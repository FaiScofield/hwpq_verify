/**
 * @copyright Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @description: csc_verify_demo.c
 * @author: vance.wu@rock-chips.com
 * @create: 2025-09-05
 * @modify: 2026-06-09
 */

#include "verify_img_io.h"
#include "verify_cmd_parser.h"
#include "verify_crc32.h"
#include "rockchip_post_csc.h"
#include "rockchip_post_csc2.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>


struct cmd_config_addition_csc {
    struct post_csc_convert_mode convert_mode;
    struct post_csc bcsh_cfg;

    char mode_str[32];
    bool b_use_float_coef; // {0, 1} TODO
    bool b_use_old_method; // [0, 1]
    int reg_dump_type;     // [0, 2]
};

struct csc_coef_float {
    float mat[9];
    float vec[3];
};

void print_usage_addition()
{
    LOGI("CSC Aditional Options:\n");
    LOGI("      --bright         [val] | BCSH.brightness, range: [0, 511], default: 256\n");
    LOGI("      --contrast       [val] | BCSH.contrast,   range: [0, 511], default: 256\n");
    LOGI("      --saturation     [val] | BCSH.saturation, range: [0, 511], default: 256\n");
    LOGI("      --hue            [val] | BCSH.hue,        range: [0, 511], default: 256\n");
    LOGI("      --r_gain         [val] | BCSH.r_gain,     range: [0, 511], default: 256\n");
    LOGI("      --g_gain         [val] | BCSH.g_gain,     range: [0, 511], default: 256\n");
    LOGI("      --b_gain         [val] | BCSH.b_gain,     range: [0, 511], default: 256\n");
    LOGI("      --r_ofs          [val] | BCSH.r_offset ,  range: [0, 511], default: 256\n");
    LOGI("      --g_ofs          [val] | BCSH.g_offset ,  range: [0, 511], default: 256\n");
    LOGI("      --b_ofs          [val] | BCSH.b_offset ,  range: [0, 511], default: 256\n");
    LOGI("  -M  --csc_mode       [val] | csc mode string like: '709l_to_rgbf', default: 'NULL'\n");
    LOGI("  -D  --pixel_depth    [val] | pixel depth, range: {8,10}, default: 10bit\n");
    LOGI("  -P  --coef_precision [val] | coef precision, range: {8,10,13}, default: 10bit\n");
    LOGI("  -d  --reg_dump_type  [val] | dump type for register values, range: [0, 2]: 0-none, 1-cluster, 2-vp\n");
    LOGI("  -O  --use_old_method       | use old method, range: [0, 1], default: 0\n");

    LOGI("\n");
}

int get_cmd_config_addition(int argc, char *const argv[], struct cmd_config_addition_csc *config)
{
    static const struct option g_cmd_args_options_csc[] = {
        {(char *)"bright",         ARG_REQ,  0, 0  }, // 0
        {(char *)"contrast",       ARG_REQ,  0, 0  }, // 1
        {(char *)"saturation",     ARG_REQ,  0, 0  }, // 2
        {(char *)"hue",            ARG_REQ,  0, 0  }, // 3
        {(char *)"r_gain",         ARG_REQ,  0, 0  }, // 4
        {(char *)"g_gain",         ARG_REQ,  0, 0  },
        {(char *)"b_gain",         ARG_REQ,  0, 0  },
        {(char *)"r_offset",       ARG_REQ,  0, 0  }, // 7
        {(char *)"g_offset",       ARG_REQ,  0, 0  },
        {(char *)"b_offset",       ARG_REQ,  0, 0  },
        {(char *)"csc_mode",       ARG_REQ,  0, 'M'},
        {(char *)"pixel_depth",    ARG_REQ,  0, 'D'},
        {(char *)"coef_precision", ARG_REQ,  0, 'P'},
        {(char *)"reg_dump_type",  ARG_REQ,  0, 'd'},
        {(char *)"use_old_method", ARG_NONE, 0, 'O'},
        {0,                        0,        0, 0  }  // end of option list
    };

    config->convert_mode.plat = VOP_VERSION_RK3572;
    config->convert_mode.swap_channels = 0; // always be 0 in this file!
    config->convert_mode.pixel_depth = 10;
    config->convert_mode.coef_precision = 10;
    config->bcsh_cfg.brightness = 256;
    config->bcsh_cfg.contrast = 256;
    config->bcsh_cfg.saturation = 256;
    config->bcsh_cfg.hue = 256;
    config->bcsh_cfg.r_gain = 256;
    config->bcsh_cfg.g_gain = 256;
    config->bcsh_cfg.b_gain = 256;
    config->bcsh_cfg.r_offset = 256;
    config->bcsh_cfg.g_offset = 256;
    config->bcsh_cfg.b_offset = 256;
    config->bcsh_cfg.csc_enable = 1;

    // Reset optind to re-scan from argv[1], so that all options work regardless of position.
    optind = 1;
    // Suppress "unrecognized option" noise from common options via opterr=0.
    opterr = 0;
    int opt = -1;
    int idx = -1;
    while ((opt = getopt_long(argc, argv, "-M:D:P:d:O", g_cmd_args_options_csc, &idx)) != -1) {
        switch (opt) {
        case 0: {
            switch (idx) {
            case 0: config->bcsh_cfg.brightness = strtol(optarg, NULL, 10); break;
            case 1: config->bcsh_cfg.contrast = strtol(optarg, NULL, 10); break;
            case 2: config->bcsh_cfg.saturation = strtol(optarg, NULL, 10); break;
            case 3: config->bcsh_cfg.hue = strtol(optarg, NULL, 10); break;
            case 4: config->bcsh_cfg.r_gain = strtol(optarg, NULL, 10); break;
            case 5: config->bcsh_cfg.g_gain = strtol(optarg, NULL, 10); break;
            case 6: config->bcsh_cfg.b_gain = strtol(optarg, NULL, 10); break;
            case 7: config->bcsh_cfg.r_offset = strtol(optarg, NULL, 10); break;
            case 8: config->bcsh_cfg.g_offset = strtol(optarg, NULL, 10); break;
            case 9: config->bcsh_cfg.b_offset = strtol(optarg, NULL, 10); break;
            }
            LOGI(" - get %dth option: %s = %s\n", idx, g_cmd_args_options_csc[idx].name, optarg);
        } break;
        case 'M': strncpy(config->mode_str, optarg, 32); break;
        case 'D': config->convert_mode.pixel_depth = strtol(optarg, NULL, 10); break;
        case 'P': config->convert_mode.coef_precision = strtol(optarg, NULL, 10); break;
        case 'd': config->reg_dump_type = strtol(optarg, NULL, 10); break;
        case 'O': config->b_use_old_method = 1; break;
        default:  break;
        }
    }

    return 0;
}

