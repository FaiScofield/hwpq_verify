/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @brief:     Image frame implementation
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-18
 */

#include "pixfmt_frame.h"
#include "verify_com.h"

#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/**
 * @brief: Get the color space name string
 */
const char *pixfmt_colorspace_str(pixfmt_colorspcae_e clrspc)
{
    switch (clrspc) {
    case PIXFMT_CLRSPC_BT709:  return "BT709";
    case PIXFMT_CLRSPC_BT601:  return "BT601";
    case PIXFMT_CLRSPC_BT2020: return "BT2020";
    default:                   return "UnknownColorSpace";
    }
}

/**
 * @brief: Get the color range name string
 */
const char *pixfmt_colorrange_str(pixfmt_colorrange_e clrrng)
{
    switch (clrrng) {
    case PIXFMT_CLRRNG_LIMIT: return "Limited";
    case PIXFMT_CLRRNG_FULL:  return "Full";
    case PIXFMT_CLRRNG_AUTO:  return "Full";
    default:                  return "UnknownColorRange";
    }
}

/**
 * @brief: Check whether a format supports the given frame layout type
 */
bool pixfmt_is_layout_supported(pixfmt_e fmt, pixfmt_layout_type_e type)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return false;

    switch (type) {
    case PIXFMT_LAYOUT_TYPE_RASTER: return true;
    case PIXFMT_LAYOUT_TYPE_TILE:
        if (attr->base_type != PIXFMT_TYPE_YUV || !attr->desc.yuv)
            return false;
        if (attr->desc.yuv->layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR)
            return true;
        /* luma-only tile: only formats supported by the tile converter */
        if (attr->desc.yuv->sampling == PIXFMT_YUV_SAMPLING_400)
            return !pixfmt_is_bitpacked(attr->bit_align) || attr->depth == 10;
        return false;
    case PIXFMT_LAYOUT_TYPE_FBC: return attr->base_type == PIXFMT_TYPE_YUV;
    default:                     return false;
    }
}

/**
 * @brief: Align a value up to the given alignment
 */
static uint32_t pixfmt_align_up_u32(uint32_t val, uint32_t align)
{
    if (align <= 1)
        return val;
    return (val + align - 1) / align * align;
}

/**
 * @brief: Align a size value up to the given alignment
 */
static size_t pixfmt_align_up_size(size_t val, size_t align)
{
    if (align <= 1)
        return val;
    return (val + align - 1) / align * align;
}


/**
 * @brief: Build raster layout geometry into frame->u.raster and bos
 */
static bool pixfmt_frame_build_raster(pixfmt_frame_t *frame, const pixfmt_attr_t *attr)
{
    uint32_t nb_bos = (frame->nb_bos == 0) ? 1 : frame->nb_bos;
    if (nb_bos > PIXFMT_MAX_BOS) {
        LOGE("pixfmt_frame_build_raster: invalid nb_bos=%u!\n", nb_bos);
        return false;
    }

    int nb_planes = pixfmt_nb_planes(attr->fmt_id);
    if (nb_planes <= 0 || nb_planes > PIXFMT_MAX_PLANES) {
        LOGE("pixfmt_frame_build_raster: invalid nb_planes=%d for fmt %d!\n", nb_planes, attr->fmt_id);
        return false;
    }
    if (nb_bos == 2 && nb_planes < 2) {
        LOGE("pixfmt_frame_build_raster: nb_bos=2 requires at least 2 planes!\n");
        return false;
    }

    int pitches[PIXFMT_MAX_PLANES] = {0};
    if (pixfmt_frame_get_min_pitches(attr->fmt_id, (int)frame->wid, pitches) != 0) {
        LOGE("pixfmt_frame_build_raster: get min pitches failed for fmt %d!\n", attr->fmt_id);
        return false;
    }

    int align_wid_unit = 1;
    int align_hgt_unit = 1;
    int align_wid = pixfmt_frame_get_align_width(attr->fmt_id, (int)frame->wid, &align_wid_unit);
    int align_hgt = pixfmt_frame_get_align_height(attr->fmt_id, (int)frame->hgt, &align_hgt_unit);
    if (align_wid <= 0 || align_hgt <= 0) {
        LOGE("pixfmt_frame_build_raster: invalid aligned size %dx%d for fmt %d!\n", align_wid,
             align_hgt, attr->fmt_id);
        return false;
    }

    pixfmt_layout_raster_t *r = &frame->u.raster;
    memset(r, 0, sizeof(*r));
    r->nb_planes = (uint32_t)nb_planes;

    size_t bo_sizes[PIXFMT_MAX_BOS] = {0};
    for (int i = 0; i < nb_planes; i++) {
        pixfmt_plane_t *p = &r->planes[i];
        p->plane_idx      = (uint8_t)i;
        p->bo_idx         = (nb_bos == 2 && i > 0) ? 1 : 0;

        if (attr->base_type == PIXFMT_TYPE_YUV) {
            const pixfmt_yuv_desc_t *desc = attr->desc.yuv;
            uint32_t hor = desc->uv_sample_ratio_hor ? desc->uv_sample_ratio_hor : 1;
            uint32_t ver = desc->uv_sample_ratio_ver ? desc->uv_sample_ratio_ver : 1;
            if (i == 0 || desc->sampling == PIXFMT_YUV_SAMPLING_400) {
                p->width      = (uint32_t)align_wid;
                p->height     = frame->hgt;
                p->vir_height = (uint32_t)align_hgt;
            }
            else {
                p->width      = (uint32_t)align_wid / hor;
                p->height     = frame->hgt / ver;
                p->vir_height = (uint32_t)align_hgt / ver;
            }
        }
        else {
            p->width      = (uint32_t)align_wid;
            p->height     = frame->hgt;
            p->vir_height = (uint32_t)align_hgt;
        }

        p->row_pitch         = (uint32_t)pitches[i];
        p->plane_size        = (size_t)p->row_pitch * p->vir_height;
        p->plane_offset      = bo_sizes[p->bo_idx];
        bo_sizes[p->bo_idx] += p->plane_size;
    }

    frame->nb_bos = nb_bos;
    for (uint32_t i = 0; i < nb_bos; i++)
        frame->bos[i].size = bo_sizes[i];
    frame->frame_size = bo_sizes[0] + ((nb_bos > 1) ? bo_sizes[1] : 0);

    return true;
}

