/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @brief:     pixfmt unit test
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-17
 */

#include "pixfmt.h"
#include "pixfmt_cvt.h"
#include "pixfmt_csc.h"
#include "verify_com.h"
#include "test_pixfmt_common.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int g_test_passed = 0;
int g_test_failed = 0;

static void test_pixfmt_check_invalid(void)
{
    printf("\n=== Test: PIXFMT_INVALID ===\n");

    TEST_ASSERT(PIXFMT_INVALID == -1, "PIXFMT_INVALID should be -1");

    const pixfmt_attr_t *attr = pixfmt_get_attr(PIXFMT_INVALID);
    TEST_ASSERT(attr == NULL, "pixfmt_get_attr(PIXFMT_INVALID) should return NULL");

    TEST_ASSERT(pixfmt_bpp(PIXFMT_INVALID) == 0, "pixfmt_bpp(PIXFMT_INVALID) should return 0");
    TEST_ASSERT(pixfmt_depth(PIXFMT_INVALID) == 0, "pixfmt_depth(PIXFMT_INVALID) should return 0");
    TEST_ASSERT(pixfmt_nb_comps(PIXFMT_INVALID) == 0,
                "pixfmt_nb_comps(PIXFMT_INVALID) should return 0");
    TEST_ASSERT(pixfmt_nb_planes(PIXFMT_INVALID) == 0,
                "pixfmt_nb_planes(PIXFMT_INVALID) should return 0");
}

static void test_pixfmt_attr_by_name(void)
{
    printf("\n=== Test: Get Format by Name ===\n");

    for (int i = 0; i < PIXFMT_NB_COUNT; i++) {
        const pixfmt_attr_t *attr = pixfmt_get_attr((pixfmt_e)i);
        TEST_ASSERT(attr != NULL, "the attr of pixfmt %#02d should not be NULL!", i);
        TEST_ASSERT(attr == pixfmt_get_attr_by_name(attr->full_name),
                    "the attr get by full_name of pixfmt %#02d should be %p", i, attr);
        TEST_ASSERT(attr == pixfmt_get_attr_by_name(attr->short_name),
                    "the attr get by short_name of pixfmt %#02d should be %p", i, attr);
        TEST_ASSERT(attr->fmt_id == i, "the attr of pixfmt %#02d should have fmt_id %#02d", i, attr->fmt_id);
    }

    const pixfmt_attr_t *attr = pixfmt_get_attr_by_name("nonexistent");
    TEST_ASSERT(attr == NULL, "pixfmt_get_attr_by_name('nonexistent') should return NULL");
}

static void test_pixfmt_all_formats_registered(bool dump_attr)
{
    printf("\n=== Test: All Formats Registered ===\n");

    TEST_ASSERT(ARRAY_SIZE(g_pixfmt_attr_table) == PIXFMT_NB_COUNT,
                "Number of formats registered should match!");

    for (int i = 0; i < PIXFMT_NB_COUNT; i++) {
        const pixfmt_attr_t *attr = pixfmt_get_attr((pixfmt_e)i);
        TEST_ASSERT(attr != NULL, "Format index %d registered", i);
        if (attr) {
            TEST_ASSERT(attr->fmt_id == i, "Format ID %d match index %d", attr->fmt_id, i);
        }
        if (dump_attr)
            pixfmt_dump_attr(attr);
    }
}

