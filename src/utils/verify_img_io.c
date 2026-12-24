/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @bref:      verify_img_io.c
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-06-05
 * @modifier:  vance.wu@rock-chips.com
 * @modify:    2026-06-05
 */

#include "verify_img_io.h"
#include "pixfmt_cvt.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#define VERIFY_IMGIO_MAX_PLANES 3

/**
 * @brief: Get the planar intermediate format for a YUV format and target depth
 */
static pixfmt_e verify_imgio_yuv_mid_fmt(pixfmt_e fmt, int depth)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_YUV || !attr->desc.yuv)
        return PIXFMT_INVALID;

    switch (attr->desc.yuv->sampling) {
    case PIXFMT_YUV_SAMPLING_444: return (depth <= 8) ? PIXFMT_YUV444P_YU24 : PIXFMT_YUV444P_10L;
    case PIXFMT_YUV_SAMPLING_422: return (depth <= 8) ? PIXFMT_YUV422P_YU16 : PIXFMT_YUV422P_10L;
    case PIXFMT_YUV_SAMPLING_420: return (depth <= 8) ? PIXFMT_YUV420P_YU12 : PIXFMT_YUV420P_10L;
    case PIXFMT_YUV_SAMPLING_411: return (depth <= 8) ? PIXFMT_YUV411P_YU11 : PIXFMT_YUV444P_10L;
    case PIXFMT_YUV_SAMPLING_410: return (depth <= 8) ? PIXFMT_YUV410P_YUV9 : PIXFMT_YUV444P_10L;
    case PIXFMT_YUV_SAMPLING_400:
        if (depth <= 8)
            return PIXFMT_YUV400_R8;
        if (depth <= 10)
            return PIXFMT_YUV400_R10;
        if (depth <= 12)
            return PIXFMT_YUV400_R12;
        return PIXFMT_YUV400_R16;
    case PIXFMT_YUV_SAMPLING_044: return (depth <= 8) ? PIXFMT_YUV444P_YU24 : PIXFMT_YUV444P_10L;
    default:                      return PIXFMT_INVALID;
    }
}

/**
 * @brief: Get the planar intermediate format for any format and target depth
 */
static pixfmt_e verify_imgio_mid_fmt(pixfmt_e fmt, int depth, bool keep_alpha)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return PIXFMT_INVALID;

    if (attr->base_type == PIXFMT_TYPE_RGB) {
        bool alpha = keep_alpha && pixfmt_has_alpha(fmt);
        if (depth <= 8)
            return alpha ? PIXFMT_RGBA888_P : PIXFMT_RGB888_P;
        return alpha ? PIXFMT_RGBA_10LP : PIXFMT_RGB_10LP;
    }
    if (attr->base_type == PIXFMT_TYPE_YUV)
        return verify_imgio_yuv_mid_fmt(fmt, depth);
    return PIXFMT_INVALID;
}

/**
 * @brief: Apply virtual raster geometry (first plane pitch and height) to a filled frame
 * @note: only enlarges the geometry; values smaller than the aligned minimum are ignored
 */
static void verify_imgio_frame_apply_virtual(pixfmt_frame_t *frame, int row_pitch, int vir_height)
{
    if (!frame || frame->layout_type != PIXFMT_LAYOUT_TYPE_RASTER)
        return;

    pixfmt_layout_raster_t *r = &frame->u.raster;
    if (r->nb_planes == 0)
        return;

    uint32_t base_pitch = r->planes[0].row_pitch;
    uint32_t base_vh    = r->planes[0].vir_height;
    if (base_pitch == 0 || base_vh == 0)
        return;

    uint32_t req_pitch = (row_pitch > (int)base_pitch) ? (uint32_t)row_pitch : base_pitch;
    uint32_t req_vh    = (vir_height > (int)base_vh) ? (uint32_t)vir_height : base_vh;
    if (req_pitch == base_pitch && req_vh == base_vh)
        return;

    uint32_t nb_bos = frame->nb_bos ? frame->nb_bos : 1;
    if (nb_bos > PIXFMT_MAX_BOS)
        return;
    for (uint32_t i = 0; i < r->nb_planes; i++) {
        if (r->planes[i].bo_idx >= nb_bos)
            return;
    }

    size_t bo_sizes[PIXFMT_MAX_BOS] = {0};
    for (uint32_t i = 0; i < r->nb_planes; i++) {
        pixfmt_plane_t *p     = &r->planes[i];
        uint32_t        pitch = (uint32_t)((uint64_t)p->row_pitch * req_pitch / base_pitch);
        uint32_t        vh    = (uint32_t)((uint64_t)p->vir_height * req_vh / base_vh);
        if (pitch < p->row_pitch)
            pitch = p->row_pitch;
        if (vh < p->vir_height)
            vh = p->vir_height;
        p->row_pitch         = pitch;
        p->vir_height        = vh;
        p->plane_size        = (size_t)pitch * vh;
        p->plane_offset      = bo_sizes[p->bo_idx];
        bo_sizes[p->bo_idx] += p->plane_size;
    }

    frame->nb_bos     = nb_bos;
    frame->frame_size = 0;
    for (uint32_t i = 0; i < nb_bos; i++) {
        frame->bos[i].size  = bo_sizes[i];
        frame->frame_size  += bo_sizes[i];
    }
}

