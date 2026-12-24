/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @brief:     Image format management module implementation
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-16
 */

#include "pixfmt.h"
#include "pixfmt_rgb.h"
#include "pixfmt_yuv.h"
#include "verify_com.h"

#include <assert.h>
#include <string.h>

/**
 * Format description table */
const pixfmt_attr_t g_pixfmt_attr_table[PIXFMT_NB_COUNT] =
    {
        /* RGB format - 8bit */
        [PIXFMT_RGB888] =
            {
                             .fmt_id     = PIXFMT_RGB888,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgb888},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 24,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "rgb888",
                             .short_name = "rgb24",
                             .alias      = "rgb",
                             },

        [PIXFMT_BGR888] =
            {
                             .fmt_id     = PIXFMT_BGR888,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_bgr888},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 24,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "bgr888",
                             .short_name = "bgr24",
                             .alias      = "bgr",
                             },

        [PIXFMT_RGBA8888] =
            {
                             .fmt_id     = PIXFMT_RGBA8888,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgba8888},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 32,
                             .depth      = 8,
                             .nb_comps   = 4,
                             .full_name  = "rgba8888",
                             .short_name = "rgba32",
                             .alias      = "rgba",
                             },

        [PIXFMT_BGRA8888] =
            {
                             .fmt_id     = PIXFMT_BGRA8888,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_bgra8888},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 32,
                             .depth      = 8,
                             .nb_comps   = 4,
                             .full_name  = "bgra8888",
                             .short_name = "bgra32",
                             .alias      = "bgra",
                             },

        [PIXFMT_ARGB8888] =
            {
                             .fmt_id     = PIXFMT_ARGB8888,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_argb8888},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 32,
                             .depth      = 8,
                             .nb_comps   = 4,
                             .full_name  = "argb8888",
                             .short_name = "argb32",
                             .alias      = "argb",
                             },

        [PIXFMT_ABGR8888] =
            {
                             .fmt_id     = PIXFMT_ABGR8888,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_abgr8888},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 32,
                             .depth      = 8,
                             .nb_comps   = 4,
                             .full_name  = "abgr8888",
                             .short_name = "abgr32",
                             .alias      = "abgr",
                             },

        [PIXFMT_RGB_10L] =
            {
                             .fmt_id     = PIXFMT_RGB_10L,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgb10lsb},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 48,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "rgb10l",
                             .short_name = "rgb10l",
                             .alias      = NULL,
                             },

        [PIXFMT_RGBA_10L] =
            {
                             .fmt_id = PIXFMT_RGBA_10L,

                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgba10lsb},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 64,
                             .depth      = 10,
                             .nb_comps   = 4,
                             .full_name  = "rgba10l",
                             .short_name = "rgba10l",
                             .alias      = NULL,
                             },

        /* RGB bit-packed format */
        [PIXFMT_RGB332] =
            {
                             .fmt_id     = PIXFMT_RGB332,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgb332},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 8,
                             .depth      = 3,
                             .nb_comps   = 3,
                             .full_name  = "rgb332",
                             .short_name = "rgb332",
                             .alias      = NULL,
                             },

        [PIXFMT_BGR233] =
            {
                             .fmt_id     = PIXFMT_BGR233,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_bgr233},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 8,
                             .depth      = 3,
                             .nb_comps   = 3,
                             .full_name  = "bgr233",
                             .short_name = "bgr233",
                             .alias      = NULL,
                             },

        [PIXFMT_RGB565] =
            {
                             .fmt_id     = PIXFMT_RGB565,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgb565},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 16,
                             .depth      = 6,
                             .nb_comps   = 3,
                             .full_name  = "rgb565",
                             .short_name = "rgb565",
                             .alias      = NULL,
                             },

        [PIXFMT_BGR565] =
            {
                             .fmt_id     = PIXFMT_BGR565,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_bgr565},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 16,
                             .depth      = 6,
                             .nb_comps   = 3,
                             .full_name  = "bgr565",
                             .short_name = "bgr565",
                             .alias      = NULL,
                             },

        [PIXFMT_RGBA5551] =
            {
                             .fmt_id     = PIXFMT_RGBA5551,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgba5551},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 16,
                             .depth      = 5,
                             .nb_comps   = 4,
                             .full_name  = "rgba5551",
                             .short_name = "rgba5551",
                             .alias      = NULL,
                             },

        [PIXFMT_ABGR1555] =
            {
                             .fmt_id = PIXFMT_ABGR1555,

                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_abgr1555},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 16,
                             .depth      = 5,
                             .nb_comps   = 4,
                             .full_name  = "abgr1555",
                             .short_name = "abgr1555",
                             .alias      = NULL,
                             },

        [PIXFMT_RGBA4444] =
            {
                             .fmt_id = PIXFMT_RGBA4444,

                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgba4444},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 16,
                             .depth      = 4,
                             .nb_comps   = 4,
                             .full_name  = "rgba4444",
                             .short_name = "rgba4444",
                             .alias      = NULL,
                             },

        [PIXFMT_ABGR4444] =
            {
                             .fmt_id = PIXFMT_ABGR4444,

                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_abgr4444},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 16,
                             .depth      = 4,
                             .nb_comps   = 4,
                             .full_name  = "abgr4444",
                             .short_name = "abgr4444",
                             .alias      = NULL,
                             },

        [PIXFMT_RGBA1010102] =
            {
                             .fmt_id = PIXFMT_RGBA1010102,

                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgba1010102},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 4,
                             .full_name  = "rgba1010102",
                             .short_name = "rgba1010102",
                             .alias      = NULL,
                             },

        [PIXFMT_BGRA1010102] =
            {
                             .fmt_id = PIXFMT_BGRA1010102,

                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_bgra1010102},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 4,
                             .full_name  = "bgra1010102",
                             .short_name = "bgra1010102",
                             .alias      = NULL,
                             },

        [PIXFMT_ARGB2101010] =
            {
                             .fmt_id = PIXFMT_ARGB2101010,

                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_argb2101010},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 4,
                             .full_name  = "argb2101010",
                             .short_name = "argb2101010",
                             .alias      = NULL,
                             },

        [PIXFMT_ABGR2101010] =
            {
                             .fmt_id = PIXFMT_ABGR2101010,

                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_abgr2101010},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 4,
                             .full_name  = "abgr2101010",
                             .short_name = "abgr2101010",
                             .alias      = NULL,
                             },

        /* RGB planar formats */
        [PIXFMT_RGB888_P] =
            {
                             .fmt_id     = PIXFMT_RGB888_P,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgb888p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 24,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "rgb888p",
                             .short_name = "rgb888p",
                             .alias      = "rgb888_p",
                             },

        [PIXFMT_RGBA888_P] =
            {
                             .fmt_id     = PIXFMT_RGBA888_P,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgba8888p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 32,
                             .depth      = 8,
                             .nb_comps   = 4,
                             .full_name  = "rgba888p",
                             .short_name = "rgba888p",
                             .alias      = "rgba888_p",
                             },

        [PIXFMT_RGB_10LP] =
            {
                             .fmt_id     = PIXFMT_RGB_10LP,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgb10lp},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 48,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "rgb10lp",
                             .short_name = "rgb10lp",
                             .alias      = "rgb_10lp",
                             },

        [PIXFMT_RGBA_10LP] =
            {
                             .fmt_id     = PIXFMT_RGBA_10LP,
                             .base_type  = PIXFMT_TYPE_RGB,
                             .desc       = {.rgb = &g_rgb_desc_rgba10lp},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 64,
                             .depth      = 10,
                             .nb_comps   = 4,
                             .full_name  = "rgba10lp",
                             .short_name = "rgba10lp",
                             .alias      = "rgba_10lp",
                             },


        /* YUV Raster format */
        [PIXFMT_YUV444I_VU24] =
            {
                             .fmt_id     = PIXFMT_YUV444I_VU24,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv444i},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 24,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv444i8",
                             .short_name = "vu24",
                             .alias      = "yuv444i_vu24",
                             },
        [PIXFMT_YUV444I_VU30] =
            {
                             .fmt_id     = PIXFMT_YUV444I_VU30,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv444i},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 30,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv444i10bp",
                             .short_name = "vu30",
                             .alias      = "yuv444i_vu30",
                             },

        [PIXFMT_YUV444I_XV30] =
            {
                             .fmt_id     = PIXFMT_YUV444I_XV30,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_uyv444i},
                             .bit_align  = PIXFMT_PIXEL_PACKED,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "uyv444i10bpl",
                             .short_name = "xv30",
                             .alias      = "yuv444i_xv30",
                             },
        [PIXFMT_YUV444I_10L] =
            {
                             .fmt_id     = PIXFMT_YUV444I_10L,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv444i},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 48,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv444i10l",
                             .short_name = "yuv444i10l",
                             .alias      = "yuv444i_10lsb",
                             },
        [PIXFMT_YUV444P_YU24] =
            {
                             .fmt_id     = PIXFMT_YUV444P_YU24,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv444p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 24,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv444p8",
                             .short_name = "yu24",
                             .alias      = "yuv444p_yu24",
                             },
        [PIXFMT_YUV444P_YV24] =
            {
                             .fmt_id     = PIXFMT_YUV444P_YV24,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvu444p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 24,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvu444p8",
                             .short_name = "yv24",
                             .alias      = "yuv444p_yv24",
                             },

        [PIXFMT_YUV444P_10L] =
            {
                             .fmt_id     = PIXFMT_YUV444P_10L,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv444p},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 48,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv444p10l",
                             .short_name = "yuv444p10l",
                             .alias      = "yuv444p_10lsb",
                             },

        [PIXFMT_YUV444SP_NV24] =
            {
                             .fmt_id     = PIXFMT_YUV444SP_NV24,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv444sp},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 24,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv444sp8",
                             .short_name = "nv24",
                             .alias      = "yuv444sp_nv24",
                             },

        [PIXFMT_YUV444SP_NV42] =
            {
                             .fmt_id     = PIXFMT_YUV444SP_NV42,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvu444sp},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 24,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvu444sp8",
                             .short_name = "nv42",
                             .alias      = "yuv444sp_nv42",
                             },

        [PIXFMT_YUV444SP_NV30] =
            {
                             .fmt_id     = PIXFMT_YUV444SP_NV30,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv444sp},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 30,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv444sp10bp",
                             .short_name = "nv30",
                             .alias      = "yuv444sp_nv30",
                             },

        [PIXFMT_YUV444SP_10L] =
            {
                             .fmt_id     = PIXFMT_YUV444SP_10L,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv444sp},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 48,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv444sp10l",
                             .short_name = "yuv444sp10l",
                             .alias      = "yuv444sp_10lsb",
                             },

        [PIXFMT_YUV422I_YUYV] =
            {
                             .fmt_id     = PIXFMT_YUV422I_YUYV,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuyv422i},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuyv422i8",
                             .short_name = "yuyv",
                             .alias      = "yuv422i_yuyv",
                             },
        [PIXFMT_YUV422I_YVYU] =
            {
                             .fmt_id     = PIXFMT_YUV422I_YVYU,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvyu422i},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvyu422i8",
                             .short_name = "yvyu",
                             .alias      = "yuv422i_yvyu",
                             },

        [PIXFMT_YUV422I_UYVY] =
            {
                             .fmt_id     = PIXFMT_YUV422I_UYVY,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_uyvy422i},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "uyvy422i8",
                             .short_name = "uyvy",
                             .alias      = "yuv422i_uyvy",
                             },

        [PIXFMT_YUV422I_VYUY] =
            {
                             .fmt_id     = PIXFMT_YUV422I_VYUY,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_vyuy422i},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "vyuy422i8",
                             .short_name = "vyuy",
                             .alias      = "yuv422i_vyuy",
                             },

        [PIXFMT_YUV422I_YUYV_10M] =
            {
                             .fmt_id     = PIXFMT_YUV422I_YUYV_10M,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuyv422i},
                             .bit_align  = PIXFMT_MSB_ALIGN,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuyv422i10m",
                             .short_name = "y210",
                             .alias      = "yuv422i_y210",
                             },
        [PIXFMT_YUV422I_YVYU_10M] =
            {
                             .fmt_id     = PIXFMT_YUV422I_YVYU_10M,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvyu422i},
                             .bit_align  = PIXFMT_MSB_ALIGN,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yvyu422i10m",
                             .short_name = "yvyu422i10m",
                             .alias      = "yuv422i_yvyu10m",
                             },

        [PIXFMT_YUV422I_UYVY_10M] =
            {
                             .fmt_id     = PIXFMT_YUV422I_UYVY_10M,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_uyvy422i},
                             .bit_align  = PIXFMT_MSB_ALIGN,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "uyvy422i10m",
                             .short_name = "uyvy422i10m",
                             .alias      = "yuv422i_uyvy10m",
                             },

        [PIXFMT_YUV422I_VYUY_10M] =
            {
                             .fmt_id     = PIXFMT_YUV422I_VYUY_10M,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_vyuy422i},
                             .bit_align  = PIXFMT_MSB_ALIGN,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "vyuy422i10m",
                             .short_name = "vyuy422i10m",
                             .alias      = "yuv422i_vyuy10m",
                             },

        [PIXFMT_YUV422I_Y212] =
            {
                             .fmt_id     = PIXFMT_YUV422I_Y212,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuyv422i},
                             .bit_align  = PIXFMT_MSB_ALIGN,
                             .bpp        = 32,
                             .depth      = 12,
                             .nb_comps   = 3,
                             .full_name  = "yuyv422i12m",
                             .short_name = "y212",
                             .alias      = "yuv422i_y212",
                             },

        [PIXFMT_YUV422I_Y216] =
            {
                             .fmt_id     = PIXFMT_YUV422I_Y216,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuyv422i},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 32,
                             .depth      = 16,
                             .nb_comps   = 3,
                             .full_name  = "yuyv422i16",
                             .short_name = "y216",
                             .alias      = "yuv422i_y216",
                             },

        [PIXFMT_YUV422P_YU16] =
            {
                             .fmt_id     = PIXFMT_YUV422P_YU16,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv422p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv422p8",
                             .short_name = "yu16",
                             .alias      = "yuv422p_yu16",
                             },

        [PIXFMT_YUV422P_YV16] =
            {
                             .fmt_id     = PIXFMT_YUV422P_YV16,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvu422p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvu422p8",
                             .short_name = "yv16",
                             .alias      = "yuv422p_yv16",
                             },

        [PIXFMT_YUV422P_10L] =
            {
                             .fmt_id     = PIXFMT_YUV422P_10L,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv422p},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv422p10l",
                             .short_name = "yuv422p10l",
                             .alias      = "yuv422p_10lsb",
                             },

        [PIXFMT_YUV422SP_NV16] =
            {
                             .fmt_id     = PIXFMT_YUV422SP_NV16,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv422sp},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv422sp8",
                             .short_name = "nv16",
                             .alias      = "yuv422sp_nv16",
                             },

        [PIXFMT_YUV422SP_NV61] =
            {
                             .fmt_id     = PIXFMT_YUV422SP_NV61,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvu422sp},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvu422sp8",
                             .short_name = "nv61",
                             .alias      = "yuv422sp_nv61",
                             },

        [PIXFMT_YUV422SP_NV20] =
            {
                             .fmt_id     = PIXFMT_YUV422SP_NV20,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv422sp},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 20,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv422sp10bp",
                             .short_name = "nv20",
                             .alias      = "yuv422sp_nv20",
                             },

        [PIXFMT_YUV422SP_10L] =
            {
                             .fmt_id     = PIXFMT_YUV422SP_10L,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv422sp},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 32,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv422sp10l",
                             .short_name = "yuv422sp10l",
                             .alias      = "yuv422sp_10lsb",
                             },

        [PIXFMT_YUV420I_LEGACY] =
            {
                             .fmt_id     = PIXFMT_YUV420I_LEGACY,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv420i_legacy},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 12,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv420i_legacy",
                             .short_name = "yuv420i",
                             .alias      = "",
                             },

        [PIXFMT_YUV420P_YU12] =
            {
                             .fmt_id     = PIXFMT_YUV420P_YU12,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv420p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 12,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv420p8",
                             .short_name = "yu12",
                             .alias      = "yuv420p_yu12",
                             },

        [PIXFMT_YUV420P_YV12] =
            {
                             .fmt_id     = PIXFMT_YUV420P_YV12,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvu420p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 12,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvu420p8",
                             .short_name = "yv12",
                             .alias      = "yuv420p_yv12",
                             },

        [PIXFMT_YUV420P_10L] =
            {
                             .fmt_id     = PIXFMT_YUV420P_10L,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv420p},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 24,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv420p10l",
                             .short_name = "yuv420p10l",
                             .alias      = "yuv420p_10lsb",
                             },


        [PIXFMT_YUV420SP_NV12] =
            {
                             .fmt_id     = PIXFMT_YUV420SP_NV12,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv420sp},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 12,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv420sp8",
                             .short_name = "nv12",
                             .alias      = "yuv420sp_nv12",
                             },

        [PIXFMT_YUV420SP_NV21] =
            {
                             .fmt_id     = PIXFMT_YUV420SP_NV21,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvu420sp},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 12,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvu420sp8",
                             .short_name = "nv21",
                             .alias      = "yuv420sp_nv21",
                             },

        [PIXFMT_YUV420SP_NV15] =
            {
                             .fmt_id     = PIXFMT_YUV420SP_NV15,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv420sp},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 15,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv420sp10bp",
                             .short_name = "nv15",
                             .alias      = "yuv420sp_nv15",
                             },

        [PIXFMT_YUV420SP_10L] =
            {
                             .fmt_id     = PIXFMT_YUV420SP_10L,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv420sp},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 24,
                             .depth      = 10,
                             .nb_comps   = 3,
                             .full_name  = "yuv420sp10l",
                             .short_name = "yuv420sp10l",
                             .alias      = "yuv420sp_10lsb",
                             },

        [PIXFMT_YUV411P_YU11] =
            {
                             .fmt_id     = PIXFMT_YUV411P_YU11,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv411p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 12,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv411p8",
                             .short_name = "yu11",
                             .alias      = "yuv411p_yu11",
                             },

        [PIXFMT_YUV411P_YV11] =
            {
                             .fmt_id     = PIXFMT_YUV411P_YV11,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvu411p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 12,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvu411p8",
                             .short_name = "yv11",
                             .alias      = "yuv411p_yv11",
                             },

        [PIXFMT_YUV410P_YUV9] =
            {
                             .fmt_id     = PIXFMT_YUV410P_YUV9,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv410p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 9,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yuv410p8",
                             .short_name = "yuv9",
                             .alias      = "yuv410p_yuv9",
                             },

        [PIXFMT_YUV410P_YVU9] =
            {
                             .fmt_id     = PIXFMT_YUV410P_YVU9,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yvu410p},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 9,
                             .depth      = 8,
                             .nb_comps   = 3,
                             .full_name  = "yvu410p8",
                             .short_name = "yvu9",
                             .alias      = "yuv410p_yvu9",
                             },

        [PIXFMT_YUV400_R1] =
            {
                             .fmt_id     = PIXFMT_YUV400_R1,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv400},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 1,
                             .depth      = 1,
                             .nb_comps   = 1,
                             .full_name  = "yuv400r1bp",
                             .short_name = "y1bp",
                             .alias      = NULL,
                             },
        [PIXFMT_YUV400_R2] =
            {
                             .fmt_id     = PIXFMT_YUV400_R2,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv400},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 2,
                             .depth      = 2,
                             .nb_comps   = 1,
                             .full_name  = "yuv400r2bp",
                             .short_name = "y2bp",
                             .alias      = NULL,
                             },
        [PIXFMT_YUV400_R4] =
            {
                             .fmt_id     = PIXFMT_YUV400_R4,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv400},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 4,
                             .depth      = 4,
                             .nb_comps   = 1,
                             .full_name  = "yuv400r4bp",
                             .short_name = "y4bp",
                             .alias      = NULL,
                             },
        [PIXFMT_YUV400_R8] =
            {
                             .fmt_id     = PIXFMT_YUV400_R8,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv400},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 8,
                             .depth      = 8,
                             .nb_comps   = 1,
                             .full_name  = "yuv400r8",
                             .short_name = "y8",
                             .alias      = NULL,
                             },
        [PIXFMT_YUV400_R10] =
            {
                             .fmt_id     = PIXFMT_YUV400_R10,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv400},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 16,
                             .depth      = 10,
                             .nb_comps   = 1,
                             .full_name  = "yuv400r10l",
                             .short_name = "y10l",
                             .alias      = NULL,
                             },
        [PIXFMT_YUV400_R12] =
            {
                             .fmt_id     = PIXFMT_YUV400_R12,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv400},
                             .bit_align  = PIXFMT_LSB_ALIGN,
                             .bpp        = 16,
                             .depth      = 12,
                             .nb_comps   = 1,
                             .full_name  = "yuv400r12l",
                             .short_name = "y12l",
                             .alias      = NULL,
                             },
        [PIXFMT_YUV400_R16] =
            {
                             .fmt_id     = PIXFMT_YUV400_R16,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv400},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 16,
                             .nb_comps   = 1,
                             .full_name  = "yuv400r16",
                             .short_name = "y16",
                             .alias      = NULL,
                             },

        [PIXFMT_YUV400_Y10BP] =
            {
                             .fmt_id     = PIXFMT_YUV400_Y10BP,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_yuv400},
                             .bit_align  = PIXFMT_BIT_PACKED,
                             .bpp        = 10,
                             .depth      = 10,
                             .nb_comps   = 1,
                             .full_name  = "yuv400y10bp",
                             .short_name = "y10bp",
                             .alias      = "yuv400_y10bp",
                             },

        [PIXFMT_YUV044_UV88] =
            {
                             .fmt_id     = PIXFMT_YUV044_UV88,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_uv044},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 2,
                             .full_name  = "yuv044uv88",
                             .short_name = "uv88",
                             .alias      = "yuv044_uv88",
                             },

        [PIXFMT_YUV044_VU88] =
            {
                             .fmt_id     = PIXFMT_YUV044_VU88,
                             .base_type  = PIXFMT_TYPE_YUV,
                             .desc       = {.yuv = &g_yuv_desc_vu044},
                             .bit_align  = PIXFMT_UNPACKED,
                             .bpp        = 16,
                             .depth      = 8,
                             .nb_comps   = 2,
                             .full_name  = "yuv044vu88",
                             .short_name = "vu88",
                             .alias      = "yuv044_vu88",
                             },
};

