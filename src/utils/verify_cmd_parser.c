/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @brief:     verify_cmd_parser.c
 * @author:    vance.wu@rock-chips.com
 * @create:    2025-09-05
 * @modifier:  vance.wu@rock-chips.com
 * @modify:    2026-05-25
 */

#include "verify_cmd_parser.h"
#include "verify_com.h"
#include "verify_img_fmt.h"
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


const struct option g_common_verify_arg_supported_options[] = {
    {"swvir",    ARG_REQ,  NULL, 0  }, // src width  stride, unit: byte
    {"shvir",    ARG_REQ,  NULL, 0  }, // src height stride, unit: pixel
    {"dwvir",    ARG_REQ,  NULL, 0  }, // dst width  stride, unit: byte
    {"dhvir",    ARG_REQ,  NULL, 0  }, // dst height stride, unit: pixel
    {"dup",      ARG_REQ,  NULL, 0  }, // dither up method, default: 0 (shift)
    {"ddn",      ARG_REQ,  NULL, 0  }, // dither down method, default: 0 (shift)
    {"dump",     ARG_REQ,  NULL, 0  }, // debug dump bitmask, default: 0
    {"help",     ARG_NONE, NULL, 'h'}, // print help message
    {"input",    ARG_REQ,  NULL, 'i'}, // input filename
    {"width",    ARG_REQ,  NULL, 'w'}, // input image width, default: 1920
    {"height",   ARG_REQ,  NULL, 'g'}, // input image height, default: 1080
    {"format",   ARG_REQ,  NULL, 'f'}, // input image format, default: 0
    {"clrspc",   ARG_REQ,  NULL, 'r'}, // input image colorspace, default: 0 (BT709). packed as (colorrange << 4) | colorspace
    {"output",   ARG_REQ,  NULL, 'o'}, // output filename, set to 'dirname(input)/custom_output_basename' if not specified
    {"outwid",   ARG_REQ,  NULL, 'W'}, // output image width, same to 'width' if not specified
    {"outhgt",   ARG_REQ,  NULL, 'G'}, // output image height, same to 'height' if not specified
    {"outfmt",   ARG_REQ,  NULL, 'F'}, // output image format, same to 'format' if not specified
    {"outclr",   ARG_REQ,  NULL, 'R'}, // output image colorspace, same to 'clrspc' if not specified
    {"nframes",  ARG_REQ,  NULL, 'n'}, // number of frames of to process, default: 1
    {"config",   ARG_REQ,  NULL, 'c'}, // config file ('.json' for config; '.bin/.dat' for register data), set to 'NULL' if not specified
    {"crc",      ARG_REQ,  NULL, 'C'}, // crc file ('.txt/.dat'), set to 'NULL' if not specified
    {"platform", ARG_REQ,  NULL, 'p'}, // rk3572, rk3576, rk3538..., set to 'rk3572' if not specified
    {"mode",     ARG_REQ,  NULL, 'm'}, // test mode, customized by each model, set to '-1' if not specified
    {"array",    ARG_REQ,  NULL, 'a'}, // array values, customized using by each model, set to '0' if not specified
    {0,          0,        0,    0  }  // end of option list
};

