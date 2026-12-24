/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @brief:     Image format conversion module implementation
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-16
 */

#include "pixfmt_cvt.h"
#include "pixfmt_csc.h"
#include "verify_com.h"

#include <string.h>
#include <math.h>
#include <assert.h>

/**
 * @brief: Get the RGB component sequence from LSB / plane 0 to MSB / last plane
 */
static int pixfmt_cvt_rgb_comp_seq(const pixfmt_rgb_desc_t *desc, int comp_seq[4])
{
    bool has_alpha = (desc->comp_bits[3] > 0);
    int  slen;
    int  rgb_seq[3];

    if (desc->order == PIXFMT_RGB_ORDER_RGB) {
        rgb_seq[0] = 0;
        rgb_seq[1] = 1;
        rgb_seq[2] = 2;
    }
    else {
        rgb_seq[0] = 2;
        rgb_seq[1] = 1;
        rgb_seq[2] = 0;
    }

    if (has_alpha) {
        slen = 4;
        if (desc->alpha_pos == PIXFMT_ALPHA_AT_LSB) {
            comp_seq[0] = 3;
            comp_seq[1] = rgb_seq[0];
            comp_seq[2] = rgb_seq[1];
            comp_seq[3] = rgb_seq[2];
        }
        else {
            comp_seq[0] = rgb_seq[0];
            comp_seq[1] = rgb_seq[1];
            comp_seq[2] = rgb_seq[2];
            comp_seq[3] = 3;
        }
    }
    else {
        slen        = 3;
        comp_seq[0] = rgb_seq[0];
        comp_seq[1] = rgb_seq[1];
        comp_seq[2] = rgb_seq[2];
    }

    return slen;
}

static uint32_t pixfmt_cvt_comp_mask(int bits)
{
    return (bits >= 32) ? 0xFFFFFFFFu : ((1u << bits) - 1u);
}

static void pixfmt_cvt_rgb_calc_param(const pixfmt_attr_t *attr,
                                      int                  comp_seq[4],
                                      int                 *seq_len_out,
                                      int                  comp_offset[4],
                                      int                  comp_shift[4],
                                      int                  comp_mask[4],
                                      int                 *pixel_bytes)
{
    const pixfmt_rgb_desc_t *desc = attr->desc.rgb;
    int                      slen = pixfmt_cvt_rgb_comp_seq(desc, comp_seq);

    if (pixfmt_is_bitpacked(attr->bit_align)) {
        int bit_pos = 0;
        for (int i = 0; i < slen; i++) {
            int ci           = comp_seq[i];
            comp_shift[ci]   = bit_pos;
            comp_mask[ci]    = (1 << desc->comp_bits[ci]) - 1;
            comp_offset[ci]  = 0;
            bit_pos         += desc->comp_bits[ci];
        }
        *pixel_bytes = ALIGN_N_DIV(bit_pos, 8) / 8;
    }
    else {
        int byte_pos = 0;
        for (int i = 0; i < slen; i++) {
            int ci           = comp_seq[i];
            int stride       = ALIGN_N_DIV(desc->comp_bits[ci], 8) / 8;
            comp_offset[ci]  = byte_pos;
            comp_shift[ci]   = 0;
            comp_mask[ci]    = (1 << desc->comp_bits[ci]) - 1;
            byte_pos        += stride;
        }
        *pixel_bytes = byte_pos;
    }

    *seq_len_out = slen;
}

static uint32_t pixfmt_cvt_rgb_read_comp(
    const uint8_t *pixel, int byte_offset, int bit_shift, int mask, bool is_bitpacked, int pixel_bytes)
{
    if (mask == 0)
        return 0;
    if (is_bitpacked) {
        uint64_t val = 0;
        memcpy(&val, pixel, pixel_bytes);
        return (uint32_t)((val >> bit_shift) & mask);
    }
    else {
        const uint8_t *ptr = pixel + byte_offset;
        if (mask <= 0xFF) {
            return *ptr & mask;
        }
        else {
            uint16_t val = 0;
            memcpy(&val, ptr, sizeof(val));
            return val & mask;
        }
    }
}

static void pixfmt_cvt_rgb_write_comp(
    uint8_t *pixel, int byte_offset, int bit_shift, int mask, uint32_t value, bool is_bitpacked, int pixel_bytes)
{
    if (mask == 0)
        return;
    if (is_bitpacked) {
        uint64_t val = 0;
        memcpy(&val, pixel, pixel_bytes);
        val &= ~((uint64_t)mask << bit_shift);
        val |= ((uint64_t)(value & mask) << bit_shift);
        memcpy(pixel, &val, pixel_bytes);
    }
    else {
        uint8_t *ptr = pixel + byte_offset;
        if (mask <= 0xFF) {
            *ptr = (uint8_t)(value & mask);
        }
        else {
            uint16_t val = 0;
            memcpy(&val, ptr, sizeof(val));
            val = (val & ~mask) | (value & mask);
            memcpy(ptr, &val, sizeof(val));
        }
    }
}

static uint32_t pixfmt_cvt_scale_comp(uint32_t val, int src_bits, int dst_bits)
{
    if (src_bits == dst_bits || src_bits == 0 || dst_bits == 0)
        return val;
    if (dst_bits > src_bits) {
        int shift = dst_bits - src_bits;
        return (val << shift) | (val >> (src_bits - shift > 0 ? src_bits - shift : 0));
    }
    else {
        int src_max = (1 << src_bits) - 1;
        int dst_max = (1 << dst_bits) - 1;
        return (val * dst_max + src_max / 2) / src_max;
    }
}

static const uint8_t *pixfmt_cvt_plane_base(const pixfmt_frame_t *frame, int plane_idx);
static int            pixfmt_cvt_impl_r2r_planar(const pixfmt_frame_t *frame0,
                                                 pixfmt_frame_t       *frame1,
                                                 const pixfmt_attr_t  *src_attr,
                                                 const pixfmt_attr_t  *dst_attr);

/**
 * @brief: Convert between two RGB frames (same layout family)
 */
static int pixfmt_cvt_impl_r2r(const pixfmt_frame_t *frame0, pixfmt_frame_t *frame1)
{
    assert(frame0 && frame1);
    assert(pixfmt_is_rgb(frame0->fmt));
    assert(pixfmt_is_rgb(frame1->fmt));

    const pixfmt_attr_t *src_attr = pixfmt_get_attr(frame0->fmt);
    const pixfmt_attr_t *dst_attr = pixfmt_get_attr(frame1->fmt);
    assert(src_attr && dst_attr);
    const pixfmt_rgb_desc_t *src_desc      = src_attr->desc.rgb;
    const pixfmt_rgb_desc_t *dst_desc      = dst_attr->desc.rgb;
    const bool               src_has_alpha = (src_desc->comp_bits[3] > 0);
    const bool               dst_has_alpha = (dst_desc->comp_bits[3] > 0);
    const int                max_alpha_val = (1 << dst_desc->comp_bits[3]) - 1;
    const bool               src_packed    = pixfmt_is_bitpacked(src_attr->bit_align);
    const bool               dst_packed    = pixfmt_is_bitpacked(dst_attr->bit_align);

    /* if same format, just copy */
    if (frame0->fmt == frame1->fmt) {
        if (src_desc->is_planar) {
            if (frame0->layout_type != PIXFMT_LAYOUT_TYPE_RASTER ||
                frame1->layout_type != PIXFMT_LAYOUT_TYPE_RASTER ||
                frame0->u.raster.nb_planes != frame1->u.raster.nb_planes)
                return -1;
            for (uint32_t p = 0; p < frame0->u.raster.nb_planes; p++) {
                const uint8_t *sp = pixfmt_cvt_plane_base(frame0, (int)p);
                const uint8_t *dp = pixfmt_cvt_plane_base(frame1, (int)p);
                if (!sp || !dp)
                    return -1;
                uint32_t spitch        = frame0->u.raster.planes[p].row_pitch;
                uint32_t dpitch        = frame1->u.raster.planes[p].row_pitch;
                uint32_t copy_row_size = MIN(spitch, dpitch);
                for (uint32_t i = 0; i < frame0->hgt; i++) {
                    memcpy((uint8_t *)dp + (size_t)i * dpitch, sp + (size_t)i * spitch, copy_row_size);
                }
            }
            return 0;
        }
        const uint32_t src_pitch     = frame0->u.raster.planes[0].row_pitch;
        const uint32_t dst_pitch     = frame1->u.raster.planes[0].row_pitch;
        const uint8_t *src_addr      = (const uint8_t *)frame0->bos[0].addr;
        uint8_t       *dst_addr      = (uint8_t *)frame1->bos[0].addr;
        int            copy_row_size = MIN(src_pitch, dst_pitch);
        for (uint32_t i = 0; i < frame0->hgt; i++) {
            memcpy(dst_addr + i * dst_pitch, src_addr + i * src_pitch, copy_row_size);
        }
        return 0;
    }

    if (src_desc->is_planar || dst_desc->is_planar)
        return pixfmt_cvt_impl_r2r_planar(frame0, frame1, src_attr, dst_attr);

    const uint32_t src_pitch = frame0->u.raster.planes[0].row_pitch;
    const uint32_t dst_pitch = frame1->u.raster.planes[0].row_pitch;
    const uint8_t *src_addr  = (const uint8_t *)frame0->bos[0].addr;
    uint8_t       *dst_addr  = (uint8_t *)frame1->bos[0].addr;

    /* do R2R */
    int src_seq[4] = {0}, src_offset[4] = {0}, src_shift[4] = {0}, src_mask[4] = {0}, src_pbytes = 0;
    int dst_seq[4] = {0}, dst_offset[4] = {0}, dst_shift[4] = {0}, dst_mask[4] = {0}, dst_pbytes = 0;
    int src_slen = 0, dst_slen = 0;

    pixfmt_cvt_rgb_calc_param(src_attr, src_seq, &src_slen, src_offset, src_shift, src_mask, &src_pbytes);
    pixfmt_cvt_rgb_calc_param(dst_attr, dst_seq, &dst_slen, dst_offset, dst_shift, dst_mask, &dst_pbytes);

    for (uint32_t i = 0; i < frame0->hgt; i++) {
        const uint8_t *psrc = src_addr + i * src_pitch;
        uint8_t       *pdst = dst_addr + i * dst_pitch;

        for (uint32_t j = 0; j < frame0->wid; j++) {
            uint32_t r = pixfmt_cvt_rgb_read_comp(psrc, src_offset[0], src_shift[0], src_mask[0],
                                                  src_packed, src_pbytes);
            uint32_t g = pixfmt_cvt_rgb_read_comp(psrc, src_offset[1], src_shift[1], src_mask[1],
                                                  src_packed, src_pbytes);
            uint32_t b = pixfmt_cvt_rgb_read_comp(psrc, src_offset[2], src_shift[2], src_mask[2],
                                                  src_packed, src_pbytes);
            uint32_t a = dst_has_alpha ? max_alpha_val : 0;

            r = pixfmt_cvt_scale_comp(r, src_desc->comp_bits[0], dst_desc->comp_bits[0]);
            g = pixfmt_cvt_scale_comp(g, src_desc->comp_bits[1], dst_desc->comp_bits[1]);
            b = pixfmt_cvt_scale_comp(b, src_desc->comp_bits[2], dst_desc->comp_bits[2]);
            if (src_has_alpha) {
                a = pixfmt_cvt_rgb_read_comp(psrc, src_offset[3], src_shift[3], src_mask[3],
                                             src_packed, src_pbytes);
                a = pixfmt_cvt_scale_comp(a, src_desc->comp_bits[3], dst_desc->comp_bits[3]);
            }

            pixfmt_cvt_rgb_write_comp(pdst, dst_offset[0], dst_shift[0], dst_mask[0], r, dst_packed,
                                      dst_pbytes);
            pixfmt_cvt_rgb_write_comp(pdst, dst_offset[1], dst_shift[1], dst_mask[1], g, dst_packed,
                                      dst_pbytes);
            pixfmt_cvt_rgb_write_comp(pdst, dst_offset[2], dst_shift[2], dst_mask[2], b, dst_packed,
                                      dst_pbytes);
            if (dst_has_alpha)
                pixfmt_cvt_rgb_write_comp(pdst, dst_offset[3], dst_shift[3], dst_mask[3], a,
                                          dst_packed, dst_pbytes);

            psrc += src_pbytes;
            pdst += dst_pbytes;
        }
    }

    return 0;
}

/**
 * @brief: Get the base address of a raster plane
 */
static const uint8_t *pixfmt_cvt_plane_base(const pixfmt_frame_t *frame, int plane_idx)
{
    if (frame->layout_type != PIXFMT_LAYOUT_TYPE_RASTER)
        return NULL;
    if (plane_idx < 0 || plane_idx >= (int)frame->u.raster.nb_planes)
        return NULL;

    const pixfmt_plane_t *p = &frame->u.raster.planes[plane_idx];
    if (p->bo_idx >= frame->nb_bos)
        return NULL;

    const uint8_t *base = (const uint8_t *)frame->bos[p->bo_idx].addr;
    return base ? base + p->plane_offset : NULL;
}

/**
 * @brief: Get the storage bytes of one planar RGB component
 */
static int pixfmt_cvt_planar_comp_bytes(int bits)
{
    return ALIGN_N_DIV(bits, 8) / 8;
}

/**
 * @brief: Read one planar RGB component value
 */
static uint32_t pixfmt_cvt_planar_read_comp(const uint8_t *ptr, int comp_bytes, uint32_t mask)
{
    if (comp_bytes == 1) {
        return (uint32_t)(*ptr) & mask;
    }
    else if (comp_bytes == 2) {
        uint16_t val = 0;
        memcpy(&val, ptr, sizeof(val));
        return (uint32_t)val & mask;
    }
    else if (comp_bytes == 4) {
        uint32_t val = 0;
        memcpy(&val, ptr, sizeof(val));
        return val & mask;
    }
    return 0;
}

/**
 * @brief: Write one planar RGB component value
 */
static void pixfmt_cvt_planar_write_comp(uint8_t *ptr, int comp_bytes, uint32_t mask, uint32_t value)
{
    if (comp_bytes == 1) {
        *ptr = (uint8_t)(value & mask);
    }
    else if (comp_bytes == 2) {
        uint16_t val = 0;
        memcpy(&val, ptr, sizeof(val));
        val = (uint16_t)((val & ~mask) | (value & mask));
        memcpy(ptr, &val, sizeof(val));
    }
    else if (comp_bytes == 4) {
        uint32_t val = 0;
        memcpy(&val, ptr, sizeof(val));
        val = (val & ~mask) | (value & mask);
        memcpy(ptr, &val, sizeof(val));
    }
}

/**
 * @brief: Convert planar RGB frames (or planar <-> interleaved)
 */