/**
 * @brief: Build tile layout geometry into frame->u.tile and bos
 */
static bool pixfmt_frame_build_tile(pixfmt_frame_t *frame, const pixfmt_attr_t *attr)
{
    uint32_t nb_bos = (frame->nb_bos == 0) ? 1 : frame->nb_bos;
    if (nb_bos > 1) {
        LOGE("pixfmt_frame_build_tile: tile layout only supports single bo, got %u!\n", nb_bos);
        return false;
    }

    pixfmt_layout_tile_t *t = &frame->u.tile;
    if (t->reserved[0] != 0 || t->reserved[1] != 0 || t->reserved[2] != 0) {
        LOGE("pixfmt_frame_build_tile: reserved fields must be 0!\n");
        return false;
    }

    uint32_t tile_w         = t->tile_w ? t->tile_w : 4;
    uint32_t tile_h         = t->tile_h ? t->tile_h : 4;
    uint32_t exp_tile_bytes = tile_w * tile_h * attr->bpp / 8;
    uint32_t exp_uv_offset  = 0;
    if (attr->desc.yuv && attr->desc.yuv->sampling == PIXFMT_YUV_SAMPLING_400)
        exp_uv_offset = 0;
    else if (pixfmt_is_bitpacked(attr->bit_align))
        exp_uv_offset = (tile_w * tile_h * attr->depth + 7) / 8;
    else if (attr->depth > 8)
        exp_uv_offset = tile_w * tile_h * 2;
    else
        exp_uv_offset = tile_w * tile_h;
    if (t->tile_bytes != 0 && t->tile_bytes != exp_tile_bytes) {
        LOGE("pixfmt_frame_build_tile: tile_bytes=%u mismatch expected=%u!\n", t->tile_bytes, exp_tile_bytes);
        return false;
    }
    if (t->tile_uv_offset != 0 && t->tile_uv_offset != exp_uv_offset) {
        LOGE("pixfmt_frame_build_tile: tile_uv_offset=%u mismatch expected=%u!\n",
             t->tile_uv_offset, exp_uv_offset);
        return false;
    }

    uint32_t tile_bytes     = t->tile_bytes ? t->tile_bytes : exp_tile_bytes;
    uint32_t tile_uv_offset = t->tile_uv_offset ? t->tile_uv_offset : exp_uv_offset;
    uint32_t row_align      = t->tile_row_align ? t->tile_row_align : 1;

    uint32_t nb_tile_w      = (frame->wid + tile_w - 1) / tile_w;
    uint32_t nb_tile_h      = (frame->hgt + tile_h - 1) / tile_h;
    uint32_t tile_row_bytes = pixfmt_align_up_u32(nb_tile_w * tile_bytes, row_align);
    uint32_t total_size     = nb_tile_h * tile_row_bytes;

    /* write back resolved input parameters */
    t->tile_w         = tile_w;
    t->tile_h         = tile_h;
    t->tile_bytes     = tile_bytes;
    t->tile_uv_offset = tile_uv_offset;
    t->tile_row_align = row_align;
    /* write derived outputs */
    t->nb_tile_w      = nb_tile_w;
    t->nb_tile_h      = nb_tile_h;
    t->tile_row_bytes = tile_row_bytes;
    t->total_size     = total_size;

    frame->nb_bos      = 1;
    frame->bos[0].size = total_size;
    frame->frame_size  = total_size;
    return true;
}

/**
 * @brief: Build FBC layout geometry into frame->u.fbc and bos
 */
static bool pixfmt_frame_build_fbc(pixfmt_frame_t *frame, const pixfmt_attr_t *attr)
{
    uint32_t nb_bos = (frame->nb_bos == 0) ? 1 : frame->nb_bos;
    if (nb_bos > 1) {
        LOGE("pixfmt_frame_build_fbc: fbc layout only supports single bo, got %u!\n", nb_bos);
        return false;
    }

    pixfmt_layout_fbc_t *f = &frame->u.fbc;
    if (f->reserved0 != 0 || f->flags != 0 || f->reserved1[0] != 0 || f->reserved1[1] != 0) {
        LOGE("pixfmt_frame_build_fbc: reserved/flags fields must be 0!\n");
        return false;
    }

    uint8_t version = f->version;
    if (version != PIXFMT_FBC_AFBC_V1 && version != PIXFMT_FBC_AFBC_V2 && version != PIXFMT_FBC_RKFBC)
    {
        LOGE("pixfmt_frame_build_fbc: invalid fbc version=%u!\n", version);
        return false;
    }

    uint32_t def_block_w = (version == PIXFMT_FBC_RKFBC) ? 64 : 16;
    uint32_t def_block_h = (version == PIXFMT_FBC_RKFBC) ? 4 : 16;
    uint32_t block_w     = f->block_w ? f->block_w : def_block_w;
    uint32_t block_h     = f->block_h ? f->block_h : def_block_h;
    if (version == PIXFMT_FBC_RKFBC) {
        if (block_w != 64 || block_h != 4) {
            LOGE("pixfmt_frame_build_fbc: RKFBC requires 64x4 block, got %ux%u!\n", block_w, block_h);
            return false;
        }
    }
    else {
        if (!((block_w == 16 && block_h == 16) || (block_w == 32 && block_h == 8))) {
            LOGE("pixfmt_frame_build_fbc: AFBC requires 16x16 or 32x8 block, got %ux%u!\n", block_w, block_h);
            return false;
        }
    }

    uint32_t header_align        = f->header_align ? f->header_align : 64;
    uint32_t payload_align       = f->payload_align ? f->payload_align : 4096;
    uint32_t header_stride_align = f->header_stride_align ? f->header_stride_align : 16;
    uint32_t size_align          = f->size_align ? f->size_align : 4096;

    /* write back resolved input parameters */
    f->block_w             = (uint8_t)block_w;
    f->block_h             = (uint8_t)block_h;
    f->header_align        = header_align;
    f->payload_align       = payload_align;
    f->header_stride_align = header_stride_align;
    f->size_align          = size_align;
    f->reserved2[0]        = 0;
    f->reserved2[1]        = 0;

    if (version == PIXFMT_FBC_RKFBC) {
        f->header_stride = pixfmt_align_up_u32(frame->wid, 64) / 64 * 16;
        LOGE("pixfmt_frame_build_fbc: RKFBC header_size/payload_size rule is undefined!\n");
        return false;
    }

    size_t aw       = pixfmt_align_up_u32(frame->wid, block_w);
    size_t ah       = pixfmt_align_up_u32(frame->hgt, block_h);
    size_t n_blocks = aw * ah / 256;

    uint32_t header_stride  = pixfmt_align_up_u32(frame->wid, header_stride_align);
    size_t   header_size    = pixfmt_align_up_size(n_blocks * 16, header_align);
    size_t   block_bytes    = pixfmt_align_up_size((size_t)attr->bpp * 256 / 8, 128);
    size_t   payload_size   = n_blocks * block_bytes;
    size_t   payload_offset = 0;
    if (version == PIXFMT_FBC_AFBC_V1) {
        size_t base = (size_t)pixfmt_align_up_u32(frame->wid, 16) *
                      pixfmt_align_up_u32(frame->hgt, 16) / 16;
        payload_offset = pixfmt_align_up_size(base, payload_align);
    }
    size_t total_size = pixfmt_align_up_size(payload_offset + payload_size, size_align);

    f->header_stride  = header_stride;
    f->header_size    = (uint32_t)header_size;
    f->payload_offset = (uint32_t)payload_offset;
    f->payload_size   = payload_size;

    frame->nb_bos      = 1;
    frame->bos[0].size = total_size;
    frame->frame_size  = total_size;
    return true;
}