void common_verify_arg_print_usage(const char *program)
{
    printf("\nUsage: %s [options]\n", program);
    printf("\nProgram Common Options:\n");
    printf("  -h  --help                      | print this message\n");
    printf("  -i  --input       [intput_file] | input filename\n");
    printf("  -w  --width       [input_width] | input image width, default: 1920\n");
    printf("  -g  --height     [input_height] | input image height, default: 1080\n");
    printf("  -f  --format     [input_format] | input image format, default: rgb888; support "
           "legacy code "
           "((rgb888=0, rgba8888=1, rgb_planar=2, yuv444p=3, ...) or format name, e.g. "
           "rgb888/nv12/nv21/yu12/"
           "yv16; optional layout suffix: _tile4x4, e.g. nv21_tile4x4)\n");
    printf("  -r  --clrspc [packed_color] | packed as (colorrange << 4) | colorspace: colorspace "
           "{0-BT709,1-BT601,2-BT2020}, colorrange {0-FULL,1-LIMIT}; default: BT709/full\n");
    printf("  -o  --output      [output_file] | output filename, default: "
           "'dirname(input)/custom_output_basename'\n");
    printf("  -W  --outwid     [output_width] | output image width, default: same to 'width'\n");
    printf("  -G  --outhgt    [output_height] | output image height, default: same to 'height'\n");
    printf("  -F  --outfmt    [output_format] | output image format, default: "
           "mod('format',16)+0x10\n");
    printf("  -R  --outclr [packed_color] | output image packed color, same format as 'clrspc'\n");
    printf("  -n  --nframes      [num_frames] | number of frames to process, default: 1\n");
    printf("  -c  --config      [config_file] | config filename, default: 'NULL'; '.json' for "
           "config; '.bin/.dat' for "
           "register data\n");
    printf("  -C  --crc            [crc_file] | crc output filename with write mode 'a', default: "
           "'NULL'\n");
    printf("  -p  --platform  [platform_name] | platform like: RK3572(default)/RK3576/RK3538...\n");
    printf(
        "  -m  --mode           [mode_num] | test mode, customized by each model, default: -1\n");
    printf("  -s  --seed        [random_seed] | random seed, customized using by each model, "
           "default: -1\n");
    printf("  -a  --array      [array_values] | array values, format: \"a b c ...\" or \"a,b,c\". "
           "customized using by each model, default: 0\n");
    printf("      --swvir    [src_wid_stride] | src width  stride\n");
    printf("      --shvir    [src_hgt_stride] | src height stride\n");
    printf("      --dwvir    [dst_wid_stride] | dst width  stride\n");
    printf("      --dhvir    [dst_hgt_stride] | dst height stride\n");
    printf("      --dup           [dither_up] | dither up method, default: 0, support: "
           "{0-shift, 1-scale, 2-fillMsb}\n");
    printf("      --ddn         [dither_down] | dither down method, default: 0, support: "
           "{0-shift, 1-scale, 3-roundShift}\n");
    printf("      --dump          [dump_mask] | debug dump flag mask, default: 0x0, support: "
           "0x{1-cfg, 2-reg, 4-blob, "
           "8-crc, 10-io, 20-med, 40-lut}\n");
    printf("\n");
}

/**
 * @brief: Parse packed color argument: (colorrange << 4) | colorspace
 * @note: colorspace: 0-BT709, 1-BT601, 2-BT2020; colorrange: 0-FULL, 1-LIMIT
 */
static int verify_cmd_parse_clrspc(
    const char *arg, pixfmt_colorspcae_e *clrspc_out, pixfmt_colorrange_e *clrrng_out)
{
    if (!arg || !*arg || !clrspc_out || !clrrng_out)
        return -1;

    char *end = NULL;
    long  val = strtol(arg, &end, 0);
    if (end == arg || *end != '\0' || val < 0) {
        LOGE("invalid clrspc value '%s'! expect (colorrange << 4) | colorspace\n", arg);
        return -1;
    }

    int range_val = (int)((val >> 4) & 0xF);
    int cs_val    = (int)(val & 0xF);
    if (range_val != 0 && range_val != 1) {
        LOGE("invalid colorrange %d in '%s'! expect 0(FULL) or 1(LIMIT)\n", range_val, arg);
        return -1;
    }

    pixfmt_colorspcae_e cs;
    switch (cs_val) {
    case 0:   cs = PIXFMT_CLRSPC_BT709; break;
    case 1:   cs = PIXFMT_CLRSPC_BT601; break;
    case 2:   cs = PIXFMT_CLRSPC_BT2020; break;
    case 0xF: cs = PIXFMT_CLRSPC_UNKNOWN; break;
    default:
        LOGE("invalid colorspace %d in '%s'! expect 0(BT709), 1(BT601) or 2(BT2020)\n", cs_val, arg);
        return -1;
    }

    *clrspc_out = cs;
    *clrrng_out = (range_val == 1) ? PIXFMT_CLRRNG_LIMIT : PIXFMT_CLRRNG_FULL;
    return 0;
}