static int pixfmt_cvt_impl_r2r_planar(const pixfmt_frame_t *frame0,
                                      pixfmt_frame_t       *frame1,
                                      const pixfmt_attr_t  *src_attr,
                                      const pixfmt_attr_t  *dst_attr)
{
    const pixfmt_rgb_desc_t *src_desc      = src_attr->desc.rgb;
    const pixfmt_rgb_desc_t *dst_desc      = dst_attr->desc.rgb;
    const bool               src_planar    = src_desc->is_planar;
    const bool               dst_planar    = dst_desc->is_planar;
    const bool               src_has_alpha = (src_desc->comp_bits[3] > 0);
    const bool               dst_has_alpha = (dst_desc->comp_bits[3] > 0);
    const int                max_alpha_val = (1 << dst_desc->comp_bits[3]) - 1;

    int src_seq[4] = {0}, src_offset[4] = {0}, src_shift[4] = {0}, src_mask[4] = {0}, src_pbytes = 0;
    int dst_seq[4] = {0}, dst_offset[4] = {0}, dst_shift[4] = {0}, dst_mask[4] = {0}, dst_pbytes = 0;
    int      src_slen = 0, dst_slen = 0;
    int      src_plane_of_comp[4] = {0};
    int      dst_plane_of_comp[4] = {0};
    int      src_comp_bytes[4]    = {0};
    int      dst_comp_bytes[4]    = {0};
    uint32_t src_comp_mask[4]     = {0};
    uint32_t dst_comp_mask[4]     = {0};

    if (src_planar) {
        src_slen = pixfmt_cvt_rgb_comp_seq(src_desc, src_seq);
        if (frame0->layout_type != PIXFMT_LAYOUT_TYPE_RASTER || (int)frame0->u.raster.nb_planes < src_slen)
            return -1;
        for (int p = 0; p < src_slen; p++) {
            int ci                = src_seq[p];
            src_plane_of_comp[ci] = p;
            src_comp_bytes[ci]    = pixfmt_cvt_planar_comp_bytes(src_desc->comp_bits[ci]);
            src_comp_mask[ci]     = pixfmt_cvt_comp_mask(src_desc->comp_bits[ci]);
        }
    }
    else {
        pixfmt_cvt_rgb_calc_param(src_attr, src_seq, &src_slen, src_offset, src_shift, src_mask, &src_pbytes);
    }

    if (dst_planar) {
        dst_slen = pixfmt_cvt_rgb_comp_seq(dst_desc, dst_seq);
        if (frame1->layout_type != PIXFMT_LAYOUT_TYPE_RASTER || (int)frame1->u.raster.nb_planes < dst_slen)
            return -1;
        for (int p = 0; p < dst_slen; p++) {
            int ci                = dst_seq[p];
            dst_plane_of_comp[ci] = p;
            dst_comp_bytes[ci]    = pixfmt_cvt_planar_comp_bytes(dst_desc->comp_bits[ci]);
            dst_comp_mask[ci]     = pixfmt_cvt_comp_mask(dst_desc->comp_bits[ci]);
        }
    }
    else {
        pixfmt_cvt_rgb_calc_param(dst_attr, dst_seq, &dst_slen, dst_offset, dst_shift, dst_mask, &dst_pbytes);
    }

    const uint32_t src_pitch = src_planar ? 0 : frame0->u.raster.planes[0].row_pitch;
    const uint32_t dst_pitch = dst_planar ? 0 : frame1->u.raster.planes[0].row_pitch;
    const uint8_t *src_addr  = src_planar ? NULL : (const uint8_t *)frame0->bos[0].addr;
    uint8_t       *dst_addr  = dst_planar ? NULL : (uint8_t *)frame1->bos[0].addr;

    for (uint32_t y = 0; y < frame0->hgt; y++) {
        const uint8_t *src_prow[4] = {0};
        uint8_t       *dst_prow[4] = {0};

        if (src_planar) {
            for (int p = 0; p < src_slen; p++) {
                int            ci   = src_seq[p];
                const uint8_t *base = pixfmt_cvt_plane_base(frame0, p);
                if (!base)
                    return -1;
                src_prow[ci] = base + (size_t)y * frame0->u.raster.planes[p].row_pitch;
            }
        }
        if (dst_planar) {
            for (int p = 0; p < dst_slen; p++) {
                int            ci   = dst_seq[p];
                const uint8_t *base = pixfmt_cvt_plane_base(frame1, p);
                if (!base)
                    return -1;
                dst_prow[ci] = (uint8_t *)base + (size_t)y * frame1->u.raster.planes[p].row_pitch;
            }
        }

        const uint8_t *psrc = src_planar ? NULL : (src_addr + (size_t)y * src_pitch);
        uint8_t       *pdst = dst_planar ? NULL : (dst_addr + (size_t)y * dst_pitch);

        for (uint32_t x = 0; x < frame0->wid; x++) {
            uint32_t r, g, b;
            uint32_t a = dst_has_alpha ? max_alpha_val : 0;

            if (src_planar) {
                r = pixfmt_cvt_planar_read_comp(src_prow[0] + (size_t)x * src_comp_bytes[0],
                                                src_comp_bytes[0], src_comp_mask[0]);
                g = pixfmt_cvt_planar_read_comp(src_prow[1] + (size_t)x * src_comp_bytes[1],
                                                src_comp_bytes[1], src_comp_mask[1]);
                b = pixfmt_cvt_planar_read_comp(src_prow[2] + (size_t)x * src_comp_bytes[2],
                                                src_comp_bytes[2], src_comp_mask[2]);
                if (src_has_alpha)
                    a = pixfmt_cvt_planar_read_comp(src_prow[3] + (size_t)x * src_comp_bytes[3],
                                                    src_comp_bytes[3], src_comp_mask[3]);
            }
            else {
                bool src_packed = pixfmt_is_bitpacked(src_attr->bit_align);
                r = pixfmt_cvt_rgb_read_comp(psrc, src_offset[0], src_shift[0], src_mask[0],
                                             src_packed, src_pbytes);
                g = pixfmt_cvt_rgb_read_comp(psrc, src_offset[1], src_shift[1], src_mask[1],
                                             src_packed, src_pbytes);
                b = pixfmt_cvt_rgb_read_comp(psrc, src_offset[2], src_shift[2], src_mask[2],
                                             src_packed, src_pbytes);
                if (src_has_alpha)
                    a = pixfmt_cvt_rgb_read_comp(psrc, src_offset[3], src_shift[3], src_mask[3],
                                                 src_packed, src_pbytes);
            }

            r = pixfmt_cvt_scale_comp(r, src_desc->comp_bits[0], dst_desc->comp_bits[0]);
            g = pixfmt_cvt_scale_comp(g, src_desc->comp_bits[1], dst_desc->comp_bits[1]);
            b = pixfmt_cvt_scale_comp(b, src_desc->comp_bits[2], dst_desc->comp_bits[2]);
            if (src_has_alpha)
                a = pixfmt_cvt_scale_comp(a, src_desc->comp_bits[3], dst_desc->comp_bits[3]);

            if (dst_planar) {
                pixfmt_cvt_planar_write_comp(dst_prow[0] + (size_t)x * dst_comp_bytes[0],
                                             dst_comp_bytes[0], dst_comp_mask[0], r);
                pixfmt_cvt_planar_write_comp(dst_prow[1] + (size_t)x * dst_comp_bytes[1],
                                             dst_comp_bytes[1], dst_comp_mask[1], g);
                pixfmt_cvt_planar_write_comp(dst_prow[2] + (size_t)x * dst_comp_bytes[2],
                                             dst_comp_bytes[2], dst_comp_mask[2], b);
                if (dst_has_alpha)
                    pixfmt_cvt_planar_write_comp(dst_prow[3] + (size_t)x * dst_comp_bytes[3],
                                                 dst_comp_bytes[3], dst_comp_mask[3], a);
            }
            else {
                bool dst_packed = pixfmt_is_bitpacked(dst_attr->bit_align);
                pixfmt_cvt_rgb_write_comp(pdst, dst_offset[0], dst_shift[0], dst_mask[0], r,
                                          dst_packed, dst_pbytes);
                pixfmt_cvt_rgb_write_comp(pdst, dst_offset[1], dst_shift[1], dst_mask[1], g,
                                          dst_packed, dst_pbytes);
                pixfmt_cvt_rgb_write_comp(pdst, dst_offset[2], dst_shift[2], dst_mask[2], b,
                                          dst_packed, dst_pbytes);
                if (dst_has_alpha)
                    pixfmt_cvt_rgb_write_comp(pdst, dst_offset[3], dst_shift[3], dst_mask[3], a,
                                              dst_packed, dst_pbytes);
            }

            if (!src_planar)
                psrc += src_pbytes;
            if (!dst_planar)
                pdst += dst_pbytes;
        }
    }

    return 0;
}

/**
 * @brief: Scale one RGB component value proportionally between bit depths
 */
static uint32_t pixfmt_cvt_rgb_scale_prop(uint32_t val, int src_bits, int dst_bits)
{
    if (src_bits == dst_bits)
        return val;
    uint32_t src_max = pixfmt_cvt_comp_mask(src_bits);
    uint32_t dst_max = pixfmt_cvt_comp_mask(dst_bits);
    if (src_max == 0)
        return 0;
    return (uint32_t)(((uint64_t)val * dst_max + src_max / 2) / src_max);
}

/**
 * @brief: Round right shift, sign term compensates arithmetic right shift for negatives
 */
static int64_t pixfmt_cvt_round_shift(int64_t val, int shift)
{
    if (shift <= 0)
        return val;
    int64_t sign = (val < 0) ? -1 : 0;
    return (val + ((int64_t)1 << (shift - 1)) + sign) >> shift;
}

/**
 * @brief: Scale one RGB component between bit depths according to dither mode
 * @note: dither: 0-shift, 1-scale, 2-fill MSB (up only), 3-round shift (down only)
 */
static uint32_t pixfmt_cvt_rgb_scale_dither(uint32_t val, int src_bits, int dst_bits, int dither)
{
    if (src_bits == dst_bits)
        return val;

    if (dither == PIXFMT_DITHER_SCALE)
        return pixfmt_cvt_rgb_scale_prop(val, src_bits, dst_bits);

    uint32_t dst_max = pixfmt_cvt_comp_mask(dst_bits);
    if (src_bits < dst_bits) {
        int sh = dst_bits - src_bits;
        if (sh >= src_bits)
            return (val << sh) & dst_max;
        if (dither == PIXFMT_DITHER_FILL_MSB) /* up only */
            return ((val << sh) | (val >> (src_bits - sh))) & dst_max;
        /* PIXFMT_DITHER_SHIFT and unsupported down-only modes fall back to left shift */
        return (val << sh) & dst_max;
    }

    int sh = src_bits - dst_bits;
    if (sh <= 0)
        return val & dst_max;
    if (dither == PIXFMT_DITHER_ROUND_SHIFT) { /* down only */
        return (uint32_t)pixfmt_cvt_round_shift((int64_t)val, sh);
    }
    /* PIXFMT_DITHER_SHIFT and unsupported up-only modes use plain right shift */
    return val >> sh;
}

/**
 * @brief: Read one RGB component from a planar plane
 */
static uint32_t pixfmt_cvt_rgb_read_planar_comp(const uint8_t *ptr, int comp_bytes, uint32_t mask)
{
    if (comp_bytes == 1)
        return (uint32_t)(*ptr) & mask;
    if (comp_bytes == 2) {
        uint16_t val = 0;
        memcpy(&val, ptr, sizeof(val));
        return (uint32_t)val & mask;
    }
    if (comp_bytes == 4) {
        uint32_t val = 0;
        memcpy(&val, ptr, sizeof(val));
        return val & mask;
    }
    return 0;
}

/**
 * @brief: Write one RGB component to a planar plane
 */
static void pixfmt_cvt_rgb_write_planar_comp(uint8_t *ptr, int comp_bytes, uint32_t val)
{
    if (comp_bytes == 1) {
        *ptr = (uint8_t)val;
    }
    else if (comp_bytes == 2) {
        uint16_t v = (uint16_t)val;
        memcpy(ptr, &v, sizeof(v));
    }
    else if (comp_bytes == 4) {
        memcpy(ptr, &val, sizeof(val));
    }
}

/**
 * @brief: Convert RGB raster frame between two RGB formats (interleaved or planar)
 * @note: for planar formats, all planes share the same row stride and are tightly packed
 */
