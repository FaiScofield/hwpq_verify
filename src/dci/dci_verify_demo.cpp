/**
 * @copyright Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @description: dci_verify_demo.cpp
 * @author: vance.wu@rock-chips.com
 * @create: 2025-09-15
 * @modify: 2026-06-09
 */

#include "dci_api.h"
#include "sharp_full_api.h"
#include "sharp_lite_api.h"
#include "rockchip_post_csc.h"

#include "verify_img_io.h"
#include "verify_cmd_parser.h"
#include "verify_crc32.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

/* Fallback pix_fmt values used by the prebuilt DCI library. */
#ifndef PIX_YUV420P_10
#define PIX_YUV420P_10 0x1000f222
#endif
#ifndef PIX_YUV422P_10
#define PIX_YUV422P_10 0x10014242
#endif
#ifndef PIX_YUV444P_10
#define PIX_YUV444P_10 0x1001e442
#endif
#ifndef PIX_RGB101010
#define PIX_RGB101010 0x2001E000
#endif
#ifndef csc_simple_round
#define csc_simple_round(x, n) \
    (((x) + (1 << ((n) - 1)) + ((x) >> 31)) >> (n)) // right shift by n, round to nearest integer
#endif

struct cmd_config_addition_dci {
    int clahe_en;           // [0, (1)]
    float clahe_clip_value; // [0.0f, (1.0f), 2.0f], higher value means higher local effect
    int clahe_local_ratio;  // [0, (19), 32], higher value means higher local effect and less global effect
    int cf_gain_low;        // 5bit fixed, [0, (32)], 0 means no CF_low  effct
    int cf_gain_mid;        // 5bit fixed, [0, (32)], 0 means no CF_mid  effct
    int cf_gain_high;       // 5bit fixed, [0, (32)], 0 means no CF_high effct
    int cf_he_ratio;        // 6bit fixed, [0, (64)], 0 means no HE effct
    int shp_type;           // 0-off, 1-full, 2-lite
    int shp_peaking_gain;   // [0, 1023]
};

#define SHP_OVERRIDE_INVALID_INT (-1)

/**
 * @brief Print extra DCI command line options.
 */
static void print_usage_addition(void)
{
    LOGI("DCI Aditional Options:\n");
    LOGI("      --clahe_en           [val] | CLAHE enable flag, range: {0,1}\n");
    LOGI("      --clahe_clip_value   [val] | CLAHE clip value, default follows json config\n");
    LOGI("      --clahe_local_ratio  [val] | CLAHE local ratio, default follows json config\n");
    LOGI("      --cf_gain_low        [val] | CF gain low, range: 5bit fixed, default follows json config\n");
    LOGI("      --cf_gain_mid        [val] | CF gain mid, range: 5bit fixed, default follows json config\n");
    LOGI("      --cf_gain_high       [val] | CF gain high, range: 5bit fixed, default follows json config\n");
    LOGI("      --cf_he_ratio        [val] | HE HE ratio, range: 5bit fixed, default follows json config\n");
    LOGI("      --shp_type           [val] | Sharp type, range: {0-disable, 1-sharp_full, 2-sharp_lite}\n");
    LOGI("      --shp_peaking_gain   [val] | Sharp peaking gain override, range: [0, 1023]\n");
    LOGI("\n");
}

/**
 * @brief Parse extra DCI command line options after the common parser.
 */
static int get_cmd_config_addition(int argc, char *const argv[], struct cmd_config_addition_dci *config)
{
    static const struct option g_cmd_args_options_dci[] = {
        {(char *)"clahe_en",          ARG_REQ, 0, 0},
        {(char *)"clahe_clip_value",  ARG_REQ, 0, 0},
        {(char *)"clahe_local_ratio", ARG_REQ, 0, 0},
        {(char *)"cf_gain_low",       ARG_REQ, 0, 0},
        {(char *)"cf_gain_mid",       ARG_REQ, 0, 0},
        {(char *)"cf_gain_high",      ARG_REQ, 0, 0},
        {(char *)"cf_he_ratio",       ARG_REQ, 0, 0},
        {(char *)"shp_type",          ARG_REQ, 0, 0},
        {(char *)"shp_peaking_gain",  ARG_REQ, 0, 0},
        {0,                           0,       0, 0}
    };

    config->clahe_en = -1;
    config->clahe_clip_value = -1.0f;
    config->clahe_local_ratio = -1;
    config->cf_gain_low = -1;
    config->cf_gain_mid = -1;
    config->cf_gain_high = -1;
    config->cf_he_ratio = -1;
    config->shp_type = -1;
    config->shp_peaking_gain = -1;

    // Reset optind to re-scan from argv[1], so that all options work regardless of position.
    optind = 1;
    // Suppress "unrecognized option" noise from common options via opterr=0.
    opterr = 0;
    int opt = -1;
    int idx = -1;
    while ((opt = getopt_long_only(argc, argv, "-", g_cmd_args_options_dci, &idx)) != -1) {
        if (opt != 0) {
            continue;
        }

        switch (idx) {
        case 0:  config->clahe_en = strtol(optarg, NULL, 10); break;
        case 1:  config->clahe_clip_value = strtod(optarg, NULL); break;
        case 2:  config->clahe_local_ratio = strtol(optarg, NULL, 10); break;
        case 3:  config->cf_gain_low = strtol(optarg, NULL, 10); break;
        case 4:  config->cf_gain_mid = strtol(optarg, NULL, 10); break;
        case 5:  config->cf_gain_high = strtol(optarg, NULL, 10); break;
        case 6:  config->cf_he_ratio = strtol(optarg, NULL, 10); break;
        case 7:  config->shp_type = strtol(optarg, NULL, 10); break;
        case 8: config->shp_peaking_gain = strtol(optarg, NULL, 10); break;
        default: break;
        }
        LOGI(" - get %dth option: %s = %s\n", idx, g_cmd_args_options_dci[idx].name, optarg);
    }

    return 0;
}