int common_verify_arg_get_cmd_config(
    int argc, char *const argv[], struct common_verify_cmd_config *pConfigRet, bool bSetDefault)
{
    (void)bSetDefault;
    if (!argv || !pConfigRet) {
        return -1;
    }

    /* set default values frist */
    struct common_verify_cmd_config config = {0};
    memset(&config.src_wid, 0xFF,
           sizeof(struct common_verify_cmd_config) - offsetof(struct common_verify_cmd_config, src_wid)); // set to -1
    config.src_fmt    = PIXFMT_INVALID;
    config.dst_fmt    = PIXFMT_INVALID;
    config.src_layout = PIXFMT_LAYOUT_TYPE_RASTER;
    config.dst_layout = PIXFMT_LAYOUT_TYPE_RASTER;
    config.src_clrspc = PIXFMT_CLRSPC_BT709;
    config.src_clrrng = PIXFMT_CLRRNG_FULL;
    config.dst_clrspc = PIXFMT_CLRSPC_UNKNOWN;
    config.dst_clrrng = PIXFMT_CLRRNG_AUTO; // sentinel for unspecified dst colorrange
    config.dither_up  = PIXFMT_DITHER_SHIFT;
    config.dither_dn  = PIXFMT_DITHER_SHIFT;
    memset(&config.src_tile, 0, sizeof(config.src_tile));
    memset(&config.dst_tile, 0, sizeof(config.dst_tile));
    memset(config.reserved, 0, sizeof(config.reserved)); // reserved array default to 0

    /* parse cmd args */
    int opt = -1;
    int idx = -1;
    const char *short_option_str = "-hi:w:g:f:r:o:W:G:F:R:n:c:C:p:m:s:a:"; // -1 for keep unknow option index unchanged
    while ((opt = getopt_long_only(argc, argv, short_option_str,
                                   g_common_verify_arg_supported_options, &idx)) != -1)
    {
        switch (opt) {
        case 0: {
            switch (idx) {
            case 0:  config.src_wid_vir = strtol(optarg, NULL, 0); break;
            case 1:  config.src_hgt_vir = strtol(optarg, NULL, 0); break;
            case 2:  config.dst_wid_vir = strtol(optarg, NULL, 0); break;
            case 3:  config.dst_hgt_vir = strtol(optarg, NULL, 0); break;
            case 4:  config.dither_up = strtol(optarg, NULL, 0); break;
            case 5:  config.dither_dn = strtol(optarg, NULL, 0); break;
            case 6:  config.dump_flag = strtol(optarg, NULL, 0); break;
            default: break;
            }
            printf(" - set %dth option: %s = %s\n", idx,
                   g_common_verify_arg_supported_options[idx].name, optarg);
        } break;
        case 'h': common_verify_arg_print_usage(argv[0]); return -1;
        case 'i': strncpy(config.input_file, optarg, 1024); break;
        case 'o': strncpy(config.output_file, optarg, 1024); break;
        case 'c': strncpy(config.config_file, optarg, 1024); break;
        case 'C': strncpy(config.crc_file, optarg, 1024); break;
        case 'p': strncpy(config.platform_name, optarg, 32); break;
        case 'w': config.src_wid = strtol(optarg, NULL, 0); break;
        case 'g': config.src_hgt = strtol(optarg, NULL, 0); break;
        case 'f': {
            pixfmt_desc_t desc;
            if (pixfmt_parse_desc(optarg, &desc) != 0) {
                return -1;
            }
            config.src_fmt    = desc.fmt;
            config.src_layout = desc.layout;
            config.src_tile   = desc.tile;
        } break;
        case 'r':
            if (verify_cmd_parse_clrspc(optarg, &config.src_clrspc, &config.src_clrrng) != 0)
                return -1;
            break;
        case 'W': config.dst_wid = strtol(optarg, NULL, 0); break;
        case 'G': config.dst_hgt = strtol(optarg, NULL, 0); break;
        case 'F': {
            pixfmt_desc_t desc;
            if (pixfmt_parse_desc(optarg, &desc) != 0) {
                return -1;
            }
            config.dst_fmt    = desc.fmt;
            config.dst_layout = desc.layout;
            config.dst_tile   = desc.tile;
        } break;
        case 'R':
            if (verify_cmd_parse_clrspc(optarg, &config.dst_clrspc, &config.dst_clrrng) != 0)
                return -1;
            break;
        case 'n': config.nb_frame = strtol(optarg, NULL, 0); break;
        case 'm': config.mode = strtol(optarg, NULL, 0); break;
        case 's': config.seed = strtol(optarg, NULL, 0); break;
        case 'a': {
            int   cnt = 0;
            char *str = (char *)malloc(strlen(optarg) + 1);
            if (!str)
                return -2;
            strcpy(str, optarg);
            char *token = strtok(str, " \t,\r\n");
            while (token && cnt < 16) { // the max count is 16
                // skip blank token
                if (*token == '\0') {
                    token = strtok(NULL, " \t,\r\n"); // pass NULL to get next token
                    continue;
                }

                // token to integer
                char *endptr;
                errno    = 0;
                long val = strtol(token, &endptr, 10);

                // check the token is valid integer
                if (errno != 0 || *endptr != '\0' || val < INT_MIN || val > INT_MAX) {
                    LOGE("Invalid integer in --array: '%s'\n", token);
                    free(str);
                    return -2;
                }

                // store integer and get next token
                config.reserved[++cnt] = (int)val;
                token                  = strtok(NULL, " \t,\r\n");
            }
            config.reserved[0] = cnt;
            free(str);
        } break;
        default: break;
        }
    }

    /* check args, set default values if necessary */
    if (config.input_file[0] == '\0')
        printf(" - input_file not set!\n");
    if (config.platform_name[0] == '\0')
        strncpy(config.platform_name, "RK3572", 32);

    if (config.src_wid < 0)
        config.src_wid = 1920;
    if (config.src_hgt < 0)
        config.src_hgt = 1080;
    if (config.src_fmt == PIXFMT_INVALID)
        config.src_fmt = PIXFMT_RGB888;
    if (config.src_wid_vir < 0)
        config.src_wid_vir = ROUND_S32(config.src_wid * pixfmt_pitch_ratio(config.src_fmt));
    if (config.src_hgt_vir < 0)
        config.src_hgt_vir = config.src_hgt;

    if (config.dst_wid < 0)
        config.dst_wid = config.src_wid;
    if (config.dst_hgt < 0)
        config.dst_hgt = config.src_hgt;
    if (config.dst_fmt == PIXFMT_INVALID) {
        config.dst_fmt    = pixfmt_default_dst_fmt(config.src_fmt);
        config.dst_layout = config.src_layout;
    }
    if (config.dst_clrspc == PIXFMT_CLRSPC_UNKNOWN)
        config.dst_clrspc = config.src_clrspc;
    if (config.dst_clrrng == PIXFMT_CLRRNG_AUTO)
        config.dst_clrrng = config.src_clrrng;
    if (config.dst_wid_vir < 0)
        config.dst_wid_vir = ROUND_S32(config.dst_wid * pixfmt_pitch_ratio(config.dst_fmt));
    if (config.dst_hgt_vir < 0)
        config.dst_hgt_vir = config.dst_hgt;

    if (config.nb_frame < 0)
        config.nb_frame = 1;
    if (config.dump_flag < 0)
        config.dump_flag = VERIFY_DBG_DUMP_NONE;

    if (config.src_layout == PIXFMT_LAYOUT_TYPE_TILE) {
        pixfmt_frame_t frame;
        memset(&frame, 0, sizeof(frame));
        frame.fmt         = config.src_fmt;
        frame.wid         = config.src_wid;
        frame.hgt         = config.src_hgt;
        frame.layout_type = PIXFMT_LAYOUT_TYPE_TILE;
        frame.u.tile      = config.src_tile;
        if (pixfmt_frame_fill(&frame))
            config.src_tile = frame.u.tile;
        else
            LOGE("failed to fill src tile layout for fmt=%d %dx%d!\n", config.src_fmt,
                 config.src_wid, config.src_hgt);
    }
    if (config.dst_layout == PIXFMT_LAYOUT_TYPE_TILE) {
        pixfmt_frame_t frame;
        memset(&frame, 0, sizeof(frame));
        frame.fmt         = config.dst_fmt;
        frame.wid         = config.dst_wid;
        frame.hgt         = config.dst_hgt;
        frame.layout_type = PIXFMT_LAYOUT_TYPE_TILE;
        frame.u.tile      = config.dst_tile;
        if (pixfmt_frame_fill(&frame))
            config.dst_tile = frame.u.tile;
        else
            LOGE("failed to fill dst tile layout for fmt=%d %dx%d!\n", config.dst_fmt,
                 config.dst_wid, config.dst_hgt);
    }
    if (config.output_file[0] == '\0') {
        strncpy(config.output_dir, get_dirname(config.input_file), 1024);
        snprintf(config.output_file, 1024, "%s/verify_out_%dx%d_%s.%s", config.output_dir,
                 config.dst_wid, config.dst_hgt, pixfmt_display_name(config.dst_fmt, config.dst_layout),
                 pixfmt_exten_str(config.dst_fmt));
        printf(" - output_file no set, force update to '%s'!\n", config.output_file);
    }
    else {
        strncpy(config.output_dir, get_dirname(config.output_file), 1024);
        mkdir(config.output_dir, 0777); // mkdir before checking
        int flag = is_directory(config.output_file);
        if (flag == 1) {
            strncpy(config.output_dir, config.output_file, 1024);
            snprintf(config.output_file, 1024, "%s/verify_out_%dx%d_%s.%s", config.output_dir,
                     config.dst_wid, config.dst_hgt,
                     pixfmt_display_name(config.dst_fmt, config.dst_layout),
                     pixfmt_exten_str(config.dst_fmt));
            printf(" - output_file is a directory, force update to: '%s'!\n", config.output_file);
        }
    }

    memcpy(pConfigRet, &config, sizeof(struct common_verify_cmd_config));
    return 0;
}