#define PIXFMT_ATTR_TABLE_SIZE (sizeof(g_pixfmt_attr_table) / sizeof(pixfmt_attr_t))


const char *pixfmt_get_extern_str(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (attr->base_type == PIXFMT_TYPE_RGB)
        return "rgb";
    if (attr->base_type == PIXFMT_TYPE_YUV)
        return "yuv";
    return "InvalidFmt";
}

/**
 * @brief: Get the YUV layout name string
 */
const char *pixfmt_get_yuv_layout_str(pixfmt_yuv_layout_e layout)
{
    switch (layout) {
    case PIXFMT_YUV_LAYOUT_UNKNOWN:     return "Unknown";
    case PIXFMT_YUV_LAYOUT_INTERLEAVED: return "Interleaved";
    case PIXFMT_YUV_LAYOUT_PLANAR:      return "Planar";
    case PIXFMT_YUV_LAYOUT_SEMIPLANAR:  return "Semi-Planar";
    default:                            return "InvalidLayout";
    }
}

/**
 * @brief: Get the YUV layout of a format
 */
pixfmt_yuv_layout_e pixfmt_get_yuv_layout(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_YUV)
        return PIXFMT_YUV_LAYOUT_UNKNOWN;
    return attr->desc.yuv->layout;
}

/**
 * @brief: Get the bit alignment name string
 */
