/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @brief:     YUV format descriptor implementation
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-16
 */

#include "pixfmt_yuv.h"
#include "pixfmt.h"
#include "verify_com.h"

#include <stdio.h>
#include <string.h>
#include <assert.h>
// #include <math.h>

const pixfmt_yuv_desc_t g_yuv_desc_yuv444i = {
    .sampling            = PIXFMT_YUV_SAMPLING_444,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV444_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV444_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv444p = {
    .sampling            = PIXFMT_YUV_SAMPLING_444,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV444_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV444_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv444sp = {
    .sampling            = PIXFMT_YUV_SAMPLING_444,
    .layout              = PIXFMT_YUV_LAYOUT_SEMIPLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV444_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV444_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvu444p = {
    .sampling            = PIXFMT_YUV_SAMPLING_444,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV444_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV444_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvu444sp = {
    .sampling            = PIXFMT_YUV_SAMPLING_444,
    .layout              = PIXFMT_YUV_LAYOUT_SEMIPLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV444_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV444_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_uyv444i = {
    .sampling            = PIXFMT_YUV_SAMPLING_444,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV444_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV444_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_UYV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuyv422i = {
    .sampling            = PIXFMT_YUV_SAMPLING_422,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV422_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV422_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUYV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvyu422i = {
    .sampling            = PIXFMT_YUV_SAMPLING_422,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV422_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV422_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVYU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_uyvy422i = {
    .sampling            = PIXFMT_YUV_SAMPLING_422,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV422_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV422_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_UYVY,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_vyuy422i = {
    .sampling            = PIXFMT_YUV_SAMPLING_422,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV422_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV422_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_VYUY,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv422p = {
    .sampling            = PIXFMT_YUV_SAMPLING_422,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV422_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV422_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv422sp = {
    .sampling            = PIXFMT_YUV_SAMPLING_422,
    .layout              = PIXFMT_YUV_LAYOUT_SEMIPLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV422_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV422_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvu422p = {
    .sampling            = PIXFMT_YUV_SAMPLING_422,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV422_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV422_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvu422sp = {
    .sampling            = PIXFMT_YUV_SAMPLING_422,
    .layout              = PIXFMT_YUV_LAYOUT_SEMIPLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV422_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV422_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv420p = {
    .sampling            = PIXFMT_YUV_SAMPLING_420,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV420_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV420_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv420sp = {
    .sampling            = PIXFMT_YUV_SAMPLING_420,
    .layout              = PIXFMT_YUV_LAYOUT_SEMIPLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV420_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV420_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvu420p = {
    .sampling            = PIXFMT_YUV_SAMPLING_420,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV420_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV420_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvu420sp = {
    .sampling            = PIXFMT_YUV_SAMPLING_420,
    .layout              = PIXFMT_YUV_LAYOUT_SEMIPLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV420_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV420_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv420i_legacy = {
    .sampling            = PIXFMT_YUV_SAMPLING_420,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV420_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV420_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_UYV,
    .is_line_variant     = true,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv411p = {
    .sampling            = PIXFMT_YUV_SAMPLING_411,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV411_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV411_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvu411p = {
    .sampling            = PIXFMT_YUV_SAMPLING_411,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV411_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV411_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv410p = {
    .sampling            = PIXFMT_YUV_SAMPLING_410,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV410_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV410_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yvu410p = {
    .sampling            = PIXFMT_YUV_SAMPLING_410,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV410_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV410_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_yuv400 = {
    .sampling            = PIXFMT_YUV_SAMPLING_400,
    .layout              = PIXFMT_YUV_LAYOUT_PLANAR,
    .uv_sample_ratio_ver = PIXFMT_YUV400_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV400_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_uv044 = {
    .sampling            = PIXFMT_YUV_SAMPLING_044,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV044_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV044_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YUV,
    .is_line_variant     = false,
};

const pixfmt_yuv_desc_t g_yuv_desc_vu044 = {
    .sampling            = PIXFMT_YUV_SAMPLING_044,
    .layout              = PIXFMT_YUV_LAYOUT_INTERLEAVED,
    .uv_sample_ratio_ver = PIXFMT_YUV044_SAMPLE_RATIO_VER,
    .uv_sample_ratio_hor = PIXFMT_YUV044_SAMPLE_RATIO_HOR,
    .order               = PIXFMT_YUV_ORDER_YVU,
    .is_line_variant     = false,
};


const char *pixfmt_yuv_sampling_name(pixfmt_yuv_sampling_e sampling)
{
    switch (sampling) {
    case PIXFMT_YUV_SAMPLING_444: return "444";
    case PIXFMT_YUV_SAMPLING_422: return "422";
    case PIXFMT_YUV_SAMPLING_420: return "420";
    case PIXFMT_YUV_SAMPLING_440: return "440";
    case PIXFMT_YUV_SAMPLING_410: return "410";
    case PIXFMT_YUV_SAMPLING_411: return "411";
    case PIXFMT_YUV_SAMPLING_400: return "400";
    case PIXFMT_YUV_SAMPLING_044: return "044";
    default:                      return "UnknownYuvSampling";
    }
}

const char *pixfmt_yuv_order_name(pixfmt_yuv_order_e order)
{
    switch (order) {
    case PIXFMT_YUV_ORDER_YUV:  return "YUV";
    case PIXFMT_YUV_ORDER_YVU:  return "YVU";
    case PIXFMT_YUV_ORDER_UYV:  return "UYV";
    case PIXFMT_YUV_ORDER_VYU:  return "VYU";
    case PIXFMT_YUV_ORDER_YUYV: return "YUYV";
    case PIXFMT_YUV_ORDER_YVYU: return "YVYU";
    case PIXFMT_YUV_ORDER_UYVY: return "UYVY";
    case PIXFMT_YUV_ORDER_VYUY: return "VYUY";
    default:                    return "UnknownYuvOrder";
    }
}

/**
 * @brief: Check whether a YUV descriptor is valid
 */
bool pixfmt_yuv_desc_is_valid(const pixfmt_yuv_desc_t *desc)
{
    if (!desc)
        return false;
    if (desc->sampling < PIXFMT_YUV_SAMPLING_444 || desc->sampling > PIXFMT_YUV_SAMPLING_044)
        return false;
    if (desc->layout != PIXFMT_YUV_LAYOUT_INTERLEAVED &&
        desc->layout != PIXFMT_YUV_LAYOUT_SEMIPLANAR && desc->layout != PIXFMT_YUV_LAYOUT_PLANAR)
        return false;
    return true;
}

bool pixfmt_yuv_desc_is_yuv_order(const pixfmt_yuv_desc_t *desc)
{
    return desc ? desc->order == PIXFMT_YUV_ORDER_YUV : false;
}

bool pixfmt_yuv_desc_is_line_variant(const pixfmt_yuv_desc_t *desc)
{
    return desc ? desc->is_line_variant : false;
}

int pixfmt_yuv_desc_get_chroma_subsampling(const pixfmt_yuv_desc_t *desc, int *h_sub, int *v_sub)
{
    if (!desc)
        return -1;

    *h_sub = desc->uv_sample_ratio_hor;
    *v_sub = desc->uv_sample_ratio_ver;
    return 0;
}

/**
 * @brief: Get the packed bits-per-pixel for a YUV sampling format
 */
uint8_t pixfmt_yuv_desc_calc_bpp(const pixfmt_yuv_desc_t *desc)
{
    if (!desc)
        return 0;

    switch (desc->sampling) {
    case PIXFMT_YUV_SAMPLING_444: return 24;
    case PIXFMT_YUV_SAMPLING_422: return 16;
    case PIXFMT_YUV_SAMPLING_420: return 12;
    case PIXFMT_YUV_SAMPLING_410: return 10;
    case PIXFMT_YUV_SAMPLING_440: return 16;
    case PIXFMT_YUV_SAMPLING_411: return 10;
    case PIXFMT_YUV_SAMPLING_400: return 8;
    case PIXFMT_YUV_SAMPLING_044: return 16;
    default:                      return 0;
    }
}

/**
 * @brief: Get the minimum aligned width for a YUV format (raster only)
 */
int pixfmt_yuv_get_min_align_width(const pixfmt_attr_t *attr, int wid, int *retAlign)
{
    assert(attr && attr->base_type == PIXFMT_TYPE_YUV);

    const pixfmt_yuv_desc_t *desc  = attr->desc.yuv;
    int                      align = 1;

    if (pixfmt_is_bitpacked(attr->bit_align)) {
        /**
         * for bitpacked formats, most of them must have an align width
         * interleaved: VU30/XV30, bpp=30/32
         * semi-planar: NV30/NV20/NV15, depth=10/10/10
         * planar: R1/R2/R4, depth=1/2/4
         */
        switch (attr->fmt_id) {
        case PIXFMT_YUV444I_VU30:  align = 4; break;
        case PIXFMT_YUV444I_XV30:  break; // no need to align
        case PIXFMT_YUV444SP_NV30:
        case PIXFMT_YUV422SP_NV20:
        case PIXFMT_YUV420SP_NV15: align = 4; break;
        case PIXFMT_YUV400_R1:     align = 8; break;
        case PIXFMT_YUV400_R2:     align = 4; break;
        case PIXFMT_YUV400_R4:     align = 2; break;
        case PIXFMT_YUV400_Y10BP:  align = 4; break;
        default:                   LOGW("Unknown bitpacked format for %s!", __func__); break;
        }
    }
    else if (desc->layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR || attr->fmt_id == PIXFMT_YUV420I_LEGACY) {
        // no YUV400 included
        align = desc->uv_sample_ratio_hor;
    }
    assert(align > 0);

    wid = ALIGN_N_DIV(wid, align);

    if (retAlign)
        *retAlign = align;

    return wid;
}

/**
 * @brief: Get the minimum aligned height for a YUV format (raster only)
 */
int pixfmt_yuv_get_min_align_height(const pixfmt_attr_t *attr, int hgt, int *retAlign)
{
    assert(attr && attr->base_type == PIXFMT_TYPE_YUV);

    const pixfmt_yuv_desc_t *desc  = attr->desc.yuv;
    int                      align = 1;

    if ((desc->layout == PIXFMT_YUV_LAYOUT_INTERLEAVED && attr->fmt_id != PIXFMT_YUV420I_LEGACY) ||
        desc->sampling == PIXFMT_YUV_SAMPLING_400)
    {
        align = 1;
    }
    else if (desc->layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR ||
             desc->layout == PIXFMT_YUV_LAYOUT_PLANAR || attr->fmt_id == PIXFMT_YUV420I_LEGACY)
    {
        // no YUV400 included
        align = desc->uv_sample_ratio_ver;
    }
    assert(align > 0);

    hgt = ALIGN_N_DIV(hgt, align);

    if (retAlign)
        *retAlign = align;

    return hgt;
}

/**
 * @brief: Get the minimum row pitches for a YUV format (raster only)
 */
int pixfmt_yuv_get_min_pitches(const pixfmt_attr_t *attr, int wid, int *retPitchesx3)
{
    assert(attr && attr->base_type == PIXFMT_TYPE_YUV && attr->desc.yuv);
    assert(retPitchesx3 != NULL);

    const pixfmt_yuv_desc_t *desc = attr->desc.yuv;

    // get align width first
    wid = pixfmt_yuv_get_min_align_width(attr, wid, NULL);

    if (PIXFMT_YUV_LAYOUT_INTERLEAVED == desc->layout) {
        // YUV420I_LEGACY packs 2 pixels (Y U V for even line, Y V U for odd line) in 3 bytes
        retPitchesx3[0] = (attr->fmt_id == PIXFMT_YUV420I_LEGACY) ? (wid * 3 / 2) : (attr->bpp * wid / 8);
        retPitchesx3[1] = retPitchesx3[2] = 0;
    }
    else {
        switch (desc->sampling) {
        case PIXFMT_YUV_SAMPLING_444: {
            retPitchesx3[0] = attr->bpp / 3 * wid / 8;
            retPitchesx3[1] = retPitchesx3[2] = (PIXFMT_YUV_LAYOUT_SEMIPLANAR == desc->layout)
                                                  ? retPitchesx3[0] * 2
                                                  : retPitchesx3[0];
        } break;
        case PIXFMT_YUV_SAMPLING_422: {
            retPitchesx3[0] = attr->bpp / 2 * wid / 8;
            retPitchesx3[1] = retPitchesx3[2] = (PIXFMT_YUV_LAYOUT_SEMIPLANAR == desc->layout)
                                                  ? retPitchesx3[0]
                                                  : retPitchesx3[0] / 2;
        } break;
        case PIXFMT_YUV_SAMPLING_420: {
            retPitchesx3[0] = attr->bpp * 2 / 3 * wid / 8;
            retPitchesx3[1] = retPitchesx3[2] = (PIXFMT_YUV_LAYOUT_SEMIPLANAR == desc->layout)
                                                  ? retPitchesx3[0]
                                                  : retPitchesx3[0] / 2;
        } break;
        case PIXFMT_YUV_SAMPLING_411: {
            retPitchesx3[0] = attr->bpp * 2 / 3 * wid / 8;
            retPitchesx3[1] = retPitchesx3[2] = (PIXFMT_YUV_LAYOUT_SEMIPLANAR == desc->layout)
                                                  ? retPitchesx3[0] / 2
                                                  : retPitchesx3[0] / 4;
        } break;
        case PIXFMT_YUV_SAMPLING_410: {
            retPitchesx3[0] = attr->bpp * 8 / 9 * wid / 8;
            retPitchesx3[1] = retPitchesx3[2] = (PIXFMT_YUV_LAYOUT_SEMIPLANAR == desc->layout)
                                                  ? retPitchesx3[0] / 2
                                                  : retPitchesx3[0] / 4;
        } break;
        case PIXFMT_YUV_SAMPLING_400: {
            retPitchesx3[0] = attr->bpp * wid / 8;
            retPitchesx3[1] = retPitchesx3[2] = 0;
        } break;
        default: return PIXFMT_INVALID;
        }
    }

    return 0;
}

/**
 * @brief: Calculate the frame size for a YUV format (raster only)
 */
size_t pixfmt_yuv_get_framesize(const pixfmt_attr_t *attr, int w, int h, int rowpitch, size_t *retPlaneSizesx3)
{
    assert(attr && attr->base_type == PIXFMT_TYPE_YUV);

    const pixfmt_yuv_desc_t *desc = attr->desc.yuv;
    size_t                   size = 0;

    {
        int alignment        = 1;
        int real_wid         = w;
        int align_wid        = pixfmt_yuv_get_min_align_width(attr, w, &alignment);
        int align_pitches[3] = {0};
        pixfmt_yuv_get_min_pitches(attr, w, align_pitches);

        if (rowpitch < align_pitches[0]) {
            if (rowpitch > 0) {
                LOGW("rowpitch %d is not valid with w=%d, fmt=%d, need %d at least!", rowpitch, w,
                     attr->fmt_id, align_pitches[0]);
            }
            real_wid = w;
        }
        else {
            if (rowpitch % alignment != 0) {
                LOGW("rowpitch %d is not valid with w=%d, fmt=%d, need to align to %d!", rowpitch,
                     w, attr->fmt_id, alignment);
            }
            rowpitch = ALIGN_N_DIV(rowpitch, alignment);
            real_wid = rowpitch * w / align_pitches[0];
        }

        size = real_wid * h * attr->bpp / 8;
    }

    /* get all plane sizes */
    if (retPlaneSizesx3) {
        int    chroma_ratio = desc->uv_sample_ratio_ver * desc->uv_sample_ratio_hor + 2;
        size_t chroma_size  = size / chroma_ratio;
        size_t luma_size    = chroma_size * desc->uv_sample_ratio_ver * desc->uv_sample_ratio_hor;

        if (PIXFMT_YUV_LAYOUT_INTERLEAVED == desc->layout || PIXFMT_YUV_SAMPLING_400 == desc->sampling)
        {
            retPlaneSizesx3[0] = size;
            retPlaneSizesx3[1] = retPlaneSizesx3[2] = 0;
        }
        else if (PIXFMT_YUV_LAYOUT_PLANAR == desc->layout) {
            retPlaneSizesx3[0] = luma_size;
            retPlaneSizesx3[1] = retPlaneSizesx3[2] = chroma_size;
        }
        else if (PIXFMT_YUV_LAYOUT_SEMIPLANAR == desc->layout) {
            retPlaneSizesx3[0] = luma_size;
            retPlaneSizesx3[1] = chroma_size * 2;
            retPlaneSizesx3[2] = 0;
        }
    }

    return size;
}

/**
 * @brief: Compare two YUV descriptors
 */
bool pixfmt_yuv_desc_equal(const pixfmt_yuv_desc_t *desc1, const pixfmt_yuv_desc_t *desc2)
{
    if (!desc1 || !desc2)
        return false;

    return desc1->sampling == desc2->sampling && desc1->layout == desc2->layout &&
           desc1->order == desc2->order && desc1->uv_sample_ratio_ver == desc2->uv_sample_ratio_ver &&
           desc1->uv_sample_ratio_hor == desc2->uv_sample_ratio_hor &&
           desc1->is_line_variant == desc2->is_line_variant;
}

/**
 * @brief: Dump a YUV descriptor for debugging
 */
void pixfmt_yuv_dump_desc(const pixfmt_yuv_desc_t *desc)
{
    LOGI(" - Sampling: %s, sample ratios: %d/%d\n", pixfmt_yuv_sampling_name(desc->sampling),
         desc->uv_sample_ratio_ver, desc->uv_sample_ratio_hor);
    LOGI(" - Layout: %s\n", pixfmt_get_yuv_layout_str(desc->layout));
    LOGI(" - Order: %s\n", pixfmt_yuv_order_name(desc->order));
    LOGI(" - LineVariant: %s\n", desc->is_line_variant ? "Yes" : "No");
}