/**
 * @brief: Validate frame input fields and build derived geometry
 */
static bool pixfmt_frame_build(pixfmt_frame_t *frame)
{
    if (!frame) {
        LOGE("pixfmt_frame_build: frame is NULL!\n");
        return false;
    }

    const pixfmt_attr_t *attr = pixfmt_get_attr(frame->fmt);
    if (!attr) {
        LOGE("pixfmt_frame_build: invalid fmt %d!\n", frame->fmt);
        return false;
    }
    if (frame->wid <= 4 || frame->hgt <= 2) {
        LOGE("pixfmt_frame_build: invalid frame size: wid=%u, hgt=%u!\n", frame->wid, frame->hgt);
        return false;
    }
    if (frame->flags != 0) {
        LOGE("pixfmt_frame_build: frame flags=%u must be 0!\n", frame->flags);
        return false;
    }
    if (frame->layout_type >= PIXFMT_LAYOUT_TYPE_MAX) {
        LOGE("pixfmt_frame_build: invalid layout_type=%d!\n", frame->layout_type);
        return false;
    }

    pixfmt_e             eff_fmt    = frame->fmt;
    pixfmt_layout_type_e eff_layout = frame->layout_type;

    if (!pixfmt_is_layout_supported(eff_fmt, eff_layout)) {
        LOGE("pixfmt_frame_build: layout_type=%d not supported for fmt %d!\n", eff_layout, frame->fmt);
        return false;
    }

    attr = pixfmt_get_attr(eff_fmt);
    if (!attr) {
        LOGE("pixfmt_frame_build: invalid base fmt %d!\n", eff_fmt);
        return false;
    }

    switch (eff_layout) {
    case PIXFMT_LAYOUT_TYPE_RASTER: return pixfmt_frame_build_raster(frame, attr);
    case PIXFMT_LAYOUT_TYPE_TILE:   return pixfmt_frame_build_tile(frame, attr);
    case PIXFMT_LAYOUT_TYPE_FBC:    return pixfmt_frame_build_fbc(frame, attr);
    default:                        return false;
    }
}

/**
 * @brief: Fill frame geometry, buffer sizes and default color attributes
 */
bool pixfmt_frame_fill(pixfmt_frame_t *frame)
{
    if (!pixfmt_frame_build(frame))
        return false;

    pixfmt_e eff_fmt = frame->fmt;
    if (pixfmt_is_rgb(eff_fmt)) {
        if (frame->clrspc == (pixfmt_colorspcae_e)0 || frame->clrspc == PIXFMT_CLRSPC_UNKNOWN)
            frame->clrspc = PIXFMT_CLRSPC_UNKNOWN;
    }
    else if (pixfmt_is_yuv(eff_fmt)) {
        if (frame->clrspc == (pixfmt_colorspcae_e)0 || frame->clrspc == PIXFMT_CLRSPC_UNKNOWN)
            frame->clrspc = PIXFMT_CLRSPC_BT709;
    }
    /* full range is the zero/default value; limited range is preserved */
    if (frame->clrrng == PIXFMT_CLRRNG_AUTO)
        frame->clrrng = PIXFMT_CLRRNG_FULL;
    return true;
}

/**
 * @brief: Initialize a frame descriptor and fill its geometry
 */
int pixfmt_frame_init(
    pixfmt_frame_t *frame, pixfmt_e fmt, int wid, int hgt, pixfmt_layout_type_e layout)
{
    if (!frame || fmt == PIXFMT_INVALID || wid <= 0 || hgt <= 0)
        return -1;

    memset(frame, 0, sizeof(*frame));
    frame->fmt         = fmt;
    frame->wid         = (uint32_t)wid;
    frame->hgt         = (uint32_t)hgt;
    frame->layout_type = layout;
    frame->clrspc      = PIXFMT_CLRSPC_UNKNOWN;
    frame->clrrng      = PIXFMT_CLRRNG_AUTO;

    if (!pixfmt_frame_fill(frame)) {
        LOGE("pixfmt_frame_init: failed to fill frame geometry, fmt=%d, %dx%d, layout=%d!\n", fmt,
             wid, hgt, (int)layout);
        return -1;
    }
    return 0;
}