const char *pixfmt_get_bit_align_str(pixfmt_bit_align_e bit_align)
{
    switch (bit_align) {
    case PIXFMT_UNPACKED:         return "Unpacked";
    case PIXFMT_LSB_ALIGN:        return "LsbAlign";
    case PIXFMT_MSB_ALIGN:        return "MsbAlign";
    case PIXFMT_BIT_PACKED:       return "BitPacked";
    case PIXFMT_PIXEL_PACKED:     return "PixelPacked";
    case PIXFMT_LSB_PACKED:       return "LsbPacked";
    case PIXFMT_BITALIGN_UNKNOWN:
    default:                      return "UnknownBitAlign";
    }
}


const pixfmt_attr_t *pixfmt_get_attr(pixfmt_e fmt)
{
    if (fmt >= 0 && fmt < PIXFMT_NB_COUNT) {
        return &g_pixfmt_attr_table[fmt];
    }
    LOGE("pixfmt_get_attr: no attr found! invalid fmt %d\n", fmt);
    return NULL;
}

const pixfmt_attr_t *pixfmt_get_attr_by_name(const char *name)
{
    for (int i = 0; i < PIXFMT_ATTR_TABLE_SIZE; i++) {
        if (g_pixfmt_attr_table[i].full_name && strcmp(g_pixfmt_attr_table[i].full_name, name) == 0) {
            return &g_pixfmt_attr_table[i];
        }
        if (g_pixfmt_attr_table[i].short_name && strcmp(g_pixfmt_attr_table[i].short_name, name) == 0)
        {
            return &g_pixfmt_attr_table[i];
        }
        if (g_pixfmt_attr_table[i].alias && strcmp(g_pixfmt_attr_table[i].alias, name) == 0) {
            return &g_pixfmt_attr_table[i];
        }
    }
    LOGE("pixfmt_get_attr_by_name: name '%s' not found!\n", name);
    return NULL;
}

const char *pixfmt_full_name(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr ? attr->full_name : "InvalidFmt";
}

const char *pixfmt_short_name(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr ? attr->short_name : "InvalidFmt";
}

const char *pixfmt_alias(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr ? attr->alias : "InvalidFmt";
}

/**
 * @brief: Get the file extension string for a pixel format
 */
const char *pixfmt_exten_str(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return "bin";
    return attr->base_type == PIXFMT_TYPE_RGB ? "rgb" : "yuv";
}

int pixfmt_bpp(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr ? attr->bpp : 0;
}

int pixfmt_depth(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr ? attr->depth : 0;
}

int pixfmt_nb_comps(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr ? attr->nb_comps : 0;
}

/**
 * @brief: Get the number of planes for a pixel format
 */
int pixfmt_nb_planes(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return 0;

    if (attr->base_type == PIXFMT_TYPE_YUV) {
        const pixfmt_yuv_desc_t *desc = attr->desc.yuv;
        if (!desc)
            return 0;
        if (desc->sampling == PIXFMT_YUV_SAMPLING_400)
            return 1;
        switch (desc->layout) {
        case PIXFMT_YUV_LAYOUT_INTERLEAVED: return 1;
        case PIXFMT_YUV_LAYOUT_SEMIPLANAR:  return 2;
        case PIXFMT_YUV_LAYOUT_PLANAR:      return attr->nb_comps;
        default:                            return 0;
        }
    }
    else if (attr->base_type == PIXFMT_TYPE_RGB) {
        const pixfmt_rgb_desc_t *desc = attr->desc.rgb;
        if (!desc)
            return 0;
        if (desc->is_planar)
            return attr->nb_comps;
        return 1;
    }

    return 0;
}

bool pixfmt_is_yuv(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr ? attr->base_type == PIXFMT_TYPE_YUV : false;
}

bool pixfmt_is_yuv444(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr && attr->base_type == PIXFMT_TYPE_YUV && attr->desc.yuv &&
           attr->desc.yuv->sampling == PIXFMT_YUV_SAMPLING_444;
}

bool pixfmt_is_yuv422(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr && attr->base_type == PIXFMT_TYPE_YUV && attr->desc.yuv &&
           attr->desc.yuv->sampling == PIXFMT_YUV_SAMPLING_422;
}

bool pixfmt_is_yuv420(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr && attr->base_type == PIXFMT_TYPE_YUV && attr->desc.yuv &&
           attr->desc.yuv->sampling == PIXFMT_YUV_SAMPLING_420;
}

/**
 * @brief: Get the row pitch ratio (bytes per pixel of the first plane)
 */
