/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @brief:     YUV format descriptor and related helper functions
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-16
 */

#ifndef _PIXFMT_YUV_H_
#define _PIXFMT_YUV_H_

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define PIXFMT_YUV444_SAMPLE_RATIO_VER 1
#define PIXFMT_YUV444_SAMPLE_RATIO_HOR 1
#define PIXFMT_YUV422_SAMPLE_RATIO_VER 1
#define PIXFMT_YUV422_SAMPLE_RATIO_HOR 2
#define PIXFMT_YUV420_SAMPLE_RATIO_VER 2
#define PIXFMT_YUV420_SAMPLE_RATIO_HOR 2
#define PIXFMT_YUV440_SAMPLE_RATIO_VER 2
#define PIXFMT_YUV440_SAMPLE_RATIO_HOR 1
#define PIXFMT_YUV411_SAMPLE_RATIO_VER 1
#define PIXFMT_YUV411_SAMPLE_RATIO_HOR 4
#define PIXFMT_YUV410_SAMPLE_RATIO_VER 4
#define PIXFMT_YUV410_SAMPLE_RATIO_HOR 4
#define PIXFMT_YUV400_SAMPLE_RATIO_VER 0
#define PIXFMT_YUV400_SAMPLE_RATIO_HOR 0
#define PIXFMT_YUV044_SAMPLE_RATIO_VER 1
#define PIXFMT_YUV044_SAMPLE_RATIO_HOR 1

/**
 * YUV sampling format enumeration
 */
typedef enum pixfmt_yuv_sampling {
    PIXFMT_YUV_SAMPLING_444 = 0, // No subsampling
    PIXFMT_YUV_SAMPLING_422 = 1, // Chroma vertical/horizontal sample ratio: x1/x2
    PIXFMT_YUV_SAMPLING_420 = 2, // Chroma vertical/horizontal sample ratio: x2/x2
    PIXFMT_YUV_SAMPLING_440 = 3, // Chroma vertical/horizontal sample ratio: x2/x1
    PIXFMT_YUV_SAMPLING_411 = 4, // Chroma vertical/horizontal sample ratio: x1/x4
    PIXFMT_YUV_SAMPLING_410 = 5, // Chroma vertical/horizontal sample ratio: x4/x4
    PIXFMT_YUV_SAMPLING_400 = 6, // Luma only
    PIXFMT_YUV_SAMPLING_044 = 7, // Chroma only
} pixfmt_yuv_sampling_e;

/**
 * YUV component order from LSB to MSB (low address to high address in memory)
 */
typedef enum pixfmt_yuv_order {
    PIXFMT_YUV_ORDER_YUV = 0,
    PIXFMT_YUV_ORDER_YVU,
    PIXFMT_YUV_ORDER_UYV,
    PIXFMT_YUV_ORDER_VYU,
    PIXFMT_YUV_ORDER_YUYV,
    PIXFMT_YUV_ORDER_YVYU,
    PIXFMT_YUV_ORDER_UYVY,
    PIXFMT_YUV_ORDER_VYUY,
} pixfmt_yuv_order_e;

/**
 * YUV layout enumeration
 */
typedef enum pixfmt_yuv_layout {
    PIXFMT_YUV_LAYOUT_UNKNOWN     = 0,
    PIXFMT_YUV_LAYOUT_INTERLEAVED = 1,
    PIXFMT_YUV_LAYOUT_SEMIPLANAR  = 2,
    PIXFMT_YUV_LAYOUT_PLANAR      = 3,
} pixfmt_yuv_layout_e;

/**
 * YUV format description structure
 */
typedef struct pixfmt_yuv_desc {
    pixfmt_yuv_sampling_e sampling;
    pixfmt_yuv_layout_e   layout;
    pixfmt_yuv_order_e    order; // always form LSB to MSB

    uint8_t uv_sample_ratio_ver;
    uint8_t uv_sample_ratio_hor;

    bool is_line_variant; // true if the component packing varies per line
} pixfmt_yuv_desc_t;

/**
 * YUV predefined format descriptors
 */
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv444i;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv444p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv444sp;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvu444p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvu444sp;
extern const pixfmt_yuv_desc_t g_yuv_desc_uyv444i;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuyv422i;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvyu422i;
extern const pixfmt_yuv_desc_t g_yuv_desc_uyvy422i;
extern const pixfmt_yuv_desc_t g_yuv_desc_vyuy422i;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv422p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv422sp;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvu422p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvu422sp;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv420p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv420sp;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv420i_legacy;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvu420p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvu420sp;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv410p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvu410p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv411p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yvu411p;
extern const pixfmt_yuv_desc_t g_yuv_desc_yuv400;
extern const pixfmt_yuv_desc_t g_yuv_desc_uv044;
extern const pixfmt_yuv_desc_t g_yuv_desc_vu044;

/* forward declaration */
struct pixfmt_attr;

#ifdef __cplusplus
extern "C" {
#endif


/** YUV format name strings */
extern const char *pixfmt_yuv_sampling_name(pixfmt_yuv_sampling_e sampling);
extern const char *pixfmt_yuv_order_name(pixfmt_yuv_order_e order);

/** YUV format information query functions */
extern bool pixfmt_yuv_desc_is_valid(const pixfmt_yuv_desc_t *desc);
extern bool pixfmt_yuv_desc_is_yuv_order(const pixfmt_yuv_desc_t *desc);
extern bool pixfmt_yuv_desc_is_line_variant(const pixfmt_yuv_desc_t *desc);

extern int pixfmt_yuv_desc_get_chroma_subsampling(const pixfmt_yuv_desc_t *desc, int *h_sub, int *v_sub);

/** YUV format calculation helper functions */
extern int pixfmt_yuv_get_min_align_width(const struct pixfmt_attr *attr, int wid, int *retAlign);
extern int pixfmt_yuv_get_min_align_height(const struct pixfmt_attr *attr, int hgt, int *retAlign);
extern int pixfmt_yuv_get_min_pitches(const struct pixfmt_attr *attr, int wid, int *retPitchesx3);
extern size_t pixfmt_yuv_get_framesize(
    const struct pixfmt_attr *attr, int w, int h, int rowpitch, size_t *retPlaneSizesx3);

extern size_t pixfmt_yuv_desc_calc_framesize(const pixfmt_yuv_desc_t *desc, int w, int h, int stride);
extern size_t pixfmt_yuv_desc_calc_planesize(
    const pixfmt_yuv_desc_t *desc, int plane_idx, int w, int h, int stride);

/** YUV format comparison function */
extern bool pixfmt_yuv_desc_equal(const pixfmt_yuv_desc_t *desc1, const pixfmt_yuv_desc_t *desc2);

/** YUV format information print function (for debugging) */
extern void pixfmt_yuv_dump_desc(const pixfmt_yuv_desc_t *desc);

#ifdef __cplusplus
}
#endif

#endif /* _PIXFMT_YUV_H_ */