/**
 * @brief: Allocate zero-filled bos buffers whose addr is NULL
 */
int pixfmt_frame_alloc(pixfmt_frame_t *frame)
{
    if (!frame) {
        LOGE("pixfmt_frame_alloc: frame is NULL!\n");
        return -1;
    }

    bool allocated[PIXFMT_MAX_BOS] = {false};
    for (uint32_t i = 0; i < frame->nb_bos && i < PIXFMT_MAX_BOS; i++) {
        if (frame->bos[i].size == 0 || frame->bos[i].addr)
            continue;
        frame->bos[i].addr = calloc(frame->bos[i].size, 1);
        if (!frame->bos[i].addr) {
            LOGE("pixfmt_frame_alloc: failed to allocate bos[%u] size %zu!\n", i,
                 frame->bos[i].size);
            for (uint32_t j = 0; j < PIXFMT_MAX_BOS; j++) {
                if (allocated[j] && frame->bos[j].addr) {
                    free(frame->bos[j].addr);
                    frame->bos[j].addr = NULL;
                }
            }
            return -1;
        }
        allocated[i] = true;
    }
    return 0;
}

/**
 * @brief: Free bos buffers whose addr is non-NULL
 */
void pixfmt_frame_free(pixfmt_frame_t *frame)
{
    if (!frame)
        return;
    for (uint32_t i = 0; i < frame->nb_bos && i < PIXFMT_MAX_BOS; i++) {
        if (frame->bos[i].addr) {
            free(frame->bos[i].addr);
            frame->bos[i].addr = NULL;
        }
    }
}

/**
 * @brief: Compare a frame against the recomputed geometry
 */
static bool pixfmt_frame_compare(const pixfmt_frame_t *frame, const pixfmt_frame_t *ref)
{
    if (frame->nb_bos < 1 || frame->nb_bos > PIXFMT_MAX_BOS) {
        LOGW("invalid frame since nb_bos=%u out of range [1,%d]!\n", frame->nb_bos, PIXFMT_MAX_BOS);
        return false;
    }
    if (frame->nb_bos != ref->nb_bos) {
        LOGW("invalid frame since nb_bos=%u, expected %u!\n", frame->nb_bos, ref->nb_bos);
        return false;
    }

    if (ref->layout_type == PIXFMT_LAYOUT_TYPE_RASTER) {
        const pixfmt_layout_raster_t *a = &frame->u.raster;
        const pixfmt_layout_raster_t *b = &ref->u.raster;
        if (a->nb_planes != b->nb_planes) {
            LOGW("invalid frame since nb_planes=%u, expected %u!\n", a->nb_planes, b->nb_planes);
            return false;
        }
        for (uint32_t i = 0; i < b->nb_planes; i++) {
            const pixfmt_plane_t *pa = &a->planes[i];
            const pixfmt_plane_t *pb = &b->planes[i];
            if (pa->plane_idx != pb->plane_idx || pa->bo_idx != pb->bo_idx ||
                pa->width != pb->width || pa->height != pb->height ||
                pa->row_pitch != pb->row_pitch || pa->vir_height != pb->vir_height ||
                pa->plane_offset != pb->plane_offset || pa->plane_size != pb->plane_size)
            {
                LOGW("invalid frame since plane %u geometry mismatch!\n", i);
                return false;
            }
            if (pa->bo_idx >= frame->nb_bos) {
                LOGW("invalid frame since plane %u bo_idx=%u >= nb_bos=%u!\n", i, pa->bo_idx, frame->nb_bos);
                return false;
            }
            if (pa->plane_offset + pa->plane_size > frame->bos[pa->bo_idx].size) {
                LOGW("invalid frame since plane %u exceeds bos[%u].size!\n", i, pa->bo_idx);
                return false;
            }
        }
    }
    else if (ref->layout_type == PIXFMT_LAYOUT_TYPE_TILE) {
        const pixfmt_layout_tile_t *a = &frame->u.tile;
        const pixfmt_layout_tile_t *b = &ref->u.tile;
        if (a->nb_tile_w != b->nb_tile_w || a->nb_tile_h != b->nb_tile_h ||
            a->tile_row_bytes != b->tile_row_bytes || a->total_size != b->total_size)
        {
            LOGW("invalid frame since tile geometry mismatch!\n");
            return false;
        }
    }
    else if (ref->layout_type == PIXFMT_LAYOUT_TYPE_FBC) {
        const pixfmt_layout_fbc_t *a = &frame->u.fbc;
        const pixfmt_layout_fbc_t *b = &ref->u.fbc;
        if (a->header_stride != b->header_stride || a->header_size != b->header_size ||
            a->payload_offset != b->payload_offset || a->payload_size != b->payload_size)
        {
            LOGW("invalid frame since fbc geometry mismatch!\n");
            return false;
        }
    }

    if (frame->frame_size < ref->frame_size) {
        LOGW("invalid frame since frame_size=%zu < required %zu!\n", frame->frame_size, ref->frame_size);
        return false;
    }

    size_t sum = 0;
    for (uint32_t i = 0; i < frame->nb_bos; i++) {
        if (frame->bos[i].size < ref->bos[i].size) {
            LOGW("invalid frame since bos[%u].size=%zu < required %zu!\n", i, frame->bos[i].size,
                 ref->bos[i].size);
            return false;
        }
        if (frame->bos[i].addr == NULL && frame->bos[i].fd < 0) {
            LOGW("invalid frame since bos[%u] addr and fd are both invalid!\n", i);
            return false;
        }
        sum += frame->bos[i].size;
    }
    if (frame->frame_size != sum) {
        LOGW("invalid frame since frame_size=%zu != sum of bos sizes %zu!\n", frame->frame_size, sum);
        return false;
    }

    return true;
}

/**
 * @brief: Check if the frame attributes are valid
 */
bool pixfmt_frame_check(const pixfmt_frame_t *frame)
{
    if (!frame) {
        LOGW("invalid frame: NULL!\n");
        return false;
    }

    pixfmt_frame_t ref = *frame;
    if (!pixfmt_frame_build(&ref))
        return false;

    return pixfmt_frame_compare(frame, &ref);
}