float pixfmt_pitch_ratio(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return 0.f;

    if (attr->base_type == PIXFMT_TYPE_RGB) {
        if (attr->desc.rgb && attr->desc.rgb->is_planar) {
            if (attr->nb_comps <= 0)
                return 0.f;
            return (float)(attr->bpp / attr->nb_comps) / 8.f;
        }
        return attr->bpp / 8.f;
    }
    if (attr->base_type == PIXFMT_TYPE_YUV && attr->desc.yuv) {
        if (attr->desc.yuv->layout == PIXFMT_YUV_LAYOUT_INTERLEAVED)
            return attr->bpp / 8.f;
        if (pixfmt_is_bitpacked(attr->bit_align))
            return attr->depth / 8.f;
        return (attr->depth > 8) ? 2.f : 1.f;
    }
    return 0.f;
}

/**
 * @brief: Get the frame size ratio relative to the first plane size
 */
float pixfmt_framesize_ratio(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return 0.f;

    if (attr->base_type == PIXFMT_TYPE_RGB) {
        if (attr->desc.rgb && attr->desc.rgb->is_planar)
            return (float)attr->nb_comps;
        return 1.f;
    }
    if (attr->base_type == PIXFMT_TYPE_YUV && attr->desc.yuv) {
        const pixfmt_yuv_desc_t *desc = attr->desc.yuv;
        if (desc->layout == PIXFMT_YUV_LAYOUT_INTERLEAVED || desc->sampling == PIXFMT_YUV_SAMPLING_400)
            return 1.f;
        int y_bits = pixfmt_is_bitpacked(attr->bit_align) ? attr->depth : ((attr->depth <= 8) ? 8 : 16);
        return y_bits > 0 ? (float)attr->bpp / (float)y_bits : 1.f;
    }
    return 0.f;
}

/**
 * @brief: Calculate the frame size for a pixel format (raster)
 */
int pixfmt_framesize(pixfmt_e fmt, int w, int h, int ws, int hs)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || w <= 0 || h <= 0)
        return 0;

    int    eff_h    = (hs > 0) ? hs : h;
    int    rowpitch = (ws > 0) ? ws : 0;
    size_t size     = 0;

    if (attr->base_type == PIXFMT_TYPE_RGB)
        size = pixfmt_rgb_get_framesize(attr, w, eff_h, rowpitch, NULL);
    else if (attr->base_type == PIXFMT_TYPE_YUV)
        size = pixfmt_yuv_get_framesize(attr, w, eff_h, rowpitch, NULL);
    return (int)size;
}

bool pixfmt_is_rgb(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    return attr ? attr->base_type == PIXFMT_TYPE_RGB : false;
}

bool pixfmt_is_uv_order(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_YUV)
        return false;
    return pixfmt_yuv_desc_is_yuv_order(attr->desc.yuv);
}

bool pixfmt_is_bgr_order(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_RGB)
        return false;
    return pixfmt_rgb_desc_is_bgr_order(attr->desc.rgb);
}

bool pixfmt_has_alpha(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_RGB)
        return false;
    return pixfmt_rgb_desc_has_alpha(attr->desc.rgb);
}

/**
 * @brief: Check whether an RGB format stores alpha at the MSB
 */
bool pixfmt_is_alpha_at_msb(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_RGB || !attr->desc.rgb)
        return false;
    return attr->desc.rgb->alpha_pos == PIXFMT_ALPHA_AT_MSB;
}

int pixfmt_get_channel_bits(pixfmt_e fmt, uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_RGB)
        return 0;
    return pixfmt_rgb_desc_get_channel_bits(attr->desc.rgb, r, g, b, a);
}

/**
 * @brief: Dump format attributes for debugging
 */
void pixfmt_dump_attr(const pixfmt_attr_t *attr)
{
    const char *layout_str = "InvalidLayout";
    if (attr->base_type == PIXFMT_TYPE_YUV && attr->desc.yuv)
        layout_str = pixfmt_get_yuv_layout_str(attr->desc.yuv->layout);
    else if (attr->base_type == PIXFMT_TYPE_RGB && attr->desc.rgb)
        layout_str = attr->desc.rgb->is_planar ? "Planar" : "Interleaved";

    LOGI("dump format %d attr below:\n", attr->fmt_id);
    LOGI(" - name: %s / %s / %s\n", attr->full_name, attr->short_name, attr->alias);
    LOGI(" - base_type: %d(%s), layout: %s, bit_align: %s\n", attr->base_type,
         pixfmt_get_extern_str(attr->fmt_id), layout_str, pixfmt_get_bit_align_str(attr->bit_align));
    LOGI(" - bpp: %d, depth: %d, nb_comps: %d\n", attr->bpp, attr->depth, attr->nb_comps);
    if (attr->base_type == PIXFMT_TYPE_RGB) {
        pixfmt_rgb_dump_desc(attr->desc.rgb);
    }
    else if (attr->base_type == PIXFMT_TYPE_YUV) {
        pixfmt_yuv_dump_desc(attr->desc.yuv);
    }
}

int pixfmt_get_chroma_subsampling(pixfmt_e fmt, int *h_sub, int *v_sub)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr || attr->base_type != PIXFMT_TYPE_YUV)
        return -1;
    return pixfmt_yuv_desc_get_chroma_subsampling(attr->desc.yuv, h_sub, v_sub);
}

pixfmt_e pixfmt_init_common_fmt_rgb(int depth, bool need_alpha)
{
    if (depth <= 8)
        return need_alpha ? PIXFMT_RGBA8888 : PIXFMT_RGB888;
    else if (depth == 10)
        // only PIXFMT_RGBA1010102 / PIXFMT_ABGR2101010
        return need_alpha ? PIXFMT_RGBA_10L : PIXFMT_RGB_10L;
    return PIXFMT_INVALID;
}

pixfmt_e pixfmt_init_common_fmt_yuv(int depth, pixfmt_yuv_layout_e layout, pixfmt_yuv_sampling_e sampling)
{
    pixfmt_e com_fmt = PIXFMT_INVALID;
    switch (sampling) {
    case PIXFMT_YUV_SAMPLING_444: {
        if (depth <= 8) {
            if (layout == PIXFMT_YUV_LAYOUT_INTERLEAVED)
                com_fmt = PIXFMT_YUV444I_VU24;
            else if (layout == PIXFMT_YUV_LAYOUT_PLANAR)
                com_fmt = PIXFMT_YUV444P_YU24;
            else if (layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR)
                com_fmt = PIXFMT_YUV444SP_NV24;
        }
        else if (depth == 10) {
            if (layout == PIXFMT_YUV_LAYOUT_INTERLEAVED)
                com_fmt = PIXFMT_YUV444I_10L;
            else if (layout == PIXFMT_YUV_LAYOUT_PLANAR)
                com_fmt = PIXFMT_YUV444P_10L;
            else if (layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR)
                com_fmt = PIXFMT_YUV444SP_10L;
        }
    } break;
    case PIXFMT_YUV_SAMPLING_422: {
        if (depth <= 8) {
            if (layout == PIXFMT_YUV_LAYOUT_INTERLEAVED)
                com_fmt = PIXFMT_YUV422I_YUYV;
            else if (layout == PIXFMT_YUV_LAYOUT_PLANAR)
                com_fmt = PIXFMT_YUV422P_YU16;
            else if (layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR)
                com_fmt = PIXFMT_YUV422SP_NV16;
        }
        else if (depth == 10) {
            if (layout == PIXFMT_YUV_LAYOUT_INTERLEAVED)
                com_fmt = PIXFMT_YUV422I_Y210;
            else if (layout == PIXFMT_YUV_LAYOUT_PLANAR)
                com_fmt = PIXFMT_YUV422P_10L;
            else if (layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR)
                com_fmt = PIXFMT_YUV422SP_10L;
        }
    } break;
    case PIXFMT_YUV_SAMPLING_420: {
        if (depth <= 8) {
            if (layout == PIXFMT_YUV_LAYOUT_PLANAR)
                com_fmt = PIXFMT_YUV420P_YU12;
            else if (layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR)
                com_fmt = PIXFMT_YUV420SP_NV12;
        }
        else if (depth == 10) {
            if (layout == PIXFMT_YUV_LAYOUT_PLANAR)
                com_fmt = PIXFMT_YUV420P_10L;
            else if (layout == PIXFMT_YUV_LAYOUT_SEMIPLANAR)
                com_fmt = PIXFMT_YUV420SP_10L;
        }
    } break;
    case PIXFMT_YUV_SAMPLING_411: {
        if (depth <= 8 && layout == PIXFMT_YUV_LAYOUT_PLANAR)
            com_fmt = PIXFMT_YUV411P_YU11;
    } break;
    case PIXFMT_YUV_SAMPLING_410: {
        if (depth <= 8 && layout == PIXFMT_YUV_LAYOUT_PLANAR)
            com_fmt = PIXFMT_YUV410P_YUV9;
    } break;
    case PIXFMT_YUV_SAMPLING_400: {
        if (depth <= 8)
            com_fmt = PIXFMT_YUV400_R8;
        else if (depth == 10)
            com_fmt = PIXFMT_YUV400_R10;
        else if (depth == 12)
            com_fmt = PIXFMT_YUV400_R12;
        else if (depth == 16)
            com_fmt = PIXFMT_YUV400_R16;
    } break;
    case PIXFMT_YUV_SAMPLING_044: {
        if (depth <= 8 && layout == PIXFMT_YUV_LAYOUT_INTERLEAVED)
            com_fmt = PIXFMT_YUV044_UV88;
    } break;
    case PIXFMT_YUV_SAMPLING_440: // no YUV440 formats for now
    default:                      break;
    }
    return com_fmt;
}

