/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @brief:     RGB format descriptor implementation
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-16
 */

#include "pixfmt_rgb.h"
#include "pixfmt.h"
#include "verify_com.h"

#include <stdio.h>
#include <string.h>
#include <assert.h>

const pixfmt_rgb_desc_t g_rgb_desc_rgb888 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {8, 8, 8, 0},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_bgr888 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {8, 8, 8, 0},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgba8888 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {8, 8, 8, 8},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_bgra8888 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {8, 8, 8, 8},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_argb8888 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_LSB,
    .comp_bits = {8, 8, 8, 8},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_abgr8888 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_ALPHA_AT_LSB,
    .comp_bits = {8, 8, 8, 8},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgb10lsb = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {10, 10, 10, 0},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgba10lsb = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {10, 10, 10, 10},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgb332 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {3, 3, 2, 0},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_bgr233 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {3, 3, 2, 0},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgb565 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {5, 6, 5, 0},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_bgr565 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {5, 6, 5, 0},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgba5551 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_ALPHA_AT_LSB,
    .comp_bits = {5, 5, 5, 1},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_abgr1555 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {5, 5, 5, 1},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgba4444 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_ALPHA_AT_LSB,
    .comp_bits = {4, 4, 4, 4},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_abgr4444 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {4, 4, 4, 4},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgba1010102 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_ALPHA_AT_LSB,
    .comp_bits = {10, 10, 10, 2},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_bgra1010102 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_LSB,
    .comp_bits = {10, 10, 10, 2},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_argb2101010 = {
    .order     = PIXFMT_RGB_ORDER_BGR,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {10, 10, 10, 2},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_abgr2101010 = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {10, 10, 10, 2},
    .is_planar = false,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgb888p = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {8, 8, 8, 0},
    .is_planar = true,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgba8888p = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {8, 8, 8, 8},
    .is_planar = true,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgb10lp = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_NO_ALPHA,
    .comp_bits = {10, 10, 10, 0},
    .is_planar = true,
};

const pixfmt_rgb_desc_t g_rgb_desc_rgba10lp = {
    .order     = PIXFMT_RGB_ORDER_RGB,
    .alpha_pos = PIXFMT_ALPHA_AT_MSB,
    .comp_bits = {10, 10, 10, 10},
    .is_planar = true,
};


const char *pixfmt_rgb_order_name(pixfmt_rgb_order_e order)
{
    switch (order) {
    case PIXFMT_RGB_ORDER_RGB: return "RGB";
    case PIXFMT_RGB_ORDER_BGR: return "BGR";
    default:                   return "UnknownRgbOrder";
    }
}

const char *pixfmt_alpha_pos_name(pixfmt_alpha_pos_e pos)
{
    switch (pos) {
    case PIXFMT_NO_ALPHA:     return "NoAlpha";
    case PIXFMT_ALPHA_AT_LSB: return "AlphaInLSM";
    case PIXFMT_ALPHA_AT_MSB: return "AlphaInMSB";
    default:                  return "UnknownAlphaPos";
    }
}

bool pixfmt_rgb_desc_is_valid(const pixfmt_rgb_desc_t *desc)
{
    if (!desc)
        return false;
    if (desc->comp_bits[0] == 0 || desc->comp_bits[1] == 0 || desc->comp_bits[2] == 0)
        return false;
    return true;
}

bool pixfmt_rgb_desc_has_alpha(const pixfmt_rgb_desc_t *desc)
{
    return desc ? desc->comp_bits[3] > 0 : false;
}

bool pixfmt_rgb_desc_is_bgr_order(const pixfmt_rgb_desc_t *desc)
{
    return desc ? desc->order == PIXFMT_RGB_ORDER_BGR : false;
}

uint8_t pixfmt_rgb_desc_get_channel_bits(
    const pixfmt_rgb_desc_t *desc, uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a)
{
    if (!desc)
        return 0;

    if (r)
        *r = desc->comp_bits[0];
    if (g)
        *g = desc->comp_bits[1];
    if (b)
        *b = desc->comp_bits[2];
    if (a)
        *a = desc->comp_bits[3];

    return desc->comp_bits[0] + desc->comp_bits[1] + desc->comp_bits[2] + desc->comp_bits[3];
}

int pixfmt_rgb_get_min_align_width(const pixfmt_attr_t *attr, int wid, int *retAlign)
{
    assert(attr && attr->base_type == PIXFMT_TYPE_RGB);
    assert(attr->bpp % 8 == 0);
    if (retAlign)
        *retAlign = 1;
    return wid;
}

/**
 * @brief: Get the minimum row pitches for an RGB format
 */
int pixfmt_rgb_get_min_pitch(const pixfmt_attr_t *attr, int wid, int *retPitch)
{
    assert(attr && attr->base_type == PIXFMT_TYPE_RGB && attr->desc.rgb);
    assert(retPitch != NULL);

    const pixfmt_rgb_desc_t *desc = attr->desc.rgb;
    if (!desc->is_planar) {
        *retPitch = attr->bpp * wid / 8;
        return 0;
    }

    if (attr->nb_comps == 0 || attr->nb_comps > 4) {
        LOGE("pixfmt_rgb_get_min_pitch: invalid nb_comps=%d for planar rgb format %d!",
             attr->nb_comps, attr->fmt_id);
        return PIXFMT_INVALID;
    }

    int plane_bpp = attr->bpp / attr->nb_comps;
    int pitch     = plane_bpp * wid / 8;
    *retPitch     = pitch;

    return 0;
}

/**
 * @brief: Calculate the frame size for an RGB format (interleaved or planar)
 * @note: for planar RGB, all planes share the same pitch and plane size
 */
size_t pixfmt_rgb_get_framesize(const pixfmt_attr_t *attr, int w, int h, int rowpitch, size_t *retPlaneSize)
{
    assert(attr && attr->base_type == PIXFMT_TYPE_RGB);
    const pixfmt_rgb_desc_t *desc = attr->desc.rgb;

    if (rowpitch < w) {
        int ret = pixfmt_rgb_get_min_pitch(attr, w, &rowpitch);
        if (ret)
            return 0;
    }

    size_t psize = (size_t)rowpitch * h;
    size_t fsize = desc->is_planar ? psize * attr->nb_comps : psize;
    if (retPlaneSize)
        *retPlaneSize = psize;

    return fsize;
}

/**
 * @brief: Compare two RGB descriptors
 */
bool pixfmt_rgb_desc_equal(const pixfmt_rgb_desc_t *desc1, const pixfmt_rgb_desc_t *desc2)
{
    if (!desc1 || !desc2)
        return false;

    return desc1->order == desc2->order && desc1->alpha_pos == desc2->alpha_pos &&
           desc1->is_planar == desc2->is_planar && memcmp(desc1->comp_bits, desc2->comp_bits, 4) == 0;
}

/**
 * @brief: Dump an RGB descriptor for debugging
 */
void pixfmt_rgb_dump_desc(const pixfmt_rgb_desc_t *desc)
{
    LOGI(" - order: %d %s%s%s, planar: %s\n", desc->order,
         desc->alpha_pos == PIXFMT_ALPHA_AT_LSB ? "A" : "", pixfmt_rgb_order_name(desc->order),
         desc->alpha_pos == PIXFMT_ALPHA_AT_MSB ? "A" : "", desc->is_planar ? "Yes" : "No");
    LOGI(" - bits: R-%d G-%d B-%d A-%d\n", desc->comp_bits[0], desc->comp_bits[1],
         desc->comp_bits[2], desc->comp_bits[3]);
}