/**
 * @brief Convert the platform name from CLI into the prebuilt DCI platform id.
 */
static int get_platform_id(const char *platform_name)
{
    if (platform_name && (_stricmp(platform_name, "RK3572") == 0)) {
        return RK_PLATFORM_RK3572;
    }
    return RK_PLATFORM_RK3576;
}

/**
 * @brief Convert verify image format into the prebuilt DCI pixel format.
 */
static int get_dci_pixel_format(pixfmt_e src_fmt)
{
    switch (src_fmt) {
    case PIXFMT_YUV422P_10L:
    case PIXFMT_YUV422SP_10L:
    case PIXFMT_YUV422SP_NV20: return PIX_YUV422P_10;
    case PIXFMT_YUV420P_10L:
    case PIXFMT_YUV420SP_10L:
    case PIXFMT_YUV420SP_NV15: return PIX_YUV420P_10;
    case PIXFMT_RGB_10L:
    case PIXFMT_RGBA_10L:
    case PIXFMT_RGB_10LP:
    case PIXFMT_RGBA_10LP:     return PIX_RGB101010;
    case PIXFMT_YUV444P_10L:
    case PIXFMT_YUV444SP_10L:
    case PIXFMT_YUV444I_10L:
    case PIXFMT_YUV444SP_NV30:
    case PIXFMT_YUV444I_VU30:  return PIX_YUV444P_10;
    default:                   return pixfmt_is_yuv(src_fmt) ? PIX_YUV444P_10 : PIX_RGB101010;
    }
}

/**
 * @brief Configure a fixed YUV709F to RGB full-range CSC path for DCI output.
 */
static int init_rgb_output_csc(struct post_csc_convert_mode *mode, struct post_csc_coef *coef)
{
    memset(mode, 0, sizeof(*mode));
    memset(coef, 0, sizeof(*coef));
    mode->intput_color_encoding = DRM_COLOR_YCBCR_BT709;
    mode->output_color_encoding = DRM_COLOR_YCBCR_BT709;
    mode->is_input_yuv = true;
    mode->is_output_yuv = false;
    mode->is_input_full_range = true;
    mode->is_output_full_range = true;
    mode->swap_channels = 0;
    mode->plat = VOP_VERSION_RK3572;
    mode->pixel_depth = 10;
    mode->coef_precision = 13;

    return rockchip_calc_post_csc(NULL, coef, mode);
}

/**
 * @brief Run a 10-bit planar CSC conversion for RGB/YUV444 buffers.
 */
static void run_csc_with_coef_13bit(const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame,
    const struct post_csc_coef *csc_coefs, const struct post_csc_convert_mode *mode)
{
    const int img_w = (int)src_frame->wid;
    const int img_h = (int)src_frame->hgt;
    const int csc_min_vl_1 = mode->is_output_full_range ? 0 : (16 << (mode->pixel_depth - 8));
    const int csc_max_vl_1 = mode->is_output_full_range ? ((1 << mode->pixel_depth) - 1) : (235 << (mode->pixel_depth - 8));
    const int csc_min_vl_2 = csc_min_vl_1;
    const int csc_max_vl_2 = mode->is_output_yuv && !mode->is_output_full_range ? (240 << (mode->pixel_depth - 8)) : csc_max_vl_1;
    const int bit_num_0 = 13;
    const int offset0 = csc_coefs->csc_dc0;
    const int offset1 = csc_coefs->csc_dc1;
    const int offset2 = csc_coefs->csc_dc2;

    int src_color[3] = {0};
    int dst_color[3] = {0};
    ushort *p_src_y = (ushort *)pixfmt_frame_get_addr(src_frame, 0, NULL);
    ushort *p_src_u = (ushort *)pixfmt_frame_get_addr(src_frame, 1, NULL);
    ushort *p_src_v = (ushort *)pixfmt_frame_get_addr(src_frame, 2, NULL);
    ushort *p_dst_y = (ushort *)pixfmt_frame_get_addr(dst_frame, 0, NULL);
    ushort *p_dst_u = (ushort *)pixfmt_frame_get_addr(dst_frame, 1, NULL);
    ushort *p_dst_v = (ushort *)pixfmt_frame_get_addr(dst_frame, 2, NULL);

    for (int i = 0; i < img_h; i++) {
        for (int j = 0; j < img_w; j++) {
            src_color[0] = *p_src_y++;
            src_color[1] = *p_src_u++;
            src_color[2] = *p_src_v++;

            int a0 = csc_coefs->csc_coef00 * src_color[0];
            int a1 = csc_coefs->csc_coef01 * src_color[1];
            int a2 = csc_coefs->csc_coef02 * src_color[2];
            int a3 = csc_coefs->csc_coef10 * src_color[0];
            int a4 = csc_coefs->csc_coef11 * src_color[1];
            int a5 = csc_coefs->csc_coef12 * src_color[2];
            int a6 = csc_coefs->csc_coef20 * src_color[0];
            int a7 = csc_coefs->csc_coef21 * src_color[1];
            int a8 = csc_coefs->csc_coef22 * src_color[2];
            int csc_chl0 = a0 + a1 + a2;
            int csc_chl1 = a3 + a4 + a5;
            int csc_chl2 = a6 + a7 + a8;

            if (mode->plat == VOP_VERSION_RK3576) {
                dst_color[0] = csc_simple_round(csc_chl0, bit_num_0) + offset0;
                dst_color[1] = csc_simple_round(csc_chl1, bit_num_0) + offset1;
                dst_color[2] = csc_simple_round(csc_chl2, bit_num_0) + offset2;
            }
            else {
                dst_color[0] = csc_simple_round(csc_chl0 + offset0, bit_num_0);
                dst_color[1] = csc_simple_round(csc_chl1 + offset1, bit_num_0);
                dst_color[2] = csc_simple_round(csc_chl2 + offset2, bit_num_0);
            }

            dst_color[0] = CLIP(dst_color[0], csc_min_vl_1, csc_max_vl_1);
            dst_color[1] = CLIP(dst_color[1], csc_min_vl_2, csc_max_vl_2);
            dst_color[2] = CLIP(dst_color[2], csc_min_vl_2, csc_max_vl_2);
            *p_dst_y++ = dst_color[0];
            *p_dst_u++ = dst_color[1];
            *p_dst_v++ = dst_color[2];
        }
    }
}

