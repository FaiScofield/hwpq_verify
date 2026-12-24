/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @brief:     Image format management module
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-16
 */

#ifndef _PIXFMT_H_
#define _PIXFMT_H_

#include "pixfmt_rgb.h"
#include "pixfmt_yuv.h"

#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>

/**
 * Image format enumeration
 */

typedef enum pixfmt {
    PIXFMT_INVALID = -1,

    /* RGB unpacked formats */
    PIXFMT_RGB888,   // DRM_FORMAT_BGR888,   24bpp, [23:0] B:G:R 8:8:8,     unpacked
    PIXFMT_BGR888,   // DRM_FORMAT_RGB888,   24bpp, [23:0] R:G:B 8:8:8,     unpacked
    PIXFMT_RGBA8888, // DRM_FORMAT_ABGR8888, 32bpp, [31:0] A:B:G:R 8:8:8:8, unpacked
    PIXFMT_BGRA8888, // DRM_FORMAT_ARGB8888, 32bpp, [31:0] A:R:G:B 8:8:8:8, unpacked
    PIXFMT_ARGB8888, // DRM_FORMAT_BGRA8888, 32bpp, [31:0] B:G:R:A 8:8:8:8, unpacked
    PIXFMT_ABGR8888, // DRM_FORMAT_RGBA8888, 32bpp, [31:0] R:G:B:A 8:8:8:8, unpacked
    PIXFMT_RGB_10L,  // no DRM_FORMAT, 48bpp, [47:0] X6R10-X6G10-X6B10, unpacked + paddingAtMsb
    PIXFMT_RGBA_10L, // no DRM_FORMAT, 64bpp, [63:0] X6A10-X6B10-X6G10-X6R10, unpacked + paddingAtMsb

    /* RGB bitpacked formats */
    PIXFMT_RGB332,      // DRM_FORMAT_RGB332,       8bpp, [ 7:0] R:G:B 3:3:2,        bitpacked
    PIXFMT_BGR233,      // DRM_FORMAT_BGR233,       8bpp, [ 7:0] B:G:R 2:3:3,        bitpacked
    PIXFMT_RGB565,      // DRM_FORMAT_RGB565,      16bpp, [15:0] R:G:B 5:6:5,        bitpacked
    PIXFMT_BGR565,      // DRM_FORMAT_BGR565,      16bpp, [15:0] B:G:R 5:6:5,        bitpacked
    PIXFMT_RGBA5551,    // DRM_FORMAT_RGBA5551,    16bpp, [15:0] R:G:B:A 5:5:5:1,    bitpacked
    PIXFMT_ABGR1555,    // DRM_FORMAT_ARGB1555,    16bpp, [15:0] A:B:G:R 1:5:5:5,    bitpacked
    PIXFMT_RGBA4444,    // DRM_FORMAT_RGBA4444,    16bpp, [15:0] R:G:B:A 4:4:4:4,    bitpacked
    PIXFMT_ABGR4444,    // DRM_FORMAT_ABGR4444,    16bpp, [15:0] A:B:G:R 4:4:4:4,    bitpacked
    PIXFMT_RGBA1010102, // DRM_FORMAT_RGBA1010102, 32bpp, [31:0] R:G:B:A 10:10:10:2, bitpacked
    PIXFMT_BGRA1010102, // DRM_FORMAT_BGRA1010102, 32bpp, [31:0] B:G:R:A 10:10:10:2, bitpacked
    PIXFMT_ARGB2101010, // DRM_FORMAT_ARGB2101010, 32bpp, [31:0] A:R:G:B 2:10:10:10, bitpacked
    PIXFMT_ABGR2101010, // DRM_FORMAT_ABGR2101010, 32bpp, [31:0] A:B:G:R 2:10:10:10, bitpacked

    /* RGB planar formats */
    PIXFMT_RGB888_P,  // no DRM_FORMAT, 24bpp
    PIXFMT_RGBA888_P, // no DRM_FORMAT, 32bpp
    PIXFMT_RGB_10LP,  // no DRM_FORMAT, 48bpp, [15:0] X6:R/G/B10, planar + unpacked + paddingAtMsb
    PIXFMT_RGBA_10LP, // no DRM_FORMAT, 64bpp, [15:0] X6:R/G/B/A10, planar + unpacked + paddingAtMsb


    /* YUV444 formats */
    PIXFMT_YUV444I_VU24, // DRM_FORMAT_VUY888, 24bpp, 1 plane: [23:0] V8-U8-Y8, unpacked
    PIXFMT_YUV444I_VU30, // DRM_FORMAT_VUY101010,   30bpp, 1 plane: [29:0] V10-U10-Y10,       bitpacked
    PIXFMT_YUV444I_XV30, // DRM_FORMAT_XVYU2101010, 32bpp, 1 plane: [31:0] X2-V10-Y10-U10,    bitpacked
    PIXFMT_YUV444I_10L, // no DRM_FORMAT,          48bpp, 1 plane: [47:0] X6V10-X6U10-X6Y10, unpacked + paddingAtMsb

    PIXFMT_YUV444P_YU24, // DRM_FORMAT_YUV444, 24bpp, 3 planes: Y8-U8-V8, unpacked
    PIXFMT_YUV444P_YV24, // DRM_FORMAT_YVU444, 24bpp, 3 planes: Y8-V8-U8, unpacked
    PIXFMT_YUV444P_10L, // no DRM_FORMAT,     48bpp, 3 planes: X6Y10-X6U10-X6V10, unpacked + paddingAtMsb

    PIXFMT_YUV444SP_NV24, // DRM_FORMAT_NV24, 24bpp, 2 planes: Y8-U8/V8,    unpacked
    PIXFMT_YUV444SP_NV42, // DRM_FORMAT_NV42, 24bpp, 2 planes: Y8-V8/U8,    unpacked
    PIXFMT_YUV444SP_NV30, // DRM_FORMAT_NV30, 30bpp, 2 planes: Y10-U10/V10, bitpacked
    PIXFMT_YUV444SP_10L, // no DRM_FORMAT,   48bpp, 2 planes: X6Y10-X6U10/X6V10, unpacked + paddingAtMsb

    /* YUV422 formats */
    PIXFMT_YUV422I_YUYV, // DRM_FORMAT_YUYV, 16bpp, 1 plane: [31:0] V8-Y8-U8-Y8, unpacked
    PIXFMT_YUV422I_YVYU, // DRM_FORMAT_YVYU, 16bpp, 1 plane: [31:0] U8-Y8-V8-Y8, unpacked
    PIXFMT_YUV422I_UYVY, // DRM_FORMAT_UYVY, 16bpp, 1 plane: [31:0] Y8-V8-Y8-U8, unpacked
    PIXFMT_YUV422I_VYUY, // DRM_FORMAT_VYUY, 16bpp, 1 plane: [31:0] Y8-U8-Y8-V8, unpacked
    PIXFMT_YUV422I_Y210, // DRM_FORMAT_Y210, 32bpp, 1 plane: [63:0] V10X6-Y10X6-U10X6-Y10X6, unpacked + paddingAtLsb
    PIXFMT_YUV422I_YUYV_10M = PIXFMT_YUV422I_Y210,
    PIXFMT_YUV422I_YVYU_10M, // no DRM_FORMAT, 32bpp, 1 palne: [63:0] U10X6-Y10X6-V10X6-Y10X6, unpacked + paddingAtLsb
    PIXFMT_YUV422I_UYVY_10M, // no DRM_FORMAT, 32bpp, 1 palne: [63:0] Y10X6-V10X6-Y10X6-U10X6, unpacked + paddingAtLsb
    PIXFMT_YUV422I_VYUY_10M, // no DRM_FORMAT, 32bpp, 1 palne: [63:0] Y10X6-U10X6-Y10X6-V10X6, unpacked + paddingAtLsb
    PIXFMT_YUV422I_Y212, // DRM_FORMAT_Y212, 32bpp, 1 plane: [63:0] V12X4-Y12X4-U12X4-Y12X4, unpacked + paddingAtLsb
    PIXFMT_YUV422I_YUYV_12M = PIXFMT_YUV422I_Y212,
    PIXFMT_YUV422I_Y216, // DRM_FORMAT_Y216, 32bpp, 1 plane: [63:0] V16-Y16-U16-Y16, unpacked
    PIXFMT_YUV422I_YUYV_16 = PIXFMT_YUV422I_Y216,

    PIXFMT_YUV422P_YU16, // DRM_FORMAT_YUV422, 16bpp, 3 planes: Y8-U8-V8, unpacked
    PIXFMT_YUV422P_YV16, // DRM_FORMAT_YVU422, 16bpp, 3 planes: Y8-V8-U8, unpacked
    PIXFMT_YUV422P_10L, // no DRM_FORMAT,     32bpp, 3 planes: X6Y10-X6U10-X6V10, unpacked + paddingAtMsb

    PIXFMT_YUV422SP_NV16, // DRM_FORMAT_NV16, 16bpp, 2 planes: Y8-U8/V8,    unpacked
    PIXFMT_YUV422SP_NV61, // DRM_FORMAT_NV61, 16bpp, 2 planes: Y8-V8/U8,    unpacked
    PIXFMT_YUV422SP_NV20, // DRM_FORMAT_NV20, 20bpp, 2 planes: Y10-U10/V10, unpacked
    PIXFMT_YUV422SP_10L, // no DRM_FORMAT,   32bpp, 2 planes: X6Y10-X6U10/X6V10, unpacked + paddingAtMsb

    /* YUV420 formats */
    PIXFMT_YUV420I_LEGACY, // no DRM_FORMAT,   12bpp, 1 plane: U8-Y8-Y8...;V8-Y8-Y8..., unpacked

    PIXFMT_YUV420P_YU12,   // DRM_FORMAT_YUV420, 12bpp, 3 planes: Y8-U8-V8, unpacked
    PIXFMT_YUV420P_YV12,   // DRM_FORMAT_YVU420, 12bpp, 3 planes: Y8-V8-U8, unpacked
    PIXFMT_YUV420P_10L, // no DRM_FORMAT,     24bpp, 3 planes: X6Y10-X6U10-X6V10, unpacked + paddingAtMsb

    PIXFMT_YUV420SP_NV12, // DRM_FORMAT_NV12, 12bpp, 2 planes: Y8-U8/V8,    unpacked
    PIXFMT_YUV420SP_NV21, // DRM_FORMAT_NV21, 12bpp, 2 planes: Y8-V8/U8,    unpacked
    PIXFMT_YUV420SP_NV15, // DRM_FORMAT_NV15, 15bpp, 2 planes: Y10-U10/V10, unpacked
    PIXFMT_YUV420SP_10L, // no DRM_FORMAT,   24bpp, 2 planes: X6Y10-X6U10/X6V10, unpacked + paddingAtMsb

    /* YUV411 formats */
    PIXFMT_YUV411P_YU11, // DRM_FORMAT_YUV411, 12bpp, 3 planes: Y8-U8-V8, unpacked
    PIXFMT_YUV411P_YV11, // DRM_FORMAT_YVU411, 12bpp, 3 planes: Y8-V8-U8, unpacked

    /* YUV410 formats */
    PIXFMT_YUV410P_YUV9, // DRM_FORMAT_YUV410, 9bpp, 3 planes: Y8-U8-V8, unpacked
    PIXFMT_YUV410P_YVU9, // DRM_FORMAT_YVU410, 9bpp, 3 planes: Y8-V8-U8, unpacked

    /* YUV400 luma only formats */
    PIXFMT_YUV400_R1, // DRM_FORMAT_R1,   1bpp, [7:0] R0:R1:R2:R3:R4:R5:R6:R7 1:1:1:1:1:1:1:1, bitpacked
    PIXFMT_YUV400_R2,    // DRM_FORMAT_R2,   2bpp, [7:0] R0:R1:R2:R3 2:2:2:2, bitpacked
    PIXFMT_YUV400_R4,    // DRM_FORMAT_R4,   4bpp, [7:0] R0:R1 4:4, bitpacked
    PIXFMT_YUV400_R8,    // DRM_FORMAT_R8,   8bpp, unpacked
    PIXFMT_YUV400_R10,   // DRM_FORMAT_R10, 16bpp, [15:0] X:R 6:10, unpacked + paddingAtMsb
    PIXFMT_YUV400_R12,   // DRM_FORMAT_R12, 16bpp, [15:0] X:R 4:12, unpacked + paddingAtMsb
    PIXFMT_YUV400_R16,   // DRM_FORMAT_R16, 16bpp, unpacked
    PIXFMT_YUV400_Y10BP, // 10bpp, bit-packed

    /* YUV044 chroma only formats */
    PIXFMT_YUV044_UV88, // DRM_FORMAT_GR88, 16bpp, 1 plane: [15:0] V8-U8, unpacked
    PIXFMT_YUV044_VU88, // DRM_FORMAT_RG88, 16bpp, 1 plane: [15:0] U8-V8, unpacked

    /* Reserved for maximum value */
    PIXFMT_NB_COUNT
} pixfmt_e;