/**
 * @brief: Initialize a raster frame descriptor and fill its geometry
 */
static int verify_imgio_frame_init(
    pixfmt_frame_t *frame, pixfmt_e fmt, int wid, int hgt, pixfmt_layout_type_e layout, int row_pitch, int vir_height)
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
        LOGE_f("failed to fill frame geometry, fmt=%d, %dx%d, layout=%d!\n", fmt, wid, hgt, (int)layout);
        return -1;
    }
    verify_imgio_frame_apply_virtual(frame, row_pitch, vir_height);
    return 0;
}

/**
 * @brief: Get plane addresses and row strides from a frame descriptor
 */
static int verify_imgio_frame_get_planes(const pixfmt_frame_t *frame,
                                         void                 *planes[VERIFY_IMGIO_MAX_PLANES],
                                         int                   strides[VERIFY_IMGIO_MAX_PLANES])
{
    for (int i = 0; i < VERIFY_IMGIO_MAX_PLANES; i++) {
        planes[i]  = NULL;
        strides[i] = 0;
    }
    if (!frame)
        return -1;

    if (frame->layout_type == PIXFMT_LAYOUT_TYPE_TILE) {
        if (frame->nb_bos < 1 || !frame->bos[0].addr)
            return -1;
        planes[0] = frame->bos[0].addr;
        return 0;
    }
    if (frame->layout_type != PIXFMT_LAYOUT_TYPE_RASTER)
        return -1;
    if (frame->u.raster.nb_planes == 0 || frame->u.raster.nb_planes > VERIFY_IMGIO_MAX_PLANES)
        return -1;

    for (uint32_t i = 0; i < frame->u.raster.nb_planes; i++) {
        const pixfmt_plane_t *p = &frame->u.raster.planes[i];
        if (p->bo_idx >= frame->nb_bos || !frame->bos[p->bo_idx].addr)
            return -1;
        planes[i]  = (uint8_t *)frame->bos[p->bo_idx].addr + p->plane_offset;
        strides[i] = (int)p->row_pitch;
    }
    return 0;
}

/**
 * @brief: Allocate bos buffers whose addr is NULL
 */
static int verify_imgio_frame_alloc(pixfmt_frame_t *frame, bool zero_fill, bool allocated[PIXFMT_MAX_BOS])
{
    for (uint32_t i = 0; i < PIXFMT_MAX_BOS; i++) {
        if (allocated)
            allocated[i] = false;
    }
    if (!frame)
        return -1;

    for (uint32_t i = 0; i < frame->nb_bos && i < PIXFMT_MAX_BOS; i++) {
        if (frame->bos[i].size == 0 || frame->bos[i].addr)
            continue;
        frame->bos[i].addr = zero_fill ? calloc(frame->bos[i].size, 1) : malloc(frame->bos[i].size);
        if (!frame->bos[i].addr) {
            LOGE_f("failed to allocate bos[%u] size %zu!\n", i, frame->bos[i].size);
            return -1;
        }
        if (allocated)
            allocated[i] = true;
    }
    return 0;
}

/**
 * @brief: Free bos buffers allocated by verify_imgio_frame_alloc()
 */
static void verify_imgio_frame_free(pixfmt_frame_t *frame, const bool allocated[PIXFMT_MAX_BOS])
{
    if (!frame || !allocated)
        return;
    for (uint32_t i = 0; i < frame->nb_bos && i < PIXFMT_MAX_BOS; i++) {
        if (allocated[i] && frame->bos[i].addr) {
            free(frame->bos[i].addr);
            frame->bos[i].addr = NULL;
        }
    }
}