/**
 * @brief  Fill an img_info_t for a YUV444 10-bit planar buffer.
 *
 * The DCI library expects planar layout. For 10-bit YUV444 this means
 * three planes (Y, U, V) each width*height samples, stored as 16-bit
 * values in little-endian.
 */
static void fill_img_info_10bit_planar(img_info_t *info, uint8_t *buf, int width, int height, int bits, bool is_yuv)
{
    memset(info, 0, sizeof(*info));
    info->plane_num = 3;
    int sample_size = (bits > 8) ? 2 : 1;

    for (int p = 0; p < 3; p++) {
        info->plane_info[p].ptr = buf + p * width * height * sample_size;
        info->plane_info[p].offset = 0;
        info->plane_info[p].pix_strd = 1;
        info->img_w[p] = width;
        info->img_h[p] = height;
        info->img_ws[p] = width;
        info->img_hs[p] = height;
    }
    info->img_bits = bits;
    info->is_yuv = is_yuv;
    info->is_rgb = !is_yuv;
}

/**
 * @brief Fill image plane metadata for the DCI prebuilt interface from a raster frame.
 */
static void fill_img_info(img_info_t *info, const pixfmt_frame_t *frame)
{
    memset(info, 0, sizeof(*info));
    const pixfmt_e fmt = frame->fmt;
    const int width = (int)frame->wid;
    const int height = (int)frame->hgt;
    info->img_bits = 10;
    info->is_yuv = pixfmt_is_yuv(fmt);
    info->is_rgb = pixfmt_is_rgb(fmt);

    info->img_w[0] = width;
    info->img_h[0] = height;
    info->img_ws[0] = (fmt == PIXFMT_RGB_10L) ? width * 3 : width;
    info->img_hs[0] = height;
    info->plane_info[0].ptr = pixfmt_frame_get_addr(frame, 0, NULL);
    info->plane_info[0].pix_strd = 1;

    if (fmt == PIXFMT_RGB_10L) {
        info->plane_num = 1;
        return;
    }

    info->plane_num = 3;

    const uint32_t nb_planes = frame->u.raster.nb_planes;
    for (int p = 1; p < 3; p++) {
        int plane_w = width;
        int plane_h = height;
        void *plane_ptr = NULL;
        if ((uint32_t)p < nb_planes) {
            plane_w = (int)frame->u.raster.planes[p].width;
            plane_h = (int)frame->u.raster.planes[p].height;
            plane_ptr = pixfmt_frame_get_addr(frame, p, NULL);
        }
        info->img_w[p] = plane_w;
        info->img_h[p] = plane_h;
        info->img_ws[p] = plane_w;
        info->img_hs[p] = plane_h;
        info->plane_info[p].ptr = plane_ptr;
        info->plane_info[p].pix_strd = 1;
    }
}

/* ------------------------------------------------------------------ */
/* Library struct translation                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate frame bos buffers with extra padding for the prebuilt PQ libraries.
 * @note The prebuilt DCI HW model may access a few samples past the active frame tail.
 */