/**
 * @brief: Check whether two frames have the same color space and range
 */
bool pixfmt_frame_is_same_color(const pixfmt_frame_t *a, const pixfmt_frame_t *b)
{
    if (!a || !b)
        return false;
    pixfmt_colorrange_e rng_a = (a->clrrng == PIXFMT_CLRRNG_AUTO) ? PIXFMT_CLRRNG_FULL : a->clrrng;
    pixfmt_colorrange_e rng_b = (b->clrrng == PIXFMT_CLRRNG_AUTO) ? PIXFMT_CLRRNG_FULL : b->clrrng;
    if (pixfmt_is_rgb(a->fmt) && pixfmt_is_rgb(b->fmt))
        return rng_a == rng_b;
    return a->clrspc == b->clrspc && rng_a == rng_b;
}

/**
 * @brief: Get the plane addresses, optionally returning up to 3 plane addresses
 */
void *pixfmt_frame_get_addr(const pixfmt_frame_t *frame, int plane_idx, void **retPlaneAddrsx3)
{
    if (!frame) {
        LOGE("frame is NULL!\n");
        return NULL;
    }

    const bool is_raster = (frame->layout_type == PIXFMT_LAYOUT_TYPE_RASTER);
    const int  nb_planes = is_raster ? (int)frame->u.raster.nb_planes : 1;
    if ((plane_idx < 0 && !retPlaneAddrsx3) || plane_idx >= nb_planes) {
        LOGE("invalid plane_idx=%d, since nb_planes=%d!\n", plane_idx, nb_planes);
        return NULL;
    }

    if (retPlaneAddrsx3) {
        retPlaneAddrsx3[0] = NULL;
        retPlaneAddrsx3[1] = NULL;
        retPlaneAddrsx3[2] = NULL;
        if (is_raster) {
            for (int i = 0; i < nb_planes && i < 3; i++) {
                const pixfmt_plane_t *p = &frame->u.raster.planes[i];
                if (p->bo_idx < frame->nb_bos) {
                    void *base         = frame->bos[p->bo_idx].addr;
                    retPlaneAddrsx3[i] = base ? (void *)((uint8_t *)base + p->plane_offset) : NULL;
                }
            }
        }
        else {
            retPlaneAddrsx3[0] = frame->bos[0].addr;
        }
    }

    if (!is_raster) {
        if (plane_idx > 0)
            return NULL;
        return frame->bos[0].addr;
    }

    if (plane_idx < 0)
        plane_idx = 0;
    const pixfmt_plane_t *p = &frame->u.raster.planes[plane_idx];
    if (p->bo_idx >= frame->nb_bos) {
        LOGE("invalid plane bo_idx=%u!\n", p->bo_idx);
        return NULL;
    }
    void *base = frame->bos[p->bo_idx].addr;
    if (!base) {
        LOGE("frame bos addr is NULL!\n");
        return NULL;
    }
    return (void *)((uint8_t *)base + p->plane_offset);
}

/**
 * @brief: Get the plane or total frame size
 */
size_t pixfmt_frame_get_size(const pixfmt_frame_t *frame, int plane_idx, size_t *retPlaneSizesx3)
{
    if (frame == NULL)
        return 0;

    if (frame->layout_type == PIXFMT_LAYOUT_TYPE_RASTER) {
        const pixfmt_layout_raster_t *r = &frame->u.raster;
        if (retPlaneSizesx3) {
            retPlaneSizesx3[0] = retPlaneSizesx3[1] = retPlaneSizesx3[2] = 0;
            for (uint32_t i = 0; i < r->nb_planes && i < 3; i++)
                retPlaneSizesx3[i] = r->planes[i].plane_size;
        }
        if (plane_idx < 0)
            return frame->frame_size;
        if (plane_idx >= (int)r->nb_planes)
            return 0;
        return r->planes[plane_idx].plane_size;
    }

    if (retPlaneSizesx3) {
        retPlaneSizesx3[0] = frame->frame_size;
        retPlaneSizesx3[1] = 0;
        retPlaneSizesx3[2] = 0;
    }
    if (plane_idx < 0)
        return frame->frame_size;
    return (plane_idx == 0) ? frame->frame_size : 0;
}

/**
 * @brief: Get the aligned width for a pixel format
 */
int pixfmt_frame_get_align_width(pixfmt_e fmt, int wid, int *retAlign)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return PIXFMT_INVALID;

    if (attr->base_type == PIXFMT_TYPE_RGB)
        return pixfmt_rgb_get_min_align_width(attr, wid, retAlign);
    if (attr->base_type == PIXFMT_TYPE_YUV)
        return pixfmt_yuv_get_min_align_width(attr, wid, retAlign);

    return PIXFMT_INVALID;
}

/**
 * @brief: Get the aligned height for a pixel format
 */
int pixfmt_frame_get_align_height(pixfmt_e fmt, int hgt, int *retAlign)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return PIXFMT_INVALID;

    if (attr->base_type == PIXFMT_TYPE_RGB) {
        if (retAlign)
            *retAlign = 1;
        return hgt;
    }
    if (attr->base_type == PIXFMT_TYPE_YUV)
        return pixfmt_yuv_get_min_align_height(attr, hgt, retAlign);

    return PIXFMT_INVALID;
}

/**
 * @brief: Get the minimum pitches for a pixel format
 */
int pixfmt_frame_get_min_pitches(pixfmt_e fmt, int wid, int *retPitchesx3)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return PIXFMT_INVALID;

    if (attr->base_type == PIXFMT_TYPE_RGB) {
        int ret = pixfmt_rgb_get_min_pitch(attr, wid, retPitchesx3);
        if (ret != 0)
            return ret;
        if (attr->desc.rgb && attr->desc.rgb->is_planar) {
            for (int i = 1; i < attr->nb_comps; i++)
                retPitchesx3[i] = retPitchesx3[0];
        }
        return 0;
    }
    if (attr->base_type == PIXFMT_TYPE_YUV)
        return pixfmt_yuv_get_min_pitches(attr, wid, retPitchesx3);

    return PIXFMT_INVALID;
}