/**
 * @brief: Get the common format for a source format and target YUV layout
 */
pixfmt_e pixfmt_get_common_fmt(pixfmt_e fmt, pixfmt_yuv_layout_e target_layout, bool need_alpha)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    assert(attr != NULL);

    pixfmt_e com_fmt = PIXFMT_INVALID;

    if (pixfmt_is_rgb(fmt)) {
        /* convert to 8/10bit rgb[a], ignore target_layout */
        com_fmt = pixfmt_init_common_fmt_rgb(attr->depth, need_alpha);
    }
    else if (pixfmt_is_yuv(fmt)) {
        /* convert to 8/10bit planar yuv in common */
        const pixfmt_yuv_desc_t *desc = attr->desc.yuv;
        com_fmt = pixfmt_init_common_fmt_yuv(attr->depth, target_layout, desc->sampling);
    }

    return com_fmt;
}

/**
 * @brief: Get the default planar format for a pixel format and depth
 */
pixfmt_e pixfmt_get_def_planar(pixfmt_e fmt, int depth)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return PIXFMT_INVALID;

    if (attr->base_type == PIXFMT_TYPE_RGB)
        return (depth <= 8) ? PIXFMT_RGB888_P : PIXFMT_RGB_10LP;

    pixfmt_yuv_sampling_e sampling = (attr->desc.yuv) ? attr->desc.yuv->sampling : PIXFMT_YUV_SAMPLING_444;
    switch (sampling) {
    case PIXFMT_YUV_SAMPLING_400: return (depth <= 8) ? PIXFMT_YUV400_R8 : PIXFMT_YUV400_R10;
    case PIXFMT_YUV_SAMPLING_420: return (depth <= 8) ? PIXFMT_YUV420P_YU12 : PIXFMT_YUV420P_10L;
    case PIXFMT_YUV_SAMPLING_422: return (depth <= 8) ? PIXFMT_YUV422P_YU16 : PIXFMT_YUV422P_10L;
    case PIXFMT_YUV_SAMPLING_411: return (depth <= 8) ? PIXFMT_YUV411P_YU11 : PIXFMT_YUV444P_10L;
    case PIXFMT_YUV_SAMPLING_410: return (depth <= 8) ? PIXFMT_YUV410P_YUV9 : PIXFMT_YUV444P_10L;
    case PIXFMT_YUV_SAMPLING_444:
    default:                      return (depth <= 8) ? PIXFMT_YUV444P_YU24 : PIXFMT_YUV444P_10L;
    }
}

/**
 * @brief: Get the default destination format for an input format
 */
pixfmt_e pixfmt_default_dst_fmt(pixfmt_e fmt)
{
    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return PIXFMT_INVALID;
    if (attr->depth > 8)
        return fmt;

    if (attr->base_type == PIXFMT_TYPE_RGB) {
        if (attr->desc.rgb && attr->desc.rgb->is_planar)
            return (attr->nb_comps == 4) ? PIXFMT_RGBA_10LP : PIXFMT_RGB_10LP;
        return (attr->nb_comps == 4) ? PIXFMT_RGBA_10L : PIXFMT_RGB_10L;
    }

    switch (fmt) {
    case PIXFMT_YUV444P_YU24:
    case PIXFMT_YUV444P_YV24:  return PIXFMT_YUV444P_10L;
    case PIXFMT_YUV444SP_NV24:
    case PIXFMT_YUV444SP_NV42: return PIXFMT_YUV444SP_10L;
    case PIXFMT_YUV444I_VU24:  return PIXFMT_YUV444I_10L;
    case PIXFMT_YUV422P_YU16:
    case PIXFMT_YUV422P_YV16:  return PIXFMT_YUV422P_10L;
    case PIXFMT_YUV422SP_NV16:
    case PIXFMT_YUV422SP_NV61: return PIXFMT_YUV422SP_10L;
    case PIXFMT_YUV420P_YU12:
    case PIXFMT_YUV420P_YV12:  return PIXFMT_YUV420P_10L;
    case PIXFMT_YUV420SP_NV12:
    case PIXFMT_YUV420SP_NV21: return PIXFMT_YUV420SP_10L;
    case PIXFMT_YUV400_R8:     return PIXFMT_YUV400_R10;
    default:                   return fmt;
    }
}

#if 0
pixfmt_e *pixfmt_get_supported_input_fmts(int *count)
{
    *count = PIXFMT_ATTR_TABLE_SIZE;
    pixfmt_e *fmts = malloc(sizeof(pixfmt_e) * PIXFMT_ATTR_TABLE_SIZE);
    if (fmts) {
        for (int i = 0; i < PIXFMT_ATTR_TABLE_SIZE; i++) {
            fmts[i] = g_pixfmt_attr_table[i].fmt_id;
        }
    }
    return fmts;
}

pixfmt_e *pixfmt_get_supported_output_fmts(int *count)
{
    *count = PIXFMT_ATTR_TABLE_SIZE;
    pixfmt_e *fmts = malloc(sizeof(pixfmt_e) * PIXFMT_ATTR_TABLE_SIZE);
    if (fmts) {
        for (int i = 0; i < PIXFMT_ATTR_TABLE_SIZE; i++) {
            fmts[i] = g_pixfmt_attr_table[i].fmt_id;
        }
    }
    return fmts;
}
#endif

/* ========== DRM FourCC mapping ========== */
/* Basic integer types required by the imported drm_fourcc.h */
typedef uint32_t __u32;
typedef uint64_t __u64;
#include "drm_fourcc.h"

static pixfmt_e pixfmt_from_drm_fourcc(uint32_t fourcc)
{
    switch (fourcc) {
    /* RGB formats */
    case DRM_FORMAT_RGB888:      return PIXFMT_BGR888;
    case DRM_FORMAT_BGR888:      return PIXFMT_RGB888;
    case DRM_FORMAT_ARGB8888:    return PIXFMT_BGRA8888;
    case DRM_FORMAT_ABGR8888:    return PIXFMT_RGBA8888;
    case DRM_FORMAT_RGBA8888:    return PIXFMT_ABGR8888;
    case DRM_FORMAT_BGRA8888:    return PIXFMT_ARGB8888;
    case DRM_FORMAT_RGB332:      return PIXFMT_RGB332;
    case DRM_FORMAT_BGR233:      return PIXFMT_BGR233;
    case DRM_FORMAT_RGB565:      return PIXFMT_RGB565;
    case DRM_FORMAT_BGR565:      return PIXFMT_BGR565;
    case DRM_FORMAT_ABGR1555:    return PIXFMT_ABGR1555;
    case DRM_FORMAT_RGBA5551:    return PIXFMT_RGBA5551;
    case DRM_FORMAT_ABGR4444:    return PIXFMT_ABGR4444;
    case DRM_FORMAT_RGBA4444:    return PIXFMT_RGBA4444;
    case DRM_FORMAT_ABGR2101010: return PIXFMT_ABGR2101010;
    case DRM_FORMAT_RGBA1010102: return PIXFMT_RGBA1010102;
    case DRM_FORMAT_BGRA1010102: return PIXFMT_BGRA1010102;
    case DRM_FORMAT_ARGB2101010: return PIXFMT_ARGB2101010;

    /* YUV interleaved/planar/semiplanar formats */
    case DRM_FORMAT_VUY888:      return PIXFMT_YUV444I_VU24;
    case DRM_FORMAT_VUY101010:   return PIXFMT_YUV444I_VU30;
    case DRM_FORMAT_XVYU2101010: return PIXFMT_YUV444I_XV30;
    case DRM_FORMAT_YUV444:      return PIXFMT_YUV444P_YU24;
    case DRM_FORMAT_YVU444:      return PIXFMT_YUV444P_YV24;
    case DRM_FORMAT_NV24:        return PIXFMT_YUV444SP_NV24;
    case DRM_FORMAT_NV42:        return PIXFMT_YUV444SP_NV42;
    case DRM_FORMAT_NV30:        return PIXFMT_YUV444SP_NV30;
    case DRM_FORMAT_YUYV:        return PIXFMT_YUV422I_YUYV;
    case DRM_FORMAT_YVYU:        return PIXFMT_YUV422I_YVYU;
    case DRM_FORMAT_UYVY:        return PIXFMT_YUV422I_UYVY;
    case DRM_FORMAT_VYUY:        return PIXFMT_YUV422I_VYUY;
    case DRM_FORMAT_Y210:        return PIXFMT_YUV422I_Y210;
    case DRM_FORMAT_Y212:        return PIXFMT_YUV422I_Y212;
    case DRM_FORMAT_Y216:        return PIXFMT_YUV422I_Y216;
    case DRM_FORMAT_YUV422:      return PIXFMT_YUV422P_YU16;
    case DRM_FORMAT_YVU422:      return PIXFMT_YUV422P_YV16;
    case DRM_FORMAT_NV16:        return PIXFMT_YUV422SP_NV16;
    case DRM_FORMAT_NV61:        return PIXFMT_YUV422SP_NV61;
    case DRM_FORMAT_NV20:        return PIXFMT_YUV422SP_NV20;
    case DRM_FORMAT_YUV420:      return PIXFMT_YUV420P_YU12;
    case DRM_FORMAT_YVU420:      return PIXFMT_YUV420P_YV12;
    case DRM_FORMAT_NV12:        return PIXFMT_YUV420SP_NV12;
    case DRM_FORMAT_NV21:        return PIXFMT_YUV420SP_NV21;
    case DRM_FORMAT_NV15:        return PIXFMT_YUV420SP_NV15;
    case DRM_FORMAT_YUV411:      return PIXFMT_YUV411P_YU11;
    case DRM_FORMAT_YVU411:      return PIXFMT_YUV411P_YV11;
    case DRM_FORMAT_YUV410:      return PIXFMT_YUV410P_YUV9;
    case DRM_FORMAT_YVU410:      return PIXFMT_YUV410P_YVU9;

    /* YUV400 (grayscale) formats */
    case DRM_FORMAT_R1:  return PIXFMT_YUV400_R1;
    case DRM_FORMAT_R2:  return PIXFMT_YUV400_R2;
    case DRM_FORMAT_R4:  return PIXFMT_YUV400_R4;
    case DRM_FORMAT_R8:  return PIXFMT_YUV400_R8;
    case DRM_FORMAT_R10: return PIXFMT_YUV400_R10;
    case DRM_FORMAT_R12: return PIXFMT_YUV400_R12;
    case DRM_FORMAT_R16: return PIXFMT_YUV400_R16;

    /* YUV044 chroma only formats */
    case DRM_FORMAT_GR88: return PIXFMT_YUV044_UV88;
    case DRM_FORMAT_RG88: return PIXFMT_YUV044_VU88;

    default: return PIXFMT_INVALID;
    }
}