/**
 * @brief: Convert between two frames through pixfmt_cvt interfaces
 */
static int verify_imgio_cvt_frames(const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int dither)
{
    if (!src_frame || !dst_frame) {
        LOGE_f("invalid frame pointer!\n");
        return -1;
    }
    if (src_frame->wid != dst_frame->wid || src_frame->hgt != dst_frame->hgt) {
        LOGE_f("frame size mismatch: src=%ux%u, dst=%ux%u!\n", src_frame->wid, src_frame->hgt,
               dst_frame->wid, dst_frame->hgt);
        return -1;
    }

    const bool src_is_rgb = pixfmt_is_rgb(src_frame->fmt);
    const bool dst_is_rgb = pixfmt_is_rgb(dst_frame->fmt);
    if (src_is_rgb != dst_is_rgb) {
        LOGE_f("cross RGB/YUV conversion is unsupported: src=%d, dst=%d!\n", src_frame->fmt,
               dst_frame->fmt);
        return -1;
    }

    if (src_is_rgb) {
        if (src_frame->layout_type != PIXFMT_LAYOUT_TYPE_RASTER ||
            dst_frame->layout_type != PIXFMT_LAYOUT_TYPE_RASTER)
        {
            LOGE_f("RGB conversion only supports raster layout!\n");
            return -1;
        }
        const pixfmt_plane_t *sp = &src_frame->u.raster.planes[0];
        const pixfmt_plane_t *dp = &dst_frame->u.raster.planes[0];
        if (sp->bo_idx >= src_frame->nb_bos || dp->bo_idx >= dst_frame->nb_bos ||
            !src_frame->bos[sp->bo_idx].addr || !dst_frame->bos[dp->bo_idx].addr)
            return -1;

        const void *src_addr = (const uint8_t *)src_frame->bos[sp->bo_idx].addr + sp->plane_offset;
        void       *dst_addr = (uint8_t *)dst_frame->bos[dp->bo_idx].addr + dp->plane_offset;
        return pixfmt_cvt_rgb(src_addr, (int)src_frame->fmt, (int)sp->row_pitch, dst_addr,
                              (int)dst_frame->fmt, (int)dp->row_pitch, (int)src_frame->wid,
                              (int)src_frame->hgt, dither);
    }

    if (!pixfmt_is_yuv(src_frame->fmt) || !pixfmt_is_yuv(dst_frame->fmt)) {
        LOGE_f("unsupported formats src=%d, dst=%d!\n", src_frame->fmt, dst_frame->fmt);
        return -1;
    }

    void *src_planes[VERIFY_IMGIO_MAX_PLANES]  = {NULL, NULL, NULL};
    void *dst_planes[VERIFY_IMGIO_MAX_PLANES]  = {NULL, NULL, NULL};
    int   src_strides[VERIFY_IMGIO_MAX_PLANES] = {0, 0, 0};
    int   dst_strides[VERIFY_IMGIO_MAX_PLANES] = {0, 0, 0};
    if (verify_imgio_frame_get_planes(src_frame, src_planes, src_strides) != 0 ||
        verify_imgio_frame_get_planes(dst_frame, dst_planes, dst_strides) != 0)
    {
        LOGE_f("failed to get frame planes!\n");
        return -1;
    }

    const bool  src_tile                      = (src_frame->layout_type == PIXFMT_LAYOUT_TYPE_TILE);
    const bool  dst_tile                      = (dst_frame->layout_type == PIXFMT_LAYOUT_TYPE_TILE);
    const void *srcs[VERIFY_IMGIO_MAX_PLANES] = {src_planes[0], src_planes[1], src_planes[2]};

    if (src_tile && dst_tile) {
        LOGE_f("tile to tile conversion is unsupported!\n");
        return -1;
    }
    if (src_tile) {
        return pixfmt_cvt_yuv_tile2raster(srcs[0], src_frame->fmt, dst_planes, dst_frame->fmt,
                                          dst_strides, (int)src_frame->wid, (int)src_frame->hgt,
                                          &src_frame->u.tile, PIXFMT_SAMPLE_BILINEAR, dither);
    }
    if (dst_tile) {
        return pixfmt_cvt_yuv_raster2tile(srcs, src_frame->fmt, src_strides, dst_planes[0],
                                          dst_frame->fmt, (int)src_frame->wid, (int)src_frame->hgt,
                                          &dst_frame->u.tile, PIXFMT_SAMPLE_BILINEAR, dither);
    }
    return pixfmt_cvt_yuv_raster_dither(srcs, src_frame->fmt, src_strides, dst_planes,
                                        dst_frame->fmt, dst_strides, (int)src_frame->wid,
                                        (int)src_frame->hgt, PIXFMT_SAMPLE_BILINEAR, dither);
}