static void test_get_common_fmt()
{
    // rgb formats
    for (int i = 0; i <= PIXFMT_ABGR8888; i++) {
        TEST_ASSERT(pixfmt_get_common_fmt(i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) == PIXFMT_RGB888,
                    "base fmt of %02d (without alpha) shoudble be RGB24", i);
        TEST_ASSERT(pixfmt_get_common_fmt(i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, true) == PIXFMT_RGBA8888,
                    "base fmt of %02d (with alpha) shoudble be RGBA32", i);
    }
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_RGB_10L, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_RGB_10L,
                "base fmt of %02d (without alpha) shoudble be RGB24", PIXFMT_RGB_10L);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_RGB_10L, PIXFMT_YUV_LAYOUT_INTERLEAVED, true) == PIXFMT_RGBA_10L,
                "base fmt of %02d (with alpha) shoudble be RGBA32", PIXFMT_RGB_10L);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_RGBA_10L, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_RGB_10L,
                "base fmt of %02d (without alpha) shoudble be RGB24", PIXFMT_RGBA_10L);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_RGBA_10L, PIXFMT_YUV_LAYOUT_INTERLEAVED, true) == PIXFMT_RGBA_10L,
                "base fmt of %02d (with alpha) shoudble be RGBA32", PIXFMT_RGBA_10L);
    for (int i = PIXFMT_RGB332; i <= PIXFMT_ABGR4444; i++) {
        TEST_ASSERT(pixfmt_get_common_fmt(i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_RGB888,
                    "base fmt of %02d (without alpha) shoudble be RGB24", i);
        TEST_ASSERT(pixfmt_get_common_fmt(i, PIXFMT_YUV_LAYOUT_INTERLEAVED, true) == PIXFMT_RGBA8888,
                    "base fmt of %02d (with alpha) shoudble be RGBA32", i);
    }
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_RGBA1010102, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_RGB_10L,
                "base fmt of %02d (without alpha) shoudble be RGB24", PIXFMT_RGBA1010102);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_RGBA1010102, PIXFMT_YUV_LAYOUT_INTERLEAVED, true) == PIXFMT_RGBA_10L,
                "base fmt of %02d (with alpha) shoudble be RGBA32", PIXFMT_RGBA1010102);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_ABGR2101010, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_RGB_10L,
                "base fmt of %02d (without alpha) shoudble be RGB24", PIXFMT_ABGR2101010);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_ABGR2101010, PIXFMT_YUV_LAYOUT_INTERLEAVED, true) == PIXFMT_RGBA_10L,
                "base fmt of %02d (with alpha) shoudble be RGBA32", PIXFMT_ABGR2101010);

    // yuv444 formats
    for (int i = PIXFMT_YUV444I_VU24; i <= PIXFMT_YUV444SP_10L; i++) {
        const pixfmt_attr_t *attr = pixfmt_get_attr((pixfmt_e)i);

        if (attr->depth <= 8) {
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) ==
                            PIXFMT_YUV444I_VU24,
                        "base fmt of %02d (I) shoudble be YUV444I_VU24", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV444P_YU24,
                        "base fmt of %02d (P) shoudble be YUV444P_YU24", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) ==
                            PIXFMT_YUV444SP_NV24,
                        "base fmt of %02d (SP) shoudble be YUV444SP_NV24", i);
        }
        else if (attr->depth == 10) {
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) ==
                            PIXFMT_YUV444I_10L,
                        "base fmt of %02d (I) shoudble be YUV444I_10LSB", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV444P_10L,
                        "base fmt of %02d (P) shoudble be YUV444P_10LSB", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) ==
                            PIXFMT_YUV444SP_10L,
                        "base fmt of %02d (SP) shoudble be YUV444SP_10LSB", i);
        }
    }

    // yuv422 formats
    for (int i = PIXFMT_YUV422I_YUYV; i <= PIXFMT_YUV422SP_10L; i++) {
        const pixfmt_attr_t *attr = pixfmt_get_attr((pixfmt_e)i);

        if (attr->depth <= 8) {
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) ==
                            PIXFMT_YUV422I_YUYV,
                        "base fmt of %02d (I) shoudble be YUV422I_YUYV", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV422P_YU16,
                        "base fmt of %02d (P) shoudble be YUV422P_YU16", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) ==
                            PIXFMT_YUV422SP_NV16,
                        "base fmt of %02d (SP) shoudble be YUV422SP_NV16", i);
        }
        else if (attr->depth == 10) {
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) ==
                            PIXFMT_YUV422I_Y210,
                        "base fmt of %02d (I) shoudble be YUV422I_Y210", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV422P_10L,
                        "base fmt of %02d (P) shoudble be YUV422P_10LSB", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) ==
                            PIXFMT_YUV422SP_10L,
                        "base fmt of %02d (SP) shoudble be YUV422SP_10LSB", i);
        }
    }

    // yuv420 formats
    for (int i = PIXFMT_YUV420P_YU12; i <= PIXFMT_YUV420SP_10L; i++) {
        const pixfmt_attr_t *attr = pixfmt_get_attr((pixfmt_e)i);

        if (attr->depth <= 8) {
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_INVALID,
                        "base fmt of %02d (I) shoudble be INVALID", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV420P_YU12,
                        "base fmt of %02d (P) shoudble be YUV420P_YU12", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) ==
                            PIXFMT_YUV420SP_NV12,
                        "base fmt of %02d (SP) shoudble be YUV420SP_NV12", i);
        }
        else if (attr->depth == 10) {
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_INVALID,
                        "base fmt of %02d (I) shoudble be INVALID", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV420P_10L,
                        "base fmt of %02d (P) shoudble be YUV420P_10LSB", i);
            TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) ==
                            PIXFMT_YUV420SP_10L,
                        "base fmt of %02d (SP) shoudble be YUV420SP_10LSB", i);
        }
    }

    // yuv411 formats
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV411P_YU11, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_INVALID,
                "base fmt of %02d (I) shoudble be INVALID", PIXFMT_YUV411P_YU11);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV411P_YU11, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV411P_YU11,
                "base fmt of %02d (P) shoudble be YUV411P_YU11", PIXFMT_YUV411P_YU11);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV411P_YU11, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) == PIXFMT_INVALID,
                "base fmt of %02d (SP) shoudble be INVALID", PIXFMT_YUV411P_YU11);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV411P_YV11, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_INVALID,
                "base fmt of %02d (I) shoudble be INVALID", PIXFMT_YUV411P_YV11);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV411P_YV11, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV411P_YU11,
                "base fmt of %02d (P) shoudble be YUV411P_YU11", PIXFMT_YUV411P_YV11);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV411P_YV11, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) == PIXFMT_INVALID,
                "base fmt of %02d (SP) shoudble be INVALID", PIXFMT_YUV411P_YV11);

    // yuv410 formats
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV410P_YUV9, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_INVALID,
                "base fmt of %02d (I) shoudble be INVALID", PIXFMT_YUV410P_YUV9);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV410P_YUV9, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV410P_YUV9,
                "base fmt of %02d (P) shoudble be YUV410P_YUV9", PIXFMT_YUV410P_YUV9);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV410P_YUV9, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) == PIXFMT_INVALID,
                "base fmt of %02d (SP) shoudble be INVALID", PIXFMT_YUV410P_YUV9);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV410P_YVU9, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_INVALID,
                "base fmt of %02d (I) shoudble be INVALID", PIXFMT_YUV410P_YVU9);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV410P_YVU9, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV410P_YUV9,
                "base fmt of %02d (P) shoudble be YUV410P_YUV9", PIXFMT_YUV410P_YVU9);
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV410P_YVU9, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) == PIXFMT_INVALID,
                "base fmt of %02d (SP) shoudble be INVALID", PIXFMT_YUV410P_YVU9);

    // yuv400 formats
    for (int i = PIXFMT_YUV400_R1; i <= PIXFMT_YUV400_R4; i++) {
        TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == PIXFMT_YUV400_R8,
                    "base fmt of %02d (I) shoudble be INVALID", i);
        TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_PLANAR, false) == PIXFMT_YUV400_R8,
                    "base fmt of %02d (P) shoudble be YUV400_R8", i);
        TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) == PIXFMT_YUV400_R8,
                    "base fmt of %02d (SP) shoudble be INVALID", i);
    }
    for (int i = PIXFMT_YUV400_R8; i <= PIXFMT_YUV400_R16; i++) {
        TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) == (pixfmt_e)i,
                    "base fmt of %02d (I) shoudble be INVALID", i);
        TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_PLANAR, false) == (pixfmt_e)i,
                    "base fmt of %02d (P) shoudble be itself", i);
        TEST_ASSERT(pixfmt_get_common_fmt((pixfmt_e)i, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) == (pixfmt_e)i,
                    "base fmt of %02d (SP) shoudble be INVALID", i);
    }

    // YUV 422 10bit interleaved line variants
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV422I_YVYU_10M, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) ==
                    PIXFMT_YUV422I_Y210,
                "base fmt of YVYU_10M (I) should be Y210");
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV422I_UYVY_10M, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) ==
                    PIXFMT_YUV422I_Y210,
                "base fmt of UYVY_10M (I) should be Y210");
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV422I_VYUY_10M, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) ==
                    PIXFMT_YUV422I_Y210,
                "base fmt of VYUY_10M (I) should be Y210");

    // YUV 420 legacy interleaved
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV420I_LEGACY, PIXFMT_YUV_LAYOUT_INTERLEAVED, false) ==
                    PIXFMT_INVALID,
                "base fmt of YUV420I_LEGACY (I) should be INVALID");
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV420I_LEGACY, PIXFMT_YUV_LAYOUT_PLANAR, false) ==
                    PIXFMT_YUV420P_YU12,
                "base fmt of YUV420I_LEGACY (P) should be YU12");
    TEST_ASSERT(pixfmt_get_common_fmt(PIXFMT_YUV420I_LEGACY, PIXFMT_YUV_LAYOUT_SEMIPLANAR, false) ==
                    PIXFMT_YUV420SP_NV12,
                "base fmt of YUV420I_LEGACY (SP) should be NV12");
}

