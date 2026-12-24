/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @brief:     Color space conversion definitions
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-05-16
 */

#ifndef PIXFMT_CSC_H
#define PIXFMT_CSC_H

#include "pixfmt_frame.h"

#include <stdbool.h>




/**
 * @brief: Check whether two color spaces are the same and known
 */
static inline bool pixfmt_colorspcae_is_same(pixfmt_colorspcae_e a, pixfmt_colorspcae_e b)
{
    return a != PIXFMT_CLRSPC_UNKNOWN && a == b;
}

/**
 * @brief: Check whether the color range is full range
 */
static inline bool pixfmt_colorrange_is_full(pixfmt_colorrange_e r)
{
    return r == PIXFMT_CLRRNG_FULL || r == PIXFMT_CLRRNG_AUTO;
}


/**
 * RGB/YUV cross-format conversion functions
 */
int pixfmt_csc_exec(const pixfmt_frame_t *src, pixfmt_frame_t *dst);

int pixfmt_cvt_rgb888_to_yuv420p(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride);
int pixfmt_cvt_yuv420p_to_rgb888(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride);
int pixfmt_cvt_rgb565_to_yuv420p(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride);
int pixfmt_cvt_yuv420p_to_rgb565(const uint8_t *src, uint8_t *dst, int w, int h, int src_stride, int dst_stride);

#endif /* PIXFMT_CSC_H */