int image_read_frame(FILE *fp, pixfmt_frame_t *frame, int frmidx)
{
    if (!fp || !frame) {
        LOGE_f("invalid fp or frame!\n");
        return -1;
    }
    if (frmidx < 0) {
        LOGE_f("invalid frame index %d!\n", frmidx);
        return -1;
    }
    if (frame->frame_size == 0 || frame->nb_bos == 0 || frame->nb_bos > PIXFMT_MAX_BOS) {
        LOGE_f("invalid frame geometry: frame_size=%zu, nb_bos=%u!\n", frame->frame_size, frame->nb_bos);
        return -1;
    }

    if (fseek(fp, (long)(frame->frame_size * (size_t)frmidx), SEEK_SET) != 0) {
        LOGE_f("failed to seek frame #%d!\n", frmidx);
        return -1;
    }
    for (uint32_t i = 0; i < frame->nb_bos; i++) {
        size_t size = frame->bos[i].size;
        if (size == 0)
            continue;
        if (!frame->bos[i].addr) {
            LOGE_f("bos[%u] addr is NULL!\n", i);
            return -1;
        }
        size_t read_size = fread(frame->bos[i].addr, 1, size, fp);
        if (read_size != size) {
            LOGE_f("read bos[%u] size %zu != %zu for frame#%d, fmt=%d!\n", i, read_size, size,
                   frmidx, frame->fmt);
            return -1;
        }
    }
    return 0;
}

int image_write_frame(FILE *fp, const pixfmt_frame_t *frame, int frmidx)
{
    if (!fp || !frame) {
        LOGE_f("invalid fp or frame!\n");
        return -1;
    }
    if (frmidx < 0) {
        LOGE_f("invalid frame index %d!\n", frmidx);
        return -1;
    }
    if (frame->frame_size == 0 || frame->nb_bos == 0 || frame->nb_bos > PIXFMT_MAX_BOS) {
        LOGE_f("invalid frame geometry: frame_size=%zu, nb_bos=%u!\n", frame->frame_size, frame->nb_bos);
        return -1;
    }

    if (fseek(fp, (long)(frame->frame_size * (size_t)frmidx), SEEK_SET) != 0) {
        LOGE_f("failed to seek frame #%d!\n", frmidx);
        return -1;
    }
    for (uint32_t i = 0; i < frame->nb_bos; i++) {
        size_t size = frame->bos[i].size;
        if (size == 0)
            continue;
        if (!frame->bos[i].addr) {
            LOGE_f("bos[%u] addr is NULL!\n", i);
            return -1;
        }
        size_t write_size = fwrite(frame->bos[i].addr, 1, size, fp);
        if (write_size != size) {
            LOGE_f("write bos[%u] size %zu != %zu for frame#%d, fmt=%d!\n", i, write_size, size,
                   frmidx, frame->fmt);
            return -1;
        }
    }
    return 0;
}

int imgcvt_to_planar_frame(const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int dither)
{
    if (!src_frame || !dst_frame || dst_frame->layout_type != PIXFMT_LAYOUT_TYPE_RASTER) {
        LOGE_f("invalid planar destination frame!\n");
        return -1;
    }
    return verify_imgio_cvt_frames(src_frame, dst_frame, dither);
}

int imgcvt_from_planar_frame(const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int dither)
{
    if (!src_frame || !dst_frame || src_frame->layout_type != PIXFMT_LAYOUT_TYPE_RASTER) {
        LOGE_f("invalid planar source frame!\n");
        return -1;
    }
    return verify_imgio_cvt_frames(src_frame, dst_frame, dither);
}