/* ============ helpers for frame layout tests ============ */
static void init_test_frame(pixfmt_frame_t *f, pixfmt_e fmt, uint32_t w, uint32_t h, pixfmt_layout_type_e layout)
{
    memset(f, 0, sizeof(*f));
    f->fmt         = fmt;
    f->wid         = w;
    f->hgt         = h;
    f->layout_type = layout;
    f->bos[0].fd   = -1;
    f->bos[1].fd   = -1;
}

static void test_pixfmt_layout_desc(void)
{
    printf("\n=== Test: Layout & Descriptor Consistency ===\n");

    TEST_ASSERT(pixfmt_get_yuv_layout(PIXFMT_YUV420SP_NV12) == PIXFMT_YUV_LAYOUT_SEMIPLANAR,
                "NV12 layout should be semiplanar");
    TEST_ASSERT(pixfmt_get_yuv_layout(PIXFMT_YUV420P_YU12) == PIXFMT_YUV_LAYOUT_PLANAR,
                "YU12 layout should be planar");
    TEST_ASSERT(pixfmt_get_yuv_layout(PIXFMT_YUV422I_YUYV) == PIXFMT_YUV_LAYOUT_INTERLEAVED,
                "YUYV layout should be interleaved");
    TEST_ASSERT(pixfmt_get_yuv_layout(PIXFMT_YUV422I_YVYU_10M) == PIXFMT_YUV_LAYOUT_INTERLEAVED,
                "YVYU_10M layout should be interleaved");
    TEST_ASSERT(pixfmt_get_yuv_layout(PIXFMT_YUV420I_LEGACY) == PIXFMT_YUV_LAYOUT_INTERLEAVED,
                "YUV420I_LEGACY layout should be interleaved");
    TEST_ASSERT(pixfmt_get_yuv_layout(PIXFMT_RGB888) == PIXFMT_YUV_LAYOUT_UNKNOWN,
                "RGB format has no YUV layout");

    TEST_ASSERT(pixfmt_yuv_desc_is_line_variant(pixfmt_get_attr(PIXFMT_YUV422I_YVYU_10M)->desc.yuv),
                "YVYU_10M desc is line variant");
    TEST_ASSERT(pixfmt_yuv_desc_is_line_variant(pixfmt_get_attr(PIXFMT_YUV422I_UYVY_10M)->desc.yuv),
                "UYVY_10M desc is line variant");
    TEST_ASSERT(pixfmt_yuv_desc_is_line_variant(pixfmt_get_attr(PIXFMT_YUV422I_VYUY_10M)->desc.yuv),
                "VYUY_10M desc is line variant");
    TEST_ASSERT(pixfmt_yuv_desc_is_line_variant(pixfmt_get_attr(PIXFMT_YUV420I_LEGACY)->desc.yuv),
                "YUV420I_LEGACY desc is line variant");
    TEST_ASSERT(!pixfmt_yuv_desc_is_line_variant(pixfmt_get_attr(PIXFMT_YUV422I_YVYU)->desc.yuv),
                "YVYU 8bit desc is not line variant");
    TEST_ASSERT(!pixfmt_yuv_desc_is_line_variant(pixfmt_get_attr(PIXFMT_YUV422I_Y210)->desc.yuv),
                "Y210 desc is not line variant");
    TEST_ASSERT(!pixfmt_yuv_desc_is_line_variant(pixfmt_get_attr(PIXFMT_YUV420P_YU12)->desc.yuv),
                "YU12 desc is not line variant");

    for (int i = PIXFMT_YUV444I_VU24; i <= PIXFMT_YUV044_VU88; i++) {
        const pixfmt_attr_t *attr = pixfmt_get_attr((pixfmt_e)i);
        TEST_ASSERT(attr != NULL && attr->desc.yuv != NULL, "YUV format %d has descriptor", i);
        if (attr && attr->desc.yuv) {
            TEST_ASSERT(attr->desc.yuv->layout != PIXFMT_YUV_LAYOUT_UNKNOWN,
                        "%s desc layout should be valid", pixfmt_short_name((pixfmt_e)i));
            TEST_ASSERT(pixfmt_yuv_desc_is_valid(attr->desc.yuv), "%s desc should be valid",
                        pixfmt_short_name((pixfmt_e)i));
            TEST_ASSERT(attr->full_name != NULL && attr->short_name != NULL,
                        "%s has full_name and short_name", pixfmt_short_name((pixfmt_e)i));
            TEST_ASSERT(attr->fmt_id == i, "%s fmt_id matches enum value", pixfmt_short_name((pixfmt_e)i));
        }
        TEST_ASSERT(pixfmt_is_layout_supported((pixfmt_e)i, PIXFMT_LAYOUT_TYPE_RASTER),
                    "%s supports raster layout", pixfmt_short_name((pixfmt_e)i));
        TEST_ASSERT(pixfmt_is_layout_supported((pixfmt_e)i, PIXFMT_LAYOUT_TYPE_FBC),
                    "%s supports fbc layout", pixfmt_short_name((pixfmt_e)i));
    }

    for (int i = PIXFMT_RGB888; i <= PIXFMT_RGBA_10LP; i++) {
        const pixfmt_attr_t *attr          = pixfmt_get_attr((pixfmt_e)i);
        const bool           expect_planar = (i >= PIXFMT_RGB888_P && i <= PIXFMT_RGBA_10LP);
        TEST_ASSERT(attr != NULL && attr->desc.rgb != NULL, "RGB format %d has descriptor", i);
        if (attr && attr->desc.rgb) {
            TEST_ASSERT(attr->desc.rgb->is_planar == expect_planar, "%s planar flag mismatch",
                        pixfmt_short_name((pixfmt_e)i));
            TEST_ASSERT(attr->full_name != NULL && attr->short_name != NULL,
                        "%s has full_name and short_name", pixfmt_short_name((pixfmt_e)i));
        }
        int expect_planes = expect_planar ? attr->nb_comps : 1;
        TEST_ASSERT(pixfmt_nb_planes((pixfmt_e)i) == expect_planes, "%s should have %d planes",
                    pixfmt_short_name((pixfmt_e)i), expect_planes);
        TEST_ASSERT(pixfmt_is_layout_supported((pixfmt_e)i, PIXFMT_LAYOUT_TYPE_RASTER),
                    "%s supports raster layout", pixfmt_short_name((pixfmt_e)i));
        TEST_ASSERT(!pixfmt_is_layout_supported((pixfmt_e)i, PIXFMT_LAYOUT_TYPE_TILE),
                    "%s does not support tile layout", pixfmt_short_name((pixfmt_e)i));
        TEST_ASSERT(!pixfmt_is_layout_supported((pixfmt_e)i, PIXFMT_LAYOUT_TYPE_FBC),
                    "%s does not support fbc layout", pixfmt_short_name((pixfmt_e)i));
    }

    TEST_ASSERT(pixfmt_is_layout_supported(PIXFMT_YUV420SP_NV12, PIXFMT_LAYOUT_TYPE_TILE),
                "NV12 supports tile layout");
    TEST_ASSERT(!pixfmt_is_layout_supported(PIXFMT_YUV420P_YU12, PIXFMT_LAYOUT_TYPE_TILE),
                "YU12 does not support tile layout");
    TEST_ASSERT(!pixfmt_is_layout_supported(PIXFMT_YUV422I_YUYV, PIXFMT_LAYOUT_TYPE_TILE),
                "YUYV does not support tile layout");
    TEST_ASSERT(pixfmt_is_layout_supported(PIXFMT_YUV444SP_NV24, PIXFMT_LAYOUT_TYPE_TILE),
                "NV24 supports tile layout");
    TEST_ASSERT(pixfmt_is_layout_supported(PIXFMT_YUV444SP_NV30, PIXFMT_LAYOUT_TYPE_TILE),
                "NV30 supports tile layout");
    TEST_ASSERT(pixfmt_is_layout_supported(PIXFMT_YUV422SP_NV16, PIXFMT_LAYOUT_TYPE_TILE),
                "NV16 supports tile layout");
    TEST_ASSERT(pixfmt_is_layout_supported(PIXFMT_YUV420SP_NV15, PIXFMT_LAYOUT_TYPE_TILE),
                "NV15 supports tile layout");
    TEST_ASSERT(pixfmt_is_layout_supported(PIXFMT_YUV422SP_NV20, PIXFMT_LAYOUT_TYPE_TILE),
                "NV20 supports tile layout");
    TEST_ASSERT(pixfmt_is_layout_supported(PIXFMT_YUV400_R8, PIXFMT_LAYOUT_TYPE_TILE),
                "YUV400_R8 supports tile layout");
    TEST_ASSERT(pixfmt_is_layout_supported(PIXFMT_YUV400_Y10BP, PIXFMT_LAYOUT_TYPE_TILE),
                "YUV400_Y10BP supports tile layout");
    TEST_ASSERT(!pixfmt_is_layout_supported(PIXFMT_YUV400_R4, PIXFMT_LAYOUT_TYPE_TILE),
                "YUV400_R4 does not support tile layout");
    TEST_ASSERT(strcmp(pixfmt_get_yuv_layout_str(PIXFMT_YUV_LAYOUT_SEMIPLANAR), "Semi-Planar") == 0,
                "layout string for semiplanar");
    TEST_ASSERT(strcmp(pixfmt_colorrange_str(PIXFMT_CLRRNG_FULL), "Full") == 0,
                "colorrange name full");
    TEST_ASSERT(strcmp(pixfmt_colorspace_str(PIXFMT_CLRSPC_BT709), "BT709") == 0,
                "colorspace name BT709");
}