/**
 * @brief: Apply virtual raster geometry (luma row pitch and frame height) to a filled frame
 * @note: only enlarges the geometry; values smaller than the aligned minimum are ignored
 */
static void verify_cmd_frame_apply_virtual(pixfmt_frame_t *frame, int row_pitch, int vir_height)
{
    if (!frame || frame->layout_type != PIXFMT_LAYOUT_TYPE_RASTER)
        return;

    pixfmt_layout_raster_t *r = &frame->u.raster;
    if (r->nb_planes == 0)
        return;

    uint32_t base_pitch = r->planes[0].row_pitch;
    uint32_t base_vh    = r->planes[0].vir_height;
    if (base_pitch == 0 || base_vh == 0)
        return;

    uint32_t req_pitch = (row_pitch > (int)base_pitch) ? (uint32_t)row_pitch : base_pitch;
    uint32_t req_vh    = (vir_height > (int)base_vh) ? (uint32_t)vir_height : base_vh;
    if (req_pitch == base_pitch && req_vh == base_vh)
        return;

    uint32_t nb_bos = frame->nb_bos ? frame->nb_bos : 1;
    if (nb_bos > PIXFMT_MAX_BOS)
        return;
    for (uint32_t i = 0; i < r->nb_planes; i++) {
        if (r->planes[i].bo_idx >= nb_bos)
            return;
    }

    size_t bo_sizes[PIXFMT_MAX_BOS] = {0};
    for (uint32_t i = 0; i < r->nb_planes; i++) {
        pixfmt_plane_t *p     = &r->planes[i];
        uint32_t        pitch = (uint32_t)((uint64_t)p->row_pitch * req_pitch / base_pitch);
        uint32_t        vh    = (uint32_t)((uint64_t)p->vir_height * req_vh / base_vh);
        if (pitch < p->row_pitch)
            pitch = p->row_pitch;
        if (vh < p->vir_height)
            vh = p->vir_height;
        p->row_pitch         = pitch;
        p->vir_height        = vh;
        p->plane_size        = (size_t)pitch * vh;
        p->plane_offset      = bo_sizes[p->bo_idx];
        bo_sizes[p->bo_idx] += p->plane_size;
    }

    frame->nb_bos     = nb_bos;
    frame->frame_size = 0;
    for (uint32_t i = 0; i < nb_bos; i++) {
        frame->bos[i].size  = bo_sizes[i];
        frame->frame_size  += bo_sizes[i];
    }
}