int pixfmt_cvt_rgb(const void *src,
                   int         sfmt,
                   int         sstride,
                   void       *dst,
                   int         dfmt,
                   int         dstride,
                   int         wid,
                   int         hgt,
                   int         dither)
{
    if (!src || !dst || sstride <= 0 || dstride <= 0 || wid <= 0 || hgt <= 0) {
        LOGE("pixfmt_cvt_rgb: invalid arguments!\n");
        return -1;
    }

    const pixfmt_attr_t *sattr = pixfmt_get_attr((pixfmt_e)sfmt);
    const pixfmt_attr_t *dattr = pixfmt_get_attr((pixfmt_e)dfmt);
    if (!sattr || sattr->base_type != PIXFMT_TYPE_RGB || !sattr->desc.rgb || !dattr ||
        dattr->base_type != PIXFMT_TYPE_RGB || !dattr->desc.rgb) {
        LOGE("pixfmt_cvt_rgb: not RGB formats src=%d dst=%d!\n", sfmt, dfmt);
        return -1;
    }

    const pixfmt_rgb_desc_t *sdesc       = sattr->desc.rgb;
    const pixfmt_rgb_desc_t *ddesc       = dattr->desc.rgb;
    const bool               s_planar    = sdesc->is_planar;
    const bool               d_planar    = ddesc->is_planar;
    const bool               s_has_alpha = (sdesc->comp_bits[3] > 0);
    const bool               d_has_alpha = (ddesc->comp_bits[3] > 0);
    const uint32_t           d_alpha_max = d_has_alpha ? pixfmt_cvt_comp_mask(ddesc->comp_bits[3]) : 0;

    int s_seq[4] = {0}, d_seq[4] = {0};
    int s_off[4] = {0}, d_off[4] = {0};
    int s_shift[4] = {0}, d_shift[4] = {0};
    int s_mask[4] = {0}, d_mask[4] = {0};
    int s_pbytes = 0, d_pbytes = 0;
    int s_slen = 0, d_slen = 0;
    int s_plane_of_comp[4] = {-1, -1, -1, -1};
    int d_plane_of_comp[4] = {-1, -1, -1, -1};
    int s_plane_sb[4] = {1, 1, 1, 1};
    int d_plane_sb[4] = {1, 1, 1, 1};
    bool s_packed = false, d_packed = false;

    if (s_planar) {
        s_slen = pixfmt_cvt_rgb_comp_seq(sdesc, s_seq);
        for (int p = 0; p < s_slen; p++) {
            int ci = s_seq[p];
            s_plane_of_comp[ci] = p;
            s_plane_sb[p]       = pixfmt_cvt_planar_comp_bytes(sdesc->comp_bits[ci]);
            if (s_plane_sb[p] <= 0 || s_plane_sb[p] > 4) {
                LOGE("pixfmt_cvt_rgb: unsupported planar comp bytes %d!\n", s_plane_sb[p]);
                return -1;
            }
        }
    }
    else {
        s_packed = pixfmt_is_bitpacked(sattr->bit_align);
        pixfmt_cvt_rgb_calc_param(sattr, s_seq, &s_slen, s_off, s_shift, s_mask, &s_pbytes);
    }

    if (d_planar) {
        d_slen = pixfmt_cvt_rgb_comp_seq(ddesc, d_seq);
        for (int p = 0; p < d_slen; p++) {
            int ci = d_seq[p];
            d_plane_of_comp[ci] = p;
            d_plane_sb[p]       = pixfmt_cvt_planar_comp_bytes(ddesc->comp_bits[ci]);
            if (d_plane_sb[p] <= 0 || d_plane_sb[p] > 4) {
                LOGE("pixfmt_cvt_rgb: unsupported planar comp bytes %d!\n", d_plane_sb[p]);
                return -1;
            }
        }
    }
    else {
        d_packed = pixfmt_is_bitpacked(dattr->bit_align);
        pixfmt_cvt_rgb_calc_param(dattr, d_seq, &d_slen, d_off, d_shift, d_mask, &d_pbytes);
    }

    for (int y = 0; y < hgt; y++) {
        const uint8_t *srow[4] = {NULL, NULL, NULL, NULL};
        uint8_t       *drow[4] = {NULL, NULL, NULL, NULL};
        const uint8_t *sptr    = NULL;
        uint8_t       *dptr    = NULL;

        if (s_planar) {
            for (int p = 0; p < s_slen; p++) {
                int ci = s_seq[p];
                srow[ci] = (const uint8_t *)src + (size_t)p * sstride * hgt + (size_t)y * sstride;
            }
        }
        else {
            sptr = (const uint8_t *)src + (size_t)y * sstride;
        }

        if (d_planar) {
            for (int p = 0; p < d_slen; p++) {
                int ci = d_seq[p];
                drow[ci] = (uint8_t *)dst + (size_t)p * dstride * hgt + (size_t)y * dstride;
            }
        }
        else {
            dptr = (uint8_t *)dst + (size_t)y * dstride;
        }

        for (int x = 0; x < wid; x++) {
            uint32_t v[4]   = {0, 0, 0, 0};
            uint32_t out[4] = {0, 0, 0, 0};

            if (s_planar) {
                for (int ci = 0; ci < 4; ci++) {
                    int p = s_plane_of_comp[ci];
                    if (p < 0)
                        continue;
                    int      sb   = s_plane_sb[p];
                    uint32_t mask = pixfmt_cvt_comp_mask(sdesc->comp_bits[ci]);
                    if (sb == 1)
                        v[ci] = (uint32_t)srow[ci][x] & mask;
                    else
                        v[ci] = pixfmt_cvt_rgb_read_planar_comp(srow[ci] + (size_t)x * sb, sb, mask);
                }
            }
            else {
                if (!sptr)
                    return -1;
                v[0] = pixfmt_cvt_rgb_read_comp(sptr, s_off[0], s_shift[0], s_mask[0], s_packed,
                                                s_pbytes);
                v[1] = pixfmt_cvt_rgb_read_comp(sptr, s_off[1], s_shift[1], s_mask[1], s_packed,
                                                s_pbytes);
                v[2] = pixfmt_cvt_rgb_read_comp(sptr, s_off[2], s_shift[2], s_mask[2], s_packed,
                                                s_pbytes);
                if (s_has_alpha)
                    v[3] = pixfmt_cvt_rgb_read_comp(sptr, s_off[3], s_shift[3], s_mask[3],
                                                    s_packed, s_pbytes);
            }

            out[0] = pixfmt_cvt_rgb_scale_dither(v[0], sdesc->comp_bits[0], ddesc->comp_bits[0],
                                                 dither);
            out[1] = pixfmt_cvt_rgb_scale_dither(v[1], sdesc->comp_bits[1], ddesc->comp_bits[1],
                                                 dither);
            out[2] = pixfmt_cvt_rgb_scale_dither(v[2], sdesc->comp_bits[2], ddesc->comp_bits[2],
                                                 dither);
            if (d_has_alpha) {
                if (s_has_alpha)
                    out[3] = pixfmt_cvt_rgb_scale_dither(v[3], sdesc->comp_bits[3],
                                                         ddesc->comp_bits[3], dither);
                else
                    out[3] = d_alpha_max;
            }

            if (d_planar) {
                for (int ci = 0; ci < 4; ci++) {
                    int p = d_plane_of_comp[ci];
                    if (p < 0)
                        continue;
                    int      sb   = d_plane_sb[p];
                    uint32_t mask = pixfmt_cvt_comp_mask(ddesc->comp_bits[ci]);
                    uint32_t val  = out[ci] & mask;
                    if (sb == 1)
                        drow[ci][x] = (uint8_t)val;
                    else
                        pixfmt_cvt_rgb_write_planar_comp(drow[ci] + (size_t)x * sb, sb, val);
                }
            }
            else {
                if (!dptr)
                    return -1;
                memset(dptr, 0, d_pbytes);
                pixfmt_cvt_rgb_write_comp(dptr, d_off[0], d_shift[0], d_mask[0], out[0], d_packed,
                                          d_pbytes);
                pixfmt_cvt_rgb_write_comp(dptr, d_off[1], d_shift[1], d_mask[1], out[1], d_packed,
                                          d_pbytes);
                pixfmt_cvt_rgb_write_comp(dptr, d_off[2], d_shift[2], d_mask[2], out[2], d_packed,
                                          d_pbytes);
                if (d_has_alpha)
                    pixfmt_cvt_rgb_write_comp(dptr, d_off[3], d_shift[3], d_mask[3], out[3],
                                              d_packed, d_pbytes);
            }

            if (!s_planar)
                sptr += s_pbytes;
            if (!d_planar)
                dptr += d_pbytes;
        }
    }

    return 0;
}

/* ================= YUV raster conversion implementation ================= */
typedef struct pixfmt_cvt_yuv_info {
    const pixfmt_attr_t     *attr;
    const pixfmt_yuv_desc_t *desc;
    pixfmt_e                 fmt;
    int                      wid;
    int                      hgt;
    int                      cw;
    int                      ch;
    int                      depth;
    uint32_t                 max_val;
    bool                     has_luma;
    bool                     has_chroma;
} pixfmt_cvt_yuv_info_t;

/**
 * @brief: Get the component character of a YUV order at the given position
 */
static char pixfmt_cvt_yuv_order_char(pixfmt_yuv_order_e order, int pos)
{
    const char *str = NULL;
    switch (order) {
    case PIXFMT_YUV_ORDER_YUV:  str = "YUV";  break;
    case PIXFMT_YUV_ORDER_YVU:  str = "YVU";  break;
    case PIXFMT_YUV_ORDER_UYV:  str = "UYV";  break;
    case PIXFMT_YUV_ORDER_VYU:  str = "VYU";  break;
    case PIXFMT_YUV_ORDER_YUYV: str = "YUYV"; break;
    case PIXFMT_YUV_ORDER_YVYU: str = "YVYU"; break;
    case PIXFMT_YUV_ORDER_UYVY: str = "UYVY"; break;
    case PIXFMT_YUV_ORDER_VYUY: str = "VYUY"; break;
    default:                    return '\0';
    }
    int len = (order >= PIXFMT_YUV_ORDER_YUYV) ? 4 : 3;
    if (pos < 0 || pos >= len)
        return '\0';
    return str[pos];
}

/**
 * @brief: Get the bit mask of one sample depth
 */
static uint32_t pixfmt_cvt_yuv_depth_mask(int depth)
{
    return (depth >= 32) ? 0xFFFFFFFFu : ((1u << depth) - 1u);
}

/**
 * @brief: Initialize YUV raster conversion geometry info
 */
static int pixfmt_cvt_yuv_info_init(pixfmt_e fmt, int wid, int hgt, pixfmt_cvt_yuv_info_t *info)
{
    memset(info, 0, sizeof(*info));
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_YUV || !attr->desc.yuv) {
        LOGE("pixfmt_cvt_yuv: invalid YUV format %d!\n", fmt);
        return -1;
    }
    const pixfmt_yuv_desc_t *desc = attr->desc.yuv;
    if (!pixfmt_yuv_desc_is_valid(desc)) {
        LOGE("pixfmt_cvt_yuv: invalid YUV desc for format %d!\n", fmt);
        return -1;
    }
    if (wid <= 0 || hgt <= 0)
        return -1;

    info->attr       = attr;
    info->desc       = desc;
    info->fmt        = fmt;
    info->wid        = wid;
    info->hgt        = hgt;
    info->depth      = attr->depth;
    info->max_val    = pixfmt_cvt_yuv_depth_mask(attr->depth);
    info->has_luma   = (desc->sampling != PIXFMT_YUV_SAMPLING_044);
    info->has_chroma = (desc->sampling != PIXFMT_YUV_SAMPLING_400);

    if (info->has_chroma) {
        switch (desc->sampling) {
        case PIXFMT_YUV_SAMPLING_444: info->cw = wid;     info->ch = hgt;     break;
        case PIXFMT_YUV_SAMPLING_422: info->cw = wid / 2; info->ch = hgt;     break;
        case PIXFMT_YUV_SAMPLING_420: info->cw = wid / 2; info->ch = hgt / 2; break;
        case PIXFMT_YUV_SAMPLING_440: info->cw = wid;     info->ch = hgt / 2; break;
        case PIXFMT_YUV_SAMPLING_411: info->cw = wid / 4; info->ch = hgt;     break;
        case PIXFMT_YUV_SAMPLING_410: info->cw = wid / 4; info->ch = hgt / 4; break;
        case PIXFMT_YUV_SAMPLING_044: info->cw = wid;     info->ch = hgt;     break;
        default:                      return -1;
        }
        if (info->cw <= 0 || info->ch <= 0)
            return -1;
    }
    return 0;
}

/**
 * @brief: Read one scalar YUV sample from unpacked/16bit storage
 */
static uint32_t pixfmt_cvt_yuv_read_scalar(const uint8_t *ptr, const pixfmt_attr_t *attr)
{
    if (attr->depth > 8) {
        uint16_t v = 0;
        memcpy(&v, ptr, sizeof(v));
        if (attr->bit_align == PIXFMT_MSB_ALIGN) {
            if (attr->depth < 16)
                v = (uint16_t)(v >> (16 - attr->depth));
        }
        else {
            v = (uint16_t)(v & pixfmt_cvt_yuv_depth_mask(attr->depth));
        }
        return (uint32_t)v;
    }
    return (uint32_t)(*ptr) & pixfmt_cvt_yuv_depth_mask(attr->depth);
}

/**
 * @brief: Write one scalar YUV sample to unpacked/16bit storage
 */
static void pixfmt_cvt_yuv_write_scalar(uint8_t *ptr, const pixfmt_attr_t *attr, uint32_t val)
{
    uint32_t mask = pixfmt_cvt_yuv_depth_mask(attr->depth);
    val          &= mask;
    if (attr->depth > 8) {
        uint16_t v = (uint16_t)val;
        if (attr->bit_align == PIXFMT_MSB_ALIGN && attr->depth < 16)
            v = (uint16_t)(val << (16 - attr->depth));
        memcpy(ptr, &v, sizeof(v));
    }
    else {
        *ptr = (uint8_t)val;
    }
}

/**
 * @brief: Unpack 4 x 10bit values from 5 bytes, LSB first
 */
static void pixfmt_cvt_yuv_unpack_bit10_4(const uint8_t *src, uint32_t vals[4])
{
    vals[0] = (uint32_t)src[0] | ((uint32_t)(src[1] & 0x03) << 8);
    vals[1] = (uint32_t)(src[1] >> 2) | ((uint32_t)(src[2] & 0x0F) << 6);
    vals[2] = (uint32_t)(src[2] >> 4) | ((uint32_t)(src[3] & 0x3F) << 4);
    vals[3] = (uint32_t)(src[3] >> 6) | ((uint32_t)src[4] << 2);
}

/**
 * @brief: Pack 4 x 10bit values into 5 bytes, LSB first
 */
static void pixfmt_cvt_yuv_pack_bit10_4(uint8_t *dst, const uint32_t vals[4])
{
    dst[0] = (uint8_t)(vals[0] & 0xFF);
    dst[1] = (uint8_t)(((vals[1] & 0x3F) << 2) | ((vals[0] >> 8) & 0x03));
    dst[2] = (uint8_t)(((vals[2] & 0x0F) << 4) | ((vals[1] >> 6) & 0x0F));
    dst[3] = (uint8_t)(((vals[3] & 0x03) << 6) | ((vals[2] >> 4) & 0x3F));
    dst[4] = (uint8_t)((vals[3] >> 2) & 0xFF);
}

/**
 * @brief: Read one sub-byte sample (R1/R2/R4, MSB first in byte)
 */
static uint32_t pixfmt_cvt_yuv_read_subbyte(const uint8_t *row, int x, int depth)
{
    int group = 8 / depth;
    int shift = 8 - depth * ((x % group) + 1);
    return (uint32_t)(row[x / group] >> shift) & pixfmt_cvt_yuv_depth_mask(depth);
}

/**
 * @brief: Write one sub-byte sample (R1/R2/R4, MSB first in byte)
 */
static void pixfmt_cvt_yuv_write_subbyte(uint8_t *row, int x, int depth, uint32_t val)
{
    int     group = 8 / depth;
    int     shift = 8 - depth * ((x % group) + 1);
    uint8_t mask  = (uint8_t)(pixfmt_cvt_yuv_depth_mask(depth) << shift);
    row[x / group] = (uint8_t)((row[x / group] & ~mask) |
                               ((val & pixfmt_cvt_yuv_depth_mask(depth)) << shift));
}

/**
 * @brief: Decode one luma plane row region into canonical uint16 samples
 */
static int pixfmt_cvt_yuv_decode_luma(
    const pixfmt_attr_t *attr, const uint8_t *plane, int pitch, int wid, int hgt, uint16_t *dst)
{
    if (!plane || !dst || pitch <= 0)
        return -1;

    if (attr->bit_align == PIXFMT_BIT_PACKED && attr->depth <= 4) {
        int group = 8 / attr->depth;
        if (wid % group != 0) {
            LOGE("pixfmt_cvt_yuv_decode_luma: width %d not aligned to %d!\n", wid, group);
            return -1;
        }
        for (int y = 0; y < hgt; y++) {
            const uint8_t *row = plane + (size_t)y * pitch;
            for (int x = 0; x < wid; x++)
                dst[(size_t)y * wid + x] = (uint16_t)pixfmt_cvt_yuv_read_subbyte(row, x, attr->depth);
        }
        return 0;
    }
    if (attr->bit_align == PIXFMT_BIT_PACKED && attr->depth == 10) {
        if (wid % 4 != 0) {
            LOGE("pixfmt_cvt_yuv_decode_luma: width %d not aligned to 4!\n", wid);
            return -1;
        }
        for (int y = 0; y < hgt; y++) {
            const uint8_t *row = plane + (size_t)y * pitch;
            for (int x = 0; x < wid; x += 4) {
                uint32_t vals[4] = {0};
                pixfmt_cvt_yuv_unpack_bit10_4(row + (size_t)(x / 4) * 5, vals);
                for (int k = 0; k < 4; k++)
                    dst[(size_t)y * wid + x + k] = (uint16_t)vals[k];
            }
        }
        return 0;
    }

    int sb = (attr->depth > 8) ? 2 : 1;
    for (int y = 0; y < hgt; y++) {
        const uint8_t *row = plane + (size_t)y * pitch;
        for (int x = 0; x < wid; x++)
            dst[(size_t)y * wid + x] =
                (uint16_t)pixfmt_cvt_yuv_read_scalar(row + (size_t)x * sb, attr);
    }
    return 0;
}

/**
 * @brief: Encode canonical uint16 luma samples into one luma plane
 */