int image_read_to_planar_frame(
    FILE *fp, const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int frmidx, int dither)
{
    if (!fp || !src_frame || !dst_frame) {
        LOGE_f("invalid argument!\n");
        return -1;
    }

    pixfmt_frame_t tmp                       = *src_frame;
    bool           allocated[PIXFMT_MAX_BOS] = {false};
    if (verify_imgio_frame_alloc(&tmp, false, allocated) != 0) {
        verify_imgio_frame_free(&tmp, allocated);
        return -1;
    }

    int ret = image_read_frame(fp, &tmp, frmidx);
    if (ret == 0)
        ret = verify_imgio_cvt_frames(&tmp, dst_frame, dither);

    verify_imgio_frame_free(&tmp, allocated);
    return ret;
}

int image_write_from_planar_frame(
    FILE *fp, const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int frmidx, int dither)
{
    if (!fp || !src_frame || !dst_frame) {
        LOGE_f("invalid argument!\n");
        return -1;
    }

    pixfmt_frame_t tmp                       = *dst_frame;
    bool           allocated[PIXFMT_MAX_BOS] = {false};
    if (verify_imgio_frame_alloc(&tmp, true, allocated) != 0) {
        verify_imgio_frame_free(&tmp, allocated);
        return -1;
    }

    int ret = verify_imgio_cvt_frames(src_frame, &tmp, dither);
    if (ret == 0)
        ret = image_write_frame(fp, &tmp, frmidx);

    verify_imgio_frame_free(&tmp, allocated);
    return ret;
}

/********** RAW file image IO functions **********/
int image_read(FILE *fp, void *p_buf, int frmidx, int w, int h, pixfmt_e fmt)
{
    if (!fp || !p_buf) {
        LOGE("invalid fp or input buffer!\n");
        return -1;
    }
    if (frmidx < 0 || w <= 0 || h <= 0) {
        LOGE("invalid argument! frmidx: %d, w: %d, h: %d\n", frmidx, w, h);
        return -1;
    }

    pixfmt_frame_t frame;
    if (verify_imgio_frame_init(&frame, fmt, w, h, PIXFMT_LAYOUT_TYPE_RASTER, 0, 0) != 0)
        return -1;
    frame.bos[0].addr = p_buf;
    LOGD("fmt: %#x(%s), frame_size: %zu\n", fmt, pixfmt_short_name(fmt), frame.frame_size);
    return image_read_frame(fp, &frame, frmidx);
}

int image_write(FILE *fp, void *p_buf, int frmidx, int w, int h, pixfmt_e fmt)
{
    if (!fp || !p_buf) {
        LOGE("invalid fp or output buffer!\n");
        return -1;
    }
    if (frmidx < 0 || w <= 0 || h <= 0) {
        LOGE("invalid argument! frmidx: %d, w: %d, h: %d\n", frmidx, w, h);
        return -1;
    }

    pixfmt_frame_t frame;
    if (verify_imgio_frame_init(&frame, fmt, w, h, PIXFMT_LAYOUT_TYPE_RASTER, 0, 0) != 0)
        return -1;
    frame.bos[0].addr = p_buf;
    LOGD("fmt: %#x(%s), frame_size: %zu\n", fmt, pixfmt_short_name(fmt), frame.frame_size);
    return image_write_frame(fp, &frame, frmidx);
}

int image_read_to_planar_pixfmt(FILE                *fp,
                                void                *p_buf,
                                int                  frmidx,
                                int                  w,
                                int                  h,
                                int                  wstrd,
                                int                  hstrd,
                                pixfmt_e             src_fmt,
                                pixfmt_layout_type_e layout,
                                int                  depth,
                                int                  dither)
{
    if (!fp || !p_buf) {
        LOGE_f("invalid fp or output buffer!\n");
        return -1;
    }
    if (frmidx < 0 || w <= 0 || h <= 0 || wstrd < w || hstrd < h) {
        LOGE_f("invalid argument! frmidx: %d, w: %d, h: %d, wstrd: %d, hstrd: %d, fmt: %d\n",
               frmidx, w, h, wstrd, hstrd, src_fmt);
        return -1;
    }

    pixfmt_e mid_fmt = verify_imgio_mid_fmt(src_fmt, depth, false);
    if (mid_fmt == PIXFMT_INVALID) {
        LOGE_f("unsupported source format %d!\n", src_fmt);
        return -1;
    }

    pixfmt_frame_t src_frame, dst_frame;
    if (verify_imgio_frame_init(&src_frame, src_fmt, w, h, layout, wstrd, hstrd) != 0 ||
        verify_imgio_frame_init(&dst_frame, mid_fmt, w, h, PIXFMT_LAYOUT_TYPE_RASTER, 0, 0) != 0)
        return -1;

    dst_frame.bos[0].addr = p_buf;
    return image_read_to_planar_frame(fp, &src_frame, &dst_frame, frmidx, dither);
}

