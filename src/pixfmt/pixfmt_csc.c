/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @brief:     Color space conversion definitions
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-05-16
 */

#include "pixfmt_csc.h"
#include "pixfmt_cvt.h"

#include <string.h>


/**
 * @brief: Copy pixel data between two frames of the same color space family
 */
int pixfmt_csc_exec(const pixfmt_frame_t *src, pixfmt_frame_t *dst)
{
    if (!src || !dst || !src->bos[0].addr || !dst->bos[0].addr)
        return -1;

    if (pixfmt_is_rgb(src->fmt) && pixfmt_is_rgb(dst->fmt)) {
        memcpy(dst->bos[0].addr, src->bos[0].addr, src->frame_size);
        return 0;
    }
    if (pixfmt_is_yuv(src->fmt) && pixfmt_is_yuv(dst->fmt)) {
        memcpy(dst->bos[0].addr, src->bos[0].addr, src->frame_size);
        return 0;
    }

    // TODO: implement RGB <-> YUV color space conversion
    return -1;
}