static void test_pixfmt_raster_frame(void)
{
    printf("\n=== Test: Raster Frame Geometry ===\n");
    uint8_t dummy = 0;

    /* NV12 64x64, single bo */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(pixfmt_frame_fill(&f), "NV12 raster fill OK");
        TEST_ASSERT(f.nb_bos == 1, "NV12 raster nb_bos=1");
        TEST_ASSERT(f.u.raster.nb_planes == 2, "NV12 raster nb_planes=2");
        TEST_ASSERT(f.frame_size == 6144 && f.bos[0].size == 6144, "NV12 raster frame_size=6144");
        const pixfmt_plane_t *p0 = &f.u.raster.planes[0];
        const pixfmt_plane_t *p1 = &f.u.raster.planes[1];
        TEST_ASSERT(p0->plane_idx == 0 && p0->bo_idx == 0 && p0->width == 64 && p0->height == 64 &&
                        p0->row_pitch == 64 && p0->vir_height == 64 && p0->plane_offset == 0 &&
                        p0->plane_size == 4096,
                    "NV12 raster plane0 geometry");
        TEST_ASSERT(p1->plane_idx == 1 && p1->bo_idx == 0 && p1->width == 32 && p1->height == 32 &&
                        p1->row_pitch == 64 && p1->vir_height == 32 && p1->plane_offset == 4096 &&
                        p1->plane_size == 2048,
                    "NV12 raster plane1 geometry");
        TEST_ASSERT(f.clrspc == PIXFMT_CLRSPC_BT709 && f.clrrng == PIXFMT_CLRRNG_FULL,
                    "NV12 default color is BT709/FULL");
        f.bos[0].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "NV12 raster check OK");
    }

    /* YU12 planar */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420P_YU12, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(pixfmt_frame_fill(&f), "YU12 raster fill OK");
        TEST_ASSERT(f.u.raster.nb_planes == 3, "YU12 nb_planes=3");
        TEST_ASSERT(f.u.raster.planes[0].row_pitch == 64 && f.u.raster.planes[1].row_pitch == 32,
                    "YU12 row pitches 64/32");
        TEST_ASSERT(f.u.raster.planes[0].plane_size == 4096 && f.u.raster.planes[1].plane_size == 1024,
                    "YU12 plane sizes 4096/1024");
        TEST_ASSERT(f.u.raster.planes[1].plane_offset == 4096 && f.u.raster.planes[2].plane_offset == 5120,
                    "YU12 plane offsets");
        TEST_ASSERT(f.frame_size == 6144, "YU12 frame_size=6144");
    }

    /* YUYV interleaved */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV422I_YUYV, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(pixfmt_frame_fill(&f), "YUYV raster fill OK");
        TEST_ASSERT(f.u.raster.nb_planes == 1, "YUYV nb_planes=1");
        TEST_ASSERT(f.u.raster.planes[0].row_pitch == 128 && f.u.raster.planes[0].plane_size == 8192,
                    "YUYV pitch/size 128/8192");
        TEST_ASSERT(f.frame_size == 8192, "YUYV frame_size=8192");
    }

    /* YUV400 */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV400_R8, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(pixfmt_frame_fill(&f), "YUV400 raster fill OK");
        TEST_ASSERT(f.u.raster.nb_planes == 1 && f.u.raster.planes[0].row_pitch == 64 &&
                        f.u.raster.planes[0].plane_size == 4096,
                    "YUV400 geometry");
        TEST_ASSERT(f.frame_size == 4096, "YUV400 frame_size=4096");
    }

    /* RGB888 */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_RGB888, 8, 8, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(pixfmt_frame_fill(&f), "RGB888 raster fill OK");
        TEST_ASSERT(f.u.raster.nb_planes == 1 && f.u.raster.planes[0].row_pitch == 24 &&
                        f.u.raster.planes[0].plane_size == 192,
                    "RGB888 geometry");
        TEST_ASSERT(f.frame_size == 192, "RGB888 frame_size=192");
        TEST_ASSERT(f.clrspc == PIXFMT_CLRSPC_UNKNOWN && f.clrrng == PIXFMT_CLRRNG_FULL,
                    "RGB default color is UNKNOWN/FULL");
    }

    /* explicit color space should not be overwritten */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420P_YU12, 8, 8, PIXFMT_LAYOUT_TYPE_RASTER);
        f.clrspc = PIXFMT_CLRSPC_BT601;
        TEST_ASSERT(pixfmt_frame_fill(&f), "explicit clrspc fill OK");
        TEST_ASSERT(f.clrspc == PIXFMT_CLRSPC_BT601 && f.clrrng == PIXFMT_CLRRNG_FULL,
                    "explicit clrspc preserved, clrrng defaulted to FULL");
    }

    /* two bos for raster */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        f.nb_bos        = 2;
        f.bos[0].fd     = 7;
        f.bos[1].fd     = 8;
        f.bos[0].offset = 123;
        f.bos[0].handle = 0xABC;
        TEST_ASSERT(pixfmt_frame_fill(&f), "NV12 two-bos fill OK");
        TEST_ASSERT(f.nb_bos == 2, "NV12 two-bos nb_bos=2");
        TEST_ASSERT(f.bos[0].size == 4096 && f.bos[1].size == 2048, "NV12 two-bos sizes");
        TEST_ASSERT(f.u.raster.planes[0].bo_idx == 0 && f.u.raster.planes[0].plane_offset == 0,
                    "NV12 plane0 in bos0");
        TEST_ASSERT(f.u.raster.planes[1].bo_idx == 1 && f.u.raster.planes[1].plane_offset == 0,
                    "NV12 plane1 in bos1");
        TEST_ASSERT(f.frame_size == 6144, "NV12 two-bos frame_size=6144");
        TEST_ASSERT(f.bos[0].fd == 7 && f.bos[1].fd == 8 && f.bos[0].offset == 123 && f.bos[0].handle == 0xABC,
                    "fill preserves bos fd/offset/handle");
        f.bos[0].addr = &dummy;
        f.bos[1].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "NV12 two-bos check OK");
        f.bos[1].addr = NULL;
        f.bos[1].fd   = -1;
        TEST_ASSERT(!pixfmt_frame_check(&f), "NV12 two-bos check rejects invalid bos1");
    }

    /* two bos requires at least two planes */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV400_R8, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        f.nb_bos = 2;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "single-plane format rejects two-bos");
    }

    /* new 422 10M interleaved line variants */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV422I_YVYU_10M, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(pixfmt_frame_fill(&f), "YVYU_10M raster fill OK");
        TEST_ASSERT(f.u.raster.nb_planes == 1, "YVYU_10M nb_planes=1");
        TEST_ASSERT(f.u.raster.planes[0].row_pitch == 256 && f.u.raster.planes[0].plane_size == 16384,
                    "YVYU_10M pitch/size 256/16384");
        TEST_ASSERT(f.frame_size == 16384, "YVYU_10M frame_size=16384");
        f.bos[0].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "YVYU_10M raster check OK");
    }
    {
        int align = 0;
        int aw    = pixfmt_frame_get_align_width(PIXFMT_YUV422I_VYUY_10M, 5, &align);
        TEST_ASSERT(aw == 6 && align == 2, "YVYU_10M width aligns to 2 pixels, got %d (align %d)",
                    aw, align);
        int ah = pixfmt_frame_get_align_height(PIXFMT_YUV422I_VYUY_10M, 5, &align);
        TEST_ASSERT(ah == 5 && align == 1, "YVYU_10M height aligns to 1 line, got %d (align %d)", ah, align);
    }

    /* new 420 legacy interleaved line variant */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420I_LEGACY, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(pixfmt_frame_fill(&f), "YUV420I_LEGACY raster fill OK");
        TEST_ASSERT(f.u.raster.nb_planes == 1, "YUV420I_LEGACY nb_planes=1");
        TEST_ASSERT(f.u.raster.planes[0].row_pitch == 96 && f.u.raster.planes[0].plane_size == 6144,
                    "YUV420I_LEGACY pitch/size 96/6144");
        TEST_ASSERT(f.frame_size == 6144, "YUV420I_LEGACY frame_size=6144");
        f.bos[0].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "YUV420I_LEGACY raster check OK");
    }
    {
        int align = 0;
        int aw    = pixfmt_frame_get_align_width(PIXFMT_YUV420I_LEGACY, 5, &align);
        TEST_ASSERT(aw == 6 && align == 2,
                    "YUV420I_LEGACY width aligns to 2 pixels, got %d (align %d)", aw, align);
        int ah = pixfmt_frame_get_align_height(PIXFMT_YUV420I_LEGACY, 5, &align);
        TEST_ASSERT(ah == 6 && align == 2,
                    "YUV420I_LEGACY height aligns to 2 lines, got %d (align %d)", ah, align);
    }
}