static uint32_t pixfmt_to_drm_fourcc(pixfmt_e fmt)
{
    switch (fmt) {
    /* RGB formats */
    case PIXFMT_RGB888:      return DRM_FORMAT_BGR888;
    case PIXFMT_BGR888:      return DRM_FORMAT_RGB888;
    case PIXFMT_RGBA8888:    return DRM_FORMAT_ABGR8888;
    case PIXFMT_BGRA8888:    return DRM_FORMAT_ARGB8888;
    case PIXFMT_ARGB8888:    return DRM_FORMAT_BGRA8888;
    case PIXFMT_ABGR8888:    return DRM_FORMAT_RGBA8888;
    case PIXFMT_RGB332:      return DRM_FORMAT_RGB332;
    case PIXFMT_BGR233:      return DRM_FORMAT_BGR233;
    case PIXFMT_RGB565:      return DRM_FORMAT_RGB565;
    case PIXFMT_BGR565:      return DRM_FORMAT_BGR565;
    case PIXFMT_ABGR1555:    return DRM_FORMAT_ABGR1555;
    case PIXFMT_RGBA5551:    return DRM_FORMAT_RGBA5551;
    case PIXFMT_ABGR4444:    return DRM_FORMAT_ABGR4444;
    case PIXFMT_RGBA4444:    return DRM_FORMAT_RGBA4444;
    case PIXFMT_ABGR2101010: return DRM_FORMAT_ABGR2101010;
    case PIXFMT_RGBA1010102: return DRM_FORMAT_RGBA1010102;
    case PIXFMT_BGRA1010102: return DRM_FORMAT_BGRA1010102;
    case PIXFMT_ARGB2101010: return DRM_FORMAT_ARGB2101010;

    /* YUV interleaved/planar/semiplanar formats */
    case PIXFMT_YUV444I_VU24:  return DRM_FORMAT_VUY888;
    case PIXFMT_YUV444I_VU30:  return DRM_FORMAT_VUY101010;
    case PIXFMT_YUV444I_XV30:  return DRM_FORMAT_XVYU2101010;
    case PIXFMT_YUV444P_YU24:  return DRM_FORMAT_YUV444;
    case PIXFMT_YUV444P_YV24:  return DRM_FORMAT_YVU444;
    case PIXFMT_YUV444SP_NV24: return DRM_FORMAT_NV24;
    case PIXFMT_YUV444SP_NV42: return DRM_FORMAT_NV42;
    case PIXFMT_YUV444SP_NV30: return DRM_FORMAT_NV30;
    case PIXFMT_YUV422I_YUYV:  return DRM_FORMAT_YUYV;
    case PIXFMT_YUV422I_YVYU:  return DRM_FORMAT_YVYU;
    case PIXFMT_YUV422I_UYVY:  return DRM_FORMAT_UYVY;
    case PIXFMT_YUV422I_VYUY:  return DRM_FORMAT_VYUY;
    case PIXFMT_YUV422I_Y210:  return DRM_FORMAT_Y210;
    case PIXFMT_YUV422I_Y212:  return DRM_FORMAT_Y212;
    case PIXFMT_YUV422I_Y216:  return DRM_FORMAT_Y216;
    case PIXFMT_YUV422P_YU16:  return DRM_FORMAT_YUV422;
    case PIXFMT_YUV422P_YV16:  return DRM_FORMAT_YVU422;
    case PIXFMT_YUV422SP_NV16: return DRM_FORMAT_NV16;
    case PIXFMT_YUV422SP_NV61: return DRM_FORMAT_NV61;
    case PIXFMT_YUV422SP_NV20: return DRM_FORMAT_NV20;
    case PIXFMT_YUV420P_YU12:  return DRM_FORMAT_YUV420;
    case PIXFMT_YUV420P_YV12:  return DRM_FORMAT_YVU420;
    case PIXFMT_YUV420SP_NV12: return DRM_FORMAT_NV12;
    case PIXFMT_YUV420SP_NV21: return DRM_FORMAT_NV21;
    case PIXFMT_YUV420SP_NV15: return DRM_FORMAT_NV15;
    case PIXFMT_YUV411P_YU11:  return DRM_FORMAT_YUV411;
    case PIXFMT_YUV411P_YV11:  return DRM_FORMAT_YVU411;
    case PIXFMT_YUV410P_YUV9:  return DRM_FORMAT_YUV410;
    case PIXFMT_YUV410P_YVU9:  return DRM_FORMAT_YVU410;

    /* YUV400 (grayscale) formats */
    case PIXFMT_YUV400_R1:  return DRM_FORMAT_R1;
    case PIXFMT_YUV400_R2:  return DRM_FORMAT_R2;
    case PIXFMT_YUV400_R4:  return DRM_FORMAT_R4;
    case PIXFMT_YUV400_R8:  return DRM_FORMAT_R8;
    case PIXFMT_YUV400_R10: return DRM_FORMAT_R10;
    case PIXFMT_YUV400_R12: return DRM_FORMAT_R12;
    case PIXFMT_YUV400_R16: return DRM_FORMAT_R16;

    /* YUV044 chroma only formats */
    case PIXFMT_YUV044_UV88: return DRM_FORMAT_GR88;
    case PIXFMT_YUV044_VU88: return DRM_FORMAT_RG88;

    /* No DRM format for these */
    case PIXFMT_RGB_10L:
    case PIXFMT_RGBA_10L:
    case PIXFMT_RGB888_P:
    case PIXFMT_RGBA888_P:
    case PIXFMT_RGB_10LP:
    case PIXFMT_RGBA_10LP:
    case PIXFMT_YUV444I_10L:
    case PIXFMT_YUV444P_10L:
    case PIXFMT_YUV444SP_10L:
    case PIXFMT_YUV422P_10L:
    case PIXFMT_YUV422SP_10L:
    case PIXFMT_YUV420P_10L:
    case PIXFMT_YUV420SP_10L:
    case PIXFMT_YUV422I_YVYU_10M:
    case PIXFMT_YUV422I_UYVY_10M:
    case PIXFMT_YUV422I_VYUY_10M:
    case PIXFMT_YUV420I_LEGACY:
    default:                      return 0;
    }
}