/* parse json cmd_config */
int parse_csc_config(const char *cfg_path, struct post_csc_coef *coef, struct post_csc *bcsh, struct post_csc_convert_mode *mode)
{
    if (!cfg_path || !coef) {
        LOGE("invalid input arguments!\n");
        return -1;
    }

    // open cmd_config file and get root node
    uint len = 0;
    char *cfg_text = NULL;
    FILE *fp = fopen(cfg_path, "r");
    if (!fp) {
        LOGE("open cfg file fail! %s. %s\n", cfg_path, strerror(errno));
        return -1;
    }
    if (fseek(fp, 0, SEEK_END) != 0 || (len = ftell(fp)) == 0 || fseek(fp, 0, SEEK_SET) != 0) {
        LOGE("cfg file len (%u) error! %s\n", len, strerror(errno));
        fclose(fp);
        return -1;
    }
    cfg_text = (char *)malloc(len + 1);
    if (!cfg_text) {
        LOGE("failed to malloc cfg_text with len: %u! %s\n", len + 1, strerror(errno));
        fclose(fp);
        return -1;
    }
    uint read_size = fread(cfg_text, 1, len, fp);
    if (read_size != len) {
        LOGE("read cfg text fail! %s\n", strerror(errno));
        fclose(fp);
        return -1;
    };
    fclose(fp);

    // get csc root node
    cJSON *cfg_root = cJSON_Parse(cfg_text);
    if (cfg_root == NULL) {
        free(cfg_text);
        LOGE("cJSON_Parse fail! %s\n", cJSON_GetErrorPtr());
        return -1;
    }
    cJSON *node_csc = cfg_root;
    if (cJSON_HasObjectItem(node_csc, "pq_tuning_param")) {
        node_csc = cJSON_GetObjectItem(node_csc, "pq_tuning_param");
    }
    if (cJSON_HasObjectItem(node_csc, "csc")) {
        node_csc = cJSON_GetObjectItem(node_csc, "csc");
    }

    int ret = 0;
    int pixel_depth = 10, precision = 10, passthrough = 1, mode_idx = -1;
    int csc_coefsx13[13] = {0};
    struct post_csc bcsh_cfg = {0};
    const struct post_csc_convert_mode *convert_mode = NULL;

    // parse csc configs
    if (cJSON_HasObjectItem(node_csc, "cscPassthrough")) {
        passthrough = cJSON_GetObjectItem(node_csc, "cscPassthrough")->valueint;
        LOGI("\t- load cscPassthrough: %d\n", passthrough);
    }
    if (cJSON_HasObjectItem(node_csc, "cscPixelDepth")) {
        pixel_depth = cJSON_GetObjectItem(node_csc, "cscPixelDepth")->valueint;
        LOGI("\t- load cscPixelDepth: %d\n", pixel_depth);
    }
    if (cJSON_HasObjectItem(node_csc, "cscCoefPrecision")) {
        precision = cJSON_GetObjectItem(node_csc, "cscCoefPrecision")->valueint;
        LOGI("\t- load cscCoefPrecision: %d\n", precision);
    }
    if (cJSON_HasObjectItem(node_csc, "cscConvertMode")) {
        mode_idx = cJSON_GetObjectItem(node_csc, "cscConvertMode")->valueint;
        LOGI("\t- load cscConvertMode: %d (%s)\n", mode_idx, g_supported_csc_mode_str[mode_idx]);
        if (mode_idx >= 0 && mode_idx < CSC_MODE_MAX) {
            convert_mode = &g_supported_standard_convert_mode[mode_idx];
            if (mode) {
                memcpy(mode, convert_mode, sizeof(struct post_csc_convert_mode));
                mode->plat = VOP_VERSION_RK3572;
                mode->pixel_depth = pixel_depth;
                mode->coef_precision = precision;
            }
        }
    }

    CHECK_GET_JSON_ITEM(node_csc, "cscEnable", bcsh_cfg.csc_enable, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscBrightness", bcsh_cfg.brightness, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscHue", bcsh_cfg.hue, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscContrast", bcsh_cfg.contrast, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscSaturation", bcsh_cfg.saturation, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscRGain", bcsh_cfg.r_gain, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscGGain", bcsh_cfg.g_gain, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscBGain", bcsh_cfg.b_gain, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscROffset", bcsh_cfg.r_offset, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscGOffset", bcsh_cfg.g_offset, valueint);
    CHECK_GET_JSON_ITEM(node_csc, "cscBOffset", bcsh_cfg.b_offset, valueint);
    if (bcsh) {
        memcpy(bcsh, &bcsh_cfg, sizeof(struct post_csc));
    }

    csc_coefsx13[12] = 1; //cJSON_GetObjectItem(node_csc, "cscEnable")->valueint;
    if (cJSON_HasObjectItem(node_csc, "cscMatrix") && cJSON_HasObjectItem(node_csc, "cscVector")) {
        cJSON *node_matrix = cJSON_GetObjectItem(node_csc, "cscMatrix");
        cJSON *node_vector = cJSON_GetObjectItem(node_csc, "cscVector");
        const int sieze_matrix = cJSON_GetArraySize(node_matrix);
        const int sieze_vector = cJSON_GetArraySize(node_vector);
        if (sieze_matrix != 9 || sieze_vector != 3) {
            LOGE("cscMatrix or cscVector size error! %d / %d\n", sieze_matrix, sieze_vector);
            ret = -1;
        }
        else {
            for (int i = 0; i < 9; i++) {
                csc_coefsx13[i] = cJSON_GetArrayItem(node_matrix, i)->valueint;
            }
            csc_coefsx13[9] = cJSON_GetArrayItem(node_vector, 0)->valueint;
            csc_coefsx13[10] = cJSON_GetArrayItem(node_vector, 1)->valueint;
            csc_coefsx13[11] = cJSON_GetArrayItem(node_vector, 2)->valueint;
        }
    }

    // adjust csc coefs if necessary
    if (passthrough == 0 && convert_mode) {
        struct post_csc_convert_mode mode;
        memcpy(&mode, convert_mode, sizeof(struct post_csc_convert_mode));
        mode.plat = VOP_VERSION_RK3572;
        mode.pixel_depth = pixel_depth;
        mode.coef_precision = precision;
        ret = rockchip_calc_post_csc(&bcsh_cfg, coef, &mode);
        ret = rockchip_calc_post_csc_coefs(&bcsh_cfg, coef, &mode);
        LOGI("\t- get csc coefs from convert mode...\n");
    }
    else {
        memcpy(coef, csc_coefsx13, sizeof(struct post_csc_coef));
        coef->range_type = convert_mode ? convert_mode->is_output_full_range : -1;
        LOGI("\t- load csc coefs from cscMatrix & cscVector...\n");
    }

    cJSON_Delete(cfg_root);
    free(cfg_text);

    return ret;
}

void run_csc_with_coef(const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame,
    const struct post_csc_coef *csc_coefs, const struct post_csc_convert_mode *mode)
{
    const int img_w = (int)src_frame->wid;
    const int img_h = (int)src_frame->hgt;
    const pixfmt_e planar_fmt = src_frame->fmt;
    void *src_planes[3] = {NULL, NULL, NULL};
    void *dst_planes[3] = {NULL, NULL, NULL};
    pixfmt_frame_get_addr(src_frame, 0, src_planes);
    pixfmt_frame_get_addr(dst_frame, 0, dst_planes);
    const int csc_min_vl_1 = mode->is_output_full_range ? 0 : (16 << (mode->pixel_depth - 8));
    const int csc_max_vl_1 = mode->is_output_full_range ? ((1 << mode->pixel_depth) - 1) : (235 << (mode->pixel_depth - 8));
    const int csc_min_vl_2 = csc_min_vl_1;
    const int csc_max_vl_2 = mode->is_output_yuv && !mode->is_output_full_range ? (240 << (mode->pixel_depth - 8)) : csc_max_vl_1;

    const int bit_num_0 = mode->coef_precision;
    const int offset0 = csc_coefs->csc_dc0;
    const int offset1 = csc_coefs->csc_dc1;
    const int offset2 = csc_coefs->csc_dc2;

    int src_color[3] = {0};
    int dst_color[3] = {0};

    if (planar_fmt == PIXFMT_RGB_10LP || planar_fmt == PIXFMT_YUV444P_10L) {
        // 10bit YUV444P or RGB planar
        ushort *p_src_y = (ushort *)src_planes[0];
        ushort *p_src_u = (ushort *)src_planes[1];
        ushort *p_src_v = (ushort *)src_planes[2];
        ushort *p_dst_y = (ushort *)dst_planes[0];
        ushort *p_dst_u = (ushort *)dst_planes[1];
        ushort *p_dst_v = (ushort *)dst_planes[2];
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
                    /* (M * Channel >> nb_shift) + Offset. low precision! */
                    dst_color[0] = csc_simple_round(csc_chl0, bit_num_0) + offset0;
                    dst_color[1] = csc_simple_round(csc_chl1, bit_num_0) + offset1;
                    dst_color[2] = csc_simple_round(csc_chl2, bit_num_0) + offset2;
                }
                else {
                    /* (M * Channel + Offset) >> nb_shift. use this after RK3576! */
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
    else if (planar_fmt == PIXFMT_RGB888_P || planar_fmt == PIXFMT_YUV444P_YU24) {
        // 8bit YUV444P or RGB planar
        uchar *p_src_y = (uchar *)src_planes[0];
        uchar *p_src_u = (uchar *)src_planes[1];
        uchar *p_src_v = (uchar *)src_planes[2];
        uchar *p_dst_y = (uchar *)dst_planes[0];
        uchar *p_dst_u = (uchar *)dst_planes[1];
        uchar *p_dst_v = (uchar *)dst_planes[2];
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
                    /* (M * Channel >> nb_shift) + Offset. low precision! */
                    dst_color[0] = csc_simple_round(csc_chl0, bit_num_0) + offset0;
                    dst_color[1] = csc_simple_round(csc_chl1, bit_num_0) + offset1;
                    dst_color[2] = csc_simple_round(csc_chl2, bit_num_0) + offset2;
                }
                else {
                    /* (M * Channel + Offset) >> nb_shift. use this after RK3576! */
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
    else if (mode->is_input_yuv && mode->is_output_yuv && planar_fmt == PIXFMT_YUV422P_YU16) {
        // Y2Y for 8bit YUV422P
        uchar *p_src_y = (uchar *)src_planes[0];
        uchar *p_src_u = (uchar *)src_planes[1];
        uchar *p_src_v = (uchar *)src_planes[2];
        uchar *p_dst_y = (uchar *)dst_planes[0];
        uchar *p_dst_u = (uchar *)dst_planes[1];
        uchar *p_dst_v = (uchar *)dst_planes[2];

        int src_luma[2] = {0};
        for (int i = 0; i < img_h; i++) {
            for (int j = 0; j < img_w / 2; j++) {
                const int idx_y = i * img_w + j * 2;
                const int idx_c = i * img_w / 2 + j;
                src_luma[0] = p_src_y[idx_y + 0];
                src_luma[1] = p_src_y[idx_y + 1];
                src_color[0] = (src_luma[0] + src_luma[1] + 1) >> 1;
                src_color[1] = p_src_u[idx_c];
                src_color[2] = p_src_v[idx_c];

                int dy0 = csc_coefs->csc_coef00 * src_luma[0] + csc_coefs->csc_coef01 * src_color[1] +
                          csc_coefs->csc_coef02 * src_color[2];
                int dy1 = csc_coefs->csc_coef00 * src_luma[1] + csc_coefs->csc_coef01 * src_color[1] +
                          csc_coefs->csc_coef02 * src_color[2];
                int du = csc_coefs->csc_coef10 * src_color[0] + csc_coefs->csc_coef11 * src_color[1] +
                         csc_coefs->csc_coef12 * src_color[2];
                int dv = csc_coefs->csc_coef20 * src_color[0] + csc_coefs->csc_coef21 * src_color[1] +
                         csc_coefs->csc_coef22 * src_color[2];
                if (mode->plat == VOP_VERSION_RK3576) {
                    /* (M * Channel >> nb_shift) + Offset. low precision! */
                    dy0 = csc_simple_round(dy0, bit_num_0) + offset0;
                    dy1 = csc_simple_round(dy1, bit_num_0) + offset0;
                    du = csc_simple_round(du, bit_num_0) + offset1;
                    dv = csc_simple_round(dv, bit_num_0) + offset2;
                }
                else {
                    /* (M * Channel + Offset) >> nb_shift. use this after RK3576! */
                    dy0 = csc_simple_round(dy0 + offset0, bit_num_0);
                    dy1 = csc_simple_round(dy1 + offset0, bit_num_0);
                    du = csc_simple_round(du + offset1, bit_num_0);
                    dv = csc_simple_round(dv + offset2, bit_num_0);
                }
                p_dst_y[idx_y + 0] = CLIP(dy0, csc_min_vl_1, csc_max_vl_1);
                p_dst_y[idx_y + 1] = CLIP(dy1, csc_min_vl_1, csc_max_vl_1);
                p_dst_u[idx_c] = CLIP(du, csc_min_vl_2, csc_max_vl_2);
                p_dst_v[idx_c] = CLIP(dv, csc_min_vl_2, csc_max_vl_2);
            }
        }
    }
    else if (mode->is_input_yuv && mode->is_output_yuv && planar_fmt == PIXFMT_YUV420P_YU12) {
        // Y2Y for 8bit YUV420P
        uchar *p_src_y = (uchar *)src_planes[0];
        uchar *p_src_u = (uchar *)src_planes[1];
        uchar *p_src_v = (uchar *)src_planes[2];
        uchar *p_dst_y = (uchar *)dst_planes[0];
        uchar *p_dst_u = (uchar *)dst_planes[1];
        uchar *p_dst_v = (uchar *)dst_planes[2];

        int src_luma[4] = {0};
        for (int i = 0; i < img_h / 2; i++) {
            for (int j = 0; j < img_w / 2; j++) {
                const int idx_y0 = i * 2 * img_w + j * 2;
                const int idx_y1 = idx_y0 + img_w;
                const int idx_uv = i * img_w / 2 + j;
                src_luma[0] = p_src_y[idx_y0 + 0];
                src_luma[1] = p_src_y[idx_y0 + 1];
                src_luma[2] = p_src_y[idx_y1 + 0];
                src_luma[3] = p_src_y[idx_y1 + 1];
                src_color[0] = (src_luma[0] + src_luma[1] + src_luma[2] + src_luma[3] + 2) >> 2;
                src_color[1] = p_src_u[idx_uv];
                src_color[2] = p_src_v[idx_uv];

                int dy0 = csc_coefs->csc_coef00 * src_luma[0] + csc_coefs->csc_coef01 * src_color[1] +
                          csc_coefs->csc_coef02 * src_color[2];
                int dy1 = csc_coefs->csc_coef00 * src_luma[1] + csc_coefs->csc_coef01 * src_color[1] +
                          csc_coefs->csc_coef02 * src_color[2];
                int dy2 = csc_coefs->csc_coef00 * src_luma[2] + csc_coefs->csc_coef01 * src_color[1] +
                          csc_coefs->csc_coef02 * src_color[2];
                int dy3 = csc_coefs->csc_coef00 * src_luma[3] + csc_coefs->csc_coef01 * src_color[1] +
                          csc_coefs->csc_coef02 * src_color[2];
                int du = csc_coefs->csc_coef10 * src_color[0] + csc_coefs->csc_coef11 * src_color[1] +
                         csc_coefs->csc_coef12 * src_color[2];
                int dv = csc_coefs->csc_coef20 * src_color[0] + csc_coefs->csc_coef21 * src_color[1] +
                         csc_coefs->csc_coef22 * src_color[2];
                if (mode->plat == VOP_VERSION_RK3576) {
                    /* (M * Channel >> nb_shift) + Offset. low precision! */
                    dy0 = csc_simple_round(dy0, bit_num_0) + offset0;
                    dy1 = csc_simple_round(dy1, bit_num_0) + offset0;
                    dy2 = csc_simple_round(dy2, bit_num_0) + offset0;
                    dy3 = csc_simple_round(dy3, bit_num_0) + offset0;
                    du = csc_simple_round(du, bit_num_0) + offset1;
                    dv = csc_simple_round(dv, bit_num_0) + offset2;
                }
                else {
                    /* (M * Channel + Offset) >> nb_shift. use this after RK3576! */
                    dy0 = csc_simple_round(dy0 + offset0, bit_num_0);
                    dy1 = csc_simple_round(dy1 + offset0, bit_num_0);
                    dy2 = csc_simple_round(dy2 + offset0, bit_num_0);
                    dy3 = csc_simple_round(dy3 + offset0, bit_num_0);
                    du = csc_simple_round(du + offset1, bit_num_0);
                    dv = csc_simple_round(dv + offset2, bit_num_0);
                }
                p_dst_y[idx_y0 + 0] = CLIP(dy0, csc_min_vl_1, csc_max_vl_1);
                p_dst_y[idx_y0 + 1] = CLIP(dy1, csc_min_vl_1, csc_max_vl_1);
                p_dst_y[idx_y1 + 0] = CLIP(dy2, csc_min_vl_1, csc_max_vl_1);
                p_dst_y[idx_y1 + 1] = CLIP(dy3, csc_min_vl_1, csc_max_vl_1);
                p_dst_u[idx_uv] = CLIP(du, csc_min_vl_2, csc_max_vl_2);
                p_dst_v[idx_uv] = CLIP(dv, csc_min_vl_2, csc_max_vl_2);
            }
        }
    }
    else {
        LOGE("%s: unsupported planar format %d!\n", __func__, planar_fmt);
    }
}

void run_csc_with_coef_float(const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame,
    const struct csc_coef_float *csc_coefs_fp, const struct post_csc_convert_mode *mode)
{
    const int img_w = (int)src_frame->wid;
    const int img_h = (int)src_frame->hgt;
    const pixfmt_e planar_fmt = src_frame->fmt;
    void *src_planes[3] = {NULL, NULL, NULL};
    void *dst_planes[3] = {NULL, NULL, NULL};
    pixfmt_frame_get_addr(src_frame, 0, src_planes);
    pixfmt_frame_get_addr(dst_frame, 0, dst_planes);
    const int csc_min_vl_1 = mode->is_output_full_range ? 0 : (16 << (mode->pixel_depth - 8));
    const int csc_max_vl_1 = mode->is_output_full_range ? ((1 << mode->pixel_depth) - 1) : (235 << (mode->pixel_depth - 8));
    const int csc_min_vl_2 = csc_min_vl_1;
    const int csc_max_vl_2 = mode->is_output_yuv && !mode->is_output_full_range ? (240 << (mode->pixel_depth - 8)) : csc_max_vl_1;

    const float offset0 = csc_coefs_fp->vec[0];
    const float offset1 = csc_coefs_fp->vec[1];
    const float offset2 = csc_coefs_fp->vec[2];

    int src_color[3] = {0};
    int dst_color[3] = {0};

    if (planar_fmt == PIXFMT_RGB_10LP || planar_fmt == PIXFMT_YUV444P_10L) {
        ushort *p_src_y = (ushort *)src_planes[0];
        ushort *p_src_u = (ushort *)src_planes[1];
        ushort *p_src_v = (ushort *)src_planes[2];
        ushort *p_dst_y = (ushort *)dst_planes[0];
        ushort *p_dst_u = (ushort *)dst_planes[1];
        ushort *p_dst_v = (ushort *)dst_planes[2];
        for (int i = 0; i < img_h; i++) {
            for (int j = 0; j < img_w; j++) {
                src_color[0] = *p_src_y++;
                src_color[1] = *p_src_u++;
                src_color[2] = *p_src_v++;

                float a0 = csc_coefs_fp->mat[0] * src_color[0];
                float a1 = csc_coefs_fp->mat[1] * src_color[1];
                float a2 = csc_coefs_fp->mat[2] * src_color[2];
                float a3 = csc_coefs_fp->mat[3] * src_color[0];
                float a4 = csc_coefs_fp->mat[4] * src_color[1];
                float a5 = csc_coefs_fp->mat[5] * src_color[2];
                float a6 = csc_coefs_fp->mat[6] * src_color[0];
                float a7 = csc_coefs_fp->mat[7] * src_color[1];
                float a8 = csc_coefs_fp->mat[8] * src_color[2];
                float csc_chl0 = a0 + a1 + a2 + offset0;
                float csc_chl1 = a3 + a4 + a5 + offset1;
                float csc_chl2 = a6 + a7 + a8 + offset2;
                dst_color[0] = ROUND_F(csc_chl0);
                dst_color[1] = ROUND_F(csc_chl1);
                dst_color[2] = ROUND_F(csc_chl2);
                dst_color[0] = CLIP(dst_color[0], csc_min_vl_1, csc_max_vl_1);
                dst_color[1] = CLIP(dst_color[1], csc_min_vl_2, csc_max_vl_2);
                dst_color[2] = CLIP(dst_color[2], csc_min_vl_2, csc_max_vl_2);
                *p_dst_y++ = dst_color[0];
                *p_dst_u++ = dst_color[1];
                *p_dst_v++ = dst_color[2];
            }
        }
    }
    else if (planar_fmt == PIXFMT_RGB888_P || planar_fmt == PIXFMT_YUV444P_YU24) {
        uchar *p_src_y = (uchar *)src_planes[0];
        uchar *p_src_u = (uchar *)src_planes[1];
        uchar *p_src_v = (uchar *)src_planes[2];
        uchar *p_dst_y = (uchar *)dst_planes[0];
        uchar *p_dst_u = (uchar *)dst_planes[1];
        uchar *p_dst_v = (uchar *)dst_planes[2];
        for (int i = 0; i < img_h; i++) {
            for (int j = 0; j < img_w; j++) {
                src_color[0] = *p_src_y++;
                src_color[1] = *p_src_u++;
                src_color[2] = *p_src_v++;

                float a0 = csc_coefs_fp->mat[0] * src_color[0];
                float a1 = csc_coefs_fp->mat[1] * src_color[1];
                float a2 = csc_coefs_fp->mat[2] * src_color[2];
                float a3 = csc_coefs_fp->mat[3] * src_color[0];
                float a4 = csc_coefs_fp->mat[4] * src_color[1];
                float a5 = csc_coefs_fp->mat[5] * src_color[2];
                float a6 = csc_coefs_fp->mat[6] * src_color[0];
                float a7 = csc_coefs_fp->mat[7] * src_color[1];
                float a8 = csc_coefs_fp->mat[8] * src_color[2];
                float csc_chl0 = a0 + a1 + a2 + offset0;
                float csc_chl1 = a3 + a4 + a5 + offset1;
                float csc_chl2 = a6 + a7 + a8 + offset2;
                dst_color[0] = ROUND_F(csc_chl0);
                dst_color[1] = ROUND_F(csc_chl1);
                dst_color[2] = ROUND_F(csc_chl2);
                dst_color[0] = CLIP(dst_color[0], csc_min_vl_1, csc_max_vl_1);
                dst_color[1] = CLIP(dst_color[1], csc_min_vl_2, csc_max_vl_2);
                dst_color[2] = CLIP(dst_color[2], csc_min_vl_2, csc_max_vl_2);
                *p_dst_y++ = dst_color[0];
                *p_dst_u++ = dst_color[1];
                *p_dst_v++ = dst_color[2];
            }
        }
    }
    else if (mode->is_input_yuv && mode->is_input_yuv && planar_fmt == PIXFMT_YUV422P_YU16) {
        uchar *p_src_y = (uchar *)src_planes[0];
        uchar *p_src_u = (uchar *)src_planes[1];
        uchar *p_src_v = (uchar *)src_planes[2];
        uchar *p_dst_y = (uchar *)dst_planes[0];
        uchar *p_dst_u = (uchar *)dst_planes[1];
        uchar *p_dst_v = (uchar *)dst_planes[2];

        int src_luma[2] = {0};
        for (int i = 0; i < img_h; i++) {
            for (int j = 0; j < img_w / 2; j++) {
                const int idx_y = i * img_w + j * 2;
                const int idx_c = i * img_w / 2 + j;
                src_luma[0] = p_src_y[idx_y + 0];
                src_luma[1] = p_src_y[idx_y + 1];
                src_color[0] = (src_luma[0] + src_luma[1] + 1) >> 1;
                src_color[1] = p_src_u[idx_c];
                src_color[2] = p_src_v[idx_c];

                float dy0 = csc_coefs_fp->mat[0] * src_luma[0] + csc_coefs_fp->mat[1] * src_color[1] +
                            csc_coefs_fp->mat[2] * src_color[2] + offset0;
                float dy1 = csc_coefs_fp->mat[0] * src_luma[1] + csc_coefs_fp->mat[1] * src_color[1] +
                            csc_coefs_fp->mat[2] * src_color[2] + offset0;
                float du = csc_coefs_fp->mat[3] * src_color[0] + csc_coefs_fp->mat[4] * src_color[1] +
                           csc_coefs_fp->mat[5] * src_color[2] + offset1;
                float dv = csc_coefs_fp->mat[6] * src_color[0] + csc_coefs_fp->mat[7] * src_color[1] +
                           csc_coefs_fp->mat[8] * src_color[2] + offset2;
                dy0 = ROUND_F(dy0);
                dy1 = ROUND_F(dy1);
                du = ROUND_F(du);
                dv = ROUND_F(dv);
                p_dst_y[idx_y + 0] = CLIP((int)dy0, csc_min_vl_1, csc_max_vl_1);
                p_dst_y[idx_y + 1] = CLIP((int)dy1, csc_min_vl_1, csc_max_vl_1);
                p_dst_u[idx_c] = CLIP((int)du, csc_min_vl_2, csc_max_vl_2);
                p_dst_v[idx_c] = CLIP((int)dv, csc_min_vl_2, csc_max_vl_2);
            }
        }
    }
    else if (mode->is_input_yuv && mode->is_input_yuv && planar_fmt == PIXFMT_YUV420P_YU12) {
        uchar *p_src_y = (uchar *)src_planes[0];
        uchar *p_src_u = (uchar *)src_planes[1];
        uchar *p_src_v = (uchar *)src_planes[2];
        uchar *p_dst_y = (uchar *)dst_planes[0];
        uchar *p_dst_u = (uchar *)dst_planes[1];
        uchar *p_dst_v = (uchar *)dst_planes[2];

        int src_luma[4] = {0};
        for (int i = 0; i < img_h / 2; i++) {
            for (int j = 0; j < img_w / 2; j++) {
                const int idx_y0 = i * 2 * img_w + j * 2;
                const int idx_y1 = idx_y0 + img_w;
                const int idx_uv = i * img_w / 2 + j;
                src_luma[0] = p_src_y[idx_y0 + 0];
                src_luma[1] = p_src_y[idx_y0 + 1];
                src_luma[2] = p_src_y[idx_y1 + 0];
                src_luma[3] = p_src_y[idx_y1 + 1];
                src_color[0] = (src_luma[0] + src_luma[1] + src_luma[2] + src_luma[3] + 2) >> 2;
                src_color[1] = p_src_u[idx_uv];
                src_color[2] = p_src_v[idx_uv];

                float dy0 = csc_coefs_fp->mat[0] * src_luma[0] + csc_coefs_fp->mat[1] * src_color[1] +
                            csc_coefs_fp->mat[2] * src_color[2] + offset0;
                float dy1 = csc_coefs_fp->mat[0] * src_luma[1] + csc_coefs_fp->mat[1] * src_color[1] +
                            csc_coefs_fp->mat[2] * src_color[2] + offset0;
                float dy2 = csc_coefs_fp->mat[0] * src_luma[2] + csc_coefs_fp->mat[1] * src_color[1] +
                            csc_coefs_fp->mat[2] * src_color[2] + offset0;
                float dy3 = csc_coefs_fp->mat[0] * src_luma[3] + csc_coefs_fp->mat[1] * src_color[1] +
                            csc_coefs_fp->mat[2] * src_color[2] + offset0;
                float du = csc_coefs_fp->mat[3] * src_color[0] + csc_coefs_fp->mat[4] * src_color[1] +
                           csc_coefs_fp->mat[5] * src_color[2] + offset1;
                float dv = csc_coefs_fp->mat[6] * src_color[0] + csc_coefs_fp->mat[7] * src_color[1] +
                           csc_coefs_fp->mat[8] * src_color[2] + offset2;
                dy0 = ROUND_F(dy0);
                dy1 = ROUND_F(dy1);
                dy2 = ROUND_F(dy2);
                dy3 = ROUND_F(dy3);
                du = ROUND_F(du);
                dv = ROUND_F(dv);
                p_dst_y[idx_y0 + 0] = CLIP((int)dy0, csc_min_vl_1, csc_max_vl_1);
                p_dst_y[idx_y0 + 1] = CLIP((int)dy1, csc_min_vl_1, csc_max_vl_1);
                p_dst_y[idx_y1 + 0] = CLIP((int)dy2, csc_min_vl_1, csc_max_vl_1);
                p_dst_y[idx_y1 + 1] = CLIP((int)dy3, csc_min_vl_1, csc_max_vl_1);
                p_dst_u[idx_uv] = CLIP((int)du, csc_min_vl_2, csc_max_vl_2);
                p_dst_v[idx_uv] = CLIP((int)dv, csc_min_vl_2, csc_max_vl_2);
            }
        }
    }
    else {
        LOGE("%s: unsupported planar format %d!\n", __func__, planar_fmt);
    }
}

void dump_csc_regs(const char *filename, unsigned int base_addr, const struct post_csc_coef *csc_coefs, int is_post_csc)
{
    FILE *fp = stdout;
    if (filename) {
        fp = fopen(filename, "wb");
        if (fp == NULL) {
            LOGE("open file %s failed! dump to stdout instead!\n", filename);
            fp = stdout;
        }
    }

    // swap YUV order to VYU order: c0->c1, c1->c2, c2->c0
    int coefs[13] = {0};
    memcpy(coefs, csc_coefs, sizeof(int) * 12);
    coefs[12] = 1; // enable

    // coefs to regs
    const int len = 8;
    const int CM = 0xFFFF; // coef mask = 0x3FF or 0xFFFF
    int regs[8] = {0};     // 8 32bit regs total
    if (is_post_csc) {
        regs[0] = 0x1 | (coefs[12] << 1) | ((coefs[0] & CM) << 16);
        regs[1] = (coefs[1] & CM) | ((coefs[2] & CM) << 16);
        regs[2] = (coefs[3] & CM) | ((coefs[4] & CM) << 16);
        regs[3] = (coefs[5] & CM) | ((coefs[6] & CM) << 16);
        regs[4] = (coefs[7] & CM) | ((coefs[8] & CM) << 16);
    }
    else {
        regs[0] = (coefs[0] & CM) | ((coefs[1] & CM) << 16);
        regs[1] = (coefs[2] & CM) | ((coefs[3] & CM) << 16);
        regs[2] = (coefs[4] & CM) | ((coefs[5] & CM) << 16);
        regs[3] = (coefs[6] & CM) | ((coefs[7] & CM) << 16);
        regs[4] = (coefs[8] & CM);
    }
    regs[5] = coefs[9];
    regs[6] = coefs[10];
    regs[7] = coefs[11];
    LOGI("dump regs to %s, base_addr: 0x%08X, num: %d\n", fp == stdout ? "stdout" : filename, base_addr, len);

    // dump regs
    const unsigned int start_addr = base_addr;
    int i = 0;
    for (i = 0; i <= len - 4; i += 4) {
        fprintf(fp, "0x%08X:  0x%08X 0x%08X 0x%08X 0x%08X\n", start_addr + i * 4, regs[i], regs[i + 1], regs[i + 2],
            regs[i + 3]);
    }

    if (fp != stdout)
        fclose(fp);
}

int main(int argc, char *const argv[])
{
    void *p_src_raw = NULL;
    pixfmt_frame_t src_frame = {0};
    pixfmt_frame_t mid_src_frame = {0};
    pixfmt_frame_t mid_dst_frame = {0};
    pixfmt_frame_t dst_frame = {0};
    FILE *fp_src = NULL, *fp_dst = NULL, *fp_crc = NULL;
    int crc_val = -1;
    pixfmt_e mid_fmt = PIXFMT_YUV444P_YU24;
    pixfmt_e mid_dst_fmt = PIXFMT_INVALID;
    int mid_stride = 0;
    int ret = 0;

    /* parse cmd parameters */
    opterr = 0; // disable getopt error message
    struct common_verify_cmd_config config = {0};
    struct cmd_config_addition_csc cmd_config2 = {0};
    ret = common_verify_arg_get_cmd_config(argc, argv, &config, true);
    if (ret < 0) {
        print_usage_addition();
        return ret;
    }

    ret = get_cmd_config_addition(argc, argv, &cmd_config2);
    common_verify_arg_dump_config(&config);

    struct post_csc_convert_mode *p_mode = &cmd_config2.convert_mode;
    struct post_csc *p_bcsh = &cmd_config2.bcsh_cfg;
    const int src_depth = (pixfmt_depth(config.src_fmt) <= 8 && pixfmt_depth(config.dst_fmt) <= 8) ? 8 : 10;
    p_mode->pixel_depth = MAX(cmd_config2.convert_mode.pixel_depth, src_depth);
    LOGI("dump CSC mode info from cmd line:\n");
    LOGI(" - pixel_depth/coef_precision: %d/%dbit\n", p_mode->pixel_depth, p_mode->coef_precision);
    LOGI(" - b/c/s/h: %d/%d/%d/%d\n", p_bcsh->brightness, p_bcsh->contrast, p_bcsh->saturation, p_bcsh->hue);
    LOGI(" - r/g/b_gain: %d/%d/%d\n", p_bcsh->r_gain, p_bcsh->g_gain, p_bcsh->b_gain);
    LOGI(" - r/g/b_offset: %d/%d/%d\n", p_bcsh->r_offset, p_bcsh->g_offset, p_bcsh->b_offset);
    LOGI(" - use old method: %d %s\n", cmd_config2.b_use_old_method,
        cmd_config2.b_use_old_method ? "(only 10-10bit coefs supported)" : "");
    LOGI(" - reg_dump_type: %d\n", cmd_config2.reg_dump_type);

    // check nessary parameters
    if (config.crc_file[0] == '\0') {
        snprintf(config.crc_file, 1024, "%s/csc_crc_out.dat", config.output_dir);
        LOGI(" - crc_file update to: '%s'!\n", config.crc_file);
    }

    struct post_csc_convert_mode csc_mode = {0}; // final csc mode
    struct post_csc_coef csc_coefs = {0};        // final csc coefs
    struct csc_coef_float csc_coefs_fp = {0};    // final csc coefs with float precision
    int mode_idx = config.mode;
    const int pixel_depth = p_mode->pixel_depth;
    const int precision = p_mode->coef_precision;
    const bool b_use_old_method = cmd_config2.b_use_old_method;

    // parse csc coefs from 'cmd_config.mode' (mode=ppii: pp-precision, ii-index)
    if (mode_idx >= 0 && mode_idx < CSC_MODE_MAX) {
        LOGI(" - get a valid csc mode(%d, %s), test with standard coefs!\n", mode_idx, g_supported_csc_mode_str[mode_idx]);
        memcpy(&csc_mode, &g_supported_standard_convert_mode[mode_idx], sizeof(struct post_csc_convert_mode));
        csc_mode.plat = p_mode->plat;
        csc_mode.swap_channels = 0;
        csc_mode.pixel_depth = p_mode->pixel_depth;
        csc_mode.coef_precision = p_mode->coef_precision;
        if (0 == csc_mode.coef_precision) /* float coefs */
            ret = get_csc_coefs_float(NULL, &csc_mode, (float *)&csc_coefs_fp);
        else if (b_use_old_method)
            ret = rockchip_calc_post_csc(NULL, &csc_coefs, &csc_mode);
        else
            ret = rockchip_calc_post_csc_coefs(NULL, &csc_coefs, &csc_mode);
    }
    // parse csc coefs from 'cmd_config2.mode_str'
    else if (cmd_config2.mode_str[0] != '\0') {
        ret = parse_csc_mode_str(cmd_config2.mode_str, &csc_mode);
        if (ret) {
            return ret;
        }
        csc_mode.plat = p_mode->plat;
        csc_mode.swap_channels = 0;
        csc_mode.pixel_depth = p_mode->pixel_depth;
        csc_mode.coef_precision = p_mode->coef_precision;
        if (0 == csc_mode.coef_precision) /* float coefs */
            ret = get_csc_coefs_float(p_bcsh, &csc_mode, (float *)&csc_coefs_fp);
        else if (b_use_old_method)
            ret = rockchip_calc_post_csc(p_bcsh, &csc_coefs, &csc_mode);
        else
            ret = rockchip_calc_post_csc_coefs(p_bcsh, &csc_coefs, &csc_mode);
        mode_idx = csc_get_mode_index(&csc_mode);
        LOGI(" - mode_string: %s -> mode_index: %d\n", cmd_config2.mode_str, mode_idx);
        if (ret || mode_idx < 0 || mode_idx >= CSC_MODE_MAX) {
            return ret;
        }
    }
    // parse csc coefs from 'cmd_config.config_file'
    else if (config.config_file[0] != '\0') {
        ret = parse_csc_config(config.config_file, &csc_coefs, p_bcsh, &csc_mode);
        if (ret)
            return ret;
    }
    else {
        csc_mode.plat = p_mode->plat;
        csc_mode.swap_channels = 0;
        csc_mode.pixel_depth = p_mode->pixel_depth;
        csc_mode.coef_precision = p_mode->coef_precision;
        csc_mode.is_input_yuv = pixfmt_is_yuv(config.src_fmt);
        csc_mode.is_input_full_range = (config.src_clrrng != PIXFMT_CLRRNG_LIMIT);
        csc_mode.is_output_yuv = pixfmt_is_yuv(config.dst_fmt);
        csc_mode.is_output_full_range = (config.dst_clrrng != PIXFMT_CLRRNG_LIMIT);
        int src_encoding = pixfmt_colorspace_to_kernel_encoding(config.src_clrspc);
        int dst_encoding = pixfmt_colorspace_to_kernel_encoding(config.dst_clrspc);
        if (csc_mode.is_input_yuv && !csc_mode.is_output_yuv)
            dst_encoding = src_encoding;
        else if (!csc_mode.is_input_yuv && csc_mode.is_output_yuv)
            src_encoding = dst_encoding;
        else if (!csc_mode.is_input_yuv && !csc_mode.is_output_yuv)
            src_encoding = dst_encoding = 1; // 709

        csc_mode.intput_color_encoding = src_encoding;
        csc_mode.output_color_encoding = dst_encoding;
        if (0 == csc_mode.coef_precision) /* float coefs */
            ret = get_csc_coefs_float(p_bcsh, &csc_mode, (float *)&csc_coefs_fp);
        else if (b_use_old_method)
            ret = rockchip_calc_post_csc(p_bcsh, &csc_coefs, &csc_mode);
        else
            ret = rockchip_calc_post_csc_coefs(p_bcsh, &csc_coefs, &csc_mode);
        mode_idx = csc_get_mode_index(&csc_mode);
        LOGI(" - get mode_index: %d(%s) from IO formats.\n", mode_idx, g_supported_csc_mode_str[mode_idx]);
        if (ret || mode_idx < 0 || mode_idx >= CSC_MODE_MAX)
            return ret;
    }

    // Replace CSC coefficients with custom values from '-a/--array' when valid
    if (config.reserved[0] >= 12) {
        LOGI(" - use custom CSC coefs from --array (count=%d)!\n", config.reserved[0]);
        csc_coefs.csc_coef00 = config.reserved[1];
        csc_coefs.csc_coef01 = config.reserved[2];
        csc_coefs.csc_coef02 = config.reserved[3];
        csc_coefs.csc_coef10 = config.reserved[4];
        csc_coefs.csc_coef11 = config.reserved[5];
        csc_coefs.csc_coef12 = config.reserved[6];
        csc_coefs.csc_coef20 = config.reserved[7];
        csc_coefs.csc_coef21 = config.reserved[8];
        csc_coefs.csc_coef22 = config.reserved[9];
        csc_coefs.csc_dc0    = config.reserved[10];
        csc_coefs.csc_dc1    = config.reserved[11];
        csc_coefs.csc_dc2    = config.reserved[12];
    }

    if (0 == csc_mode.coef_precision) {
        LOGI(" - get csc_coef_fp matrix: [%.4f, %.4f, %.4f; %.4f, %.4f, %.4f; %.4f, %.4f, %.4f]\n", csc_coefs_fp.mat[0],
            csc_coefs_fp.mat[1], csc_coefs_fp.mat[2], csc_coefs_fp.mat[3], csc_coefs_fp.mat[4], csc_coefs_fp.mat[5],
            csc_coefs_fp.mat[6], csc_coefs_fp.mat[7], csc_coefs_fp.mat[8]);
        LOGI(" - get csc_coef_fp offset: [%.4f, %.4f, %.4f]\n", csc_coefs_fp.vec[0], csc_coefs_fp.vec[1], csc_coefs_fp.vec[2]);
    }
    else {
        LOGI(" - get csc_coef matrix: [%d, %d, %d; %d, %d, %d; %d, %d, %d]\n", csc_coefs.csc_coef00,
            csc_coefs.csc_coef01, csc_coefs.csc_coef02, csc_coefs.csc_coef10, csc_coefs.csc_coef11,
            csc_coefs.csc_coef12, csc_coefs.csc_coef20, csc_coefs.csc_coef21, csc_coefs.csc_coef22);
        LOGI(" - get csc_coef offset: [%d, %d, %d], bFullRangeOut: %d\n", csc_coefs.csc_dc0, csc_coefs.csc_dc1,
            csc_coefs.csc_dc2, csc_coefs.range_type);
    }
    const int bCscEnable = 1; //csc_coefs[12] > 0;
    const int bIsInputYuv = csc_mode.is_input_yuv;
    const int bIsOutputYuv = bCscEnable ? csc_mode.is_output_yuv : bIsInputYuv;
    const int bIsPostCsc = (2 == cmd_config2.reg_dump_type) ? 1 : 0;
    LOGI(" - bCscEnable: %d, bIsOutputYuv: %d, bIsPostCsc: %d\n", bCscEnable, bIsOutputYuv, bIsPostCsc);

    /*
     * If no input file is specified, only print the CSC coefs and optionally
     * dump the register values according to '-d/--reg_dump_type', then exit.
     */
    if (config.input_file[0] == '\0') {
        if (cmd_config2.reg_dump_type > 0 && 0 != csc_mode.coef_precision) {
            dump_csc_regs(NULL, 0x0, &csc_coefs, bIsPostCsc);
        }
        return ret;
    }
    /* alloc i/o/t memories */
    const bool is_src_stb_img = is_stb_image(config.input_file);
    if (is_src_stb_img) {
        int nb_channels = 0;
        p_src_raw = read_stb_image_auto(config.input_file, &config.src_wid, &config.src_hgt, &nb_channels, 3);
        if (p_src_raw) {
            config.nb_frame = 1;
            config.src_fmt = PIXFMT_RGB888;
            config.src_layout = PIXFMT_LAYOUT_TYPE_RASTER;
            config.src_wid_vir = config.src_wid * 3;
            config.src_hgt_vir = config.src_hgt;
            LOGW("stb image read success, src size: %dx%d, fmt: RGB888\n", config.src_wid, config.src_hgt);
            if (config.dst_hgt != config.src_hgt || config.dst_wid != config.src_wid) {
                config.dst_hgt = config.src_hgt;
                config.dst_wid = config.src_wid;
                config.dst_wid_vir = MAX(config.dst_wid_vir,
                    ROUND_S32(config.dst_wid * pixfmt_pitch_ratio(config.dst_fmt)));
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
            goto EXIT;
        }
    }

    mid_fmt = pixfmt_get_def_planar(config.src_fmt, pixel_depth);
    mid_dst_fmt = mid_fmt;
    if (pixfmt_is_rgb(config.src_fmt) != pixfmt_is_rgb(config.dst_fmt))
        mid_dst_fmt = pixfmt_get_def_planar(config.dst_fmt, pixel_depth);
    if (common_verify_arg_get_frame(&config, false, &src_frame) != 0 ||
        common_verify_arg_get_frame(&config, true, &dst_frame) != 0)
        goto EXIT;
    if (pixfmt_frame_init(&mid_src_frame, mid_fmt, config.src_wid, config.src_hgt,
            PIXFMT_LAYOUT_TYPE_RASTER) != 0 ||
        pixfmt_frame_init(&mid_dst_frame, mid_dst_fmt, config.src_wid, config.src_hgt,
            PIXFMT_LAYOUT_TYPE_RASTER) != 0)
        goto EXIT;
    if (pixfmt_frame_alloc(&mid_src_frame) != 0 || pixfmt_frame_alloc(&mid_dst_frame) != 0)
        goto EXIT;
    fp_dst = fopen(config.output_file, "wb");
    if (!fp_dst) {
        LOGE("Failed to open the output file '%s'! %s\n", config.output_file, strerror(errno));
        goto EXIT;
    }
    fp_crc = fopen(config.crc_file, "a");
    if (!fp_crc) {
        LOGW("Failed to open the crc output file '%s'! %s. CRC value will not be written!\n", config.crc_file, strerror(errno));
    }

    ret = 0;
    crc_val = -1;
    LOGI("mid_fmt: %#x(%s), bpp: %d, frame_size: %zu\n", mid_fmt, pixfmt_short_name(mid_fmt),
        pixfmt_bpp(mid_fmt), mid_src_frame.frame_size);

    for (int k = 0; k < config.nb_frame; k++) {
        if (is_src_stb_img) {
            if (pixel_depth != 8 && pixel_depth != 10) {
                LOGE("unsupported pixel depth: %d\n", pixel_depth);
                break;
            }
            src_frame.bos[0].addr = p_src_raw;
            ret = imgcvt_to_planar_frame(&src_frame, &mid_src_frame, 0);
        }
        else {
            ret = image_read_to_planar_frame(
                fp_src, &src_frame, &mid_src_frame, k, config.dither_up);
        }
        if (ret) {
            LOGE("Failed to read frame #%d from input file '%s'! %s\n", k, config.input_file, strerror(errno));
            break;
        }
        mid_stride = (int)mid_src_frame.u.raster.planes[0].row_pitch;

        // write planar src data
        if (VERIFY_DBG_DUMP_ENABLED(config.dump_flag, VERIFY_DBG_DUMP_MED_IMG)) {
            char filename[1024];
            snprintf(filename, 1023, "%s_midFmt_%s.%s", config.output_file, pixfmt_short_name(mid_fmt),
                pixfmt_exten_str(mid_fmt));
            FILE *fp = fopen(filename, "wb");
            fwrite(mid_src_frame.bos[0].addr, 1, mid_src_frame.frame_size, fp);
            fclose(fp);
        }

        if (pixel_depth == 10) {
            crc_val = calc_crc32_rtl_10bit_planar(
                mid_src_frame.bos[0].addr, config.src_wid, config.src_hgt, mid_stride, bIsInputYuv);
            LOGI("src CRC (%s MSB order) of frame #%04d: 0x%08X\n", bIsInputYuv ? "VYU" : "RGB", k, crc_val);
        }

        if (0 == csc_mode.coef_precision)
            run_csc_with_coef_float(&mid_src_frame, &mid_dst_frame, &csc_coefs_fp, &csc_mode);
        else {
            run_csc_with_coef(&mid_src_frame, &mid_dst_frame, &csc_coefs, &csc_mode);
            dump_csc_regs(NULL, 0x0, &csc_coefs, bIsPostCsc);
        }

        ret = image_write_from_planar_frame(
            fp_dst, &mid_dst_frame, &dst_frame, k, config.dither_dn);
        if (ret) {
            break;
        }
        // fwrite(p_src, 2, cmd_config.src_wid * cmd_config.src_hgt * 3, fp_dst); // write src after dst

        // get CRC
        if (pixel_depth == 10) {
            crc_val = calc_crc32_rtl_10bit_planar(
                mid_dst_frame.bos[0].addr, config.dst_wid, config.dst_hgt, mid_stride,
                bIsOutputYuv);
            LOGI("dst CRC (%s MSB order) of frame #%04d: 0x%08X\n", bIsOutputYuv ? "VYU" : "RGB", k, crc_val);
            if (fp_crc) {
                if (mode_idx >= 0 && mode_idx < CSC_MODE_MAX) {
                    fprintf(fp_crc,
                        "input: %s, cmd_config: csc_standard_mode_%02d_%s, crc (%s MSB order) of frame #%04d: 0x%08X\n",
                        get_basename(config.input_file), mode_idx, g_supported_csc_mode_str[mode_idx],
                        bIsOutputYuv ? "VYU" : "RGB", k, crc_val);
                }
                else {
                    fprintf(fp_crc, "input: %s, cmd_config: %s, crc (%s MSB order) of frame #%04d: 0x%08X\n",
                        get_basename(config.input_file), get_basename(config.config_file), bIsOutputYuv ? "VYU" : "RGB",
                        k, crc_val);
                }
            }
        }
    }
    if (0 == ret) {
        LOGI("done. write output to file: '%s'\n", config.output_file);
    }
    else {
        LOGE("error happened, please have a check!\n");
    }

EXIT:
    if (fp_src)
        fclose(fp_src);
    if (fp_dst)
        fclose(fp_dst);
    if (fp_crc)
        fclose(fp_crc);
    if (p_src_raw)
        free_stb_image_auto((uint8_t *)p_src_raw);
    pixfmt_frame_free(&mid_src_frame);
    pixfmt_frame_free(&mid_dst_frame);

    return ret;
}