static int pixfmt_cvt_yuv_encode_luma(const pixfmt_attr_t *attr,
                                      uint8_t             *plane,
                                      int                  pitch,
                                      int                  wid,
                                      int                  hgt,
                                      const uint16_t      *src)
{
    if (!plane || !src || pitch <= 0)
        return -1;

    if (attr->bit_align == PIXFMT_BIT_PACKED && attr->depth <= 4) {
        int group = 8 / attr->depth;
        if (wid % group != 0) {
            LOGE("pixfmt_cvt_yuv_encode_luma: width %d not aligned to %d!\n", wid, group);
            return -1;
        }
        int row_bytes = wid * attr->depth / 8;
        for (int y = 0; y < hgt; y++) {
            uint8_t *row = plane + (size_t)y * pitch;
            memset(row, 0, row_bytes);
            for (int x = 0; x < wid; x++)
                pixfmt_cvt_yuv_write_subbyte(row, x, attr->depth, src[(size_t)y * wid + x]);
        }
        return 0;
    }
    if (attr->bit_align == PIXFMT_BIT_PACKED && attr->depth == 10) {
        if (wid % 4 != 0) {
            LOGE("pixfmt_cvt_yuv_encode_luma: width %d not aligned to 4!\n", wid);
            return -1;
        }
        uint32_t mask = pixfmt_cvt_yuv_depth_mask(attr->depth);
        for (int y = 0; y < hgt; y++) {
            uint8_t *row = plane + (size_t)y * pitch;
            for (int x = 0; x < wid; x += 4) {
                uint32_t vals[4] = {0};
                for (int k = 0; k < 4; k++)
                    vals[k] = src[(size_t)y * wid + x + k] & mask;
                pixfmt_cvt_yuv_pack_bit10_4(row + (size_t)(x / 4) * 5, vals);
            }
        }
        return 0;
    }

    int sb = (attr->depth > 8) ? 2 : 1;
    for (int y = 0; y < hgt; y++) {
        uint8_t *row = plane + (size_t)y * pitch;
        for (int x = 0; x < wid; x++)
            pixfmt_cvt_yuv_write_scalar(row + (size_t)x * sb, attr, src[(size_t)y * wid + x]);
    }
    return 0;
}

/**
 * @brief: Decode one scalar YUV plane into canonical uint16 samples
 */
static int pixfmt_cvt_yuv_decode_plane(
    const pixfmt_attr_t *attr, const uint8_t *plane, int pitch, int wid, int hgt, uint16_t *dst)
{
    if (!plane || !dst || pitch <= 0)
        return -1;
    int sb = (attr->depth > 8) ? 2 : 1;
    for (int y = 0; y < hgt; y++) {
        const uint8_t *row = plane + (size_t)y * pitch;
        for (int x = 0; x < wid; x++)
            dst[(size_t)y * wid + x] =
                (uint16_t)pixfmt_cvt_yuv_read_scalar(row + (size_t)x * sb, attr);
    }
    return 0;
}

/**
 * @brief: Encode canonical uint16 samples into one scalar YUV plane
 */
static int pixfmt_cvt_yuv_encode_plane(const pixfmt_attr_t *attr,
                                       uint8_t             *plane,
                                       int                  pitch,
                                       int                  wid,
                                       int                  hgt,
                                       const uint16_t      *src)
{
    if (!plane || !src || pitch <= 0)
        return -1;
    int sb = (attr->depth > 8) ? 2 : 1;
    for (int y = 0; y < hgt; y++) {
        uint8_t *row = plane + (size_t)y * pitch;
        for (int x = 0; x < wid; x++)
            pixfmt_cvt_yuv_write_scalar(row + (size_t)x * sb, attr, src[(size_t)y * wid + x]);
    }
    return 0;
}

/**
 * @brief: Decode a YUV raster format into canonical Y/U/V uint16 planes
 */
static int pixfmt_cvt_yuv_decode(const void *srcs[3],
                                 int         sfmt,
                                 const int   sstrides[3],
                                 int         wid,
                                 int         hgt,
                                 uint16_t  **ret_y,
                                 uint16_t  **ret_u,
                                 uint16_t  **ret_v)
{
    *ret_y = *ret_u = *ret_v = NULL;

    if (!srcs || !sstrides || !srcs[0] || sstrides[0] <= 0)
        return -1;

    pixfmt_cvt_yuv_info_t info;
    if (pixfmt_cvt_yuv_info_init((pixfmt_e)sfmt, wid, hgt, &info) != 0)
        return -1;

    const pixfmt_attr_t     *attr = info.attr;
    const pixfmt_yuv_desc_t *desc = info.desc;
    uint16_t                *y    = NULL;
    uint16_t                *u    = NULL;
    uint16_t                *v    = NULL;

    if (info.has_luma) {
        y = (uint16_t *)calloc((size_t)wid * hgt, sizeof(uint16_t));
        if (!y)
            goto fail;
    }
    if (info.has_chroma) {
        u = (uint16_t *)calloc((size_t)info.cw * info.ch, sizeof(uint16_t));
        v = (uint16_t *)calloc((size_t)info.cw * info.ch, sizeof(uint16_t));
        if (!u || !v)
            goto fail;
    }

    int ret = -1;

    if (desc->layout == PIXFMT_YUV_LAYOUT_PLANAR) {
        if (desc->sampling == PIXFMT_YUV_SAMPLING_400) {
            if (pixfmt_cvt_yuv_decode_luma(attr, (const uint8_t *)srcs[0], sstrides[0], wid, hgt, y) !=
                0)
                goto done;
            ret = 0;
            goto done;
        }

        if (!srcs[1] || !srcs[2] || sstrides[1] <= 0 || sstrides[2] <= 0)
            goto done;

        const uint8_t *py        = (const uint8_t *)srcs[0];
        const uint8_t *pu        = NULL;
        const uint8_t *pv        = NULL;
        int            pu_stride = 0;
        int            pv_stride = 0;
        char           c1        = pixfmt_cvt_yuv_order_char(desc->order, 1);
        char           c2        = pixfmt_cvt_yuv_order_char(desc->order, 2);
        if (c1 == 'U' && c2 == 'V') {
            pu        = (const uint8_t *)srcs[1];
            pu_stride = sstrides[1];
            pv        = (const uint8_t *)srcs[2];
            pv_stride = sstrides[2];
        }
        else if (c1 == 'V' && c2 == 'U') {
            pv        = (const uint8_t *)srcs[1];
            pv_stride = sstrides[1];
            pu        = (const uint8_t *)srcs[2];
            pu_stride = sstrides[2];
        }
        else {
            LOGE("pixfmt_cvt_yuv_decode: bad planar order %d!\n", desc->order);
            goto done;
        }

        if (pixfmt_cvt_yuv_decode_plane(attr, py, sstrides[0], wid, hgt, y) != 0 ||
            pixfmt_cvt_yuv_decode_plane(attr, pu, pu_stride, info.cw, info.ch, u) != 0 ||
            pixfmt_cvt_yuv_decode_plane(attr, pv, pv_stride, info.cw, info.ch, v) != 0)
            goto done;
        ret = 0;
    }
    else if (desc->layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR) {
        if (!srcs[1] || sstrides[1] <= 0)
            goto done;

        const uint8_t *py        = (const uint8_t *)srcs[0];
        const uint8_t *pc        = (const uint8_t *)srcs[1];
        int            py_stride = sstrides[0];
        int            pc_stride = sstrides[1];
        char           c1        = pixfmt_cvt_yuv_order_char(desc->order, 1);
        char           c2        = pixfmt_cvt_yuv_order_char(desc->order, 2);
        if (!((c1 == 'U' && c2 == 'V') || (c1 == 'V' && c2 == 'U'))) {
            LOGE("pixfmt_cvt_yuv_decode: bad semiplanar order %d!\n", desc->order);
            goto done;
        }

        if (pixfmt_cvt_yuv_decode_luma(attr, py, py_stride, wid, hgt, y) != 0)
            goto done;

        if (attr->bit_align == PIXFMT_BIT_PACKED && attr->depth == 10) {
            int n = 2 * info.cw;
            if (n % 4 != 0) {
                LOGE("pixfmt_cvt_yuv_decode: chroma width %d not aligned for bit10!\n", n);
                goto done;
            }
            for (int yy = 0; yy < info.ch; yy++) {
                const uint8_t *row = pc + (size_t)yy * pc_stride;
                for (int x = 0; x < n; x += 4) {
                    uint32_t vals[4] = {0};
                    pixfmt_cvt_yuv_unpack_bit10_4(row + (size_t)(x / 4) * 5, vals);
                    for (int k = 0; k < 4; k++) {
                        int   sx = (x + k) / 2;
                        char  cc = (((x + k) % 2) == 0) ? c1 : c2;
                        size_t idx = (size_t)yy * info.cw + sx;
                        if (cc == 'U')
                            u[idx] = (uint16_t)vals[k];
                        else
                            v[idx] = (uint16_t)vals[k];
                    }
                }
            }
        }
        else {
            int sb = (attr->depth > 8) ? 2 : 1;
            for (int yy = 0; yy < info.ch; yy++) {
                const uint8_t *row = pc + (size_t)yy * pc_stride;
                for (int xx = 0; xx < info.cw; xx++) {
                    const uint8_t *pair = row + (size_t)xx * 2 * sb;
                    uint32_t       a    = pixfmt_cvt_yuv_read_scalar(pair, attr);
                    uint32_t       b    = pixfmt_cvt_yuv_read_scalar(pair + sb, attr);
                    size_t         idx  = (size_t)yy * info.cw + xx;
                    if (c1 == 'U') {
                        u[idx] = (uint16_t)a;
                        v[idx] = (uint16_t)b;
                    }
                    else {
                        v[idx] = (uint16_t)a;
                        u[idx] = (uint16_t)b;
                    }
                }
            }
        }
        ret = 0;
    }
    else if (desc->layout == PIXFMT_YUV_LAYOUT_INTERLEAVED) {
        const uint8_t *p0     = (const uint8_t *)srcs[0];
        int            stride = sstrides[0];

        if (attr->fmt_id == PIXFMT_YUV420I_LEGACY) {
            if (wid % 2 != 0 || hgt % 2 != 0) {
                LOGE("pixfmt_cvt_yuv_decode: odd size %dx%d for YUV420I_LEGACY!\n", wid, hgt);
                goto done;
            }
            int cw = wid / 2;
            for (int yy = 0; yy < hgt; yy++) {
                const uint8_t *row = p0 + (size_t)yy * stride;
                for (int gx = 0; gx < cw; gx++) {
                    const uint8_t *g = row + (size_t)gx * 3;
                    y[(size_t)yy * wid + gx * 2 + 0] = g[1];
                    y[(size_t)yy * wid + gx * 2 + 1] = g[2];
                    if ((yy % 2) == 0)
                        u[(size_t)(yy / 2) * cw + gx] = g[0];
                    else
                        v[(size_t)(yy / 2) * cw + gx] = g[0];
                }
            }
            ret = 0;
        }
        else if (desc->sampling == PIXFMT_YUV_SAMPLING_044) {
            int cw = wid;
            for (int yy = 0; yy < hgt; yy++) {
                const uint8_t *row = p0 + (size_t)yy * stride;
                for (int xx = 0; xx < cw; xx++) {
                    const uint8_t *p   = row + (size_t)xx * 2;
                    uint8_t        a   = p[0];
                    uint8_t        b   = p[1];
                    size_t         idx = (size_t)yy * cw + xx;
                    if (desc->order == PIXFMT_YUV_ORDER_YVU) {
                        v[idx] = a;
                        u[idx] = b;
                    }
                    else {
                        u[idx] = a;
                        v[idx] = b;
                    }
                }
            }
            ret = 0;
        }
        else if (desc->sampling == PIXFMT_YUV_SAMPLING_444) {
            if (attr->bit_align == PIXFMT_PIXEL_PACKED) {
                if (attr->depth != 10) {
                    LOGE("pixfmt_cvt_yuv_decode: unsupported pixel packed depth %d!\n", attr->depth);
                    goto done;
                }
                for (int yy = 0; yy < hgt; yy++) {
                    const uint8_t *row = p0 + (size_t)yy * stride;
                    for (int xx = 0; xx < wid; xx++) {
                        uint32_t word = 0;
                        memcpy(&word, row + (size_t)xx * 4, sizeof(word));
                        for (int pos = 0; pos < 3; pos++) {
                            char     c   = pixfmt_cvt_yuv_order_char(desc->order, pos);
                            uint32_t val = (word >> (10 * pos)) & 0x3FFu;
                            size_t   idx = (size_t)yy * wid + xx;
                            if (c == 'Y')
                                y[idx] = (uint16_t)val;
                            else if (c == 'U')
                                u[idx] = (uint16_t)val;
                            else if (c == 'V')
                                v[idx] = (uint16_t)val;
                            else
                                goto done;
                        }
                    }
                }
                ret = 0;
            }
            else if (attr->bit_align == PIXFMT_BIT_PACKED) {
                if (attr->depth != 10) {
                    LOGE("pixfmt_cvt_yuv_decode: unsupported bitpacked depth %d!\n", attr->depth);
                    goto done;
                }
                int n = wid * 3;
                if (n % 4 != 0) {
                    LOGE("pixfmt_cvt_yuv_decode: width %d not aligned for 444 bit10!\n", wid);
                    goto done;
                }
                uint32_t *row_vals = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
                if (!row_vals)
                    goto done;
                for (int yy = 0; yy < hgt; yy++) {
                    const uint8_t *row = p0 + (size_t)yy * stride;
                    for (int g = 0; g < n / 4; g++) {
                        uint32_t vals[4] = {0};
                        pixfmt_cvt_yuv_unpack_bit10_4(row + (size_t)g * 5, vals);
                        for (int k = 0; k < 4; k++)
                            row_vals[g * 4 + k] = vals[k];
                    }
                    for (int xx = 0; xx < wid; xx++) {
                        for (int pos = 0; pos < 3; pos++) {
                            char     c   = pixfmt_cvt_yuv_order_char(desc->order, pos);
                            uint32_t val = row_vals[xx * 3 + pos];
                            size_t   idx = (size_t)yy * wid + xx;
                            if (c == 'Y')
                                y[idx] = (uint16_t)val;
                            else if (c == 'U')
                                u[idx] = (uint16_t)val;
                            else if (c == 'V')
                                v[idx] = (uint16_t)val;
                            else {
                                free(row_vals);
                                goto done;
                            }
                        }
                    }
                }
                free(row_vals);
                ret = 0;
            }
            else {
                int sb = (attr->depth > 8) ? 2 : 1;
                for (int yy = 0; yy < hgt; yy++) {
                    const uint8_t *row = p0 + (size_t)yy * stride;
                    for (int xx = 0; xx < wid; xx++) {
                        const uint8_t *pix = row + (size_t)xx * 3 * sb;
                        for (int pos = 0; pos < 3; pos++) {
                            char     c   = pixfmt_cvt_yuv_order_char(desc->order, pos);
                            uint32_t val = pixfmt_cvt_yuv_read_scalar(pix + (size_t)pos * sb, attr);
                            size_t   idx = (size_t)yy * wid + xx;
                            if (c == 'Y')
                                y[idx] = (uint16_t)val;
                            else if (c == 'U')
                                u[idx] = (uint16_t)val;
                            else if (c == 'V')
                                v[idx] = (uint16_t)val;
                            else
                                goto done;
                        }
                    }
                }
                ret = 0;
            }
        }
        else if (desc->sampling == PIXFMT_YUV_SAMPLING_422) {
            if (wid % 2 != 0) {
                LOGE("pixfmt_cvt_yuv_decode: odd width %d for 422 interleaved!\n", wid);
                goto done;
            }
            int y_pix[4] = {-1, -1, -1, -1};
            int y_seen   = 0;
            for (int pos = 0; pos < 4; pos++) {
                char c = pixfmt_cvt_yuv_order_char(desc->order, pos);
                if (c == 'Y')
                    y_pix[pos] = y_seen++;
                else if (c != 'U' && c != 'V') {
                    LOGE("pixfmt_cvt_yuv_decode: bad 422 order %d!\n", desc->order);
                    goto done;
                }
            }
            if (y_seen != 2) {
                LOGE("pixfmt_cvt_yuv_decode: bad 422 order %d!\n", desc->order);
                goto done;
            }
            int sb        = (attr->depth > 8) ? 2 : 1;
            int groups    = wid / 2;
            for (int yy = 0; yy < hgt; yy++) {
                const uint8_t *row = p0 + (size_t)yy * stride;
                for (int gx = 0; gx < groups; gx++) {
                    const uint8_t *grp = row + (size_t)gx * 4 * sb;
                    for (int pos = 0; pos < 4; pos++) {
                        char     c   = pixfmt_cvt_yuv_order_char(desc->order, pos);
                        uint32_t val = pixfmt_cvt_yuv_read_scalar(grp + (size_t)pos * sb, attr);
                        if (c == 'Y')
                            y[(size_t)yy * wid + gx * 2 + y_pix[pos]] = (uint16_t)val;
                        else if (c == 'U')
                            u[(size_t)yy * info.cw + gx] = (uint16_t)val;
                        else if (c == 'V')
                            v[(size_t)yy * info.cw + gx] = (uint16_t)val;
                        else
                            goto done;
                    }
                }
            }
            ret = 0;
        }
        else {
            LOGE("pixfmt_cvt_yuv_decode: unsupported sampling %d!\n", desc->sampling);
            goto done;
        }
    }
    else {
        LOGE("pixfmt_cvt_yuv_decode: unsupported layout %d!\n", desc->layout);
        goto done;
    }

done:
    if (ret != 0) {
        free(y);
        free(u);
        free(v);
        return -1;
    }
    *ret_y = y;
    *ret_u = u;
    *ret_v = v;
    return 0;

fail:
    free(y);
    free(u);
    free(v);
    return -1;
}