int image_write_from_planar_pixfmt(FILE                *fp,
                                   void                *p_buf,
                                   int                  frmidx,
                                   int                  w,
                                   int                  h,
                                   int                  wstrd,
                                   int                  hstrd,
                                   pixfmt_e             src_fmt,
                                   pixfmt_e             dst_fmt,
                                   pixfmt_layout_type_e layout,
                                   int                  depth,
                                   int                  dither)
{
    if (!fp || !p_buf) {
        LOGE_f("invalid fp or output buffer!\n");
        return -1;
    }
    if (frmidx < 0 || w <= 0 || h <= 0 || wstrd < w || hstrd < h) {
        LOGE_f("invalid argument! frmidx: %d, w: %d, h: %d, wstrd: %d, hstrd: %d, fmt: %d\n",
               frmidx, w, h, wstrd, hstrd, dst_fmt);
        return -1;
    }
    if (pixfmt_is_rgb(src_fmt) != pixfmt_is_rgb(dst_fmt)) {
        LOGE_f("cross RGB/YUV conversion is unsupported: src=%d, dst=%d!\n", src_fmt, dst_fmt);
        return -1;
    }

    pixfmt_e mid_fmt = verify_imgio_mid_fmt(src_fmt, depth, false);
    if (mid_fmt == PIXFMT_INVALID) {
        LOGE_f("unsupported source format %d!\n", src_fmt);
        return -1;
    }

    pixfmt_frame_t src_frame, dst_frame;
    if (verify_imgio_frame_init(&src_frame, mid_fmt, w, h, PIXFMT_LAYOUT_TYPE_RASTER, 0, 0) != 0 ||
        verify_imgio_frame_init(&dst_frame, dst_fmt, w, h, layout, wstrd, hstrd) != 0)
        return -1;

    src_frame.bos[0].addr = p_buf;
    return image_write_from_planar_frame(fp, &src_frame, &dst_frame, frmidx, dither);
}

int image_read_to_planar(
    FILE *fp, void *p_buf, int frmidx, int w, int h, int wstrd, int hstrd, pixfmt_e src_fmt, int depth, int dither)
{
    return image_read_to_planar_pixfmt(fp, p_buf, frmidx, w, h, wstrd, hstrd, src_fmt,
                                       PIXFMT_LAYOUT_TYPE_RASTER, depth, dither);
}

int image_write_from_plannar(
    FILE *fp, void *p_buf, int frmidx, int w, int h, int wstrd, int hstrd, pixfmt_e dst_fmt, int depth, int dither)
{
    pixfmt_e src_fmt = verify_imgio_mid_fmt(dst_fmt, depth, false);
    if (src_fmt == PIXFMT_INVALID)
        return -1;
    return image_write_from_planar_pixfmt(fp, p_buf, frmidx, w, h, wstrd, hstrd, src_fmt, dst_fmt,
                                          PIXFMT_LAYOUT_TYPE_RASTER, depth, dither);
}

int image_read_to_10bit_planar(
    FILE *fp, void *p_buf, int frmidx, int w, int h, int wstrd, int hstrd, pixfmt_e src_fmt, int dither)
{
    return image_read_to_planar(fp, p_buf, frmidx, w, h, wstrd, hstrd, src_fmt, 10, dither);
}

int image_write_from_10bit_plannar(
    FILE *fp, void *p_buf, int frmidx, int w, int h, int wstrd, int hstrd, pixfmt_e dst_fmt, int dither)
{
    return image_write_from_plannar(fp, p_buf, frmidx, w, h, wstrd, hstrd, dst_fmt, 10, dither);
}