/**
 * @brief: Dump frame information for debugging
 */
void pixfmt_frame_dump_info(const pixfmt_frame_t *frame)
{
    LOGI(" - pixel format: %d (%s)\n", frame->fmt, pixfmt_full_name(frame->fmt));
    LOGI(" - colorspace:   %d (%s), range: %d (%s)\n", frame->clrspc,
         pixfmt_colorspace_str(frame->clrspc), frame->clrrng, pixfmt_colorrange_str(frame->clrrng));
    LOGI(" - real size:    %ux%u [pixel]\n", frame->wid, frame->hgt);
    LOGI(" - layout type:  %d, nb_bos: %u, frame size: %zu [byte]\n", frame->layout_type,
         frame->nb_bos, frame->frame_size);
    for (uint32_t i = 0; i < frame->nb_bos && i < PIXFMT_MAX_BOS; i++) {
        LOGI(" - bos[%u]: addr=%p, fd=%d, offset=%zu, size=%zu\n", i, frame->bos[i].addr,
             frame->bos[i].fd, frame->bos[i].offset, frame->bos[i].size);
    }
    if (frame->layout_type == PIXFMT_LAYOUT_TYPE_RASTER) {
        for (uint32_t i = 0; i < frame->u.raster.nb_planes && i < PIXFMT_MAX_PLANES; i++) {
            const pixfmt_plane_t *p = &frame->u.raster.planes[i];
            LOGI(" - plane[%u]: bo=%u, %ux%u, pitch=%u, vir_h=%u, offset=%zu, size=%zu\n", i, p->bo_idx,
                 p->width, p->height, p->row_pitch, p->vir_height, p->plane_offset, p->plane_size);
        }
    }
    else if (frame->layout_type == PIXFMT_LAYOUT_TYPE_TILE) {
        LOGI(" - tile: %ux%u, bytes=%u, uv_off=%u, align=%u, grid=%ux%u, row_bytes=%u, total=%u\n",
             frame->u.tile.tile_w, frame->u.tile.tile_h, frame->u.tile.tile_bytes,
             frame->u.tile.tile_uv_offset, frame->u.tile.tile_row_align, frame->u.tile.nb_tile_w,
             frame->u.tile.nb_tile_h, frame->u.tile.tile_row_bytes, frame->u.tile.total_size);
    }
    else if (frame->layout_type == PIXFMT_LAYOUT_TYPE_FBC) {
        LOGI(" - fbc: ver=%u, block=%ux%u, hdr_stride=%u, hdr_size=%u, payload_off=%u, "
             "payload_size=%zu\n",
             frame->u.fbc.version, frame->u.fbc.block_w, frame->u.fbc.block_h, frame->u.fbc.header_stride,
             frame->u.fbc.header_size, frame->u.fbc.payload_offset, frame->u.fbc.payload_size);
    }
}

/**
 * @brief: Read raw frame data from file into frame buffers
 * @note: geometry is rebuild by pixfmt_frame_fill(); bos[].addr is allocated when NULL
 */
void pixfmt_frame_read(const char *filename, pixfmt_frame_t *frame)
{
    if (!filename || !frame) {
        LOGE("pixfmt_frame_read: invalid filename or frame!\n");
        return;
    }

    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        LOGE("pixfmt_frame_read: failed to open '%s'! %s\n", filename, strerror(errno));
        return;
    }

    if (!pixfmt_frame_fill(frame)) {
        LOGE("pixfmt_frame_read: failed to fill frame geometry!\n");
        fclose(fp);
        return;
    }

    for (uint32_t i = 0; i < frame->nb_bos && i < PIXFMT_MAX_BOS; i++) {
        size_t bos_size = frame->bos[i].size;
        if (bos_size == 0)
            continue;
        if (!frame->bos[i].addr) {
            frame->bos[i].addr = malloc(bos_size);
            if (!frame->bos[i].addr) {
                LOGE("pixfmt_frame_read: failed to allocate bos[%u] size %zu!\n", i, bos_size);
                break;
            }
        }
        size_t read_size = fread(frame->bos[i].addr, 1, bos_size, fp);
        if (read_size != bos_size) {
            LOGE("pixfmt_frame_read: read bos[%u] size %zu != %zu from '%s'!\n", i, read_size,
                 bos_size, filename);
            break;
        }
    }

    fclose(fp);
}

/**
 * @brief: Write raw frame data from frame buffers to file
 */
void pixfmt_frame_write(const char *filename, pixfmt_frame_t *frame)
{
    if (!filename || !frame) {
        LOGE("pixfmt_frame_write: invalid filename or frame!\n");
        return;
    }

    if (!pixfmt_frame_fill(frame)) {
        LOGE("pixfmt_frame_write: failed to fill frame geometry!\n");
        return;
    }

    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        LOGE("pixfmt_frame_write: failed to open '%s'! %s\n", filename, strerror(errno));
        return;
    }

    for (uint32_t i = 0; i < frame->nb_bos && i < PIXFMT_MAX_BOS; i++) {
        size_t bos_size = frame->bos[i].size;
        if (bos_size == 0)
            continue;
        if (!frame->bos[i].addr) {
            LOGE("pixfmt_frame_write: bos[%u] addr is NULL!\n", i);
            break;
        }
        size_t write_size = fwrite(frame->bos[i].addr, 1, bos_size, fp);
        if (write_size != bos_size) {
            LOGE("pixfmt_frame_write: write bos[%u] size %zu != %zu to '%s'!\n", i, write_size,
                 bos_size, filename);
            break;
        }
    }

    fclose(fp);
}

/* ========== Legacy image format code adapter ========== */
typedef struct pixfmt_legacy_entry {
    int                  code;
    pixfmt_e             fmt;
    pixfmt_layout_type_e layout;
} pixfmt_legacy_entry_t;