/**
 * @brief: Encode canonical Y/U/V uint16 planes into a YUV raster format
 */
static int pixfmt_cvt_yuv_encode(int             dfmt,
                                 void           *dsts[3],
                                 const int       dstrides[3],
                                 int             wid,
                                 int             hgt,
                                 const uint16_t *y,
                                 const uint16_t *u,
                                 const uint16_t *v)
{
    if (!dsts || !dstrides || !dsts[0] || dstrides[0] <= 0)
        return -1;

    pixfmt_cvt_yuv_info_t info;
    if (pixfmt_cvt_yuv_info_init((pixfmt_e)dfmt, wid, hgt, &info) != 0)
        return -1;
    if (info.has_luma && !y)
        return -1;
    if (info.has_chroma && (!u || !v))
        return -1;

    const pixfmt_attr_t     *attr = info.attr;
    const pixfmt_yuv_desc_t *desc = info.desc;

    if (desc->layout == PIXFMT_YUV_LAYOUT_PLANAR) {
        if (desc->sampling == PIXFMT_YUV_SAMPLING_400) {
            return pixfmt_cvt_yuv_encode_luma(attr, (uint8_t *)dsts[0], dstrides[0], wid, hgt, y);
        }

        if (!dsts[1] || !dsts[2] || dstrides[1] <= 0 || dstrides[2] <= 0)
            return -1;
        uint8_t *py       = (uint8_t *)dsts[0];
        uint8_t *pu       = NULL;
        uint8_t *pv       = NULL;
        int      pu_stride = 0;
        int      pv_stride = 0;
        char     c1       = pixfmt_cvt_yuv_order_char(desc->order, 1);
        char     c2       = pixfmt_cvt_yuv_order_char(desc->order, 2);
        if (c1 == 'U' && c2 == 'V') {
            pu        = (uint8_t *)dsts[1];
            pu_stride = dstrides[1];
            pv        = (uint8_t *)dsts[2];
            pv_stride = dstrides[2];
        }
        else if (c1 == 'V' && c2 == 'U') {
            pv        = (uint8_t *)dsts[1];
            pv_stride = dstrides[1];
            pu        = (uint8_t *)dsts[2];
            pu_stride = dstrides[2];
        }
        else {
            LOGE("pixfmt_cvt_yuv_encode: bad planar order %d!\n", desc->order);
            return -1;
        }
        if (pixfmt_cvt_yuv_encode_plane(attr, py, dstrides[0], wid, hgt, y) != 0 ||
            pixfmt_cvt_yuv_encode_plane(attr, pu, pu_stride, info.cw, info.ch, u) != 0 ||
            pixfmt_cvt_yuv_encode_plane(attr, pv, pv_stride, info.cw, info.ch, v) != 0)
            return -1;
        return 0;
    }
    else if (desc->layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR) {
        if (!dsts[1] || dstrides[1] <= 0)
            return -1;
        uint8_t *py        = (uint8_t *)dsts[0];
        uint8_t *pc        = (uint8_t *)dsts[1];
        int      pc_stride = dstrides[1];
        char     c1        = pixfmt_cvt_yuv_order_char(desc->order, 1);
        char     c2        = pixfmt_cvt_yuv_order_char(desc->order, 2);
        if (!((c1 == 'U' && c2 == 'V') || (c1 == 'V' && c2 == 'U'))) {
            LOGE("pixfmt_cvt_yuv_encode: bad semiplanar order %d!\n", desc->order);
            return -1;
        }
        if (pixfmt_cvt_yuv_encode_luma(attr, py, dstrides[0], wid, hgt, y) != 0)
            return -1;

        if (attr->bit_align == PIXFMT_BIT_PACKED && attr->depth == 10) {
            int n = 2 * info.cw;
            if (n % 4 != 0) {
                LOGE("pixfmt_cvt_yuv_encode: chroma width %d not aligned for bit10!\n", n);
                return -1;
            }
            uint32_t mask = pixfmt_cvt_yuv_depth_mask(attr->depth);
            for (int yy = 0; yy < info.ch; yy++) {
                uint8_t *row = pc + (size_t)yy * pc_stride;
                for (int x = 0; x < n; x += 4) {
                    uint32_t vals[4] = {0};
                    for (int k = 0; k < 4; k++) {
                        int    sx  = (x + k) / 2;
                        char   cc  = (((x + k) % 2) == 0) ? c1 : c2;
                        size_t idx = (size_t)yy * info.cw + sx;
                        vals[k]    = ((cc == 'U') ? u[idx] : v[idx]) & mask;
                    }
                    pixfmt_cvt_yuv_pack_bit10_4(row + (size_t)(x / 4) * 5, vals);
                }
            }
        }
        else {
            int sb = (attr->depth > 8) ? 2 : 1;
            for (int yy = 0; yy < info.ch; yy++) {
                uint8_t *row = pc + (size_t)yy * pc_stride;
                for (int xx = 0; xx < info.cw; xx++) {
                    uint8_t *pair = row + (size_t)xx * 2 * sb;
                    size_t   idx  = (size_t)yy * info.cw + xx;
                    uint32_t a    = (c1 == 'U') ? u[idx] : v[idx];
                    uint32_t b    = (c1 == 'U') ? v[idx] : u[idx];
                    pixfmt_cvt_yuv_write_scalar(pair, attr, a);
                    pixfmt_cvt_yuv_write_scalar(pair + sb, attr, b);
                }
            }
        }
        return 0;
    }
    else if (desc->layout == PIXFMT_YUV_LAYOUT_INTERLEAVED) {
        uint8_t *p0     = (uint8_t *)dsts[0];
        int      stride = dstrides[0];

        if (attr->fmt_id == PIXFMT_YUV420I_LEGACY) {
            if (wid % 2 != 0 || hgt % 2 != 0) {
                LOGE("pixfmt_cvt_yuv_encode: odd size %dx%d for YUV420I_LEGACY!\n", wid, hgt);
                return -1;
            }
            int cw = wid / 2;
            for (int yy = 0; yy < hgt; yy++) {
                uint8_t       *row = p0 + (size_t)yy * stride;
                const uint16_t *c   = ((yy % 2) == 0) ? u : v;
                for (int gx = 0; gx < cw; gx++) {
                    uint8_t *g = row + (size_t)gx * 3;
                    g[0]       = (uint8_t)c[(size_t)(yy / 2) * cw + gx];
                    g[1]       = (uint8_t)y[(size_t)yy * wid + gx * 2 + 0];
                    g[2]       = (uint8_t)y[(size_t)yy * wid + gx * 2 + 1];
                }
            }
            return 0;
        }
        else if (desc->sampling == PIXFMT_YUV_SAMPLING_044) {
            int cw = wid;
            for (int yy = 0; yy < hgt; yy++) {
                uint8_t *row = p0 + (size_t)yy * stride;
                for (int xx = 0; xx < cw; xx++) {
                    uint8_t *p   = row + (size_t)xx * 2;
                    size_t   idx = (size_t)yy * cw + xx;
                    if (desc->order == PIXFMT_YUV_ORDER_YVU) {
                        p[0] = (uint8_t)v[idx];
                        p[1] = (uint8_t)u[idx];
                    }
                    else {
                        p[0] = (uint8_t)u[idx];
                        p[1] = (uint8_t)v[idx];
                    }
                }
            }
            return 0;
        }
        else if (desc->sampling == PIXFMT_YUV_SAMPLING_444) {
            if (attr->bit_align == PIXFMT_PIXEL_PACKED) {
                if (attr->depth != 10) {
                    LOGE("pixfmt_cvt_yuv_encode: unsupported pixel packed depth %d!\n", attr->depth);
                    return -1;
                }
                uint32_t mask = pixfmt_cvt_yuv_depth_mask(attr->depth);
                for (int yy = 0; yy < hgt; yy++) {
                    uint8_t *row = p0 + (size_t)yy * stride;
                    for (int xx = 0; xx < wid; xx++) {
                        uint32_t word = 0;
                        size_t   idx  = (size_t)yy * wid + xx;
                        for (int pos = 0; pos < 3; pos++) {
                            char     c   = pixfmt_cvt_yuv_order_char(desc->order, pos);
                            uint32_t val = 0;
                            if (c == 'Y')
                                val = y[idx];
                            else if (c == 'U')
                                val = u[idx];
                            else if (c == 'V')
                                val = v[idx];
                            else
                                return -1;
                            word |= (val & mask) << (10 * pos);
                        }
                        memcpy(row + (size_t)xx * 4, &word, sizeof(word));
                    }
                }
                return 0;
            }
            else if (attr->bit_align == PIXFMT_BIT_PACKED) {
                if (attr->depth != 10) {
                    LOGE("pixfmt_cvt_yuv_encode: unsupported bitpacked depth %d!\n", attr->depth);
                    return -1;
                }
                int n = wid * 3;
                if (n % 4 != 0) {
                    LOGE("pixfmt_cvt_yuv_encode: width %d not aligned for 444 bit10!\n", wid);
                    return -1;
                }
                uint32_t *row_vals = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
                if (!row_vals)
                    return -1;
                uint32_t mask = pixfmt_cvt_yuv_depth_mask(attr->depth);
                for (int yy = 0; yy < hgt; yy++) {
                    uint8_t *row = p0 + (size_t)yy * stride;
                    for (int xx = 0; xx < wid; xx++) {
                        size_t idx = (size_t)yy * wid + xx;
                        for (int pos = 0; pos < 3; pos++) {
                            char     c = pixfmt_cvt_yuv_order_char(desc->order, pos);
                            uint32_t val = 0;
                            if (c == 'Y')
                                val = y[idx];
                            else if (c == 'U')
                                val = u[idx];
                            else if (c == 'V')
                                val = v[idx];
                            else {
                                free(row_vals);
                                return -1;
                            }
                            row_vals[xx * 3 + pos] = val & mask;
                        }
                    }
                    for (int g = 0; g < n / 4; g++) {
                        uint32_t vals[4] = {row_vals[g * 4 + 0], row_vals[g * 4 + 1],
                                            row_vals[g * 4 + 2], row_vals[g * 4 + 3]};
                        pixfmt_cvt_yuv_pack_bit10_4(row + (size_t)g * 5, vals);
                    }
                }
                free(row_vals);
                return 0;
            }
            else {
                int sb = (attr->depth > 8) ? 2 : 1;
                for (int yy = 0; yy < hgt; yy++) {
                    uint8_t *row = p0 + (size_t)yy * stride;
                    for (int xx = 0; xx < wid; xx++) {
                        uint8_t *pix = row + (size_t)xx * 3 * sb;
                        size_t   idx = (size_t)yy * wid + xx;
                        for (int pos = 0; pos < 3; pos++) {
                            char     c   = pixfmt_cvt_yuv_order_char(desc->order, pos);
                            uint32_t val = 0;
                            if (c == 'Y')
                                val = y[idx];
                            else if (c == 'U')
                                val = u[idx];
                            else if (c == 'V')
                                val = v[idx];
                            else
                                return -1;
                            pixfmt_cvt_yuv_write_scalar(pix + (size_t)pos * sb, attr, val);
                        }
                    }
                }
                return 0;
            }
        }
        else if (desc->sampling == PIXFMT_YUV_SAMPLING_422) {
            if (wid % 2 != 0) {
                LOGE("pixfmt_cvt_yuv_encode: odd width %d for 422 interleaved!\n", wid);
                return -1;
            }
            int y_pix[4] = {-1, -1, -1, -1};
            int y_seen   = 0;
            for (int pos = 0; pos < 4; pos++) {
                char c = pixfmt_cvt_yuv_order_char(desc->order, pos);
                if (c == 'Y')
                    y_pix[pos] = y_seen++;
                else if (c != 'U' && c != 'V') {
                    LOGE("pixfmt_cvt_yuv_encode: bad 422 order %d!\n", desc->order);
                    return -1;
                }
            }
            if (y_seen != 2) {
                LOGE("pixfmt_cvt_yuv_encode: bad 422 order %d!\n", desc->order);
                return -1;
            }
            int sb     = (attr->depth > 8) ? 2 : 1;
            int groups = wid / 2;
            for (int yy = 0; yy < hgt; yy++) {
                uint8_t *row = p0 + (size_t)yy * stride;
                for (int gx = 0; gx < groups; gx++) {
                    uint8_t *grp = row + (size_t)gx * 4 * sb;
                    for (int pos = 0; pos < 4; pos++) {
                        char     c   = pixfmt_cvt_yuv_order_char(desc->order, pos);
                        uint32_t val = 0;
                        if (c == 'Y')
                            val = y[(size_t)yy * wid + gx * 2 + y_pix[pos]];
                        else if (c == 'U')
                            val = u[(size_t)yy * info.cw + gx];
                        else if (c == 'V')
                            val = v[(size_t)yy * info.cw + gx];
                        else
                            return -1;
                        pixfmt_cvt_yuv_write_scalar(grp + (size_t)pos * sb, attr, val);
                    }
                }
            }
            return 0;
        }
        else {
            LOGE("pixfmt_cvt_yuv_encode: unsupported sampling %d!\n", desc->sampling);
            return -1;
        }
    }
    else {
        LOGE("pixfmt_cvt_yuv_encode: unsupported layout %d!\n", desc->layout);
        return -1;
    }
}

