/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @brief:     RGB format descriptor validation and R2R conversion tests
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-22
 *
 * Included by test_pixfmt.c — relies on g_test_passed/g_test_failed/TEST_ASSERT
 * from test_pixfmt_common.h.
 *
 * NOTE: pixfmt_frame_fill requires wid > 4 && hgt > 2, so all test frames
 *       use w >= 8, h >= 4.
 */

/* ============ validate comp_bits for a specific RGB format ============ */
static void pixfmt_rgb_check_comp_bits(pixfmt_e fmt, uint8_t eb_r, uint8_t eb_g, uint8_t eb_b, uint8_t eb_a)
{
    uint8_t r, g, b, a;
    pixfmt_get_channel_bits(fmt, &r, &g, &b, &a);
    TEST_ASSERT(r == eb_r && g == eb_g && b == eb_b && a == eb_a,
                "%s comp_bits: R=%d G=%d B=%d A=%d (expect R=%d G=%d B=%d A=%d)",
                pixfmt_short_name(fmt), r, g, b, a, eb_r, eb_g, eb_b, eb_a);
}

/* ============ cover EVERY registered RGB format descriptor ============ */
static void test_pixfmt_rgb_desc_all(void)
{
    printf("\n=== Test: All RGB Format Descriptors ===\n");

    /* --- 8bit unpacked --- */
    pixfmt_rgb_check_comp_bits(PIXFMT_RGB888, 8, 8, 8, 0);
    pixfmt_rgb_check_comp_bits(PIXFMT_BGR888, 8, 8, 8, 0);
    pixfmt_rgb_check_comp_bits(PIXFMT_RGBA8888, 8, 8, 8, 8);
    pixfmt_rgb_check_comp_bits(PIXFMT_BGRA8888, 8, 8, 8, 8);
    pixfmt_rgb_check_comp_bits(PIXFMT_ARGB8888, 8, 8, 8, 8);
    pixfmt_rgb_check_comp_bits(PIXFMT_ABGR8888, 8, 8, 8, 8);

    TEST_ASSERT(pixfmt_has_alpha(PIXFMT_RGBA8888), "RGBA8888 should have alpha");
    TEST_ASSERT(!pixfmt_has_alpha(PIXFMT_RGB888), "RGB888 should not have alpha");
    TEST_ASSERT(!pixfmt_is_bgr_order(PIXFMT_RGB888), "RGB888 is RGB order");
    TEST_ASSERT(pixfmt_is_bgr_order(PIXFMT_BGR888), "BGR888 is BGR order");
    TEST_ASSERT(pixfmt_is_alpha_at_msb(PIXFMT_RGBA8888), "RGBA8888 alpha at MSB");
    TEST_ASSERT(pixfmt_is_alpha_at_msb(PIXFMT_BGRA8888), "BGRA8888 alpha at MSB");
    TEST_ASSERT(!pixfmt_is_alpha_at_msb(PIXFMT_ARGB8888), "ARGB8888 alpha at LSB");
    TEST_ASSERT(!pixfmt_is_alpha_at_msb(PIXFMT_ABGR8888), "ABGR8888 alpha at LSB");
    TEST_ASSERT(!pixfmt_is_alpha_at_msb(PIXFMT_RGB888), "RGB888 has no alpha");
    TEST_ASSERT(pixfmt_is_alpha_at_msb(PIXFMT_ABGR1555), "ABGR1555 alpha at MSB");
    TEST_ASSERT(!pixfmt_is_alpha_at_msb(PIXFMT_RGBA5551), "RGBA5551 alpha at LSB");
    TEST_ASSERT(pixfmt_is_alpha_at_msb(PIXFMT_ARGB2101010), "ARGB2101010 alpha at MSB");
    TEST_ASSERT(!pixfmt_is_alpha_at_msb(PIXFMT_BGRA1010102), "BGRA1010102 alpha at LSB");
    TEST_ASSERT(!pixfmt_is_alpha_at_msb(PIXFMT_YUV420SP_NV12), "YUV format has no alpha at MSB");

    /* --- 10bit LSB (unpacked, padding at MSB) --- */
    pixfmt_rgb_check_comp_bits(PIXFMT_RGB_10L, 10, 10, 10, 0);
    pixfmt_rgb_check_comp_bits(PIXFMT_RGBA_10L, 10, 10, 10, 10);

    const pixfmt_attr_t *a10l = pixfmt_get_attr(PIXFMT_RGB_10L);
    TEST_ASSERT(a10l->bit_align == PIXFMT_LSB_ALIGN, "RGB10Lsb valid data at LSB");
    TEST_ASSERT(!pixfmt_is_bitpacked(a10l->bit_align), "RGB10Lsb is not bitpacked");
    TEST_ASSERT(a10l->bpp == 48, "RGB10Lsb bpp=48");
    TEST_ASSERT(a10l->depth == 10, "RGB10Lsb depth=10");

    const pixfmt_attr_t *a10la = pixfmt_get_attr(PIXFMT_RGBA_10L);
    TEST_ASSERT(a10la->bit_align == PIXFMT_LSB_ALIGN, "RGBA10Lsb valid data at LSB");
    TEST_ASSERT(!pixfmt_is_bitpacked(a10la->bit_align), "RGBA10Lsb is not bitpacked");
    TEST_ASSERT(a10la->bpp == 64, "RGBA10Lsb bpp=64");

    /* --- 8bpp bitpacked --- */
    pixfmt_rgb_check_comp_bits(PIXFMT_RGB332, 3, 3, 2, 0);
    pixfmt_rgb_check_comp_bits(PIXFMT_BGR233, 3, 3, 2, 0);

    const pixfmt_attr_t *a332 = pixfmt_get_attr(PIXFMT_RGB332);
    TEST_ASSERT(a332->bit_align == PIXFMT_BIT_PACKED, "RGB332 is bit packed");
    TEST_ASSERT(a332->bpp == 8, "RGB332 bpp=8");
    TEST_ASSERT(a332->depth == 3, "RGB332 depth=3");

    /* --- 16bpp bitpacked --- */
    pixfmt_rgb_check_comp_bits(PIXFMT_RGB565, 5, 6, 5, 0);
    pixfmt_rgb_check_comp_bits(PIXFMT_BGR565, 5, 6, 5, 0);
    pixfmt_rgb_check_comp_bits(PIXFMT_RGBA5551, 5, 5, 5, 1);
    pixfmt_rgb_check_comp_bits(PIXFMT_ABGR1555, 5, 5, 5, 1);
    pixfmt_rgb_check_comp_bits(PIXFMT_RGBA4444, 4, 4, 4, 4);
    pixfmt_rgb_check_comp_bits(PIXFMT_ABGR4444, 4, 4, 4, 4);

    const pixfmt_attr_t *a565 = pixfmt_get_attr(PIXFMT_RGB565);
    TEST_ASSERT(a565->bit_align == PIXFMT_BIT_PACKED, "RGB565 is bit packed");
    TEST_ASSERT(a565->bpp == 16, "RGB565 bpp=16");

    /* --- 32bpp 10bit bitpacked --- */
    pixfmt_rgb_check_comp_bits(PIXFMT_RGBA1010102, 10, 10, 10, 2);
    pixfmt_rgb_check_comp_bits(PIXFMT_BGRA1010102, 10, 10, 10, 2);
    pixfmt_rgb_check_comp_bits(PIXFMT_ARGB2101010, 10, 10, 10, 2);
    pixfmt_rgb_check_comp_bits(PIXFMT_ABGR2101010, 10, 10, 10, 2);

    const pixfmt_attr_t *a1010 = pixfmt_get_attr(PIXFMT_RGBA1010102);
    TEST_ASSERT(a1010->bit_align == PIXFMT_BIT_PACKED, "RGBA1010102 is bit packed");
    TEST_ASSERT(a1010->bpp == 32, "RGBA1010102 bpp=32");
    TEST_ASSERT(a1010->depth == 10, "RGBA1010102 depth=10");

    const pixfmt_attr_t *abgra1010 = pixfmt_get_attr(PIXFMT_BGRA1010102);
    TEST_ASSERT(abgra1010->bit_align == PIXFMT_BIT_PACKED && abgra1010->bpp == 32 && abgra1010->depth == 10,
                "BGRA1010102 is 32bpp 10bit bit packed");
    TEST_ASSERT(abgra1010->desc.rgb->order == PIXFMT_RGB_ORDER_RGB &&
                    abgra1010->desc.rgb->alpha_pos == PIXFMT_ALPHA_AT_LSB,
                "BGRA1010102 desc order RGB with alpha at LSB");
    const pixfmt_attr_t *aargb2101 = pixfmt_get_attr(PIXFMT_ARGB2101010);
    TEST_ASSERT(aargb2101->bit_align == PIXFMT_BIT_PACKED && aargb2101->bpp == 32 && aargb2101->depth == 10,
                "ARGB2101010 is 32bpp 10bit bit packed");
    TEST_ASSERT(aargb2101->desc.rgb->order == PIXFMT_RGB_ORDER_BGR &&
                    aargb2101->desc.rgb->alpha_pos == PIXFMT_ALPHA_AT_MSB,
                "ARGB2101010 desc order BGR with alpha at MSB");
    TEST_ASSERT(pixfmt_has_alpha(PIXFMT_BGRA1010102) && pixfmt_has_alpha(PIXFMT_ARGB2101010),
                "new 10bit RGB formats have alpha");

    /* --- planar formats --- */
    pixfmt_rgb_check_comp_bits(PIXFMT_RGB888_P, 8, 8, 8, 0);
    pixfmt_rgb_check_comp_bits(PIXFMT_RGBA888_P, 8, 8, 8, 8);
    pixfmt_rgb_check_comp_bits(PIXFMT_RGB_10LP, 10, 10, 10, 0);
    pixfmt_rgb_check_comp_bits(PIXFMT_RGBA_10LP, 10, 10, 10, 10);

    TEST_ASSERT(!pixfmt_has_alpha(PIXFMT_RGB888_P), "RGB888_P has no alpha");
    TEST_ASSERT(pixfmt_has_alpha(PIXFMT_RGBA888_P), "RGBA888_P has alpha");
    TEST_ASSERT(!pixfmt_has_alpha(PIXFMT_RGB_10LP), "RGB_10LP has no alpha");
    TEST_ASSERT(pixfmt_has_alpha(PIXFMT_RGBA_10LP), "RGBA_10LP has alpha");
    TEST_ASSERT(pixfmt_is_alpha_at_msb(PIXFMT_RGBA888_P), "RGBA888_P alpha at MSB");
    TEST_ASSERT(pixfmt_is_alpha_at_msb(PIXFMT_RGBA_10LP), "RGBA_10LP alpha at MSB");

    const pixfmt_attr_t *a_rgbp = pixfmt_get_attr(PIXFMT_RGB888_P);
    TEST_ASSERT(a_rgbp->desc.rgb->is_planar && a_rgbp->bpp == 24 && a_rgbp->depth == 8 &&
                    a_rgbp->nb_comps == 3 && a_rgbp->bit_align == PIXFMT_UNPACKED,
                "RGB888_P attr");
    const pixfmt_attr_t *a_rgbap = pixfmt_get_attr(PIXFMT_RGBA888_P);
    TEST_ASSERT(a_rgbap->desc.rgb->is_planar && a_rgbap->bpp == 32 && a_rgbap->depth == 8 &&
                    a_rgbap->nb_comps == 4 && a_rgbap->bit_align == PIXFMT_UNPACKED,
                "RGBA888_P attr");
    const pixfmt_attr_t *a_rgb10lp = pixfmt_get_attr(PIXFMT_RGB_10LP);
    TEST_ASSERT(a_rgb10lp->desc.rgb->is_planar && a_rgb10lp->bpp == 48 && a_rgb10lp->depth == 10 &&
                    a_rgb10lp->nb_comps == 3 && a_rgb10lp->bit_align == PIXFMT_LSB_ALIGN,
                "RGB_10LP attr");
    const pixfmt_attr_t *a_rgba10lp = pixfmt_get_attr(PIXFMT_RGBA_10LP);
    TEST_ASSERT(a_rgba10lp->desc.rgb->is_planar && a_rgba10lp->bpp == 64 && a_rgba10lp->depth == 10 &&
                    a_rgba10lp->nb_comps == 4 && a_rgba10lp->bit_align == PIXFMT_LSB_ALIGN,
                "RGBA_10LP attr");

    /* planar formats have no DRM FourCC */
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGB888_P, PIXFMT_FOURCC_DRM) == 0,
                "RGB888_P has no DRM fourcc");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGBA888_P, PIXFMT_FOURCC_DRM) == 0,
                "RGBA888_P has no DRM fourcc");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGB_10LP, PIXFMT_FOURCC_DRM) == 0,
                "RGB_10LP has no DRM fourcc");
    TEST_ASSERT(pixfmt_to_fourcc(PIXFMT_RGBA_10LP, PIXFMT_FOURCC_DRM) == 0,
                "RGBA_10LP has no DRM fourcc");

    /* --- name-based lookups --- */
    TEST_ASSERT(pixfmt_get_attr_by_name("rgb888") != NULL, "find 'rgb888' by full_name");
    TEST_ASSERT(pixfmt_get_attr_by_name("rgb24") != NULL, "find 'rgb24' by short_name");
    TEST_ASSERT(pixfmt_get_attr_by_name("rgb") != NULL, "find 'rgb' by alias");

    /* --- DRM FourCC round-trip (non-10LSB formats) --- */
    pixfmt_e drm_rgb_fmts[] = {
        PIXFMT_RGB888,      PIXFMT_BGR888,      PIXFMT_RGBA8888,    PIXFMT_BGRA8888,
        PIXFMT_ARGB8888,    PIXFMT_ABGR8888,    PIXFMT_RGB332,      PIXFMT_BGR233,
        PIXFMT_RGB565,      PIXFMT_BGR565,      PIXFMT_RGBA5551,    PIXFMT_ABGR1555,
        PIXFMT_RGBA4444,    PIXFMT_ABGR4444,    PIXFMT_RGBA1010102, PIXFMT_BGRA1010102,
        PIXFMT_ARGB2101010, PIXFMT_ABGR2101010,
    };
    for (int i = 0; i < ARRAY_SIZE(drm_rgb_fmts); i++) {
        uint32_t fourcc = pixfmt_to_fourcc(drm_rgb_fmts[i], PIXFMT_FOURCC_DRM);
        TEST_ASSERT(fourcc != 0, "%s drm_fourcc should be non-zero", pixfmt_short_name(drm_rgb_fmts[i]));
        pixfmt_e back = pixfmt_from_fourcc(fourcc, PIXFMT_FOURCC_DRM);
        TEST_ASSERT(back == drm_rgb_fmts[i], "%s drm_fourcc round-trip",
                    pixfmt_short_name(drm_rgb_fmts[i]));
    }
}