/**
 * Base format type enumeration
 */
typedef enum pixfmt_type {
    PIXFMT_TYPE_UNKNOWN = -1,
    PIXFMT_TYPE_YUV     = 0,
    PIXFMT_TYPE_RGB     = 1,
    PIXFMT_TYPE_MAX
} pixfmt_type_e;

typedef enum pixfmt_bit_align {
    PIXFMT_BITALIGN_UNKNOWN = -1,
    PIXFMT_UNPACKED = 0, /* unpacked, valid data at full byte/word: VU24(V8:U8:Y8), BGR888(R8:G8:B8) */
    PIXFMT_LSB_ALIGN,    /* unpacked, valid data at LSB word: 444I_10L(X6V10:X6U10:X6Y10) */
    PIXFMT_MSB_ALIGN,    /* unpacked, valid data at MSB word: Y210(V10X6:Y10X6:U10X6:Y10X6) */
    PIXFMT_BIT_PACKED, /* bit-packed by channel, no padding: RGB565(R5:G6:B5), ABGR2101010(A2:B10:G10:R10) */
    PIXFMT_PIXEL_PACKED, /* bit-packed by pixel, with padding at MSB: XV30(X2:V10:Y10:U10) */
    // PIXFMT_PIXEL_PACKED_MSB, /* RESERVED. bit-packed by pixel, with padding at LSB */
    PIXFMT_LSB_PACKED, /* RESERVED. like: (V2Y2U2Y2:V8:Y8:U8:Y8) */
} pixfmt_bit_align_e;