static void test_pixfmt_tile_frame(void)
{
    printf("\n=== Test: Tile Frame Geometry ===\n");
    uint8_t dummy = 0;

    struct {
        pixfmt_e fmt;
        uint32_t tile_bytes;
        uint32_t total;
    } cases[] = {
        {PIXFMT_YUV420SP_NV12, 24, 6144 },
        {PIXFMT_YUV422SP_NV16, 32, 8192 },
        {PIXFMT_YUV444SP_NV24, 48, 12288},
    };
    for (int i = 0; i < ARRAY_SIZE(cases); i++) {
        pixfmt_frame_t f;
        init_test_frame(&f, cases[i].fmt, 64, 64, PIXFMT_LAYOUT_TYPE_TILE);
        TEST_ASSERT(pixfmt_frame_fill(&f), "%s tile fill OK", pixfmt_short_name(cases[i].fmt));
        TEST_ASSERT(f.u.tile.tile_w == 4 && f.u.tile.tile_h == 4, "%s tile default 4x4",
                    pixfmt_short_name(cases[i].fmt));
        TEST_ASSERT(f.u.tile.tile_bytes == cases[i].tile_bytes, "%s tile_bytes=%u",
                    pixfmt_short_name(cases[i].fmt), f.u.tile.tile_bytes);
        TEST_ASSERT(f.u.tile.tile_uv_offset == 16, "%s tile_uv_offset=16",
                    pixfmt_short_name(cases[i].fmt));
        TEST_ASSERT(f.u.tile.nb_tile_w == 16 && f.u.tile.nb_tile_h == 16, "%s tile grid 16x16",
                    pixfmt_short_name(cases[i].fmt));
        TEST_ASSERT(f.u.tile.tile_row_bytes == 16 * cases[i].tile_bytes, "%s tile_row_bytes",
                    pixfmt_short_name(cases[i].fmt));
        TEST_ASSERT(f.u.tile.total_size == cases[i].total && f.frame_size == cases[i].total &&
                        f.bos[0].size == cases[i].total && f.nb_bos == 1,
                    "%s tile total/frame/bos size", pixfmt_short_name(cases[i].fmt));
        f.bos[0].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "%s tile check OK", pixfmt_short_name(cases[i].fmt));
        f.u.tile.nb_tile_w += 1;
        TEST_ASSERT(!pixfmt_frame_check(&f), "%s tile check rejects tampered nb_tile_w",
                    pixfmt_short_name(cases[i].fmt));
    }

    /* custom tile_row_align */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 20, 8, PIXFMT_LAYOUT_TYPE_TILE);
        f.u.tile.tile_row_align = 64;
        TEST_ASSERT(pixfmt_frame_fill(&f), "tile custom row align fill OK");
        TEST_ASSERT(f.u.tile.nb_tile_w == 5 && f.u.tile.tile_row_bytes == 128 && f.u.tile.total_size == 256,
                    "tile custom row align geometry");
    }

    /* inconsistent tile params */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_TILE);
        f.u.tile.tile_w     = 4;
        f.u.tile.tile_h     = 4;
        f.u.tile.tile_bytes = 20;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "tile inconsistent tile_bytes rejected");
    }
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_TILE);
        f.u.tile.reserved[0] = 1;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "tile nonzero reserved rejected");
    }
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420P_YU12, 64, 64, PIXFMT_LAYOUT_TYPE_TILE);
        TEST_ASSERT(!pixfmt_frame_fill(&f), "tile on planar YUV format rejected");
    }
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_TILE);
        f.nb_bos = 2;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "tile with two bos rejected");
    }
}