static int verify_imgio_imgcvt_to_planar(uint8_t const *p_src,
                                         uint8_t       *p_dst,
                                         int            w,
                                         int            h,
                                         int            sw_strd,
                                         int            sh_strd,
                                         int            dw_strd,
                                         int            dh_strd,
                                         pixfmt_e       src_fmt,
                                         int            depth,
                                         bool           keep_alpha,
                                         int            dither)
{
    if (!p_src || !p_dst || w <= 0 || h <= 0)
        return -1;

    pixfmt_e mid_fmt = verify_imgio_mid_fmt(src_fmt, depth, keep_alpha);
    if (mid_fmt == PIXFMT_INVALID) {
        LOGE_f("unsupported source format %d!\n", src_fmt);
        return -1;
    }

    pixfmt_frame_t src_frame, dst_frame;
    if (verify_imgio_frame_init(&src_frame, src_fmt, w, h, PIXFMT_LAYOUT_TYPE_RASTER, sw_strd, sh_strd) != 0 ||
        verify_imgio_frame_init(&dst_frame, mid_fmt, w, h, PIXFMT_LAYOUT_TYPE_RASTER, dw_strd, dh_strd) != 0)
        return -1;

    src_frame.bos[0].addr = (void *)p_src;
    dst_frame.bos[0].addr = p_dst;
    return verify_imgio_cvt_frames(&src_frame, &dst_frame, dither);
}

static int verify_imgio_imgcvt_from_planar(uint8_t const *p_src,
                                           uint8_t       *p_dst,
                                           int            w,
                                           int            h,
                                           int            sw_strd,
                                           int            sh_strd,
                                           int            dw_strd,
                                           int            dh_strd,
                                           pixfmt_e       dst_fmt,
                                           int            depth,
                                           bool           has_alpha,
                                           int            dither)
{
    if (!p_src || !p_dst || w <= 0 || h <= 0)
        return -1;

    pixfmt_e mid_fmt = verify_imgio_mid_fmt(dst_fmt, depth, has_alpha);
    if (mid_fmt == PIXFMT_INVALID) {
        LOGE_f("unsupported destination format %d!\n", dst_fmt);
        return -1;
    }

    pixfmt_frame_t src_frame, dst_frame;
    if (verify_imgio_frame_init(&src_frame, mid_fmt, w, h, PIXFMT_LAYOUT_TYPE_RASTER, sw_strd, sh_strd) != 0 ||
        verify_imgio_frame_init(&dst_frame, dst_fmt, w, h, PIXFMT_LAYOUT_TYPE_RASTER, dw_strd, dh_strd) != 0)
        return -1;

    src_frame.bos[0].addr = (void *)p_src;
    dst_frame.bos[0].addr = p_dst;
    return verify_imgio_cvt_frames(&src_frame, &dst_frame, dither);
}

int imgcvt_to_planar_8bit_pixfmt(uint8_t const *p_src,
                                 uint8_t       *p_dst,
                                 int            w,
                                 int            h,
                                 int            sw_strd,
                                 int            sh_strd,
                                 int            dw_strd,
                                 int            dh_strd,
                                 pixfmt_e       src_fmt,
                                 bool           keep_alpha,
                                 int            dither)
{
    return verify_imgio_imgcvt_to_planar(p_src, p_dst, w, h, sw_strd, sh_strd, dw_strd, dh_strd,
                                         src_fmt, 8, keep_alpha, dither);
}

int imgcvt_to_planar_10bit_pixfmt(uint8_t const *p_src,
                                  uint16_t      *p_dst,
                                  int            w,
                                  int            h,
                                  int            sw_strd,
                                  int            sh_strd,
                                  int            dw_strd,
                                  int            dh_strd,
                                  pixfmt_e       src_fmt,
                                  bool           has_alpha,
                                  int            dither)
{
    return verify_imgio_imgcvt_to_planar(p_src, (uint8_t *)p_dst, w, h, sw_strd, sh_strd, dw_strd,
                                         dh_strd, src_fmt, 10, has_alpha, dither);
}

int imgcvt_from_planar_8bit_pixfmt(uint8_t const *p_src,
                                   uint8_t       *p_dst,
                                   int            w,
                                   int            h,
                                   int            sw_strd,
                                   int            sh_strd,
                                   int            dw_strd,
                                   int            dh_strd,
                                   pixfmt_e       dst_fmt,
                                   bool           has_alpha,
                                   int            dither)
{
    return verify_imgio_imgcvt_from_planar(p_src, p_dst, w, h, sw_strd, sh_strd, dw_strd, dh_strd,
                                           dst_fmt, 8, has_alpha, dither);
}