int common_verify_arg_get_frame(
    const struct common_verify_cmd_config *config, bool is_dst, pixfmt_frame_t *frame)
{
    if (!config || !frame)
        return -1;

    memset(frame, 0, sizeof(*frame));
    frame->fmt         = is_dst ? config->dst_fmt : config->src_fmt;
    frame->wid         = (uint32_t)(is_dst ? config->dst_wid : config->src_wid);
    frame->hgt         = (uint32_t)(is_dst ? config->dst_hgt : config->src_hgt);
    frame->layout_type = (pixfmt_layout_type_e)(is_dst ? config->dst_layout : config->src_layout);
    frame->clrspc      = is_dst ? config->dst_clrspc : config->src_clrspc;
    frame->clrrng      = is_dst ? config->dst_clrrng : config->src_clrrng;
    if (frame->layout_type == PIXFMT_LAYOUT_TYPE_TILE)
        frame->u.tile = is_dst ? config->dst_tile : config->src_tile;

    if (!pixfmt_frame_fill(frame)) {
        LOGE("%s: failed to fill %s frame geometry, fmt=%d, %ux%u, layout=%d!\n", __func__,
             is_dst ? "dst" : "src", frame->fmt, frame->wid, frame->hgt, (int)frame->layout_type);
        return -1;
    }

    verify_cmd_frame_apply_virtual(frame, is_dst ? config->dst_wid_vir : config->src_wid_vir,
                                   is_dst ? config->dst_hgt_vir : config->src_hgt_vir);
    return 0;
}