static void test_pixfmt_fbc_frame(void)
{
    printf("\n=== Test: FBC Frame Geometry ===\n");
    uint8_t dummy = 0;

    /* AFBC V1 16x16 */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_AFBC_V1;
        TEST_ASSERT(pixfmt_frame_fill(&f), "AFBC V1 fill OK");
        TEST_ASSERT(f.u.fbc.block_w == 16 && f.u.fbc.block_h == 16, "AFBC V1 default block 16x16");
        TEST_ASSERT(f.u.fbc.header_stride == 64, "AFBC V1 header_stride=64");
        TEST_ASSERT(f.u.fbc.header_size == 256, "AFBC V1 header_size=256");
        TEST_ASSERT(f.u.fbc.payload_size == 6144, "AFBC V1 payload_size=6144");
        TEST_ASSERT(f.u.fbc.payload_offset == 4096, "AFBC V1 payload_offset=4096");
        TEST_ASSERT(f.frame_size == 12288 && f.bos[0].size == 12288 && f.nb_bos == 1,
                    "AFBC V1 frame_size=12288");
        f.bos[0].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "AFBC V1 check OK");
        f.u.fbc.header_size += 1;
        TEST_ASSERT(!pixfmt_frame_check(&f), "AFBC V1 check rejects tampered header_size");
    }

    /* AFBC V2 16x16 */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_AFBC_V2;
        TEST_ASSERT(pixfmt_frame_fill(&f), "AFBC V2 fill OK");
        TEST_ASSERT(f.u.fbc.payload_offset == 0, "AFBC V2 payload_offset=0");
        TEST_ASSERT(f.u.fbc.header_size == 256 && f.u.fbc.payload_size == 6144,
                    "AFBC V2 header/payload sizes");
        TEST_ASSERT(f.frame_size == 8192, "AFBC V2 frame_size=8192");
    }

    /* AFBC V1 32x8 */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 48, 32, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_AFBC_V1;
        f.u.fbc.block_w = 32;
        f.u.fbc.block_h = 8;
        TEST_ASSERT(pixfmt_frame_fill(&f), "AFBC 32x8 fill OK");
        TEST_ASSERT(f.u.fbc.header_stride == 48, "AFBC 32x8 header_stride=48");
        TEST_ASSERT(f.u.fbc.header_size == 128, "AFBC 32x8 header_size=128");
        TEST_ASSERT(f.u.fbc.payload_size == 3072, "AFBC 32x8 payload_size=3072");
        TEST_ASSERT(f.u.fbc.payload_offset == 4096 && f.frame_size == 8192,
                    "AFBC 32x8 offset/frame_size");
    }

    /* invalid FBC configs */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_AFBC_V1;
        f.u.fbc.block_w = 8;
        f.u.fbc.block_h = 8;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "AFBC invalid block 8x8 rejected");
    }
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_NONE;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "FBC NONE version rejected");
    }
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_AFBC_V1;
        f.u.fbc.flags   = 1;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "FBC nonzero flags rejected");
    }
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_RGB888, 64, 64, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_AFBC_V1;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "RGB with FBC layout rejected");
    }
    /* RKFBC: header_stride computed, size rule undefined -> error */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_RKFBC;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "RKFBC fill returns error");
        TEST_ASSERT(f.u.fbc.header_stride == 16, "RKFBC header_stride=16");
        TEST_ASSERT(f.u.fbc.block_w == 64 && f.u.fbc.block_h == 4, "RKFBC default block 64x4");
    }
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_FBC);
        f.u.fbc.version = PIXFMT_FBC_RKFBC;
        f.u.fbc.block_w = 16;
        f.u.fbc.block_h = 16;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "RKFBC invalid block rejected");
    }
}