/**
 * @brief: Check whether the bit alignment describes a bit-packed format
 */
static inline bool pixfmt_is_bitpacked(pixfmt_bit_align_e bit_align)
{
    return bit_align == PIXFMT_BIT_PACKED || bit_align == PIXFMT_PIXEL_PACKED ||
           bit_align == PIXFMT_LSB_PACKED;
}

/**
 * Format description structure
 */
typedef struct pixfmt_attr {
    pixfmt_e fmt_id;

    pixfmt_type_e base_type;
    union {
        const pixfmt_yuv_desc_t *yuv;
        const pixfmt_rgb_desc_t *rgb;
    } desc;

    pixfmt_bit_align_e bit_align; // bit packing / alignment layout of the pixel data

    uint8_t bpp;                  // bits-per-pixe;
    uint8_t depth;                // bit-depth of the main channel (Y/G)
    uint8_t nb_comps;             // number of components (channels)

    const char *full_name;        // not NULL
    const char *short_name;       // not NULL
    const char *alias;            // might be NULL, split by ','
} pixfmt_attr_t;

extern const pixfmt_attr_t g_pixfmt_attr_table[PIXFMT_NB_COUNT];

#ifdef __cplusplus
extern "C" {
#endif

extern const char         *pixfmt_get_extern_str(pixfmt_e fmt);
extern const char         *pixfmt_get_bit_align_str(pixfmt_bit_align_e bit_align);
extern const char         *pixfmt_get_yuv_layout_str(pixfmt_yuv_layout_e layout);
extern pixfmt_yuv_layout_e pixfmt_get_yuv_layout(pixfmt_e fmt);

/* ========== Format query functions ========== */
extern const pixfmt_attr_t *pixfmt_get_attr(pixfmt_e fmt);
extern const pixfmt_attr_t *pixfmt_get_attr_by_name(const char *name);

/* ========== General information retrieval ========== */
extern const char *pixfmt_full_name(pixfmt_e fmt);
extern const char *pixfmt_short_name(pixfmt_e fmt);
extern const char *pixfmt_alias(pixfmt_e fmt);
extern const char *pixfmt_exten_str(pixfmt_e fmt);
extern int         pixfmt_bpp(pixfmt_e fmt);
extern int         pixfmt_depth(pixfmt_e fmt);
extern int         pixfmt_nb_comps(pixfmt_e fmt);
extern int         pixfmt_nb_planes(pixfmt_e fmt);
extern float       pixfmt_pitch_ratio(pixfmt_e fmt);
extern float       pixfmt_framesize_ratio(pixfmt_e fmt);
extern int         pixfmt_framesize(pixfmt_e fmt, int w, int h, int ws, int hs);

/* ========== YUV specific functions ========== */
extern bool pixfmt_is_yuv(pixfmt_e fmt);
extern bool pixfmt_is_yuv444(pixfmt_e fmt);
extern bool pixfmt_is_yuv422(pixfmt_e fmt);
extern bool pixfmt_is_yuv420(pixfmt_e fmt);
extern bool pixfmt_is_uv_order(pixfmt_e fmt);
extern int  pixfmt_get_chroma_subsampling(pixfmt_e fmt, int *h_sub, int *v_sub);

/* ========== RGB specific functions ========== */
extern bool pixfmt_is_rgb(pixfmt_e fmt);
extern bool pixfmt_is_bgr_order(pixfmt_e fmt);
extern bool pixfmt_has_alpha(pixfmt_e fmt);
extern bool pixfmt_is_alpha_at_msb(pixfmt_e fmt);
extern int  pixfmt_get_channel_bits(pixfmt_e fmt, uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a);

extern void pixfmt_dump_attr(const pixfmt_attr_t *attr);

/* ========== Conversion capability query ========== */
extern pixfmt_e pixfmt_init_common_fmt_rgb(int depth, bool need_alpha);
extern pixfmt_e pixfmt_init_common_fmt_yuv(
    int depth, pixfmt_yuv_layout_e layout, pixfmt_yuv_sampling_e sampling);
extern pixfmt_e pixfmt_get_common_fmt(pixfmt_e src_fmt, pixfmt_yuv_layout_e target_layout, bool need_alpha);
extern pixfmt_e pixfmt_get_def_planar(pixfmt_e fmt, int depth);
extern pixfmt_e pixfmt_default_dst_fmt(pixfmt_e fmt);
// extern pixfmt_e *pixfmt_get_supported_input_fmts(int *count);
// extern pixfmt_e *pixfmt_get_supported_output_fmts(int *count);

/* ========== FourCC mapping ========== */
typedef enum pixfmt_fourcc_kind {
    PIXFMT_FOURCC_DRM  = 0,
    PIXFMT_FOURCC_V4L2 = 1,
} pixfmt_fourcc_kind_e;
extern pixfmt_e pixfmt_from_fourcc(uint32_t fourcc, pixfmt_fourcc_kind_e kind);
extern uint32_t pixfmt_to_fourcc(pixfmt_e fmt, pixfmt_fourcc_kind_e kind);

#ifdef __cplusplus
}
#endif

#endif