static const pixfmt_legacy_entry_t g_pixfmt_legacy_table[] = {
    {0x00, PIXFMT_RGB888,        PIXFMT_LAYOUT_TYPE_RASTER},
    {0x01, PIXFMT_RGBA8888,      PIXFMT_LAYOUT_TYPE_RASTER},
    {0x02, PIXFMT_RGB888_P,      PIXFMT_LAYOUT_TYPE_RASTER},
    {0x03, PIXFMT_YUV444P_YU24,  PIXFMT_LAYOUT_TYPE_RASTER},
    {0x04, PIXFMT_YUV444SP_NV24, PIXFMT_LAYOUT_TYPE_RASTER},
    {0x05, PIXFMT_YUV444I_VU24,  PIXFMT_LAYOUT_TYPE_RASTER},
    {0x06, PIXFMT_YUV422P_YU16,  PIXFMT_LAYOUT_TYPE_RASTER},
    {0x07, PIXFMT_YUV422SP_NV16, PIXFMT_LAYOUT_TYPE_RASTER},
    {0x08, PIXFMT_YUV420P_YU12,  PIXFMT_LAYOUT_TYPE_RASTER},
    {0x09, PIXFMT_YUV420SP_NV12, PIXFMT_LAYOUT_TYPE_RASTER},
    {0x0a, PIXFMT_YUV400_R8,     PIXFMT_LAYOUT_TYPE_RASTER},

    {0x10, PIXFMT_RGB_10L,       PIXFMT_LAYOUT_TYPE_RASTER},
    {0x12, PIXFMT_RGB_10LP,      PIXFMT_LAYOUT_TYPE_RASTER},
    {0x13, PIXFMT_YUV444P_10L,   PIXFMT_LAYOUT_TYPE_RASTER},
    {0x14, PIXFMT_YUV444SP_10L,  PIXFMT_LAYOUT_TYPE_RASTER},
    {0x15, PIXFMT_YUV444I_10L,   PIXFMT_LAYOUT_TYPE_RASTER},
    {0x16, PIXFMT_YUV422P_10L,   PIXFMT_LAYOUT_TYPE_RASTER},
    {0x17, PIXFMT_YUV422SP_10L,  PIXFMT_LAYOUT_TYPE_RASTER},
    {0x18, PIXFMT_YUV420P_10L,   PIXFMT_LAYOUT_TYPE_RASTER},
    {0x19, PIXFMT_YUV420SP_10L,  PIXFMT_LAYOUT_TYPE_RASTER},
    {0x1a, PIXFMT_YUV400_R10,    PIXFMT_LAYOUT_TYPE_RASTER},

    {0x21, PIXFMT_ABGR2101010,   PIXFMT_LAYOUT_TYPE_RASTER},
    {0x24, PIXFMT_YUV444SP_NV30, PIXFMT_LAYOUT_TYPE_RASTER},
    {0x25, PIXFMT_YUV444I_VU30,  PIXFMT_LAYOUT_TYPE_RASTER},
    {0x27, PIXFMT_YUV422SP_NV20, PIXFMT_LAYOUT_TYPE_RASTER},
    {0x29, PIXFMT_YUV420SP_NV15, PIXFMT_LAYOUT_TYPE_RASTER},
    {0x2a, PIXFMT_YUV400_Y10BP,  PIXFMT_LAYOUT_TYPE_RASTER},

    {0x34, PIXFMT_YUV444SP_NV24, PIXFMT_LAYOUT_TYPE_TILE  },
    {0x37, PIXFMT_YUV422SP_NV16, PIXFMT_LAYOUT_TYPE_TILE  },
    {0x39, PIXFMT_YUV420SP_NV12, PIXFMT_LAYOUT_TYPE_TILE  },
    {0x3a, PIXFMT_YUV400_R8,     PIXFMT_LAYOUT_TYPE_TILE  },
    {0x44, PIXFMT_YUV444SP_NV30, PIXFMT_LAYOUT_TYPE_TILE  },
    {0x47, PIXFMT_YUV422SP_NV20, PIXFMT_LAYOUT_TYPE_TILE  },
    {0x49, PIXFMT_YUV420SP_NV15, PIXFMT_LAYOUT_TYPE_TILE  },
};

static const pixfmt_legacy_entry_t *pixfmt_find_legacy_entry_by_code(int code)
{
    for (size_t i = 0; i < sizeof(g_pixfmt_legacy_table) / sizeof(g_pixfmt_legacy_table[0]); i++) {
        if (g_pixfmt_legacy_table[i].code == code)
            return &g_pixfmt_legacy_table[i];
    }
    return NULL;
}

/**
 * @brief: Convert a legacy image format code to a pixfmt descriptor
 */
int pixfmt_from_legacy_code(int code, pixfmt_desc_t *desc)
{
    if (!desc)
        return -1;
    memset(desc, 0, sizeof(*desc));
    const pixfmt_legacy_entry_t *entry = pixfmt_find_legacy_entry_by_code(code);
    if (!entry) {
        LOGE("%s: unsupported legacy imgfmt code %#x!\n", __func__, code);
        return -1;
    }
    desc->fmt    = entry->fmt;
    desc->layout = entry->layout;
    if (desc->layout == PIXFMT_LAYOUT_TYPE_TILE) {
        desc->tile.tile_w = 4;
        desc->tile.tile_h = 4;
    }
    return 0;
}

/**
 * @brief: Convert a pixfmt format and layout back to a legacy image format code
 */
int pixfmt_to_legacy_code(pixfmt_e fmt, pixfmt_layout_type_e layout)
{
    for (size_t i = 0; i < sizeof(g_pixfmt_legacy_table) / sizeof(g_pixfmt_legacy_table[0]); i++) {
        if (g_pixfmt_legacy_table[i].fmt == fmt && g_pixfmt_legacy_table[i].layout == layout)
            return g_pixfmt_legacy_table[i].code;
    }
    return -1;
}

static bool pixfmt_name_eq(const char *lhs, const char *rhs)
{
    if (!lhs || !rhs)
        return false;
    return strcmp(lhs, rhs) == 0;
}