static void test_pixfmt_frame_check_rules(void)
{
    printf("\n=== Test: Frame Fill/Check Validation ===\n");
    uint8_t dummy = 0;

    /* invalid inputs */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 4, 8, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(!pixfmt_frame_fill(&f), "wid=4 rejected");
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 8, 2, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(!pixfmt_frame_fill(&f), "hgt=2 rejected");
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        f.flags = 1;
        TEST_ASSERT(!pixfmt_frame_fill(&f), "nonzero frame flags rejected");
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_MAX);
        TEST_ASSERT(!pixfmt_frame_fill(&f), "invalid layout_type rejected");
    }

    /* tampered raster outputs */
    {
        pixfmt_frame_t f;
        init_test_frame(&f, PIXFMT_YUV420SP_NV12, 64, 64, PIXFMT_LAYOUT_TYPE_RASTER);
        TEST_ASSERT(pixfmt_frame_fill(&f), "NV12 raster fill OK");
        f.bos[0].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "NV12 raster check OK");

        f.u.raster.planes[0].row_pitch += 1;
        TEST_ASSERT(!pixfmt_frame_check(&f), "check rejects tampered row_pitch");
        f.u.raster.planes[0].row_pitch -= 1;

        f.frame_size -= 1;
        TEST_ASSERT(!pixfmt_frame_check(&f), "check rejects smaller frame_size");
        f.frame_size += 1;

        f.bos[0].size -= 1;
        TEST_ASSERT(!pixfmt_frame_check(&f), "check rejects smaller bos size");
        f.bos[0].size += 1;

        f.bos[0].addr = NULL;
        f.bos[0].fd   = -1;
        TEST_ASSERT(!pixfmt_frame_check(&f), "check rejects invalid addr/fd");
        f.bos[0].addr = &dummy;

        f.nb_bos = 0;
        TEST_ASSERT(!pixfmt_frame_check(&f), "check rejects nb_bos=0");
    }
}

static void test_pixfmt_frame_color(void)
{
    printf("\n=== Test: Frame Color Rules ===\n");

    pixfmt_frame_t a = {0}, b = {0};
    a.fmt    = PIXFMT_RGB888;
    a.clrspc = PIXFMT_CLRSPC_BT709;
    a.clrrng = PIXFMT_CLRRNG_FULL;
    b.fmt    = PIXFMT_BGR888;
    b.clrspc = PIXFMT_CLRSPC_UNKNOWN;
    b.clrrng = PIXFMT_CLRRNG_FULL;
    TEST_ASSERT(pixfmt_frame_is_same_color(&a, &b), "RGB frames compare range only");
    b.clrrng = PIXFMT_CLRRNG_LIMIT;
    TEST_ASSERT(!pixfmt_frame_is_same_color(&a, &b), "RGB frames differ in range");

    a.fmt    = PIXFMT_YUV420SP_NV12;
    a.clrspc = PIXFMT_CLRSPC_BT709;
    a.clrrng = PIXFMT_CLRRNG_FULL;
    b.fmt    = PIXFMT_YUV420P_YU12;
    b.clrspc = PIXFMT_CLRSPC_BT709;
    b.clrrng = PIXFMT_CLRRNG_FULL;
    TEST_ASSERT(pixfmt_frame_is_same_color(&a, &b), "YUV frames same colorspace and range");
    b.clrspc = PIXFMT_CLRSPC_BT601;
    TEST_ASSERT(!pixfmt_frame_is_same_color(&a, &b), "YUV frames differ in colorspace");
    b.clrspc = PIXFMT_CLRSPC_BT709;
    b.clrrng = PIXFMT_CLRRNG_LIMIT;
    TEST_ASSERT(!pixfmt_frame_is_same_color(&a, &b), "YUV frames differ in range");

    TEST_ASSERT(pixfmt_colorspcae_is_same(PIXFMT_CLRSPC_BT709, PIXFMT_CLRSPC_BT709),
                "is_same same");
    TEST_ASSERT(!pixfmt_colorspcae_is_same(PIXFMT_CLRSPC_UNKNOWN, PIXFMT_CLRSPC_UNKNOWN),
                "is_same unknown is false");
    TEST_ASSERT(pixfmt_colorrange_is_full(PIXFMT_CLRRNG_FULL), "is_full true");
    TEST_ASSERT(!pixfmt_colorrange_is_full(PIXFMT_CLRRNG_LIMIT), "is_full false for limit");
}

#define TEST_FOURCC(a, b, c, d) \
    ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))

