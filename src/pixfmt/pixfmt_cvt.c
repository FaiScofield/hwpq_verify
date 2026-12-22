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
            else if (frame0->clrrng != frame1->clrrng) {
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