static bool pixfmt_alias_match(const char *alias, const char *name)
{
    if (!alias || !name)
        return false;
    const char *p = alias;
    while (*p) {
        const char *comma = strchr(p, ',');
        size_t      len   = comma ? (size_t)(comma - p) : strlen(p);
        if (len == strlen(name) && strncmp(p, name, len) == 0)
            return true;
        if (!comma)
            break;
        p = comma + 1;
    }
    return false;
}

static pixfmt_e pixfmt_find_by_name(const char *name)
{
    if (!name || !*name)
        return PIXFMT_INVALID;

    for (int i = 0; i < PIXFMT_NB_COUNT; i++) {
        const pixfmt_attr_t *attr = &g_pixfmt_attr_table[i];
        if (!attr->full_name)
            continue;
        if (pixfmt_name_eq(attr->full_name, name) || pixfmt_name_eq(attr->short_name, name) ||
            pixfmt_alias_match(attr->alias, name))
            return (pixfmt_e)i;
    }
    return PIXFMT_INVALID;
}

/**
 * @brief: Parse a CLI image format string with optional layout suffix
 */
int pixfmt_parse_desc(const char *text, pixfmt_desc_t *desc)
{
    if (!text || !desc)
        return -1;
    memset(desc, 0, sizeof(*desc));

    char   buf[128];
    size_t len = strlen(text);
    if (len == 0 || len >= sizeof(buf)) {
        LOGE("%s: invalid imgfmt string '%s'!\n", __func__, text ? text : "(null)");
        return -1;
    }

    const char *src = text;
    while (*src && isspace((unsigned char)*src))
        src++;
    const char *end_src = src + strlen(src);
    while (end_src > src && isspace((unsigned char)end_src[-1]))
        end_src--;
    size_t out_len = (size_t)(end_src - src);
    if (out_len == 0 || out_len >= sizeof(buf)) {
        LOGE("%s: invalid imgfmt string '%s'!\n", __func__, text);
        return -1;
    }
    for (size_t i = 0; i < out_len; i++)
        buf[i] = (char)tolower((unsigned char)src[i]);
    buf[out_len] = '\0';

    bool          has_layout = false;
    pixfmt_desc_t layout_desc;
    memset(&layout_desc, 0, sizeof(layout_desc));

    char *suffix_sep = strrchr(buf, '_');
    if (suffix_sep && suffix_sep[1]) {
        const char *suf = suffix_sep + 1;
        if (strcmp(suf, "tile4x4") == 0) {
            has_layout              = true;
            layout_desc.layout      = PIXFMT_LAYOUT_TYPE_TILE;
            layout_desc.tile.tile_w = 4;
            layout_desc.tile.tile_h = 4;
            *suffix_sep             = '\0';
        }
        else {
            unsigned bw = 0, bh = 0;
            int      consumed = 0;
            if (sscanf(suf, "fbc%ux%u%n", &bw, &bh, &consumed) == 2 &&
                consumed == (int)strlen(suf) && bw > 0 && bh > 0 && bw <= 255 && bh <= 255)
            {
                has_layout              = true;
                layout_desc.layout      = PIXFMT_LAYOUT_TYPE_FBC;
                layout_desc.fbc.block_w = (uint8_t)bw;
                layout_desc.fbc.block_h = (uint8_t)bh;
                if (bw == 64 && bh == 4)
                    layout_desc.fbc.version = PIXFMT_FBC_RKFBC;
                else if (bw == 32 && bh == 8)
                    layout_desc.fbc.version = PIXFMT_FBC_AFBC_V2;
                else
                    layout_desc.fbc.version = PIXFMT_FBC_AFBC_V1;
                *suffix_sep = '\0';
            }
        }
    }

    pixfmt_e fmt    = PIXFMT_INVALID;
    char    *endptr = NULL;
    long     code   = strtol(buf, &endptr, 0);
    if (endptr != buf && *endptr == '\0') {
        pixfmt_desc_t tmp;
        if (pixfmt_from_legacy_code((int)code, &tmp) != 0) {
            LOGE("%s: unsupported legacy imgfmt code '%s'!\n", __func__, text);
            return -1;
        }
        fmt = tmp.fmt;
    }
    else {
        fmt = pixfmt_find_by_name(buf);
        if (fmt == PIXFMT_INVALID) {
            LOGE("%s: unknown imgfmt '%s'!\n", __func__, text);
            return -1;
        }
    }

    desc->fmt = fmt;
    if (has_layout) {
        if (!pixfmt_is_layout_supported(fmt, layout_desc.layout)) {
            LOGE("%s: layout %d is not supported by format %s!\n", __func__, layout_desc.layout,
                 pixfmt_short_name(fmt));
            return -1;
        }
        desc->layout = layout_desc.layout;
        desc->tile   = layout_desc.tile;
        desc->fbc    = layout_desc.fbc;
    }
    else {
        desc->layout = PIXFMT_LAYOUT_TYPE_RASTER;
    }
    return 0;
}

/**
 * @brief: Get display name with layout suffix
 */
const char *pixfmt_display_name(pixfmt_e fmt, pixfmt_layout_type_e layout)
{
    static char name_buf[128];
    const char *base = pixfmt_short_name(fmt);

    if (layout == PIXFMT_LAYOUT_TYPE_TILE)
        snprintf(name_buf, sizeof(name_buf), "%s_tile4x4", base);
    else if (layout == PIXFMT_LAYOUT_TYPE_FBC)
        snprintf(name_buf, sizeof(name_buf), "%s_fbc", base);
    else
        snprintf(name_buf, sizeof(name_buf), "%s", base);
    return name_buf;
}

/**
 * @brief: Convert pixfmt colorspace to kernel drm_color_encoding value
 */
int pixfmt_colorspace_to_kernel_encoding(pixfmt_colorspcae_e clrspc)
{
    switch (clrspc) {
    case PIXFMT_CLRSPC_UNKNOWN: return -2;
    case PIXFMT_CLRSPC_BT601:   return 0;
    case PIXFMT_CLRSPC_BT709:   return 1;
    case PIXFMT_CLRSPC_BT2020:  return 2;
    default:                    LOGE("%s: UnknownClrspc=%d!\n", __func__, clrspc); return -1;
    }
}
