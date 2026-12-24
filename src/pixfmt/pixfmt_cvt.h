/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @brief:     Image format conversion module
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-16
 */

#ifndef _PIXFMT_CVT_H_
#define _PIXFMT_CVT_H_

#include "pixfmt_frame.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum pixfmt_dither_method {
    PIXFMT_DITHER_SHIFT       = 0, // up/down
    PIXFMT_DITHER_SCALE       = 1, // up/down
    PIXFMT_DITHER_FILL_MSB    = 2, // up
    PIXFMT_DITHER_ROUND_SHIFT = 3, // down
    PIXFMT_DITHER_FS          = 4, // down
} pixfmt_dither_method_e;

typedef enum pixfmt_sample_method {
    PIXFMT_SAMPLE_NEAREST  = 0,
    PIXFMT_SAMPLE_BILINEAR = 1,
    PIXFMT_SAMPLE_BICUBIC  = 2,
} pixfmt_sample_method_e;

/**
 * Check if format conversion is supported
 */
bool pixfmt_cvt_is_supported(
    pixfmt_e src_fmt, pixfmt_e dst_fmt, pixfmt_e *retSrcBaseFmt, pixfmt_e *retDstBaseFmt);

/**
 * Format conversion initialization
 */
bool pixfmt_cvt_check(const pixfmt_frame_t *frame0, const pixfmt_frame_t *frame1);

/**
 * Format conversion execution
 */
int pixfmt_cvt_exec(const pixfmt_frame_t *frame0, pixfmt_frame_t *frame1);

/////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 * RGB conversion functions
 */
int pixfmt_cvt_rgb(
    const void *src, int sfmt, int sstride, void *dst, int dfmt, int dstride, int wid, int hgt, int dither);


/**
 * YUV conversion functions
 */
int pixfmt_cvt_yuv_raster(
    const void *srcs[3], int sfmt, int sstrides[3], void *dsts[3], int dfmt, int dstrides[3], int wid, int hgt, int sample);
int pixfmt_cvt_yuv_raster_dither(const void *srcs[3],
                                 int         sfmt,
                                 const int   sstrides[3],
                                 void       *dsts[3],
                                 int         dfmt,
                                 const int   dstrides[3],
                                 int         wid,
                                 int         hgt,
                                 int         sample,
                                 int         dither);
int pixfmt_cvt_yuv_raster2tile(const void                    *srcs[3],
                               pixfmt_e                       sfmt,
                               const int                      sstrides[3],
                               void                          *dst,
                               pixfmt_e                       dfmt,
                               int                            wid,
                               int                            hgt,
                               const pixfmt_layout_tile_t    *tile,
                               int                            sample,
                               int                            dither);
int pixfmt_cvt_yuv_tile2raster(const void                 *src,
                               pixfmt_e                    sfmt,
                               void                      *dsts[3],
                               pixfmt_e                    dfmt,
                               const int                   dstrides[3],
                               int                         wid,
                               int                         hgt,
                               const pixfmt_layout_tile_t *tile,
                               int                         sample,
                               int                         dither);

#ifdef __cplusplus
}
#endif

#endif