static int dci_frame_alloc_padded(pixfmt_frame_t *frame)
{
    for (uint32_t i = 0; i < frame->nb_bos && i < PIXFMT_MAX_BOS; i++) {
        if (frame->bos[i].size == 0 || frame->bos[i].addr)
            continue;
        const size_t pad = (size_t)frame->wid * frame->hgt * 2; // one extra 16-bit plane
        const size_t legacy_size = (size_t)frame->wid * frame->hgt * 4 * 2;
        size_t alloc_size = frame->bos[i].size + pad;
        if (alloc_size < legacy_size)
            alloc_size = legacy_size;
        frame->bos[i].addr = calloc(alloc_size, 1);
        if (!frame->bos[i].addr) {
            LOGE("failed to allocate bos[%u] with size %zu!\n", i, alloc_size);
            return -1;
        }
    }
    return 0;
}

/**
 * @brief Build a file path for dumping intermediate image data.
 */
static void build_dump_path(char *path, size_t path_size, const char *output_dir, const char *tag, int frame_idx,
    pixfmt_e fmt, int width, int height)
{
    snprintf(path, path_size, "%s/%s_frm%d_%dx%d_%s.%s", output_dir, tag, frame_idx, width, height,
        pixfmt_short_name(fmt), pixfmt_exten_str(fmt));
}

/**
 * @brief Dump a planar raster frame into a standalone file.
 */
static int dump_image_file(const char *output_dir, const char *tag, int frame_idx,
    const pixfmt_frame_t *frame, int dither)
{
    char dump_path[1024] = {0};
    build_dump_path(dump_path, sizeof(dump_path), output_dir, tag, frame_idx, frame->fmt,
        (int)frame->wid, (int)frame->hgt);
    FILE *fp = fopen(dump_path, "wb");
    if (!fp) {
        LOGE("failed to create dump file '%s'! %s\n", dump_path, strerror(errno));
        return -1;
    }

    pixfmt_frame_t tmp = {};
    int ret = pixfmt_frame_init(&tmp, frame->fmt, (int)frame->wid, (int)frame->hgt,
        PIXFMT_LAYOUT_TYPE_RASTER);
    if (ret == 0)
        ret = pixfmt_frame_alloc(&tmp);
    if (ret == 0)
        ret = image_write_from_planar_frame(fp, frame, &tmp, 0, dither);
    pixfmt_frame_free(&tmp);
    fclose(fp);
    if (ret == 0) {
        LOGI("dump intermediate image to: %s\n", dump_path);
    }
    return ret;
}

/**
 * @brief Dump an 8-bit RGB frame to a raw file.
 */
static int dump_rgb888_frame(
    const char *output_dir, const char *tag, int frame_idx, const pixfmt_frame_t *frame)
{
    char dump_path[1024] = {0};
    build_dump_path(dump_path, sizeof(dump_path), output_dir, tag, frame_idx, frame->fmt,
        (int)frame->wid, (int)frame->hgt);
    FILE *fp = fopen(dump_path, "wb");
    if (!fp) {
        LOGE("failed to create dump file '%s'! %s\n", dump_path, strerror(errno));
        return -1;
    }

    int ret = image_write_frame(fp, frame, 0);
    fclose(fp);
    if (ret == 0) {
        LOGI("dump intermediate RGB data to: %s\n", dump_path);
    }
    return ret;
}


/**
 * @brief Dump a planar 10-bit RGB frame into an stb image file.
 */
static int write_rgb10bit_stb_image(const char *filename, const pixfmt_frame_t *rgb10_frame,
    int dither, const char *output_dir, int dump_flag, int frame_idx)
{
    pixfmt_frame_t rgb_frame = {};
    if (pixfmt_frame_init(&rgb_frame, PIXFMT_RGB888, (int)rgb10_frame->wid,
            (int)rgb10_frame->hgt, PIXFMT_LAYOUT_TYPE_RASTER) != 0)
        return -1;
    if (pixfmt_frame_alloc(&rgb_frame) != 0) {
        pixfmt_frame_free(&rgb_frame);
        return -1;
    }

    int ret = imgcvt_from_planar_frame(rgb10_frame, &rgb_frame, dither);
    if (ret == 0) {
        if (VERIFY_DBG_DUMP_ENABLED(dump_flag, VERIFY_DBG_DUMP_MED_IMG)) {
            ret = dump_rgb888_frame(output_dir, "dci_dbg_input_stb", frame_idx, &rgb_frame);
        }
    }
    if (ret == 0) {
        const int width = (int)rgb_frame.wid;
        const int height = (int)rgb_frame.hgt;
        const int pitch = (int)rgb_frame.u.raster.planes[0].row_pitch;
        ret = write_stb_image_auto(filename, width, height, 3, rgb_frame.bos[0].addr, pitch);
    }
    pixfmt_frame_free(&rgb_frame);
    return ret;
}

