/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @brief:     Color space conversion definitions
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-05-16
 */

#ifndef _PIXFMT_CSC_H_
#define _PIXFMT_CSC_H_

#include <stdbool.h>

typedef enum pixfmt_colorspcae {
    PIXFMT_CLRSPC_UNKNOWN = -1,
    PIXFMT_CLRSPC_BT709 = 0,
    PIXFMT_CLRSPC_BT601 = 1,
    PIXFMT_CLRSPC_BT2020 = 2,
} pixfmt_colorspcae_e;

typedef enum pixfmt_colorrange {
    PIXFMT_CLRRNG_LIMIT = 0,
    PIXFMT_CLRRNG_FULL = 1,
} pixfmt_colorrange_e;

extern const char *pixfmt_colorspcae_name(pixfmt_colorspcae_e clrspc);
extern const char *pixfmt_colorrange_name(pixfmt_colorrange_e clrrng);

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
    return r == PIXFMT_CLRRNG_FULL;
}

#endif /* _PIXFMT_CSC_H_ */