static void test_pixfmt_fourcc_new(void)
{
    printf("\n=== Test: FourCC DRM/V4L2 ===\n");

    /* DRM mapping through generic interface */
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGB888, PIXFMT_FOURCC_DRM) == TEST_FOURCC('B', 'G', '2', '4'),
                "DRM RGB888 fourcc unchanged");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('B', 'G', '2', '4'), PIXFMT_FOURCC_DRM) == PIXFMT_RGB888,
                "DRM RGB888 round-trip");

    /* V4L2 mapping */
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGB888, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('R', 'G', 'B', '3'),
                "V4L2 RGB888 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('R', 'G', 'B', '3'), PIXFMT_FOURCC_V4L2) == PIXFMT_RGB888,
                "V4L2 RGB888 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_BGR888, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('B', 'G', 'R', '3'),
                "V4L2 BGR888 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('B', 'G', 'R', '3'), PIXFMT_FOURCC_V4L2) == PIXFMT_BGR888,
                "V4L2 BGR888 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGB565, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('R', 'G', 'B', 'P'),
                "V4L2 RGB565 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('R', 'G', 'B', 'P'), PIXFMT_FOURCC_V4L2) == PIXFMT_RGB565,
                "V4L2 RGB565 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV420SP_NV12, PIXFMT_FOURCC_V4L2) ==
                    TEST_FOURCC('N', 'V', '1', '2'),
                "V4L2 NV12 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('N', 'V', '1', '2'), PIXFMT_FOURCC_V4L2) == PIXFMT_YUV420SP_NV12,
                "V4L2 NV12 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV422P_YU16, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('4', '2', '2', 'P'),
                "V4L2 YUV422P fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('4', '2', '2', 'P'), PIXFMT_FOURCC_V4L2) == PIXFMT_YUV422P_YU16,
                "V4L2 YUV422P round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV400_R8, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('G', 'R', 'E', 'Y'),
                "V4L2 GREY fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('G', 'R', 'E', 'Y'), PIXFMT_FOURCC_V4L2) == PIXFMT_YUV400_R8,
                "V4L2 GREY round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGB332, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('R', 'G', 'B', '1'),
                "V4L2 RGB332 fourcc is RGB1");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('R', 'G', 'B', '1'), PIXFMT_FOURCC_V4L2) == PIXFMT_RGB332,
                "V4L2 RGB332 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGBA4444, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('R', 'A', '1', '2'),
                "V4L2 RGBA444 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('R', 'A', '1', '2'), PIXFMT_FOURCC_V4L2) == PIXFMT_RGBA4444,
                "V4L2 RGBA444 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGBA5551, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('R', 'A', '1', '5'),
                "V4L2 RGBA555 fourcc");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_ABGR1555, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('A', 'B', '1', '5'),
                "V4L2 ABGR555 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('A', 'B', '1', '5'), PIXFMT_FOURCC_V4L2) == PIXFMT_ABGR1555,
                "V4L2 ABGR555 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGBA1010102, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('R', 'A', '3', '0'),
                "V4L2 RGBA1010102 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('R', 'A', '3', '0'), PIXFMT_FOURCC_V4L2) == PIXFMT_RGBA1010102,
                "V4L2 RGBA1010102 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_ARGB2101010, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('A', 'R', '3', '0'),
                "V4L2 ARGB2101010 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('A', 'R', '3', '0'), PIXFMT_FOURCC_V4L2) == PIXFMT_ARGB2101010,
                "V4L2 ARGB2101010 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV400_R4, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('Y', '0', '4', ' '),
                "V4L2 Y4 fourcc");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV400_R10, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('Y', '1', '0', ' '),
                "V4L2 Y10 fourcc");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV400_R12, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('Y', '1', '2', ' '),
                "V4L2 Y12 fourcc");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV400_R16, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('Y', '1', '6', ' '),
                "V4L2 Y16 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('Y', '1', '6', ' '), PIXFMT_FOURCC_V4L2) == PIXFMT_YUV400_R16,
                "V4L2 Y16 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV444I_VU24, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('Y', 'U', 'V', '3'),
                "V4L2 YUV24 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('Y', 'U', 'V', '3'), PIXFMT_FOURCC_V4L2) == PIXFMT_YUV444I_VU24,
                "V4L2 YUV24 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV444P_YU24, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('Y', 'M', '2', '4'),
                "V4L2 YUV444M fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('Y', 'M', '2', '4'), PIXFMT_FOURCC_V4L2) == PIXFMT_YUV444P_YU24,
                "V4L2 YUV444M round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV444P_YV24, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('Y', 'M', '4', '2'),
                "V4L2 YVU444M fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('Y', 'M', '4', '2'), PIXFMT_FOURCC_V4L2) == PIXFMT_YUV444P_YV24,
                "V4L2 YVU444M round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV044_UV88, PIXFMT_FOURCC_V4L2) == TEST_FOURCC('U', 'V', '8', ' '),
                "V4L2 UV8 fourcc");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('U', 'V', '8', ' '), PIXFMT_FOURCC_V4L2) == PIXFMT_YUV044_UV88,
                "V4L2 UV8 round-trip");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV044_VU88, PIXFMT_FOURCC_V4L2) == 0,
                "VU88 has no V4L2 fourcc");

    /* unmapped / invalid */
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_YUV400_R1, PIXFMT_FOURCC_V4L2) == 0,
                "unmapped V4L2 fourcc returns 0");
    TEST_ASSERT(pixfmt_from_fourcc(0x12345678u, PIXFMT_FOURCC_V4L2) == PIXFMT_INVALID,
                "unmapped V4L2 code returns INVALID");
    TEST_ASSERT(pixfmt_from_fourcc(0, PIXFMT_FOURCC_DRM) == PIXFMT_INVALID,
                "unmapped DRM code returns INVALID");
    TEST_ASSERT(pixfmt_from_fourcc(TEST_FOURCC('R', 'G', 'B', '3'), (pixfmt_fourcc_kind_e)9) == PIXFMT_INVALID,
                "invalid fourcc kind returns INVALID");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGB888, (pixfmt_fourcc_kind_e)9) == 0,
                "invalid kind to fourcc returns 0");
}

#include "test_pixfmt_rgb.c"
#include "test_pixfmt_yuv.c"

int main(void)
{
    bool dump_attr = false;

    printf("===========================================\n");
    printf("       PIXFMT Unit Test Suite\n");
    printf("===========================================\n");

    //test_pixfmt_check_invalid();
    //test_pixfmt_attr_by_name();
    //test_pixfmt_all_formats_registered(dump_attr);
    //test_get_common_fmt();

    test_pixfmt_rgb_desc_all();
    test_pixfmt_rgb_cvt();
    test_pixfmt_rgb_planar();

    test_pixfmt_yuv_desc_all();
    test_pixfmt_yuv_queries();
    test_pixfmt_yuv_framesize();
    test_pixfmt_yuv_drm();
    test_pixfmt_yuv_common_fmt();
    test_pixfmt_yuv_tile_cvt();

    test_pixfmt_layout_desc();
    test_pixfmt_raster_frame();
    test_pixfmt_tile_frame();
    test_pixfmt_fbc_frame();
    test_pixfmt_frame_check_rules();
    test_pixfmt_frame_color();
    test_pixfmt_fourcc_new();

    printf("\n===========================================\n");
    printf("       Test Results\n");
    printf("===========================================\n");
    printf("Passed: %d\n", g_test_passed);
    printf("Failed: %d\n", g_test_failed);
    printf("Total:  %d\n", g_test_passed + g_test_failed);

    if (g_test_failed > 0) {
        printf("\n*** SOME TESTS FAILED ***\n");
        return 1;
    }
    else {
        printf("\n*** ALL TESTS PASSED ***\n");
        return 0;
    }
}