int imgcvt_from_planar_10bit_pixfmt(uint16_t const *p_src,
                                    uint8_t        *p_dst,
                                    int             w,
                                    int             h,
                                    int             sw_strd,
                                    int             sh_strd,
                                    int             dw_strd,
                                    int             dh_strd,
                                    pixfmt_e        dst_fmt,
                                    bool            has_alpha,
                                    int             dither)
{
    return verify_imgio_imgcvt_from_planar((uint8_t *)p_src, p_dst, w, h, sw_strd, sh_strd, dw_strd,
                                           dh_strd, dst_fmt, 10, has_alpha, dither);
}


void dump_regs_to_dat(const char *filename, uint const *regs, int nb_regs, unsigned int start_addr)
{
    FILE *fp = stdout;
    if (filename) {
        fp = fopen(filename, "wb");
        if (fp == NULL) {
            LOGE("open file %s failed! dump to stdout instead!\n", filename);
            fp = stdout;
        }
    }

    // dump regs
    int i = 0;
    for (; i <= nb_regs - 4; i += 4) {
        fprintf(fp, "0x%08X:  0x%08X 0x%08X 0x%08X 0x%08X\n", start_addr + i * 4, regs[i],
                regs[i + 1], regs[i + 2], regs[i + 3]);
    }
    if (i < nb_regs) {
        fprintf(fp, "0x%08X: ", start_addr + i * 4);
        for (; i < nb_regs; ++i) {
            fprintf(fp, " 0x%08X", regs[i]);
        }
        fprintf(fp, "\n");
    }

    if (fp != stdout) {
        fclose(fp);
        LOGI("write reg data(length=%d) to file: %s\n", nb_regs, filename);
    }
}

/********** STB image IO functions **********/
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_PSD
#define STBI_NO_TGA
#define STBI_NO_GIF
#define STBI_NO_HDR
#define STBI_NO_PIC
#define STBI_NO_PNM
#include "stb_image.h" // only jpeg//png/bmp support
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

bool is_stb_image(const char *filename)
{
    if (ends_with(filename, ".jpg", true) || ends_with(filename, ".jpeg", true) ||
        ends_with(filename, ".png", true) || ends_with(filename, ".bmp", true))
    {
        return true;
    }
    return false;
}

/** @note: stbi_load() will allocate memory for the image data, caller should call stbi_image_free() to free the memory */
uint8_t *read_stb_image_auto(const char *filename, int *width, int *height, int *channel, int reqChannel)
{
    assert(filename != NULL);

    if (2 == reqChannel) {
        LOGE("reqChannel=2 is unsupported here!\n");
        return NULL;
    }

    uint8_t *data = NULL;
    if (is_stb_image(filename)) {
        data = stbi_load(filename, width, height, channel, reqChannel);
        if (!data) {
            LOGE("failed to read image file '%s' with reqChannel=%d, %s\n", filename, reqChannel,
                 stbi_failure_reason());
        }
        else {
            LOGI("get stb image info: width=%d, height=%d, channel=%d(reqChannel=%d)\n", *width,
                 *height, *channel, reqChannel);
        }
    }
    else {
        LOGW("input file '%s' is not a stb image!\n", filename);
    }
    return data;
}

/**
 * @brief Write an interleaved 8-bit image with an stb-supported file extension.
 */
int write_stb_image_auto(const char *filename, int width, int height, int channel, const void *data, int pitch)
{
    assert(filename != NULL);
    assert(data != NULL);

    if (channel < 1 || channel > 4) {
        LOGE("unsupported image channel count: %d\n", channel);
        return -1;
    }

    int ret = 0;
    if (ends_with(filename, ".png", true)) {
        ret = stbi_write_png(filename, width, height, channel, data, pitch);
    }
    else if (ends_with(filename, ".bmp", true)) {
        ret = stbi_write_bmp(filename, width, height, channel, data);
    }
    else if (ends_with(filename, ".jpg", true) || ends_with(filename, ".jpeg", true)) {
        ret = stbi_write_jpg(filename, width, height, channel, data, 95);
    }
    else {
        LOGE("unsupported stb output image suffix: '%s'\n", filename);
        return -1;
    }

    if (ret == 0) {
        LOGE("failed to write stb image file '%s'\n", filename);
        return -1;
    }

    LOGI("write stb image to file: %s\n", filename);
    return 0;
}

void free_stb_image_auto(uint8_t *data)
{
    if (data)
        stbi_image_free(data);
}