int common_verify_arg_dump_config(struct common_verify_cmd_config *config)
{
    if (!config) {
        return -1;
    }
    LOGI("----------------------------------------\n");
    LOGI("dump common verify cmd config below: \n");
    LOGI(" - input_file: %s\n", config->input_file);
    LOGI(" - output_file: %s\n", config->output_file);
    LOGI(" - output_dir: %s\n", config->output_dir);
    LOGI(" - config_file: %s\n", config->config_file);
    LOGI(" - crc_file: %s\n", config->crc_file);
    LOGI(" - platform name: %s\n", config->platform_name);
    LOGI(" - src_wid: %d (%d)\n", config->src_wid, config->src_wid_vir);
    LOGI(" - src_hgt: %d (%d)\n", config->src_hgt, config->src_hgt_vir);
    LOGI(" - src_fmt: %d (%s), layout: %d\n", config->src_fmt,
         pixfmt_display_name(config->src_fmt, config->src_layout), config->src_layout);
    if (config->src_layout == PIXFMT_LAYOUT_TYPE_TILE) {
        LOGI(" - src_tile: tile_w=%u, tile_h=%u, tile_bytes=%u, tile_uv_offset=%u, "
             "tile_row_align=%u, reserved={%u,%u,%u}, nb_tile_w=%u, nb_tile_h=%u, "
             "tile_row_bytes=%u, total_size=%u\n",
             config->src_tile.tile_w, config->src_tile.tile_h, config->src_tile.tile_bytes,
             config->src_tile.tile_uv_offset, config->src_tile.tile_row_align,
             config->src_tile.reserved[0], config->src_tile.reserved[1],
             config->src_tile.reserved[2], config->src_tile.nb_tile_w, config->src_tile.nb_tile_h,
             config->src_tile.tile_row_bytes, config->src_tile.total_size);
    }
    LOGI(" - src_clrspc: %d (%s), src_clrrng: %d (%s)\n", config->src_clrspc,
         pixfmt_colorspace_str(config->src_clrspc), config->src_clrrng,
         pixfmt_colorrange_str(config->src_clrrng));
    LOGI(" - dst_wid: %d (%d)\n", config->dst_wid, config->dst_wid_vir);
    LOGI(" - dst_hgt: %d (%d)\n", config->dst_hgt, config->dst_hgt_vir);
    LOGI(" - dst_fmt: %d (%s), layout: %d\n", config->dst_fmt,
         pixfmt_display_name(config->dst_fmt, config->dst_layout), config->dst_layout);
    if (config->dst_layout == PIXFMT_LAYOUT_TYPE_TILE) {
        LOGI(" - dst_tile: tile_w=%u, tile_h=%u, tile_bytes=%u, tile_uv_offset=%u, "
             "tile_row_align=%u, reserved={%u,%u,%u}, nb_tile_w=%u, nb_tile_h=%u, "
             "tile_row_bytes=%u, total_size=%u\n",
             config->dst_tile.tile_w, config->dst_tile.tile_h, config->dst_tile.tile_bytes,
             config->dst_tile.tile_uv_offset, config->dst_tile.tile_row_align,
             config->dst_tile.reserved[0], config->dst_tile.reserved[1],
             config->dst_tile.reserved[2], config->dst_tile.nb_tile_w, config->dst_tile.nb_tile_h,
             config->dst_tile.tile_row_bytes, config->dst_tile.total_size);
    }
    LOGI(" - dst_clrspc: %d (%s), dst_clrrng: %d (%s)\n", config->dst_clrspc,
         pixfmt_colorspace_str(config->dst_clrspc), config->dst_clrrng,
         pixfmt_colorrange_str(config->dst_clrrng));
    LOGI(" - nb_frame: %d\n", config->nb_frame);
    LOGI(" - custom mode: %d\n", config->mode);
    LOGI(" - random seed: %d\n", config->seed);
    LOGI(" - dither up/down: %d / %d\n", config->dither_up, config->dither_dn);
    LOGI(" - dump_flag: %#X\n", config->dump_flag);
    if (config->reserved[0] > 0) {
        LOGI(" - reserved array num: %d\n", config->reserved[0]);
        for (int i = 1; i <= config->reserved[0]; i++) {
            LOGI(" - reserved array[%2d]: %d\n", i, config->reserved[i]);
        }
    }
    LOGI("----------------------------------------\n");
    return 0;
}