int main(int argc, char *const argv[])
{
    void *p_src_stb = NULL;
    pixfmt_frame_t src_raw_frame = {};
    pixfmt_frame_t src_stb_frame = {};
    pixfmt_frame_t src_frame = {};
    pixfmt_frame_t src_dci_frame = {};
    pixfmt_frame_t dst_frame = {};
    pixfmt_frame_t dst_raw_frame = {};
    pixfmt_frame_t shp_frame = {};
    pixfmt_frame_t rgb_frame = {};
    pixfmt_frame_t *p_final_frame = NULL;
    FILE *fp_src = NULL;
    FILE *fp_dst = NULL;
    FILE *fp_crc = NULL;
    dci_handle_t handle = NULL;
    sharp_full_handle_t sharp_full_handle = NULL;
    sharp_lite_handle_t sharp_lite_handle = NULL;
    bool bIsInputYuv = true;
    bool bIsOutputYuv = true;
    int crc_val = 0;
    int ret = 0;
    int nb_channels = 0;
    unsigned int src_crc = 0;
    unsigned int dst_crc = 0;
    bool is_src_stb_img = false;
    bool is_dst_stb_img = false;
    bool need_rgb_input_pack = false;
    bool enable_dump_med_img = false;
    bool can_calc_crc = false;
    int shp_type = 0;
    int crc_h_sub = 1;
    int crc_v_sub = 1;
    pixfmt_e dci_dst_fmt = PIXFMT_YUV444P_10L;
    pixfmt_e dci_src_dump_fmt = PIXFMT_YUV444P_10L;
    dci_proc_param_t dci_proc_param = {0};
    dci_init_param_t dci_init_param = {0};
    sharp_full_proc_param_t shpfull_proc_param = {0};
    sharp_full_init_param_t shpfull_init_param = {0};
    sharp_lite_proc_param_t shplite_proc_param = {0};
    sharp_lite_init_param_t shplite_init_param = {0};
    struct post_csc_convert_mode rgb_output_csc_mode {};
    // memset(&rgb_output_csc_mode, 0, sizeof(rgb_output_csc_mode));
    struct post_csc_coef rgb_output_csc_coef;

    /* parse cmd parameters */
    struct common_verify_cmd_config config = {0};
    ret = common_verify_arg_get_cmd_config(argc, argv, &config, true);
    if (ret < 0) {
        common_verify_arg_print_usage("dci_verify_demo");
        print_usage_addition();
        return ret;
    }
    common_verify_arg_dump_config(&config);

    struct cmd_config_addition_dci config2 = {0};
    ret = get_cmd_config_addition(argc, argv, &config2);
    LOGI("dump DCI config from cmd line:\n");
    // LOGI(" - clahe_en: %d\n", config2.clahe_en);
    // LOGI(" - clahe_clip_value: %.2f\n", config2.clahe_clip_value);
    // LOGI(" - clahe_local_ratio: %d\n", config2.clahe_local_ratio);
    // LOGI(" - cf_gain_low: %d\n", config2.cf_gain_low);
    // LOGI(" - cf_gain_mid: %d\n", config2.cf_gain_mid);
    // LOGI(" - cf_gain_high: %d\n", config2.cf_gain_high);
    // LOGI(" - cf_he_ratio: %d\n", config2.cf_he_ratio);
    LOGI(" - shp_type: %d\n", config2.shp_type);
    // LOGI(" - shp_peaking_gain: %d\n", config2.shp_peaking_gain);

    // check necessary parameters
    const bool write_crc = ((config.dump_flag & VERIFY_DBG_DUMP_CRC) != 0) && (config.crc_file[0] != '\0');
    if (write_crc) {
        snprintf(config.crc_file, 1024, "%s/dci_crc_out.dat", config.output_dir);
        LOGI(" - crc_file update to: '%s'!\n", config.crc_file);
    }

    is_src_stb_img = is_stb_image(config.input_file);
    is_dst_stb_img = is_stb_image(config.output_file);
    if (is_dst_stb_img && config.nb_frame != 1) {
        LOGE("stb image output only supports a single frame!\n");
        return -1;
    }

    if (config.mode != 4 && config.config_file[0] == '\0') {
        LOGE(" - config_file is not specified when dci_mode != 4\n");
        return -1;
    }
    if (is_dst_stb_img && !pixfmt_is_rgb((pixfmt_e)config.dst_fmt)) {
        LOGE("stb image output currently requires an RGB-family dst_fmt\n");
        return -1;
    }
    shp_type = config2.shp_type;
    enable_dump_med_img = VERIFY_DBG_DUMP_ENABLED(config.dump_flag, VERIFY_DBG_DUMP_MED_IMG);
    if (shp_type < 0 || shp_type > 2) {
        LOGW("invalid --shp_type value: %d, expected 0/1/2\n", shp_type);
        shp_type = 0;
    }

    if (is_src_stb_img) {
        int nb_channels = 0;
        p_src_stb = read_stb_image_auto(config.input_file, &config.src_wid, &config.src_hgt, &nb_channels, 3);
        if (p_src_stb) {
            config.nb_frame = 1;
            config.src_fmt = PIXFMT_RGB888;
            config.src_wid_vir = config.src_wid * 3;
            config.src_hgt_vir = config.src_hgt;
            bIsInputYuv = false;
            LOGW("stb image read success, src size: %dx%d, fmt: RGB888\n", config.src_wid, config.src_hgt);
            if (pixfmt_frame_init(&src_stb_frame, PIXFMT_RGB888, config.src_wid, config.src_hgt,
                    PIXFMT_LAYOUT_TYPE_RASTER) != 0)
                goto EXIT;
            src_stb_frame.bos[0].addr = p_src_stb;
            if (enable_dump_med_img) {
                dump_rgb888_frame(config.output_dir, "dci_dbg1_intput_stb", 0, &src_stb_frame);
            }
            if (config.dst_hgt != config.src_hgt || config.dst_wid != config.src_wid) {
                config.dst_hgt = config.src_hgt;
                config.dst_wid = config.src_wid;
                config.dst_wid_vir = MAX(config.dst_wid_vir,
                    ROUND_S32(config.dst_wid * pixfmt_pitch_ratio((pixfmt_e)config.dst_fmt)));
                config.dst_hgt_vir = MAX(config.dst_hgt_vir, config.dst_hgt);
                LOGW("dst size updated to: %dx%d, the resolution in dst filename '%s' might not match!\n",
                    config.dst_wid, config.dst_hgt, config.output_file);
            }
        }
        else
            goto EXIT;
    }
    else {
        fp_src = fopen(config.input_file, "rb");
        if (!fp_src) {
            LOGE("Failed to open the input file '%s'! %s\n", config.input_file, strerror(errno));
            ret = -1;
            goto EXIT;
        }
    }

    need_rgb_input_pack = pixfmt_is_rgb((pixfmt_e)config.src_fmt);

    if (!is_dst_stb_img) {
        fp_dst = fopen(config.output_file, "wb");
        if (!fp_dst) {
            LOGE("Failed to open the output file '%s'! %s\n", config.output_file, strerror(errno));
            ret = -1;
            goto EXIT;
        }
    }
    if (write_crc) {
        fp_crc = fopen(config.crc_file, "a");
        if (!fp_crc) {
            LOGW("Failed to open the crc output file '%s'! %s. CRC value will not be written!\n", config.crc_file,
                strerror(errno));
        }
    }

    dci_src_dump_fmt = pixfmt_get_def_planar((pixfmt_e)config.src_fmt, 10);
    if (common_verify_arg_get_frame(&config, false, &src_raw_frame) != 0 ||
        common_verify_arg_get_frame(&config, true, &dst_raw_frame) != 0)
    {
        ret = -1;
        goto EXIT;
    }
    if (pixfmt_frame_init(&src_frame, dci_src_dump_fmt, config.src_wid, config.src_hgt,
            PIXFMT_LAYOUT_TYPE_RASTER) != 0 ||
        pixfmt_frame_init(&dst_frame, dci_dst_fmt, config.dst_wid, config.dst_hgt,
            PIXFMT_LAYOUT_TYPE_RASTER) != 0)
    {
        ret = -1;
        goto EXIT;
    }
    if (dci_frame_alloc_padded(&src_frame) != 0 || dci_frame_alloc_padded(&dst_frame) != 0) {
        ret = -1;
        goto EXIT;
    }
    if (need_rgb_input_pack) {
        if (pixfmt_frame_init(&src_dci_frame, PIXFMT_RGB_10L, config.src_wid, config.src_hgt,
                PIXFMT_LAYOUT_TYPE_RASTER) != 0 ||
            dci_frame_alloc_padded(&src_dci_frame) != 0)
        {
            ret = -1;
            goto EXIT;
        }
    }
    if (shp_type > 0) {
        if (pixfmt_frame_init(&shp_frame, dci_dst_fmt, config.dst_wid, config.dst_hgt,
                PIXFMT_LAYOUT_TYPE_RASTER) != 0 ||
            dci_frame_alloc_padded(&shp_frame) != 0)
        {
            ret = -1;
            goto EXIT;
        }
    }
    if (is_dst_stb_img) {
        if (pixfmt_frame_init(&rgb_frame, PIXFMT_RGB_10LP, config.dst_wid, config.dst_hgt,
                PIXFMT_LAYOUT_TYPE_RASTER) != 0 ||
            dci_frame_alloc_padded(&rgb_frame) != 0)
        {
            ret = -1;
            goto EXIT;
        }
    }

    /* create handler */
    dciSetDefaultParams(&dci_proc_param);
    dci_proc_param.dci_enable = 1;
    dci_proc_param.dci_mode = config.mode >= 0 ? config.mode : 1;
    dci_proc_param.is_src_fullrange = (config.src_clrrng != PIXFMT_CLRRNG_LIMIT);
    dci_proc_param.pixel_format = get_dci_pixel_format((pixfmt_e)config.src_fmt);
    // dci_proc_param.clahe.enable = config2.clahe_en;
    // dci_proc_param.clahe.clip_value = config2.clahe_clip_value;
    // dci_proc_param.clahe.local_ratio = config2.clahe_local_ratio;
    // dci_proc_param.cf.gain_low = config2.cf_gain_low;
    // dci_proc_param.cf.gain_mid = config2.cf_gain_mid;
    // dci_proc_param.cf.gain_high = config2.cf_gain_high;
    // dci_proc_param.cf_he_ratio = config2.cf_he_ratio;

    dci_init_param.platform = get_platform_id(config.platform_name);
    dci_init_param.debug_dump_mask = (unsigned int)config.dump_flag;
    snprintf(dci_init_param.debug_path, sizeof(dci_init_param.debug_path), "%s", config.output_dir);
    shpfull_init_param.platform = dci_init_param.platform;
    shpfull_init_param.debug_dump_mask = dci_init_param.debug_dump_mask;
    snprintf(shpfull_init_param.debug_path, sizeof(shpfull_init_param.debug_path), "%s", config.output_dir);
    shplite_init_param.platform = dci_init_param.platform;
    shplite_init_param.debug_dump_mask = dci_init_param.debug_dump_mask;
    snprintf(shplite_init_param.debug_path, sizeof(shplite_init_param.debug_path), "%s", config.output_dir);

    if (ends_with(config.config_file, ".json", false)) {
        snprintf(dci_proc_param.config_path, sizeof(dci_proc_param.config_path), "%s", config.config_file);
        if (dci_proc_param.dci_mode >= 1 && dci_proc_param.dci_mode <= 3) {
            LOGE(" - for .json config file, dci_mode(%d) should NOT be in [1, 3]!\n", dci_proc_param.dci_mode);
            ret = -1;
            goto EXIT;
        }
    }
    else if (ends_with(config.config_file, ".bin", false)) {
        snprintf(dci_proc_param.reg_path, sizeof(dci_proc_param.reg_path), "%s", config.config_file);
        if (dci_proc_param.dci_mode != 1 && dci_proc_param.dci_mode != 2) {
            LOGE(" - for .bin reg file, dci_mode(%d) should be 1 or 2!\n", dci_proc_param.dci_mode);
            ret = -1;
            goto EXIT;
        }
    }
    else if (config.mode != 4) {
        LOGE("invalid config file suffix: %s !\n", config.config_file);
        ret = -1;
        goto EXIT;
    }
    if (shp_type == 1) {
        shpfull_proc_param.sharp_full_enable = 1;
        shpfull_proc_param.sharp_full_mode = ends_with(config.config_file, ".json", false) ? 0 : 1;
        // shpfull_proc_param.peaking_gain = (config2.shp_peaking_gain >= 0) ? config2.shp_peaking_gain : 320;
        snprintf(shpfull_proc_param.config_path, sizeof(shpfull_proc_param.config_path), "%s", config.config_file);
    }
    else if (shp_type == 2) {
        shplite_proc_param.sharp_lite_enable = 1;
        shplite_proc_param.legacy_config_mode = 0;
        if (ends_with(config.config_file, ".bin", false)) {
            if (config.mode == 1)
                shplite_proc_param.legacy_config_mode = 1;
            else if (config.mode == 2)
                shplite_proc_param.legacy_config_mode = 2;
        }
        shplite_proc_param.peaking_gain = (config2.shp_peaking_gain != SHP_OVERRIDE_INVALID_INT) ? config2.shp_peaking_gain
                                                                                                 : 320;
        snprintf(shplite_proc_param.config_path, sizeof(shplite_proc_param.config_path), "%s", config.config_file);

        shplite_proc_param.src_info.img_w[0] = config.src_wid;
        shplite_proc_param.src_info.img_h[0] = config.src_hgt;
        shplite_proc_param.src_info.img_ws[0] = config.src_wid;
        shplite_proc_param.src_info.img_hs[0] = config.src_hgt;
    }

    ret = dciVerifyInit(&handle, &dci_init_param);
    if (ret) {
        LOGE("failed to init handler! %d\n", ret);
        goto EXIT;
    }

    if (is_dst_stb_img) {
        ret = init_rgb_output_csc(&rgb_output_csc_mode, &rgb_output_csc_coef);
        if (ret) {
            LOGE("failed to init RGB output CSC! %d\n", ret);
            goto EXIT;
        }
    }
    if (shp_type == 1) {
        ret = sharpFullVerifyInit(&sharp_full_handle, &shpfull_init_param);
        if (ret) {
            LOGE("failed to init sharp_full handler! %d\n", ret);
            goto EXIT;
        }
    }
    else if (shp_type == 2) {
        ret = sharpLiteVerifyInit(&sharp_lite_handle, &shplite_init_param);
        if (ret) {
            LOGE("failed to init sharp_lite handler! %d\n", ret);
            goto EXIT;
        }
    }

    bIsInputYuv = pixfmt_is_yuv((pixfmt_e)config.src_fmt);
    bIsOutputYuv = pixfmt_is_yuv((pixfmt_e)config.dst_fmt);
    can_calc_crc = pixfmt_is_rgb((pixfmt_e)config.dst_fmt) ||
                   (pixfmt_get_chroma_subsampling((pixfmt_e)config.dst_fmt, &crc_h_sub, &crc_v_sub) == 0 &&
                       crc_h_sub == 1 && crc_v_sub == 1);

    for (int k = 0; k < config.nb_frame; k++) {
        if (is_src_stb_img) {
            // DCI library expects 10-bit planar YUV or RGB?
            // Currently DCI process expects planar layout, let's use 10bit planar
            ret = imgcvt_to_planar_frame(&src_stb_frame, &src_frame, 0);
        }
        else {
            ret = image_read_to_planar_frame(
                fp_src, &src_raw_frame, &src_frame, k, config.dither_up);
        }
        if (ret) {
            LOGE("Failed to read frame #%d from input file '%s'! %s\n", k, config.input_file, strerror(errno));
            break;
        }
        if (enable_dump_med_img) {
            ret = dump_image_file(
                config.output_dir, "dci_dbg2_input_10bit", k, &src_frame, config.dither_up);
        }

        if (can_calc_crc) {
            crc_val = calc_crc32_rtl_10bit_planar(src_frame.bos[0].addr, config.src_wid,
                config.src_hgt, config.src_wid * 2, bIsInputYuv);
            printf("src CRC (%s MSB order) of frame #%04d: 0x%08X\n", bIsInputYuv ? "VYU" : "RGB", k, crc_val);
        }

        if (need_rgb_input_pack) {
            ret = imgcvt_from_planar_frame(&src_frame, &src_dci_frame, config.dither_up);
            if (ret) {
                LOGE("failed to convert frame #%d from RGB_PLANAR10LSB to RGB_101010LSB\n", k);
                break;
            }
        }

        fill_img_info(&dci_proc_param.src_info, need_rgb_input_pack ? &src_dci_frame : &src_frame);
        fill_img_info(&dci_proc_param.dst_info, &dst_frame);
        dci_proc_param.frame_idx = k;
        dci_proc_param.frame_num = config.nb_frame;

        ret = dciVerifyProc(handle, &dci_proc_param);
        if (ret) {
            LOGE("dciVerifyProc failed on frame #%d, ret=%d\n", k, ret);
            break;
        }
        if (enable_dump_med_img) {
            ret = dump_image_file(
                config.output_dir, "dci_dbg3_output_dci_10bit", k, &dst_frame, config.dither_dn);
        }

        p_final_frame = &dst_frame;
        if (shp_type > 0) {
            if (shp_type == 1) {
                fill_img_info(&shpfull_proc_param.src_info, &dst_frame);
                fill_img_info(&shpfull_proc_param.dst_info, &shp_frame);
                shpfull_proc_param.frame_idx = k;
                shpfull_proc_param.frame_num = config.nb_frame;
                ret = sharpFullVerifyProc(sharp_full_handle, &shpfull_proc_param);
                if (ret) {
                    LOGE("sharpFullVerifyProc failed on frame #%d, ret=%d\n", k, ret);
                    break;
                }
            }
            else if (shp_type == 2) {
                fill_img_info(&shplite_proc_param.src_info, &dst_frame);
                fill_img_info(&shplite_proc_param.dst_info, &shp_frame);
                shplite_proc_param.frame_idx = k;
                ret = sharpLiteVerifyProc(sharp_lite_handle, &shplite_proc_param);
                if (ret) {
                    LOGE("sharpLiteVerifyProc failed on frame #%d, ret=%d\n", k, ret);
                    break;
                }
            }
            p_final_frame = &shp_frame;
            if (enable_dump_med_img) {
                ret = dump_image_file(
                    config.output_dir, "dci_dbg4_output_shp", k, &shp_frame, config.dither_dn);
            }
        }

        if (is_dst_stb_img) {
            run_csc_with_coef_13bit(
                p_final_frame, &rgb_frame, &rgb_output_csc_coef, &rgb_output_csc_mode);
            if (enable_dump_med_img) {
                ret = dump_image_file(
                    config.output_dir, "dci_dbg5_output_y2r", k, &rgb_frame, config.dither_dn);
            }
            p_final_frame = &rgb_frame;

            /* Convert 10bit RGB planar to 8bit interleaved RGB before stb output. */
            ret = write_rgb10bit_stb_image(config.output_file, &rgb_frame, config.dither_dn,
                config.output_dir, config.dump_flag, k);
            if (ret)
                break;
        }
        else {
            ret = image_write_from_planar_frame(
                fp_dst, p_final_frame, &dst_raw_frame, k, config.dither_dn);
            if (ret) {
                LOGE("failed to write frame #%d to output file '%s'\n", k, config.output_file);
                break;
            }
            if (config.nb_frame == 1) {
                image_write_from_planar_frame(
                    fp_dst, &src_frame, &src_raw_frame, 0, config.dither_dn);
            }
        }

        if (can_calc_crc) {
            dst_crc = calc_crc32_rtl_10bit_planar(p_final_frame->bos[0].addr, config.dst_wid,
                config.dst_hgt, config.dst_wid * 2, bIsOutputYuv);
            LOGI("dst CRC (%s MSB order) of frame #%04d: 0x%08X\n", bIsOutputYuv ? "VYU" : "RGB", k, dst_crc);
            if (fp_crc) {
                fprintf(fp_crc, "input: %s, config: %s, crc of frame #%04d: 0x%08X\n", get_basename(config.input_file),
                    get_basename(config.config_file[0] ? config.config_file : "mode_only"), k, dst_crc);
            }
        }
    }

EXIT:
    if (sharp_full_handle)
        sharpFullVerifyDeinit(sharp_full_handle);
    if (sharp_lite_handle)
        sharpLiteVerifyDeinit(sharp_lite_handle);
    if (handle)
        dciVerifyDeinit(handle);
    if (fp_src)
        fclose(fp_src);
    if (fp_dst)
        fclose(fp_dst);
    if (fp_crc)
        fclose(fp_crc);
    pixfmt_frame_free(&src_frame);
    pixfmt_frame_free(&src_dci_frame);
    pixfmt_frame_free(&dst_frame);
    pixfmt_frame_free(&shp_frame);
    pixfmt_frame_free(&rgb_frame);
    if (p_src_stb)
        free_stb_image_auto((uint8_t *)p_src_stb);

    if (ret == 0) {
        LOGI("verify done. please check the output file: %s\n", config.output_file);
    }
    return ret;
}