/**
 * @brief: Scale one sample between bit depths with full-range mapping
 */
static uint32_t pixfmt_cvt_yuv_scale_sample(uint32_t val, int src_depth, int dst_depth, int dither)
{
    if (src_depth == dst_depth)
        return val;

    uint32_t src_max = pixfmt_cvt_yuv_depth_mask(src_depth);
    uint32_t dst_max = pixfmt_cvt_yuv_depth_mask(dst_depth);
    if (src_max == 0)
        return 0;

    val &= src_max;
    if (dither == PIXFMT_DITHER_SCALE)
        return (uint32_t)(((uint64_t)val * dst_max + src_max / 2) / src_max);

    if (src_depth < dst_depth) {
        int sh = dst_depth - src_depth;
        if (sh >= src_depth)
            return (val << sh) & dst_max;
        if (dither == PIXFMT_DITHER_FILL_MSB)
            return ((val << sh) | (val >> (src_depth - sh))) & dst_max;
        return (val << sh) & dst_max;
    }

    int sh = src_depth - dst_depth;
    if (sh <= 0)
        return val & dst_max;
    if (dither == PIXFMT_DITHER_ROUND_SHIFT)
        return (uint32_t)pixfmt_cvt_round_shift((int64_t)val, sh) & dst_max;
    return (val >> sh) & dst_max;
}

/**
 * @brief: Quantize a resampled floating sample to destination depth
 */
static uint16_t pixfmt_cvt_yuv_quantize_resampled(
    double val, int src_depth, int dst_depth, int dither)
{
    double src_max = (double)pixfmt_cvt_yuv_depth_mask(src_depth);
    double dst_max = (double)pixfmt_cvt_yuv_depth_mask(dst_depth);
    if (val < 0.0)
        val = 0.0;
    if (val > src_max)
        val = src_max;

    if (src_depth == dst_depth) {
        uint32_t iv = (uint32_t)(val + 0.5);
        if (iv > (uint32_t)dst_max)
            iv = (uint32_t)dst_max;
        return (uint16_t)iv;
    }
    if (dither == PIXFMT_DITHER_SCALE) {
        double   out = val * (dst_max / src_max) + 0.5;
        uint32_t iv  = (uint32_t)out;
        if (iv > (uint32_t)dst_max)
            iv = (uint32_t)dst_max;
        return (uint16_t)iv;
    }
    uint32_t src_iv = (uint32_t)(val + 0.5);
    if (src_iv > (uint32_t)src_max)
        src_iv = (uint32_t)src_max;
    return (uint16_t)pixfmt_cvt_yuv_scale_sample(src_iv, src_depth, dst_depth, dither);
}

/**
 * @brief: Resample a chroma plane between different sampling shapes
 */
static int pixfmt_cvt_yuv_resample_plane(const uint16_t *src,
                                         int             sw,
                                         int             sh,
                                         uint16_t       *dst,
                                         int             dw,
                                         int             dh,
                                         int             src_depth,
                                         int             dst_depth,
                                         int             sample,
                                         int             dither)
{
    if (sw == dw && sh == dh) {
        for (int i = 0; i < dw * dh; i++)
            dst[i] = (uint16_t)pixfmt_cvt_yuv_scale_sample(
                src[i], src_depth, dst_depth, dither);
        return 0;
    }

    if (sample == PIXFMT_SAMPLE_NEAREST) {
        for (int dy = 0; dy < dh; dy++) {
            int sy = (int)(((double)dy + 0.5) * sh / dh);
            if (sy >= sh)
                sy = sh - 1;
            for (int dx = 0; dx < dw; dx++) {
                int sx = (int)(((double)dx + 0.5) * sw / dw);
                if (sx >= sw)
                    sx = sw - 1;
                uint32_t val = src[(size_t)sy * sw + sx];
                dst[(size_t)dy * dw + dx] =
                    (uint16_t)pixfmt_cvt_yuv_scale_sample(val, src_depth, dst_depth, dither);
            }
        }
        return 0;
    }

    int    *x0 = (int *)malloc((size_t)dw * sizeof(int));
    int    *x1 = (int *)malloc((size_t)dw * sizeof(int));
    double *wx = (double *)malloc((size_t)dw * sizeof(double));
    if (!x0 || !x1 || !wx) {
        free(x0);
        free(x1);
        free(wx);
        return -1;
    }
    for (int dx = 0; dx < dw; dx++) {
        double sx = ((double)dx + 0.5) * sw / dw - 0.5;
        if (sx < 0.0)
            sx = 0.0;
        if (sx > (double)(sw - 1))
            sx = (double)(sw - 1);
        int ix = (int)sx;
        if (ix > sw - 1)
            ix = sw - 1;
        x0[dx] = ix;
        x1[dx] = (ix + 1 < sw) ? (ix + 1) : (sw - 1);
        wx[dx] = sx - ix;
    }

    for (int dy = 0; dy < dh; dy++) {
        double sy = ((double)dy + 0.5) * sh / dh - 0.5;
        if (sy < 0.0)
            sy = 0.0;
        if (sy > (double)(sh - 1))
            sy = (double)(sh - 1);
        int iy = (int)sy;
        if (iy > sh - 1)
            iy = sh - 1;
        int iy1 = (iy + 1 < sh) ? (iy + 1) : (sh - 1);
        double fy = sy - iy;

        const uint16_t *row0 = src + (size_t)iy * sw;
        const uint16_t *row1 = src + (size_t)iy1 * sw;
        uint16_t       *drow = dst + (size_t)dy * dw;

        for (int dx = 0; dx < dw; dx++) {
            int    a0 = x0[dx];
            int    a1 = x1[dx];
            double fx = wx[dx];
            double top = (double)row0[a0] * (1.0 - fx) + (double)row0[a1] * fx;
            double bot = (double)row1[a0] * (1.0 - fx) + (double)row1[a1] * fx;
            double val = top * (1.0 - fy) + bot * fy;
            drow[dx]   = pixfmt_cvt_yuv_quantize_resampled(val, src_depth, dst_depth, dither);
        }
    }

    free(x0);
    free(x1);
    free(wx);
    return 0;
}

/**
 * @brief: Prepare destination canonical planes from source canonical planes
 */
static int pixfmt_cvt_yuv_prepare(const pixfmt_cvt_yuv_info_t *sinfo,
                                  const uint16_t              *sy,
                                  const uint16_t              *su,
                                  const uint16_t              *sv,
                                  const pixfmt_cvt_yuv_info_t *dinfo,
                                  int                          sample,
                                  int                          dither,
                                  uint16_t                   **ret_dy,
                                  uint16_t                   **ret_du,
                                  uint16_t                   **ret_dv)
{
    *ret_dy = *ret_du = *ret_dv = NULL;

    uint16_t *dy = NULL;
    uint16_t *du = NULL;
    uint16_t *dv = NULL;

    size_t y_count = dinfo->has_luma ? (size_t)dinfo->wid * dinfo->hgt : 0;
    size_t c_count = dinfo->has_chroma ? (size_t)dinfo->cw * dinfo->ch : 0;

    if (y_count) {
        dy = (uint16_t *)malloc(y_count * sizeof(uint16_t));
        if (!dy)
            goto fail;
    }
    if (c_count) {
        du = (uint16_t *)malloc(c_count * sizeof(uint16_t));
        dv = (uint16_t *)malloc(c_count * sizeof(uint16_t));
        if (!du || !dv)
            goto fail;
    }

    if (y_count) {
        if (!sinfo->has_luma || !sy) {
            memset(dy, 0, y_count * sizeof(uint16_t));
        }
        else {
            for (size_t i = 0; i < y_count; i++)
                dy[i] = (uint16_t)pixfmt_cvt_yuv_scale_sample(
                    sy[i], sinfo->depth, dinfo->depth, dither);
        }
    }

    if (c_count) {
        if (!sinfo->has_chroma || !su || !sv) {
            uint16_t neutral = (uint16_t)(1u << (dinfo->depth - 1));
            for (size_t i = 0; i < c_count; i++) {
                du[i] = neutral;
                dv[i] = neutral;
            }
        }
        else {
            if (pixfmt_cvt_yuv_resample_plane(su, sinfo->cw, sinfo->ch, du, dinfo->cw, dinfo->ch,
                                              sinfo->depth, dinfo->depth, sample, dither) != 0 ||
                pixfmt_cvt_yuv_resample_plane(sv, sinfo->cw, sinfo->ch, dv, dinfo->cw, dinfo->ch,
                                              sinfo->depth, dinfo->depth, sample, dither) != 0)
                goto fail;
        }
    }

    *ret_dy = dy;
    *ret_du = du;
    *ret_dv = dv;
    return 0;

fail:
    free(dy);
    free(du);
    free(dv);
    return -1;
}

/**
 * @brief: Convert one YUV raster frame to another YUV raster format
 */
static int pixfmt_cvt_yuv_raster_internal(const void *srcs[3],
                                          int         sfmt,
                                          const int   sstrides[3],
                                          void       *dsts[3],
                                          int         dfmt,
                                          const int   dstrides[3],
                                          int         wid,
                                          int         hgt,
                                          int         sample,
                                          int         dither)
{
    if (!srcs || !dsts || !sstrides || !dstrides || wid <= 0 || hgt <= 0) {
        LOGE("pixfmt_cvt_yuv_raster: invalid arguments!\n");
        return -1;
    }
    const pixfmt_attr_t *src_attr = pixfmt_get_attr((pixfmt_e)sfmt);
    const pixfmt_attr_t *dst_attr = pixfmt_get_attr((pixfmt_e)dfmt);
    if (!src_attr || src_attr->base_type != PIXFMT_TYPE_YUV || !dst_attr ||
        dst_attr->base_type != PIXFMT_TYPE_YUV) {
        LOGE("pixfmt_cvt_yuv_raster: not YUV formats src=%d dst=%d!\n", sfmt, dfmt);
        return -1;
    }

    pixfmt_cvt_yuv_info_t sinfo, dinfo;
    if (pixfmt_cvt_yuv_info_init((pixfmt_e)sfmt, wid, hgt, &sinfo) != 0 ||
        pixfmt_cvt_yuv_info_init((pixfmt_e)dfmt, wid, hgt, &dinfo) != 0)
        return -1;

    uint16_t *sy = NULL, *su = NULL, *sv = NULL;
    uint16_t *dy = NULL, *du = NULL, *dv = NULL;
    int       ret = -1;

    if (pixfmt_cvt_yuv_decode(srcs, sfmt, sstrides, wid, hgt, &sy, &su, &sv) != 0)
        goto done;
    if (pixfmt_cvt_yuv_prepare(&sinfo, sy, su, sv, &dinfo, sample, dither, &dy, &du, &dv) != 0)
        goto done;
    ret = pixfmt_cvt_yuv_encode(dfmt, dsts, dstrides, wid, hgt, dy, du, dv);

done:
    free(sy);
    free(su);
    free(sv);
    free(dy);
    free(du);
    free(dv);
    return ret;
}

int pixfmt_cvt_yuv_raster(const void *srcs[3],
                          int         sfmt,
                          int         sstrides[3],
                          void       *dsts[3],
                          int         dfmt,
                          int         dstrides[3],
                          int         wid,
                          int         hgt,
                          int         sample)
{
    return pixfmt_cvt_yuv_raster_internal(
        srcs, sfmt, sstrides, dsts, dfmt, dstrides, wid, hgt, sample, PIXFMT_DITHER_SCALE);
}

int pixfmt_cvt_yuv_raster_dither(const void *srcs[3],
                                 int         sfmt,
                                 const int   sstrides[3],
                                 void       *dsts[3],
                                 int         dfmt,
                                 const int   dstrides[3],
                                 int         wid,
                                 int         hgt,
                                 int         sample,
                                 int         dither)
{
    return pixfmt_cvt_yuv_raster_internal(
        srcs, sfmt, sstrides, dsts, dfmt, dstrides, wid, hgt, sample, dither);
}

typedef struct pixfmt_cvt_yuv_tile_desc {
    const pixfmt_attr_t     *attr;
    const pixfmt_yuv_desc_t *desc;
    int                      tile_w;
    int                      tile_h;
    int                      ctw;
    int                      cth;
    int                      y_count;
    int                      uv_count;
    int                      sample_bytes;
    int                      tile_bytes;
    int                      uv_offset;
    int                      tile_row_bytes;
    int                      nb_tile_w;
    int                      nb_tile_h;
    bool                     bit10;
} pixfmt_cvt_yuv_tile_desc_t;

/**
 * @brief: Resolve tile layout parameters for a semiplanar YUV format
 */