/* ========== V4L2 FourCC mapping ========== */
#ifndef v4l2_fourcc
#define v4l2_fourcc(a, b, c, d) fourcc_code(a, b, c, d)
#endif
#define V4L2_PIX_FMT_RGB332       v4l2_fourcc('R', 'G', 'B', '1')
#define V4L2_PIX_FMT_RGB444       v4l2_fourcc('R', '4', '4', '4')
#define V4L2_PIX_FMT_ARGB444      v4l2_fourcc('A', 'R', '1', '2')
#define V4L2_PIX_FMT_XRGB444      v4l2_fourcc('X', 'R', '1', '2')
#define V4L2_PIX_FMT_RGBA444      v4l2_fourcc('R', 'A', '1', '2')
#define V4L2_PIX_FMT_RGBX444      v4l2_fourcc('R', 'X', '1', '2')
#define V4L2_PIX_FMT_ABGR444      v4l2_fourcc('A', 'B', '1', '2')
#define V4L2_PIX_FMT_XBGR444      v4l2_fourcc('X', 'B', '1', '2')
#define V4L2_PIX_FMT_BGRA444      v4l2_fourcc('G', 'A', '1', '2')
#define V4L2_PIX_FMT_BGRX444      v4l2_fourcc('B', 'X', '1', '2')
#define V4L2_PIX_FMT_RGB555       v4l2_fourcc('R', 'G', 'B', 'O')
#define V4L2_PIX_FMT_ARGB555      v4l2_fourcc('A', 'R', '1', '5')
#define V4L2_PIX_FMT_XRGB555      v4l2_fourcc('X', 'R', '1', '5')
#define V4L2_PIX_FMT_RGBA555      v4l2_fourcc('R', 'A', '1', '5')
#define V4L2_PIX_FMT_RGBX555      v4l2_fourcc('R', 'X', '1', '5')
#define V4L2_PIX_FMT_ABGR555      v4l2_fourcc('A', 'B', '1', '5')
#define V4L2_PIX_FMT_XBGR555      v4l2_fourcc('X', 'B', '1', '5')
#define V4L2_PIX_FMT_BGRA555      v4l2_fourcc('B', 'A', '1', '5')
#define V4L2_PIX_FMT_BGRX555      v4l2_fourcc('B', 'X', '1', '5')
#define V4L2_PIX_FMT_RGB565       v4l2_fourcc('R', 'G', 'B', 'P')
#define V4L2_PIX_FMT_RGB555X      v4l2_fourcc('R', 'G', 'B', 'Q')
#define V4L2_PIX_FMT_RGB565X      v4l2_fourcc('R', 'G', 'B', 'R')
#define V4L2_PIX_FMT_BGR666       v4l2_fourcc('B', 'G', 'R', 'H')
#define V4L2_PIX_FMT_BGR24        v4l2_fourcc('B', 'G', 'R', '3')
#define V4L2_PIX_FMT_RGB24        v4l2_fourcc('R', 'G', 'B', '3')
#define V4L2_PIX_FMT_BGR32        v4l2_fourcc('B', 'G', 'R', '4')
#define V4L2_PIX_FMT_ABGR32       v4l2_fourcc('A', 'R', '2', '4')
#define V4L2_PIX_FMT_XBGR32       v4l2_fourcc('X', 'R', '2', '4')
#define V4L2_PIX_FMT_BGRA32       v4l2_fourcc('R', 'A', '2', '4')
#define V4L2_PIX_FMT_BGRX32       v4l2_fourcc('R', 'X', '2', '4')
#define V4L2_PIX_FMT_RGB32        v4l2_fourcc('R', 'G', 'B', '4')
#define V4L2_PIX_FMT_RGBA32       v4l2_fourcc('A', 'B', '2', '4')
#define V4L2_PIX_FMT_RGBX32       v4l2_fourcc('X', 'B', '2', '4')
#define V4L2_PIX_FMT_ARGB32       v4l2_fourcc('B', 'A', '2', '4')
#define V4L2_PIX_FMT_XRGB32       v4l2_fourcc('B', 'X', '2', '4')
#define V4L2_PIX_FMT_RGBX1010102  v4l2_fourcc('R', 'X', '3', '0')
#define V4L2_PIX_FMT_RGBA1010102  v4l2_fourcc('R', 'A', '3', '0')
#define V4L2_PIX_FMT_ARGB2101010  v4l2_fourcc('A', 'R', '3', '0')
#define V4L2_PIX_FMT_GREY         v4l2_fourcc('G', 'R', 'E', 'Y')
#define V4L2_PIX_FMT_Y4           v4l2_fourcc('Y', '0', '4', ' ')
#define V4L2_PIX_FMT_Y6           v4l2_fourcc('Y', '0', '6', ' ')
#define V4L2_PIX_FMT_Y10          v4l2_fourcc('Y', '1', '0', ' ')
#define V4L2_PIX_FMT_Y12          v4l2_fourcc('Y', '1', '2', ' ')
#define V4L2_PIX_FMT_Y14          v4l2_fourcc('Y', '1', '4', ' ')
#define V4L2_PIX_FMT_Y16          v4l2_fourcc('Y', '1', '6', ' ')
#define V4L2_PIX_FMT_Y10BPACK     v4l2_fourcc('Y', '1', '0', 'B')
#define V4L2_PIX_FMT_Y10P         v4l2_fourcc('Y', '1', '0', 'P')
#define V4L2_PIX_FMT_IPU3_Y10     v4l2_fourcc('i', 'p', '3', 'y')
#define V4L2_PIX_FMT_PAL8         v4l2_fourcc('P', 'A', 'L', '8')
#define V4L2_PIX_FMT_UV8          v4l2_fourcc('U', 'V', '8', ' ')
#define V4L2_PIX_FMT_YUYV         v4l2_fourcc('Y', 'U', 'Y', 'V')
#define V4L2_PIX_FMT_YYUV         v4l2_fourcc('Y', 'Y', 'U', 'V')
#define V4L2_PIX_FMT_YVYU         v4l2_fourcc('Y', 'V', 'Y', 'U')
#define V4L2_PIX_FMT_UYVY         v4l2_fourcc('U', 'Y', 'V', 'Y')
#define V4L2_PIX_FMT_VYUY         v4l2_fourcc('V', 'Y', 'U', 'Y')
#define V4L2_PIX_FMT_Y41P         v4l2_fourcc('Y', '4', '1', 'P')
#define V4L2_PIX_FMT_YUV444       v4l2_fourcc('Y', '4', '4', '4')
#define V4L2_PIX_FMT_YUV555       v4l2_fourcc('Y', 'U', 'V', 'O')
#define V4L2_PIX_FMT_YUV565       v4l2_fourcc('Y', 'U', 'V', 'P')
#define V4L2_PIX_FMT_YUV24        v4l2_fourcc('Y', 'U', 'V', '3')
#define V4L2_PIX_FMT_YUV32        v4l2_fourcc('Y', 'U', 'V', '4')
#define V4L2_PIX_FMT_AYUV32       v4l2_fourcc('A', 'Y', 'U', 'V')
#define V4L2_PIX_FMT_XYUV32       v4l2_fourcc('X', 'Y', 'U', 'V')
#define V4L2_PIX_FMT_VUYA32       v4l2_fourcc('V', 'U', 'Y', 'A')
#define V4L2_PIX_FMT_VUYX32       v4l2_fourcc('V', 'U', 'Y', 'X')
#define V4L2_PIX_FMT_YUVA32       v4l2_fourcc('Y', 'U', 'V', 'A')
#define V4L2_PIX_FMT_YUVX32       v4l2_fourcc('Y', 'U', 'V', 'X')
#define V4L2_PIX_FMT_M420         v4l2_fourcc('M', '4', '2', '0')
#define V4L2_PIX_FMT_Y210         v4l2_fourcc('Y', '2', '1', '0')
#define V4L2_PIX_FMT_Y212         v4l2_fourcc('Y', '2', '1', '2')
#define V4L2_PIX_FMT_Y216         v4l2_fourcc('Y', '2', '1', '6')
#define V4L2_PIX_FMT_NV12         v4l2_fourcc('N', 'V', '1', '2')
#define V4L2_PIX_FMT_NV21         v4l2_fourcc('N', 'V', '2', '1')
#define V4L2_PIX_FMT_NV16         v4l2_fourcc('N', 'V', '1', '6')
#define V4L2_PIX_FMT_NV61         v4l2_fourcc('N', 'V', '6', '1')
#define V4L2_PIX_FMT_NV24         v4l2_fourcc('N', 'V', '2', '4')
#define V4L2_PIX_FMT_NV42         v4l2_fourcc('N', 'V', '4', '2')
#define V4L2_PIX_FMT_P010         v4l2_fourcc('P', '0', '1', '0')
#define V4L2_PIX_FMT_NV12M        v4l2_fourcc('N', 'M', '1', '2')
#define V4L2_PIX_FMT_NV21M        v4l2_fourcc('N', 'M', '2', '1')
#define V4L2_PIX_FMT_NV16M        v4l2_fourcc('N', 'M', '1', '6')
#define V4L2_PIX_FMT_NV61M        v4l2_fourcc('N', 'M', '6', '1')
#define V4L2_PIX_FMT_YUV410       v4l2_fourcc('Y', 'U', 'V', '9')
#define V4L2_PIX_FMT_YVU410       v4l2_fourcc('Y', 'V', 'U', '9')
#define V4L2_PIX_FMT_YUV411P      v4l2_fourcc('4', '1', '1', 'P')
#define V4L2_PIX_FMT_YUV420       v4l2_fourcc('Y', 'U', '1', '2')
#define V4L2_PIX_FMT_YVU420       v4l2_fourcc('Y', 'V', '1', '2')
#define V4L2_PIX_FMT_YUV422P      v4l2_fourcc('4', '2', '2', 'P')
#define V4L2_PIX_FMT_YUV420M      v4l2_fourcc('Y', 'M', '1', '2')
#define V4L2_PIX_FMT_YVU420M      v4l2_fourcc('Y', 'M', '2', '1')
#define V4L2_PIX_FMT_YUV422M      v4l2_fourcc('Y', 'M', '1', '6')
#define V4L2_PIX_FMT_YVU422M      v4l2_fourcc('Y', 'M', '6', '1')
#define V4L2_PIX_FMT_YUV444M      v4l2_fourcc('Y', 'M', '2', '4')
#define V4L2_PIX_FMT_YVU444M      v4l2_fourcc('Y', 'M', '4', '2')
#define V4L2_PIX_FMT_NV12_4L4     v4l2_fourcc('V', 'T', '1', '2')
#define V4L2_PIX_FMT_NV12_16L16   v4l2_fourcc('H', 'M', '1', '2')
#define V4L2_PIX_FMT_NV12_32L32   v4l2_fourcc('S', 'T', '1', '2')
#define V4L2_PIX_FMT_P010_4L4     v4l2_fourcc('T', '0', '1', '0')
#define V4L2_PIX_FMT_NV12_8L128   v4l2_fourcc('A', 'T', '1', '2')
#define V4L2_PIX_FMT_NV12MT       v4l2_fourcc('T', 'M', '1', '2')
#define V4L2_PIX_FMT_NV12MT_16X16 v4l2_fourcc('V', 'M', '1', '2')
#define V4L2_PIX_FMT_NV12M_8L128  v4l2_fourcc('N', 'A', '1', '2')

/**
 * @brief: Map a V4L2 FourCC code to a pixel format
 */
