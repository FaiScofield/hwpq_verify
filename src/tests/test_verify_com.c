/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @bref:      test_verify_com.c
 * @author:    vance.wu@rock-chips.com
 * @create:    2025-10-21
 * @modifier:  vance.wu@rock-chips.com
 * @modify:    2026-03-10
 */

#include "verify_img_io.h"
#include "verify_cmd_parser.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char *const argv[])
{
    int ret = 0;

    /* parse cmd parameters */
    struct common_verify_cmd_config config = {0};
    ret = common_verify_arg_get_cmd_config(argc, argv, &config, true);
    if (ret < 0)
        return ret;
    common_verify_arg_dump_config(&config);

    void          *p_src_raw = NULL;
    FILE          *fp_src = NULL, *fp_dst = NULL;
    pixfmt_frame_t src_frame = {0}, mid_frame = {0}, dst_frame = {0};
    int            src_depth = pixfmt_depth(config.src_fmt);
    const int      dst_depth = pixfmt_depth(config.dst_fmt);
    const int      mid_depth = MAX(src_depth, dst_depth);
    pixfmt_e       mid_fmt;
    int            mid_fmt_bpp;

    /* alloc i/o/t memories */
    const bool is_src_stb_img = is_stb_image(config.input_file);
    if (is_src_stb_img) {
        int nb_channels = 0;
        p_src_raw       = read_stb_image_auto(config.input_file, &config.src_wid, &config.src_hgt,
                                              &nb_channels, 3);
        if (p_src_raw) {
            // update resolution
            config.nb_frame    = 1;
            config.src_fmt     = PIXFMT_RGB888;
            config.src_layout  = PIXFMT_LAYOUT_TYPE_RASTER;
            config.src_wid_vir = config.src_wid * 3;
            config.src_hgt_vir = config.src_hgt;
            src_depth          = 8;
            LOGW("stb image read success, src size: %dx%d, fmt: RGB888\n", config.src_wid, config.src_hgt);
            if (config.dst_hgt != config.src_hgt || config.dst_wid != config.src_wid) {
                config.dst_hgt     = config.src_hgt;
                config.dst_wid     = config.src_wid;
                config.dst_wid_vir = ROUND_S32(config.dst_wid * pixfmt_pitch_ratio(config.dst_fmt));
                config.dst_hgt_vir = config.dst_hgt;
                LOGW("dst size updated to: %dx%d, the resolution in dst filename '%s' might not "
                     "match!\n",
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

    mid_fmt     = pixfmt_get_def_planar(config.src_fmt, mid_depth);
    mid_fmt_bpp = pixfmt_bpp(mid_fmt);

    /* fill src / dst frame geometry */
    if (common_verify_arg_get_frame(&config, false, &src_frame) != 0)
        goto EXIT;
    if (common_verify_arg_get_frame(&config, true, &dst_frame) != 0)
        goto EXIT;

    /* build planar intermediate frame */
    mid_frame.fmt         = mid_fmt;
    mid_frame.wid         = (uint32_t)config.src_wid;
    mid_frame.hgt         = (uint32_t)config.src_hgt;
    mid_frame.layout_type = PIXFMT_LAYOUT_TYPE_RASTER;
    if (!pixfmt_frame_fill(&mid_frame)) {
        LOGE("failed to fill mid frame geometry, fmt=%d, %dx%d!\n", mid_fmt, config.src_wid, config.src_hgt);
        goto EXIT;
    }
    mid_frame.bos[0].addr = calloc(mid_frame.frame_size, 1);
    if (!mid_frame.bos[0].addr)
        goto EXIT;

    LOGI("mid_fmt: %d(%s), bpp: %d, frame_size: %zu\n", mid_fmt,
         pixfmt_display_name(mid_fmt, PIXFMT_LAYOUT_TYPE_RASTER), mid_fmt_bpp, mid_frame.frame_size);

    fp_dst = fopen(config.output_file, "wb");
    if (!fp_dst) {
        LOGE("Failed to open the output file '%s'! %s\n", config.output_file, strerror(errno));
        goto EXIT;
    }

    /* run format convert */
    for (int k = 0; k < config.nb_frame; k++) {
        // read src data
        if (is_src_stb_img) {
            src_frame.bos[0].addr = p_src_raw;
            ret                   = imgcvt_to_planar_frame(&src_frame, &mid_frame, 0);
        }
        else {
            ret = image_read_to_planar_frame(fp_src, &src_frame, &mid_frame, k, config.dither_up);
        }
        if (ret) {
            LOGE("Failed to read frame #%d from input file '%s'! %s\n", k, config.input_file,
                 strerror(errno));
            break;
        }

        // write planar src data
        if (VERIFY_DBG_DUMP_ENABLED(config.dump_flag, VERIFY_DBG_DUMP_MED_IMG)) {
            char filename[1024];
            snprintf(filename, 1023, "%s_midFmt_%s.%s", config.output_file,
                     pixfmt_display_name(mid_fmt, PIXFMT_LAYOUT_TYPE_RASTER), pixfmt_exten_str(mid_fmt));
            FILE *fp = fopen(filename, "wb");
            if (fp) {
                fwrite(mid_frame.bos[0].addr, 1, mid_frame.frame_size, fp);
                fclose(fp);
            }
        }

        // write dst data
        ret = image_write_from_planar_frame(fp_dst, &mid_frame, &dst_frame, k, config.dither_dn);
        if (ret) {
            LOGE("Failed to write frame #%d to output file '%s'! %s\n", k, config.output_file,
                 strerror(errno));
            break;
        }
    }

    if (0 == ret) {
        LOGI("done. write output to file: '%s'\n", config.output_file);
    }
    else {
        LOGE("error happened, please have a check!\n");
    }

EXIT:
    if (p_src_raw)
        free_stb_image_auto(p_src_raw);
    if (fp_src)
        fclose(fp_src);
    if (fp_dst)
        fclose(fp_dst);
    if (mid_frame.bos[0].addr)
        free(mid_frame.bos[0].addr);

    LOGI("done. ret=%d\n", ret);
    return ret;
}