/* ============ RGB-to-RGB conversion test helpers ============ */

#define TEST_R2R_W        8
#define TEST_R2R_H        4
#define TEST_R2R_BUF_SIZE 2048

static void pixfmt_setup_frame(pixfmt_frame_t *f, pixfmt_e fmt, int w, int h, void *buf, size_t buf_sz)
{
    memset(f, 0, sizeof(*f));
    f->fmt         = fmt;
    f->clrspc      = PIXFMT_CLRSPC_UNKNOWN;
    f->clrrng      = PIXFMT_CLRRNG_FULL;
    f->wid         = w;
    f->hgt         = h;
    f->layout_type = PIXFMT_LAYOUT_TYPE_RASTER;
    pixfmt_frame_fill(f);
    f->bos[0].addr = buf;
    f->bos[0].size = buf_sz;
    f->frame_size  = buf_sz;
}

/* fill rgb888 src with known ramp: pixel(x,y) = { (x*17)&0xFF, (y*37)&0xFF, 0x80 } */
static void fill_rgb888_ramp(uint8_t *buf, int w, int h, int pitch)
{
    for (int y = 0; y < h; y++) {
        uint8_t *row = buf + y * pitch;
        for (int x = 0; x < w; x++) {
            row[x * 3 + 0] = (uint8_t)((x * 17) & 0xFF);
            row[x * 3 + 1] = (uint8_t)((y * 37) & 0xFF);
            row[x * 3 + 2] = 0x80;
        }
    }
}