static int pixfmt_cvt_yuv_tile_init(pixfmt_e             fmt,
                                    int                  wid,
                                    int                  hgt,
                                    const pixfmt_layout_tile_t *tile_in,
                                    pixfmt_cvt_yuv_tile_desc_t *td)
{
    memset(td, 0, sizeof(*td));
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_YUV || !attr->desc.yuv ||
        !pixfmt_is_layout_supported(fmt, PIXFMT_LAYOUT_TYPE_TILE)) {
        LOGE("pixfmt_cvt_yuv_tile: unsupported YUV tile format %d!\n", fmt);
        return -1;
    }
    const pixfmt_yuv_desc_t *desc = attr->desc.yuv;
    int tile_w = (tile_in && tile_in->tile_w) ? (int)tile_in->tile_w : 4;
    int tile_h = (tile_in && tile_in->tile_h) ? (int)tile_in->tile_h : 4;
    if (tile_w <= 0 || tile_h <= 0)
        return -1;

    bool has_luma   = (desc->sampling != PIXFMT_YUV_SAMPLING_044);
    bool has_chroma = (desc->sampling != PIXFMT_YUV_SAMPLING_400);
    int  hor        = (int)(desc->uv_sample_ratio_hor ? desc->uv_sample_ratio_hor : 1);
    int  ver        = (int)(desc->uv_sample_ratio_ver ? desc->uv_sample_ratio_ver : 1);
    int  ctw        = 0, cth = 0;
    if (has_chroma) {
        if (hor <= 0 || ver <= 0 || tile_w % hor != 0 || tile_h % ver != 0) {
            LOGE("pixfmt_cvt_yuv_tile: tile %dx%d not aligned for chroma ratio %dx%d!\n", tile_w,
                 tile_h, hor, ver);
            return -1;
        }
        ctw = tile_w / hor;
        cth = tile_h / ver;
        if (ctw <= 0 || cth <= 0)
            return -1;
    }

    int y_count   = has_luma ? tile_w * tile_h : 0;
    int uv_count  = has_chroma ? 2 * ctw * cth : 0;
    bool bit10    = (attr->bit_align == PIXFMT_BIT_PACKED && attr->depth == 10);
    if (attr->bit_align == PIXFMT_BIT_PACKED && attr->depth != 10) {
        LOGE("pixfmt_cvt_yuv_tile: unsupported bit-packed depth %d!\n", attr->depth);
        return -1;
    }
    int sample_bytes = (attr->depth > 8) ? 2 : 1;
    int y_bytes = 0, uv_bytes = 0;
    if (bit10) {
        if ((y_count * 10) % 8 != 0 || (uv_count * 10) % 8 != 0 || (y_count % 4) != 0 ||
            (uv_count % 4) != 0) {
            LOGE("pixfmt_cvt_yuv_tile: tile %dx%d bit10 alignment invalid!\n", tile_w, tile_h);
            return -1;
        }
        y_bytes  = y_count * 10 / 8;
        uv_bytes = uv_count * 10 / 8;
    }
    else {
        y_bytes  = y_count * sample_bytes;
        uv_bytes = uv_count * sample_bytes;
    }

    int tile_bytes = y_bytes + uv_bytes;
    if (tile_in && tile_in->tile_bytes && (int)tile_in->tile_bytes != tile_bytes) {
        LOGE("pixfmt_cvt_yuv_tile: tile_bytes=%u mismatch expected=%d!\n", tile_in->tile_bytes,
             tile_bytes);
        return -1;
    }
    if (tile_in && tile_in->tile_uv_offset && (int)tile_in->tile_uv_offset != y_bytes) {
        LOGE("pixfmt_cvt_yuv_tile: tile_uv_offset=%u mismatch expected=%d!\n",
             tile_in->tile_uv_offset, y_bytes);
        return -1;
    }

    int nb_tile_w = (tile_in && tile_in->nb_tile_w) ? (int)tile_in->nb_tile_w
                                                    : (wid + tile_w - 1) / tile_w;
    int nb_tile_h = (tile_in && tile_in->nb_tile_h) ? (int)tile_in->nb_tile_h
                                                    : (hgt + tile_h - 1) / tile_h;
    int tile_row_bytes = (tile_in && tile_in->tile_row_bytes)
                             ? (int)tile_in->tile_row_bytes
                             : nb_tile_w * tile_bytes;
    if (nb_tile_w <= 0 || nb_tile_h <= 0 || tile_row_bytes < nb_tile_w * tile_bytes) {
        LOGE("pixfmt_cvt_yuv_tile: invalid tile row geometry!\n");
        return -1;
    }

    td->attr           = attr;
    td->desc           = desc;
    td->tile_w         = tile_w;
    td->tile_h         = tile_h;
    td->ctw            = ctw;
    td->cth            = cth;
    td->y_count        = y_count;
    td->uv_count       = uv_count;
    td->sample_bytes   = sample_bytes;
    td->tile_bytes     = tile_bytes;
    td->uv_offset      = y_bytes;
    td->tile_row_bytes = tile_row_bytes;
    td->nb_tile_w      = nb_tile_w;
    td->nb_tile_h      = nb_tile_h;
    td->bit10          = bit10;
    return 0;
}

/**
 * @brief: Write sequential samples into a tile sub-region
 */
static void pixfmt_cvt_tile_write_samples(uint8_t                    *region,
                                          const uint16_t             *vals,
                                          int                         count,
                                          const pixfmt_attr_t        *attr,
                                          const pixfmt_cvt_yuv_tile_desc_t *td)
{
    if (td->bit10) {
        for (int i = 0; i < count; i += 4) {
            uint32_t v[4] = {0, 0, 0, 0};
            for (int k = 0; k < 4 && i + k < count; k++)
                v[k] = vals[i + k];
            pixfmt_cvt_yuv_pack_bit10_4(region + (i / 4) * 5, v);
        }
    }
    else {
        for (int i = 0; i < count; i++)
            pixfmt_cvt_yuv_write_scalar(region + (size_t)i * td->sample_bytes, attr, vals[i]);
    }
}

/**
 * @brief: Read sequential samples from a tile sub-region
 */
static void pixfmt_cvt_tile_read_samples(const uint8_t              *region,
                                         uint16_t                   *vals,
                                         int                         count,
                                         const pixfmt_attr_t        *attr,
                                         const pixfmt_cvt_yuv_tile_desc_t *td)
{
    if (td->bit10) {
        for (int i = 0; i < count; i += 4) {
            uint32_t v[4] = {0, 0, 0, 0};
            pixfmt_cvt_yuv_unpack_bit10_4(region + (i / 4) * 5, v);
            for (int k = 0; k < 4 && i + k < count; k++)
                vals[i + k] = (uint16_t)v[k];
        }
    }
    else {
        for (int i = 0; i < count; i++)
            vals[i] = (uint16_t)pixfmt_cvt_yuv_read_scalar(region + (size_t)i * td->sample_bytes, attr);
    }
}

/**
 * @brief: Write normalized YUV planes into YUV tile layout
 */
static int pixfmt_cvt_yuv_write_tile(uint8_t                   *dst,
                                     pixfmt_e                   dfmt,
                                     const pixfmt_cvt_yuv_info_t *info,
                                     const uint16_t            *y,
                                     const uint16_t            *u,
                                     const uint16_t            *v,
                                     int                        wid,
                                     int                        hgt,
                                     const pixfmt_layout_tile_t *tile_in)
{
    pixfmt_cvt_yuv_tile_desc_t td;
    if (pixfmt_cvt_yuv_tile_init(dfmt, wid, hgt, tile_in, &td) != 0)
        return -1;

    uint16_t *yvals  = td.y_count ? (uint16_t *)calloc((size_t)td.y_count, sizeof(uint16_t)) : NULL;
    uint16_t *uvvals = td.uv_count ? (uint16_t *)calloc((size_t)td.uv_count, sizeof(uint16_t)) : NULL;
    if ((td.y_count && !yvals) || (td.uv_count && !uvvals)) {
        free(yvals);
        free(uvvals);
        return -1;
    }

    char c1 = pixfmt_cvt_yuv_order_char(td.desc->order, 1);
    char c2 = pixfmt_cvt_yuv_order_char(td.desc->order, 2);
    int  ret = 0;

    for (int ty = 0; ty < td.nb_tile_h && ret == 0; ty++) {
        for (int tx = 0; tx < td.nb_tile_w; tx++) {
            uint8_t *tile_base = dst + (size_t)ty * td.tile_row_bytes + (size_t)tx * td.tile_bytes;
            if (td.y_count) {
                for (int row = 0; row < td.tile_h; row++) {
                    int gy = ty * td.tile_h + row;
                    for (int col = 0; col < td.tile_w; col++) {
                        int gx = tx * td.tile_w + col;
                        yvals[row * td.tile_w + col] =
                            (info->has_luma && gy < hgt && gx < wid) ? y[(size_t)gy * wid + gx] : 0;
                    }
                }
                pixfmt_cvt_tile_write_samples(tile_base, yvals, td.y_count, td.attr, &td);
            }
            if (td.uv_count) {
                for (int row = 0; row < td.cth; row++) {
                    int cy = ty * td.cth + row;
                    for (int col = 0; col < td.ctw; col++) {
                        int      cx      = tx * td.ctw + col;
                        int      pair    = (row * td.ctw + col) * 2;
                        uint16_t uval    = (info->has_chroma && cy < info->ch && cx < info->cw)
                                               ? u[(size_t)cy * info->cw + cx]
                                               : 0;
                        uint16_t vval    = (info->has_chroma && cy < info->ch && cx < info->cw)
                                               ? v[(size_t)cy * info->cw + cx]
                                               : 0;
                        uvvals[pair + 0] = (c1 == 'U') ? uval : vval;
                        uvvals[pair + 1] = (c1 == 'U') ? vval : uval;
                        (void)c2;
                    }
                }
                pixfmt_cvt_tile_write_samples(
                    tile_base + td.uv_offset, uvvals, td.uv_count, td.attr, &td);
            }
        }
    }

    free(yvals);
    free(uvvals);
    return ret;
}

/**
 * @brief: Read YUV tile layout into normalized YUV planes
 */
static int pixfmt_cvt_yuv_read_tile(const uint8_t                   *src,
                                    pixfmt_e                         sfmt,
                                    const pixfmt_cvt_yuv_info_t     *info,
                                    const pixfmt_layout_tile_t      *tile_in,
                                    int                              wid,
                                    int                              hgt,
                                    uint16_t                       **ret_y,
                                    uint16_t                       **ret_u,
                                    uint16_t                       **ret_v)
{
    *ret_y = *ret_u = *ret_v = NULL;
    pixfmt_cvt_yuv_tile_desc_t td;
    if (pixfmt_cvt_yuv_tile_init(sfmt, wid, hgt, tile_in, &td) != 0)
        return -1;

    uint16_t *y  = info->has_luma ? (uint16_t *)calloc((size_t)wid * hgt, sizeof(uint16_t)) : NULL;
    uint16_t *u  = info->has_chroma ? (uint16_t *)calloc((size_t)info->cw * info->ch, sizeof(uint16_t)) : NULL;
    uint16_t *v  = info->has_chroma ? (uint16_t *)calloc((size_t)info->cw * info->ch, sizeof(uint16_t)) : NULL;
    uint16_t *yvals  = td.y_count ? (uint16_t *)calloc((size_t)td.y_count, sizeof(uint16_t)) : NULL;
    uint16_t *uvvals = td.uv_count ? (uint16_t *)calloc((size_t)td.uv_count, sizeof(uint16_t)) : NULL;
    if ((info->has_luma && !y) || (info->has_chroma && (!u || !v)) ||
        (td.y_count && !yvals) || (td.uv_count && !uvvals)) {
        free(y);
        free(u);
        free(v);
        free(yvals);
        free(uvvals);
        return -1;
    }

    char c1 = pixfmt_cvt_yuv_order_char(td.desc->order, 1);
    for (int ty = 0; ty < td.nb_tile_h; ty++) {
        for (int tx = 0; tx < td.nb_tile_w; tx++) {
            const uint8_t *tile_base =
                src + (size_t)ty * td.tile_row_bytes + (size_t)tx * td.tile_bytes;
            if (td.y_count) {
                pixfmt_cvt_tile_read_samples(tile_base, yvals, td.y_count, td.attr, &td);
                for (int row = 0; row < td.tile_h; row++) {
                    int gy = ty * td.tile_h + row;
                    for (int col = 0; col < td.tile_w; col++) {
                        int gx = tx * td.tile_w + col;
                        if (info->has_luma && gy < hgt && gx < wid)
                            y[(size_t)gy * wid + gx] = yvals[row * td.tile_w + col];
                    }
                }
            }
            if (td.uv_count) {
                pixfmt_cvt_tile_read_samples(
                    tile_base + td.uv_offset, uvvals, td.uv_count, td.attr, &td);
                for (int row = 0; row < td.cth; row++) {
                    int cy = ty * td.cth + row;
                    for (int col = 0; col < td.ctw; col++) {
                        int cx   = tx * td.ctw + col;
                        int pair = (row * td.ctw + col) * 2;
                        if (info->has_chroma && cy < info->ch && cx < info->cw) {
                            uint16_t a = uvvals[pair + 0];
                            uint16_t b = uvvals[pair + 1];
                            u[(size_t)cy * info->cw + cx] = (c1 == 'U') ? a : b;
                            v[(size_t)cy * info->cw + cx] = (c1 == 'U') ? b : a;
                        }
                    }
                }
            }
        }
    }

    free(yvals);
    free(uvvals);
    *ret_y = y;
    *ret_u = u;
    *ret_v = v;
    return 0;
}

/**
 * @brief: Convert YUV raster planes into YUV tile layout
 */
int pixfmt_cvt_yuv_raster2tile(const void                 *srcs[3],
                               pixfmt_e                    sfmt,
                               const int                   sstrides[3],
                               void                       *dst,
                               pixfmt_e                    dfmt,
                               int                         wid,
                               int                         hgt,
                               const pixfmt_layout_tile_t *tile,
                               int                         sample,
                               int                         dither)
{
    if (!srcs || !sstrides || !dst || wid <= 0 || hgt <= 0) {
        LOGE("pixfmt_cvt_yuv_raster2tile: invalid arguments!\n");
        return -1;
    }

    pixfmt_cvt_yuv_info_t sinfo, dinfo;
    if (pixfmt_cvt_yuv_info_init(sfmt, wid, hgt, &sinfo) != 0 ||
        pixfmt_cvt_yuv_info_init(dfmt, wid, hgt, &dinfo) != 0)
        return -1;

    uint16_t *sy = NULL, *su = NULL, *sv = NULL;
    uint16_t *dy = NULL, *du = NULL, *dv = NULL;
    int       ret = -1;

    if (pixfmt_cvt_yuv_decode(srcs, (int)sfmt, sstrides, wid, hgt, &sy, &su, &sv) != 0)
        goto done;
    if (pixfmt_cvt_yuv_prepare(&sinfo, sy, su, sv, &dinfo, sample, dither, &dy, &du, &dv) != 0)
        goto done;
    ret = pixfmt_cvt_yuv_write_tile(
        (uint8_t *)dst, dfmt, &dinfo, dy, du, dv, wid, hgt, tile);

done:
    free(sy);
    free(su);
    free(sv);
    free(dy);
    free(du);
    free(dv);
    return ret;
}

/**
 * @brief: Convert YUV tile layout into YUV raster planes
 */
int pixfmt_cvt_yuv_tile2raster(const void                 *src,
                               pixfmt_e                    sfmt,
                               void                       *dsts[3],
                               pixfmt_e                    dfmt,
                               const int                   dstrides[3],
                               int                         wid,
                               int                         hgt,
                               const pixfmt_layout_tile_t *tile,
                               int                         sample,
                               int                         dither)
{
    if (!src || !dsts || !dstrides || wid <= 0 || hgt <= 0) {
        LOGE("pixfmt_cvt_yuv_tile2raster: invalid arguments!\n");
        return -1;
    }

    pixfmt_cvt_yuv_info_t sinfo, dinfo;
    if (pixfmt_cvt_yuv_info_init(sfmt, wid, hgt, &sinfo) != 0 ||
        pixfmt_cvt_yuv_info_init(dfmt, wid, hgt, &dinfo) != 0)
        return -1;

    uint16_t *sy = NULL, *su = NULL, *sv = NULL;
    uint16_t *dy = NULL, *du = NULL, *dv = NULL;
    int       ret = -1;

    if (pixfmt_cvt_yuv_read_tile(
            (const uint8_t *)src, sfmt, &sinfo, tile, wid, hgt, &sy, &su, &sv) != 0)
        goto done;
    if (pixfmt_cvt_yuv_prepare(&sinfo, sy, su, sv, &dinfo, sample, dither, &dy, &du, &dv) != 0)
        goto done;
    ret = pixfmt_cvt_yuv_encode((int)dfmt, dsts, dstrides, wid, hgt, dy, du, dv);

done:
    free(sy);
    free(su);
    free(sv);
    free(dy);
    free(du);
    free(dv);
    return ret;
}

static int pixfmt_cvt_impl_y2y(const pixfmt_frame_t *frame0, pixfmt_frame_t *frame1)
{
    // todo
    return -1;
}

static int pixfmt_cvt_range_r2r(const pixfmt_frame_t *frame0, pixfmt_frame_t *frame1)
{
    // todo
    return -1;
}

static int pixfmt_cvt_range_y2y(const pixfmt_frame_t *frame0, pixfmt_frame_t *frame1)
{
    // todo
    return -1;
}

/**
 * @brief: Get the effective YUV layout passed to common format selection
 */
