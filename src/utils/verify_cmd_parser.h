/**
 * @copyright:   Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @description: verify_cmd_parser.h
 * @author:      vance.wu@rock-chips.com
 * @create:      2025-09-05
 * @modifier:    vance.wu@rock-chips.com
 * @modify:      2026-05-25
 */

#ifndef _VERIFY_CMD_PARSER_
#define _VERIFY_CMD_PARSER_

#include "pixfmt_cvt.h"
#include "verify_img_fmt.h"
#include <stdbool.h>
#ifdef __GNUC__
#include <getopt.h>
#ifndef ARG_NONE
#define ARG_NONE no_argument
#define ARG_REQ  required_argument
#define ARG_OPT  optional_argument
#endif
#else
#include "getopt_win32.h"
#endif

/** Macros for debug dump flag */
#define VERIFY_DBG_DUMP_NONE                (0u)
#define VERIFY_DBG_DUMP_CFG                 (1u << 0)
#define VERIFY_DBG_DUMP_REG                 (1u << 1)
#define VERIFY_DBG_DUMP_BLOB                (1u << 2)
#define VERIFY_DBG_DUMP_CRC                 (1u << 3)
#define VERIFY_DBG_DUMP_IO_IMG              (1u << 4)
#define VERIFY_DBG_DUMP_MED_IMG             (1u << 5)
#define VERIFY_DBG_DUMP_LUT                 (1u << 6)
#define VERIFY_DBG_DUMP_ALL                 (~(0u))
#define VERIFY_DBG_DUMP_ENABLED(flag, mask) (((flag) & (mask)) != 0)

#ifdef __cplusplus
extern "C" {
#endif

/* common verify arguments */
struct common_verify_cmd_config {
    char input_file[1024];           // input raw file
    char output_file[1024];          // output raw file
    char output_dir[1024];           // parsed from 'output_file'
    char config_file[1024];          // '.json' config file
    char crc_file[1024];             // '.txt' file to record CRC values. NOTE: opened by mode 'a'
    char platform_name[32];          // RK3576/RK3572/...

    int                 src_wid;     // defaut: 1920
    int                 src_hgt;     // default: 1080
    int                 src_wid_vir; // default: src_wid
    int                 src_hgt_vir; // default: src_hgt
    pixfmt_e            src_fmt;
    int                 src_layout;  // see pixfmt_layout_type_e
    pixfmt_colorspcae_e src_clrspc;
    pixfmt_colorrange_e src_clrrng;

    int                 dst_wid;     // default: 1920
    int                 dst_hgt;     // default: 1080
    int                 dst_wid_vir; // default: dst_wid
    int                 dst_hgt_vir; // default: dst_hgt
    pixfmt_e            dst_fmt;
    int                 dst_layout;  // see pixfmt_layout_type_e
    pixfmt_colorspcae_e dst_clrspc;
    pixfmt_colorrange_e dst_clrrng;

    pixfmt_layout_tile_t src_tile;    // valid if src_layout==PIXFMT_LAYOUT_TYPE_TILE
    pixfmt_layout_tile_t dst_tile;    // valid if dst_layout==PIXFMT_LAYOUT_TYPE_TILE

    pixfmt_dither_method_e dither_up; // dither up method, default: PIXFMT_DITHER_SHIFT
    pixfmt_dither_method_e dither_dn; // dither down method, default: PIXFMT_DITHER_SHIFT

    int nb_frame;                     // default: 1
    int mode;                         // default: -1, further parsed for some modules needed
    int seed;                         // random seed, default: -1
    int dump_flag;                    // debug dump flag, default: 0x0
    int reserved[17]; // reserved array, default: 0. {array_num, elemen0, elemen1,..., elemen7}
};

void common_verify_arg_print_usage(const char *program);
int  common_verify_arg_get_cmd_config(
     int argc, char *const argv[], struct common_verify_cmd_config *config, bool bSetDefault);
int common_verify_arg_get_frame(
    const struct common_verify_cmd_config *config, bool is_dst, pixfmt_frame_t *frame);
int common_verify_arg_dump_config(struct common_verify_cmd_config *config);

extern const struct option g_common_verify_arg_supported_options[];

#ifdef __cplusplus
}
#endif
#endif /* _VERIFY_CMD_PARSER_ */