/* verify dst matches rgb888 ramp (allow small rounding error) */
static void verify_rgb888_ramp(const uint8_t *buf, int w, int h, int pitch, const char *tag, int tolerance)
{
    for (int y = 0; y < h; y++) {
        const uint8_t *row = buf + y * pitch;
        for (int x = 0; x < w; x++) {
            int exp_r = (x * 17) & 0xFF;
            int exp_g = (y * 37) & 0xFF;
            int exp_b = 0x80;
            int got_r = row[x * 3 + 0];
            int got_g = row[x * 3 + 1];
            int got_b = row[x * 3 + 2];
            TEST_ASSERT(abs(got_r - exp_r) <= tolerance && abs(got_g - exp_g) <= tolerance &&
                            abs(got_b - exp_b) <= tolerance,
                        "%s pixel(%d,%d): got RGB=%d/%d/%d expect ~%d/%d/%d", tag, x, y, got_r,
                        got_g, got_b, exp_r, exp_g, exp_b);
        }
    }
}

static void test_pixfmt_rgb_cvt(void)
{
    printf("\n=== Test: RGB-to-RGB Conversion ===\n");

    uint8_t src_buf[TEST_R2R_BUF_SIZE];
    uint8_t dst_buf[TEST_R2R_BUF_SIZE];
    int     w = TEST_R2R_W, h = TEST_R2R_H;

    /* ----- 1. Same format, different pitch (copy) ----- */
    {
        pixfmt_frame_t src, dst;
        memset(src_buf, 0, sizeof(src_buf));
        memset(dst_buf, 0, sizeof(dst_buf));
        pixfmt_setup_frame(&src, PIXFMT_RGB888, w, h, src_buf, sizeof(src_buf));
        src.u.raster.planes[0].row_pitch = w * 4; // extra padding per row
        fill_rgb888_ramp(src_buf, w, h, src.u.raster.planes[0].row_pitch);

        pixfmt_setup_frame(&dst, PIXFMT_RGB888, w, h, dst_buf, sizeof(dst_buf));
        dst.u.raster.planes[0].row_pitch = w * 3; // normal pitch

        int ret = pixfmt_cvt_exec(&src, &dst);
        TEST_ASSERT(ret == 0, "R2R same-format copy OK");
        verify_rgb888_ramp(dst_buf, w, h, dst.u.raster.planes[0].row_pitch, "same-fmt-copy", 0);
    }

    /* ----- 2. RGB888 -> BGR888 (channel swap) ----- */
    {
        pixfmt_frame_t src, dst;
        memset(src_buf, 0, sizeof(src_buf));
        memset(dst_buf, 0, sizeof(dst_buf));
        pixfmt_setup_frame(&src, PIXFMT_RGB888, w, h, src_buf, sizeof(src_buf));
        fill_rgb888_ramp(src_buf, w, h, src.u.raster.planes[0].row_pitch);

        pixfmt_setup_frame(&dst, PIXFMT_BGR888, w, h, dst_buf, sizeof(dst_buf));

        int ret = pixfmt_cvt_exec(&src, &dst);
        TEST_ASSERT(ret == 0, "RGB888->BGR888 cvt OK");

        for (int y = 0; y < h; y++) {
            const uint8_t *sr = src_buf + y * src.u.raster.planes[0].row_pitch;
            const uint8_t *dr = dst_buf + y * dst.u.raster.planes[0].row_pitch;
            for (int x = 0; x < w; x++) {
                TEST_ASSERT(dr[x * 3 + 0] == sr[x * 3 + 2], "BGR[%d,%d] B==src.R", x, y);
                TEST_ASSERT(dr[x * 3 + 1] == sr[x * 3 + 1], "BGR[%d,%d] G==src.G", x, y);
                TEST_ASSERT(dr[x * 3 + 2] == sr[x * 3 + 0], "BGR[%d,%d] R==src.B", x, y);
            }
        }
    }

    /* ----- 3. RGB888 -> RGB565 -> RGB888 roundtrip ----- */
    {
        pixfmt_frame_t src, dst;
        memset(src_buf, 0, sizeof(src_buf));
        memset(dst_buf, 0, sizeof(dst_buf));
        pixfmt_setup_frame(&src, PIXFMT_RGB888, w, h, src_buf, sizeof(src_buf));
        fill_rgb888_ramp(src_buf, w, h, src.u.raster.planes[0].row_pitch);

        pixfmt_setup_frame(&dst, PIXFMT_RGB565, w, h, dst_buf, sizeof(dst_buf));

        int ret = pixfmt_cvt_exec(&src, &dst);
        TEST_ASSERT(ret == 0, "RGB888->RGB565 cvt OK");

        uint8_t        back_buf[TEST_R2R_BUF_SIZE];
        pixfmt_frame_t back;
        memset(back_buf, 0, sizeof(back_buf));
        pixfmt_setup_frame(&src, PIXFMT_RGB565, w, h, dst_buf, sizeof(dst_buf));
        pixfmt_setup_frame(&back, PIXFMT_RGB888, w, h, back_buf, sizeof(back_buf));

        ret = pixfmt_cvt_exec(&src, &back);
        TEST_ASSERT(ret == 0, "RGB565->RGB888 cvt OK");

        verify_rgb888_ramp(back_buf, w, h, back.u.raster.planes[0].row_pitch, "565-rt", 8);
    }

    /* ----- 4. RGBA8888 -> ABGR8888 (full reorder) ----- */
    {
        pixfmt_frame_t src, dst;
        memset(src_buf, 0, sizeof(src_buf));
        memset(dst_buf, 0, sizeof(dst_buf));
        pixfmt_setup_frame(&src, PIXFMT_RGBA8888, w, h, src_buf, sizeof(src_buf));
        src_buf[0] = 0x11;
        src_buf[1] = 0x22;
        src_buf[2] = 0x33;
        src_buf[3] = 0xAA;
        src_buf[4] = 0xCC;
        src_buf[5] = 0xDD;
        src_buf[6] = 0xEE;
        src_buf[7] = 0xFF;

        pixfmt_setup_frame(&dst, PIXFMT_ABGR8888, w, h, dst_buf, sizeof(dst_buf));

        int ret = pixfmt_cvt_exec(&src, &dst);
        TEST_ASSERT(ret == 0, "RGBA->ABGR cvt OK");

        TEST_ASSERT(dst_buf[0] == 0xAA && dst_buf[1] == 0x33 && dst_buf[2] == 0x22 && dst_buf[3] == 0x11,
                    "p0 RGBA->ABGR: A=%02x B=%02x G=%02x R=%02x", dst_buf[0], dst_buf[1],
                    dst_buf[2], dst_buf[3]);
        TEST_ASSERT(dst_buf[4] == 0xFF && dst_buf[5] == 0xEE && dst_buf[6] == 0xDD && dst_buf[7] == 0xCC,
                    "p1 RGBA->ABGR: A=%02x B=%02x G=%02x R=%02x", dst_buf[4], dst_buf[5],
                    dst_buf[6], dst_buf[7]);
    }

    /* ----- 5. RGB888 -> RGBA8888 (alpha fill=255) ----- */
    {
        pixfmt_frame_t src, dst;
        memset(src_buf, 0, sizeof(src_buf));
        memset(dst_buf, 0, sizeof(dst_buf));
        pixfmt_setup_frame(&src, PIXFMT_RGB888, w, h, src_buf, sizeof(src_buf));
        src_buf[0] = 10;
        src_buf[1] = 20;
        src_buf[2] = 30;
        src_buf[3] = 40;
        src_buf[4] = 50;
        src_buf[5] = 60;

        pixfmt_setup_frame(&dst, PIXFMT_RGBA8888, w, h, dst_buf, sizeof(dst_buf));

        int ret = pixfmt_cvt_exec(&src, &dst);
        TEST_ASSERT(ret == 0, "RGB->RGBA cvt OK");

        TEST_ASSERT(dst_buf[0] == 10 && dst_buf[1] == 20 && dst_buf[2] == 30 && dst_buf[3] == 255,
                    "p0 RGB->RGBA: R=%d G=%d B=%d A=%d", dst_buf[0], dst_buf[1], dst_buf[2], dst_buf[3]);
        TEST_ASSERT(dst_buf[4] == 40 && dst_buf[5] == 50 && dst_buf[6] == 60 && dst_buf[7] == 255,
                    "p1 RGB->RGBA: R=%d G=%d B=%d A=%d", dst_buf[4], dst_buf[5], dst_buf[6], dst_buf[7]);
    }

    /* ----- 6. RGBA8888 -> RGB888 (drop alpha) ----- */
    {
        pixfmt_frame_t src, dst;
        memset(src_buf, 0, sizeof(src_buf));
        memset(dst_buf, 0, sizeof(dst_buf));
        pixfmt_setup_frame(&src, PIXFMT_RGBA8888, w, h, src_buf, sizeof(src_buf));
        src_buf[0] = 10;
        src_buf[1] = 20;
        src_buf[2] = 30;
        src_buf[3] = 0xAA;
        src_buf[4] = 40;
        src_buf[5] = 50;
        src_buf[6] = 60;
        src_buf[7] = 0xBB;

        pixfmt_setup_frame(&dst, PIXFMT_RGB888, w, h, dst_buf, sizeof(dst_buf));

        int ret = pixfmt_cvt_exec(&src, &dst);
        TEST_ASSERT(ret == 0, "RGBA->RGB cvt OK");

        TEST_ASSERT(dst_buf[0] == 10 && dst_buf[1] == 20 && dst_buf[2] == 30,
                    "p0 RGBA->RGB: R=%d G=%d B=%d", dst_buf[0], dst_buf[1], dst_buf[2]);
        TEST_ASSERT(dst_buf[3] == 40 && dst_buf[4] == 50 && dst_buf[5] == 60,
                    "p1 RGBA->RGB: R=%d G=%d B=%d", dst_buf[3], dst_buf[4], dst_buf[5]);
    }

    /* ----- 7. planar RGB888_P -> interleaved RGB888 -> planar RGB888_P ----- */
    {
        pixfmt_frame_t src, dst, back;
        memset(src_buf, 0, sizeof(src_buf));
        memset(dst_buf, 0, sizeof(dst_buf));
        uint8_t back_buf[TEST_R2R_BUF_SIZE];
        memset(back_buf, 0, sizeof(back_buf));

        pixfmt_setup_frame(&src, PIXFMT_RGB888_P, w, h, src_buf, sizeof(src_buf));
        const pixfmt_plane_t *planes = src.u.raster.planes;
        for (int y = 0; y < h; y++) {
            uint8_t *rrow = src_buf + planes[0].plane_offset + (size_t)y * planes[0].row_pitch;
            uint8_t *grow = src_buf + planes[1].plane_offset + (size_t)y * planes[1].row_pitch;
            uint8_t *brow = src_buf + planes[2].plane_offset + (size_t)y * planes[2].row_pitch;
            for (int x = 0; x < w; x++) {
                rrow[x] = (uint8_t)((x * 17) & 0xFF);
                grow[x] = (uint8_t)((y * 37) & 0xFF);
                brow[x] = 0x80;
            }
        }

        pixfmt_setup_frame(&dst, PIXFMT_RGB888, w, h, dst_buf, sizeof(dst_buf));
        int ret = pixfmt_cvt_exec(&src, &dst);
        TEST_ASSERT(ret == 0, "RGB888_P->RGB888 cvt OK");
        verify_rgb888_ramp(dst_buf, w, h, dst.u.raster.planes[0].row_pitch, "planar-to-packed", 0);

        pixfmt_setup_frame(&back, PIXFMT_RGB888_P, w, h, back_buf, sizeof(back_buf));
        ret = pixfmt_cvt_exec(&dst, &back);
        TEST_ASSERT(ret == 0, "RGB888->RGB888_P cvt OK");
        const pixfmt_plane_t *bplanes = back.u.raster.planes;
        for (int y = 0; y < h; y++) {
            const uint8_t *rrow = back_buf + bplanes[0].plane_offset + (size_t)y * bplanes[0].row_pitch;
            const uint8_t *grow = back_buf + bplanes[1].plane_offset + (size_t)y * bplanes[1].row_pitch;
            const uint8_t *brow = back_buf + bplanes[2].plane_offset + (size_t)y * bplanes[2].row_pitch;
            for (int x = 0; x < w; x++) {
                TEST_ASSERT(rrow[x] == ((x * 17) & 0xFF) && grow[x] == ((y * 37) & 0xFF) && brow[x] == 0x80,
                            "planar roundtrip pixel(%d,%d)", x, y);
            }
        }
    }
}