static pixfmt_yuv_layout_e pixfmt_cvt_get_target_layout(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (attr && attr->base_type == PIXFMT_TYPE_YUV)
        return attr->desc.yuv->layout;
    return PIXFMT_YUV_LAYOUT_INTERLEAVED;
}

bool pixfmt_cvt_is_supported(pixfmt_e src_fmt, pixfmt_e dst_fmt, pixfmt_e *retSrcBaseFmt, pixfmt_e *retDstBaseFmt)
{
    pixfmt_e src_base = src_fmt;
    pixfmt_e dst_base = dst_fmt;

    do {
        if (src_fmt == dst_fmt)
            break;

        const pixfmt_attr_t *src_attr = pixfmt_get_attr(src_fmt);
        const pixfmt_attr_t *dst_attr = pixfmt_get_attr(dst_fmt);
        assert(src_attr && dst_attr);

        const bool                need_alpha = pixfmt_has_alpha(dst_fmt);
        const pixfmt_yuv_layout_e src_layout = pixfmt_cvt_get_target_layout(src_fmt);
        const pixfmt_yuv_layout_e dst_layout = pixfmt_cvt_get_target_layout(dst_fmt);
        src_base = pixfmt_get_common_fmt(src_fmt, src_layout, need_alpha);
        dst_base = pixfmt_get_common_fmt(dst_fmt, src_layout, need_alpha);
        if (src_base != PIXFMT_INVALID && dst_base != PIXFMT_INVALID)
            break;

        src_base = pixfmt_get_common_fmt(src_fmt, dst_layout, need_alpha);
        dst_base = pixfmt_get_common_fmt(dst_fmt, dst_layout, need_alpha);
    } while (0);

    if (src_base != PIXFMT_INVALID && dst_base != PIXFMT_INVALID) {
        if (retSrcBaseFmt)
            *retSrcBaseFmt = src_base;
        if (retDstBaseFmt)
            *retDstBaseFmt = dst_base;
        return true;
    }

    return false;
}

bool pixfmt_cvt_check(const pixfmt_frame_t *frame0, const pixfmt_frame_t *frame1)
{
    // check if same resolution
    if (frame0->wid != frame1->wid || frame0->hgt != frame1->hgt)
        return false;

    /* check if same color space and range */
    if (!pixfmt_frame_is_same_color(frame0, frame1))
        return false;

    /* check if memory valid */
    if (!frame0->bos[0].addr || !frame1->bos[0].addr)
        return false;
    if (frame0->bos[0].fd > 0 && frame1->bos[0].fd > 0 && frame0->bos[0].fd == frame1->bos[0].fd)
        return false;

    return true;
}

int pixfmt_cvt_exec(const pixfmt_frame_t *frame0, pixfmt_frame_t *frame1)
{
    assert(frame0 && frame1);

    bool ok = pixfmt_cvt_check(frame0, frame1);
    if (!ok)
        return -1;

    pixfmt_frame_t src_base_frame       = {0};
    pixfmt_frame_t dst_base_frame       = {0};
    pixfmt_e       src_base_fmt         = PIXFMT_INVALID;
    pixfmt_e       dst_base_fmt         = PIXFMT_INVALID;
    bool           src_base_frame_reuse = true;
    bool           dst_base_frame_reuse = true;
    int            ret                  = 0;

    do {
        ok = pixfmt_cvt_is_supported(frame0->fmt, frame1->fmt, &src_base_fmt, &dst_base_fmt);
        if (!ok) {
            ret = -1;
            break;
        }

        /* do conversion directly from frame0 to frame1 */
        if (frame0->fmt == frame1->fmt) {
            if (pixfmt_frame_is_same_color(frame0, frame1)) {
                const pixfmt_attr_t *attr0 = pixfmt_get_attr(frame0->fmt);
                if (attr0 && attr0->base_type == PIXFMT_TYPE_RGB && attr0->desc.rgb &&
                    attr0->desc.rgb->is_planar)
                {
                    ret = pixfmt_cvt_impl_r2r(frame0, frame1);
                    break;
                }
                int src_pitch     = (int)frame0->u.raster.planes[0].row_pitch;
                int dst_pitch     = (int)frame1->u.raster.planes[0].row_pitch;
                int copy_row_size = MIN(src_pitch, dst_pitch);
                for (uint32_t i = 0; i < frame0->hgt; i++) {
                    memcpy((uchar *)frame1->bos[0].addr + i * dst_pitch,
                           (uchar *)frame0->bos[0].addr + i * src_pitch, copy_row_size);
                }
                break;
            }
            else if (pixfmt_colorrange_is_full(frame0->clrrng) !=
                     pixfmt_colorrange_is_full(frame1->clrrng)) {
                if (pixfmt_is_rgb(frame0->fmt)) {
                    ret = pixfmt_cvt_range_r2r(frame0, frame1);
                    break;
                }
                else if (pixfmt_is_yuv(frame0->fmt)) {
                    ret = pixfmt_cvt_range_y2y(frame0, frame1);
                    break;
                }
                else {
                    ret = -1;
                    break;
                }
            }
            else {
                ret = -1;
                break;
            }
        }

        /* do conversion from frame0 to src_base_frame, malloc memory if need */
        if (src_base_fmt == frame0->fmt)
            memcpy(&src_base_frame, frame0, sizeof(src_base_frame));
        else {
            // malloc memory for src_base_frame
            src_base_frame.fmt         = src_base_fmt;
            src_base_frame.wid         = frame0->wid;
            src_base_frame.hgt         = frame0->hgt;
            src_base_frame.layout_type = PIXFMT_LAYOUT_TYPE_RASTER;
            pixfmt_frame_fill(&src_base_frame);
            src_base_frame.clrspc      = frame0->clrspc;
            src_base_frame.clrrng      = frame0->clrrng;
            src_base_frame.bos[0].addr = malloc(src_base_frame.frame_size);
            src_base_frame_reuse       = false;

            // src to src_base
            if (pixfmt_is_rgb(frame0->fmt))
                ret = pixfmt_cvt_impl_r2r(frame0, &src_base_frame);
            else if (pixfmt_is_yuv(frame0->fmt))
                ret = pixfmt_cvt_impl_y2y(frame0, &src_base_frame);
            else {
                ret = -1;
                break;
            }
        }

        /* malloc memory for dst_base_frame if need */
        if (dst_base_fmt == frame1->fmt)
            memcpy(&dst_base_frame, frame1, sizeof(dst_base_frame));
        else {
            dst_base_frame.fmt         = dst_base_fmt;
            dst_base_frame.wid         = frame1->wid;
            dst_base_frame.hgt         = frame1->hgt;
            dst_base_frame.layout_type = PIXFMT_LAYOUT_TYPE_RASTER;
            pixfmt_frame_fill(&dst_base_frame);
            dst_base_frame.clrspc      = frame1->clrspc;
            dst_base_frame.clrrng      = frame1->clrrng;
            dst_base_frame.bos[0].addr = malloc(dst_base_frame.frame_size);
            dst_base_frame_reuse       = false;
        }

        /* do conversion from src_base_frame to dst_base_frame via CSC */
        if (src_base_fmt == dst_base_fmt) {
            size_t copy_sz = MIN(src_base_frame.frame_size, dst_base_frame.frame_size);
            memcpy(dst_base_frame.bos[0].addr, src_base_frame.bos[0].addr, copy_sz);
        }
        else {
            ret = pixfmt_csc_exec(&src_base_frame, &dst_base_frame);
            if (ret != 0)
                break;
        }

        /* do conversion from dst_base_frame to frame1 */
        if (dst_base_fmt != frame1->fmt) {
            if (pixfmt_is_rgb(dst_base_fmt))
                ret = pixfmt_cvt_impl_r2r(&dst_base_frame, frame1);
            else if (pixfmt_is_yuv(dst_base_fmt))
                ret = pixfmt_cvt_impl_y2y(&dst_base_frame, frame1);
            else {
                ret = -1;
                break;
            }
        }
    } while (0);

    /* release the base frames */
    if (!src_base_frame_reuse && src_base_frame.bos[0].addr)
        free(src_base_frame.bos[0].addr);
    if (!dst_base_frame_reuse && dst_base_frame.bos[0].addr)
        free(dst_base_frame.bos[0].addr);

    return ret;
}

#if 0
int pixfmt_cvt_rgb888_to_rgb565(const void *src, void *dst, int w, int h, int src_stride, int dst_stride)
{
    for (int y = 0; y < h; y++) {
        const uint8_t *src_row = src + y * src_stride;
        uint16_t *dst_row = (uint16_t *)(dst + y * dst_stride);

        for (int x = 0; x < w; x++) {
            const uint8_t *pixel = src_row + x * 3;
            uint8_t r = pixel[0];
            uint8_t g = pixel[1];
            uint8_t b = pixel[2];

            uint16_t rgb565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
            dst_row[x] = rgb565;
        }
    }

    return 0;
}

int pixfmt_cvt_rgb565_to_rgb888(const void *src, void *dst, int w, int h, int src_stride, int dst_stride)
{
    for (int y = 0; y < h; y++) {
        const uint16_t *src_row = (const uint16_t *)(src + y * src_stride);
        uint8_t *dst_row = dst + y * dst_stride;

        for (int x = 0; x < w; x++) {
            uint16_t rgb565 = src_row[x];
            uint8_t r = (rgb565 >> 11) & 0x1F;
            uint8_t g = (rgb565 >> 5) & 0x3F;
            uint8_t b = (rgb565 << 3) & 0xF8;

            dst_row[x * 3 + 0] = r;
            dst_row[x * 3 + 1] = g;
            dst_row[x * 3 + 2] = b;
        }
    }

    return 0;
}

int pixfmt_cvt_rgb888_to_rgb332(const void *src, void *dst, int w, int h, int src_stride, int dst_stride)
{
    for (int y = 0; y < h; y++) {
        const uint8_t *src_row = src + y * src_stride;
        uint8_t *dst_row = dst + y * dst_stride;

        for (int x = 0; x < w; x++) {
            const uint8_t *pixel = src_row + x * 3;
            uint8_t r = pixel[0] >> 5;
            uint8_t g = (pixel[1] >> 5) & 0x07;
            uint8_t b = (pixel[2] >> 6) & 0x03;

            dst_row[x] = (r << 5) | (g << 2) | b;
        }
    }

    return 0;
}

int pixfmt_cvt_rgb332_to_rgb888(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride)
{
    for (int y = 0; y < h; y++) {
        const uint8_t *src_row = src + y * src_stride;
        uint8_t *dst_row = dst + y * dst_stride;

        for (int x = 0; x < w; x++) {
            uint8_t rgb332 = src_row[x];
            uint8_t r = (rgb332 >> 5) & 0x07;
            uint8_t g = (rgb332 >> 2) & 0x07;
            uint8_t b = rgb332 & 0x03;

            dst_row[x * 3 + 0] = (r << 5) | r;
            dst_row[x * 3 + 1] = (g << 5) | g;
            dst_row[x * 3 + 2] = (b << 6) | b;
        }
    }

    return 0;
}

int pixfmt_cvt_yuv420sp_to_yuv420p(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride)
{
    int uv_w = (w + 1) / 2;
    int uv_h = (h + 1) / 2;

    size_t y_size = w * h;
    size_t uv_size = uv_w * uv_h;

    const uint8_t *y_plane = src;
    const uint8_t *uv_plane = src + y_size;

    uint8_t *dst_y = dst;
    uint8_t *dst_u = dst + y_size;
    uint8_t *dst_v = dst + y_size + uv_size;

    memcpy(dst_y, y_plane, y_size);
    memcpy(dst_u, uv_plane, uv_size);
    memcpy(dst_v, uv_plane + uv_size, uv_size);

    return 0;
}

int pixfmt_cvt_yuv420p_to_yuv420sp(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride)
{
    int uv_w = (w + 1) / 2;
    int uv_h = (h + 1) / 2;

    size_t y_size = w * h;
    size_t uv_size = uv_w * uv_h;

    const uint8_t *y_plane = src;
    const uint8_t *u_plane = src + y_size;
    const uint8_t *v_plane = src + y_size + uv_size;

    uint8_t *dst_y = dst;
    uint8_t *dst_uv = dst + y_size;

    memcpy(dst_y, y_plane, y_size);
    memcpy(dst_uv, u_plane, uv_size);
    memcpy(dst_uv + uv_size, v_plane, uv_size);

    return 0;
}

int pixfmt_cvt_rgb888_to_yuv420p(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride)
{
    int uv_w = (w + 1) / 2;
    int uv_h = (h + 1) / 2;

    size_t y_size = w * h;
    size_t uv_size = uv_w * uv_h;

    uint8_t *dst_y = dst;
    uint8_t *dst_u = dst + y_size;
    uint8_t *dst_v = dst + y_size + uv_size;

    for (int y = 0; y < h; y++) {
        const uint8_t *src_row = src + y * src_stride;
        uint8_t *dst_y_row = dst_y + y * w;
        uint8_t *dst_u_row = dst_u + (y / 2) * uv_w;
        uint8_t *dst_v_row = dst_v + (y / 2) * uv_w;

        for (int x = 0; x < w; x++) {
            uint8_t r = src_row[x * 3 + 0];
            uint8_t g = src_row[x * 3 + 1];
            uint8_t b = src_row[x * 3 + 2];

            uint8_t y = (uint8_t)((66 * r + 129 * g + 25 * b + 16) >> 8);
            uint8_t u = (uint8_t)((-38 * r - 74 * g + 112 * b + 128) >> 8);
            uint8_t v = (uint8_t)((112 * r - 94 * g - 18 * b + 128) >> 8);

            dst_y_row[x] = y;
            if (x % 2 == 0 && y % 2 == 0) {
                dst_u_row[x / 2] = u;
                dst_v_row[x / 2] = v;
            }
        }
    }

    return 0;
}

int pixfmt_cvt_yuv420p_to_rgb888(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride)
{
    int uv_w = (w + 1) / 2;
    int uv_h = (h + 1) / 2;

    size_t y_size = w * h;
    size_t uv_size = uv_w * uv_h;

    const uint8_t *y_plane = src;
    const uint8_t *u_plane = src + y_size;
    const uint8_t *v_plane = src + y_size + uv_size;

    for (int y = 0; y < h; y++) {
        const uint8_t *src_y_row = y_plane + y * w;
        const uint8_t *src_u_row = u_plane + (y / 2) * uv_w;
        const uint8_t *src_v_row = v_plane + (y / 2) * uv_w;
        uint8_t *dst_row = dst + y * dst_stride;

        for (int x = 0; x < w; x++) {
            uint8_t y = src_y_row[x];
            uint8_t u = (x % 2 == 0) ? src_u_row[x / 2] : src_u_row[(x + 1) / 2];
            uint8_t v = (x % 2 == 0) ? src_v_row[x / 2] : src_v_row[(x + 1) / 2];

            int16_t c = y - 16;
            int16_t d = 5 * u - 128;
            int16_t e = 409 * v - 128;
            int16_t r = (298 * c + 409 * e + 128) >> 8;
            int16_t g = (100 * c - 208 * e - 519 * d) >> 8;
            int16_t b = (516 * c + 100 * e + 127 * d) >> 8;

            dst_row[x * 3 + 0] = (uint8_t)r;
            dst_row[x * 3 + 1] = (uint8_t)g;
            dst_row[x * 3 + 2] = (uint8_t)b;
        }
    }

    return 0;
}
#endif