static pixfmt_e pixfmt_from_v4l2_fourcc(uint32_t fourcc)
{
    switch (fourcc) {
    /* RGB formats */
    case V4L2_PIX_FMT_RGB332:      return PIXFMT_RGB332;
    case V4L2_PIX_FMT_RGB24:       return PIXFMT_RGB888;
    case V4L2_PIX_FMT_BGR24:       return PIXFMT_BGR888;
    case V4L2_PIX_FMT_RGB565:      return PIXFMT_RGB565;
    case V4L2_PIX_FMT_RGBA32:      return PIXFMT_RGBA8888;
    case V4L2_PIX_FMT_ABGR32:      return PIXFMT_BGRA8888;
    case V4L2_PIX_FMT_BGRA32:      return PIXFMT_ABGR8888;
    case V4L2_PIX_FMT_ARGB32:      return PIXFMT_ARGB8888;
    case V4L2_PIX_FMT_RGBA444:     return PIXFMT_RGBA4444;
    case V4L2_PIX_FMT_ABGR444:     return PIXFMT_ABGR4444;
    case V4L2_PIX_FMT_RGBA555:     return PIXFMT_RGBA5551;
    case V4L2_PIX_FMT_ABGR555:     return PIXFMT_ABGR1555;
    case V4L2_PIX_FMT_RGBA1010102: return PIXFMT_RGBA1010102;
    case V4L2_PIX_FMT_ARGB2101010: return PIXFMT_ARGB2101010;

    /* Grey formats */
    case V4L2_PIX_FMT_GREY: return PIXFMT_YUV400_R8;
    case V4L2_PIX_FMT_Y4:   return PIXFMT_YUV400_R4;
    case V4L2_PIX_FMT_Y10:  return PIXFMT_YUV400_R10;
    case V4L2_PIX_FMT_Y12:  return PIXFMT_YUV400_R12;
    case V4L2_PIX_FMT_Y16:  return PIXFMT_YUV400_R16;
    case V4L2_PIX_FMT_UV8:  return PIXFMT_YUV044_UV88;

    /* YUV formats */
    case V4L2_PIX_FMT_YUYV:    return PIXFMT_YUV422I_YUYV;
    case V4L2_PIX_FMT_YVYU:    return PIXFMT_YUV422I_YVYU;
    case V4L2_PIX_FMT_UYVY:    return PIXFMT_YUV422I_UYVY;
    case V4L2_PIX_FMT_VYUY:    return PIXFMT_YUV422I_VYUY;
    case V4L2_PIX_FMT_Y210:    return PIXFMT_YUV422I_Y210;
    case V4L2_PIX_FMT_Y212:    return PIXFMT_YUV422I_Y212;
    case V4L2_PIX_FMT_Y216:    return PIXFMT_YUV422I_Y216;
    case V4L2_PIX_FMT_YUV24:   return PIXFMT_YUV444I_VU24;
    case V4L2_PIX_FMT_YUV444M: return PIXFMT_YUV444P_YU24;
    case V4L2_PIX_FMT_YVU444M: return PIXFMT_YUV444P_YV24;
    case V4L2_PIX_FMT_YUV422P: return PIXFMT_YUV422P_YU16;
    case V4L2_PIX_FMT_NV24:    return PIXFMT_YUV444SP_NV24;
    case V4L2_PIX_FMT_NV42:    return PIXFMT_YUV444SP_NV42;
    case V4L2_PIX_FMT_NV16:    return PIXFMT_YUV422SP_NV16;
    case V4L2_PIX_FMT_NV61:    return PIXFMT_YUV422SP_NV61;
    case V4L2_PIX_FMT_YUV420:  return PIXFMT_YUV420P_YU12;
    case V4L2_PIX_FMT_YVU420:  return PIXFMT_YUV420P_YV12;
    case V4L2_PIX_FMT_NV12:    return PIXFMT_YUV420SP_NV12;
    case V4L2_PIX_FMT_NV21:    return PIXFMT_YUV420SP_NV21;
    case V4L2_PIX_FMT_YUV411P: return PIXFMT_YUV411P_YU11;
    case V4L2_PIX_FMT_YUV410:  return PIXFMT_YUV410P_YUV9;
    case V4L2_PIX_FMT_YVU410:  return PIXFMT_YUV410P_YVU9;

    default: return PIXFMT_INVALID;
    }
}

/**
 * @brief: Map a pixel format to a V4L2 FourCC code
 */
static uint32_t pixfmt_to_v4l2_fourcc(pixfmt_e fmt)
{
    switch (fmt) {
    /* RGB formats */
    case PIXFMT_RGB332:      return V4L2_PIX_FMT_RGB332;
    case PIXFMT_RGB888:      return V4L2_PIX_FMT_RGB24;
    case PIXFMT_BGR888:      return V4L2_PIX_FMT_BGR24;
    case PIXFMT_RGB565:      return V4L2_PIX_FMT_RGB565;
    case PIXFMT_RGBA8888:    return V4L2_PIX_FMT_RGBA32;
    case PIXFMT_BGRA8888:    return V4L2_PIX_FMT_ABGR32;
    case PIXFMT_ABGR8888:    return V4L2_PIX_FMT_BGRA32;
    case PIXFMT_ARGB8888:    return V4L2_PIX_FMT_ARGB32;
    case PIXFMT_RGBA4444:    return V4L2_PIX_FMT_RGBA444;
    case PIXFMT_ABGR4444:    return V4L2_PIX_FMT_ABGR444;
    case PIXFMT_RGBA5551:    return V4L2_PIX_FMT_RGBA555;
    case PIXFMT_ABGR1555:    return V4L2_PIX_FMT_ABGR555;
    case PIXFMT_RGBA1010102: return V4L2_PIX_FMT_RGBA1010102;
    case PIXFMT_ARGB2101010: return V4L2_PIX_FMT_ARGB2101010;

    /* Grey formats */
    case PIXFMT_YUV400_R8:   return V4L2_PIX_FMT_GREY;
    case PIXFMT_YUV400_R4:   return V4L2_PIX_FMT_Y4;
    case PIXFMT_YUV400_R10:  return V4L2_PIX_FMT_Y10;
    case PIXFMT_YUV400_R12:  return V4L2_PIX_FMT_Y12;
    case PIXFMT_YUV400_R16:  return V4L2_PIX_FMT_Y16;
    case PIXFMT_YUV044_UV88: return V4L2_PIX_FMT_UV8;

    /* YUV formats */
    case PIXFMT_YUV422I_YUYV:  return V4L2_PIX_FMT_YUYV;
    case PIXFMT_YUV422I_YVYU:  return V4L2_PIX_FMT_YVYU;
    case PIXFMT_YUV422I_UYVY:  return V4L2_PIX_FMT_UYVY;
    case PIXFMT_YUV422I_VYUY:  return V4L2_PIX_FMT_VYUY;
    case PIXFMT_YUV422I_Y210:  return V4L2_PIX_FMT_Y210;
    case PIXFMT_YUV422I_Y212:  return V4L2_PIX_FMT_Y212;
    case PIXFMT_YUV422I_Y216:  return V4L2_PIX_FMT_Y216;
    case PIXFMT_YUV444I_VU24:  return V4L2_PIX_FMT_YUV24;
    case PIXFMT_YUV444P_YU24:  return V4L2_PIX_FMT_YUV444M;
    case PIXFMT_YUV444P_YV24:  return V4L2_PIX_FMT_YVU444M;
    case PIXFMT_YUV422P_YU16:  return V4L2_PIX_FMT_YUV422P;
    case PIXFMT_YUV444SP_NV24: return V4L2_PIX_FMT_NV24;
    case PIXFMT_YUV444SP_NV42: return V4L2_PIX_FMT_NV42;
    case PIXFMT_YUV422SP_NV16: return V4L2_PIX_FMT_NV16;
    case PIXFMT_YUV422SP_NV61: return V4L2_PIX_FMT_NV61;
    case PIXFMT_YUV420P_YU12:  return V4L2_PIX_FMT_YUV420;
    case PIXFMT_YUV420P_YV12:  return V4L2_PIX_FMT_YVU420;
    case PIXFMT_YUV420SP_NV12: return V4L2_PIX_FMT_NV12;
    case PIXFMT_YUV420SP_NV21: return V4L2_PIX_FMT_NV21;
    case PIXFMT_YUV411P_YU11:  return V4L2_PIX_FMT_YUV411P;
    case PIXFMT_YUV410P_YUV9:  return V4L2_PIX_FMT_YUV410;
    case PIXFMT_YUV410P_YVU9:  return V4L2_PIX_FMT_YVU410;

    default: return 0;
    }
}

/**
 * @brief: Map a FourCC code of the given kind to a pixel format
 */
pixfmt_e pixfmt_from_fourcc(uint32_t fourcc, pixfmt_fourcc_kind_e kind)
{
    switch (kind) {
    case PIXFMT_FOURCC_DRM:  return pixfmt_from_drm_fourcc(fourcc);
    case PIXFMT_FOURCC_V4L2: return pixfmt_from_v4l2_fourcc(fourcc);
    default:                 return PIXFMT_INVALID;
    }
}

/**
 * @brief: Map a pixel format to a FourCC code of the given kind
 */
uint32_t pixfmt_to_fourcc(pixfmt_e fmt, pixfmt_fourcc_kind_e kind)
{
    switch (kind) {
    case PIXFMT_FOURCC_DRM:  return pixfmt_to_drm_fourcc(fmt);
    case PIXFMT_FOURCC_V4L2: return pixfmt_to_v4l2_fourcc(fmt);
    default:                 return 0;
    }
}