/* ============ planar RGB geometry tests ============ */
static void test_pixfmt_rgb_planar(void)
{
    printf("\n=== Test: RGB Planar Geometry ===\n");
    uint8_t dummy = 0;

    struct {
        pixfmt_e fmt;
        int      planes;
        uint32_t pitch;
        size_t   plane_size;
        size_t   total;
    } cases[] = {
        {PIXFMT_RGB888_P,  3, 8,  32, 96 },
        {PIXFMT_RGBA888_P, 4, 8,  32, 128},
        {PIXFMT_RGB_10LP,  3, 16, 64, 192},
        {PIXFMT_RGBA_10LP, 4, 16, 64, 256},
    };

    for (int i = 0; i < ARRAY_SIZE(cases); i++) {
        pixfmt_frame_t f = {0};
        f.fmt            = cases[i].fmt;
        f.wid            = 8;
        f.hgt            = 4;
        f.layout_type    = PIXFMT_LAYOUT_TYPE_RASTER;
        f.bos[0].fd      = -1;
        f.bos[1].fd      = -1;
        TEST_ASSERT(pixfmt_frame_fill(&f), "%s planar frame fill OK", pixfmt_short_name(cases[i].fmt));
        TEST_ASSERT(pixfmt_nb_planes(cases[i].fmt) == cases[i].planes, "%s nb_planes=%d",
                    pixfmt_short_name(cases[i].fmt), pixfmt_nb_planes(cases[i].fmt));
        TEST_ASSERT(f.u.raster.nb_planes == (uint32_t)cases[i].planes, "%s raster nb_planes",
                    pixfmt_short_name(cases[i].fmt));
        TEST_ASSERT(f.frame_size == cases[i].total && f.bos[0].size == cases[i].total,
                    "%s frame size=%zu", pixfmt_short_name(cases[i].fmt), f.frame_size);
        for (int p = 0; p < cases[i].planes; p++) {
            const pixfmt_plane_t *pl = &f.u.raster.planes[p];
            TEST_ASSERT(pl->row_pitch == cases[i].pitch && pl->plane_size == cases[i].plane_size,
                        "%s plane[%d] pitch/size", pixfmt_short_name(cases[i].fmt), p);
            TEST_ASSERT(pl->plane_offset == (size_t)p * cases[i].plane_size, "%s plane[%d] offset",
                        pixfmt_short_name(cases[i].fmt), p);
        }
        if (cases[i].planes == 4) {
            int pitches[4] = {0};
            TEST_ASSERT(pixfmt_frame_get_min_pitches(cases[i].fmt, 8, pitches) == 0,
                        "%s min pitches OK", pixfmt_short_name(cases[i].fmt));
            TEST_ASSERT(pitches[0] == cases[i].pitch && pitches[3] == cases[i].pitch,
                        "%s four plane pitches", pixfmt_short_name(cases[i].fmt));
        }
        const pixfmt_attr_t *attr       = pixfmt_get_attr(cases[i].fmt);
        int                  pitches[4] = {0};
        TEST_ASSERT(pixfmt_rgb_get_min_pitch(attr, 8, pitches) == 0, "%s rgb min pitches OK",
                    pixfmt_short_name(cases[i].fmt));
        for (int p = 0; p < cases[i].planes; p++) {
            TEST_ASSERT(pitches[p] == (int)cases[i].pitch, "%s rgb plane[%d] pitch=%d",
                        pixfmt_short_name(cases[i].fmt), p, pitches[p]);
        }
        size_t plane_size = 0;
        size_t total      = pixfmt_rgb_get_framesize(attr, 8, 4, 0, &plane_size);
        TEST_ASSERT(plane_size == cases[i].plane_size && total == cases[i].total,
                    "%s rgb framesize plane_size=%zu total=%zu", pixfmt_short_name(cases[i].fmt),
                    plane_size, total);
        f.bos[0].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "%s planar frame check OK", pixfmt_short_name(cases[i].fmt));
    }

    /* planar RGBA with two bo */
    {
        pixfmt_frame_t f = {0};
        f.fmt            = PIXFMT_RGBA888_P;
        f.wid            = 8;
        f.hgt            = 4;
        f.layout_type    = PIXFMT_LAYOUT_TYPE_RASTER;
        f.nb_bos         = 2;
        f.bos[0].fd      = -1;
        f.bos[1].fd      = -1;
        TEST_ASSERT(pixfmt_frame_fill(&f), "RGBA888_P two-bos fill OK");
        TEST_ASSERT(f.bos[0].size == 32 && f.bos[1].size == 96, "RGBA888_P two-bos sizes");
        TEST_ASSERT(f.u.raster.planes[0].bo_idx == 0 && f.u.raster.planes[1].bo_idx == 1 &&
                        f.u.raster.planes[2].bo_idx == 1 && f.u.raster.planes[3].bo_idx == 1,
                    "RGBA888_P two-bos plane mapping");
        f.bos[0].addr = &dummy;
        f.bos[1].addr = &dummy;
        TEST_ASSERT(pixfmt_frame_check(&f), "RGBA888_P two-bos check OK");
    }
}
