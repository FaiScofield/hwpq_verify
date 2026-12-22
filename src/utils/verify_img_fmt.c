/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2025-. All rights reserved.
 * @bref:      verify_img_fmt.c
 * @author:    vance.wu@rock-chips.com
 * @create:    2025-09-05
 * @modifier:  vance.wu@rock-chips.com
 * @modify:    2026-03-10
 */

#include "verify_img_fmt.h"
#include "verify_com.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *common_verify_imgfmt_name(int fmt)
{
    switch (fmt) {
    case RGB888:             return "rgb24";
    case RGBA8888:           return "rgba32";
    case RGB_PLANAR:         return "rgb_planar";
    case YUV444P:            return "yu24";
    case YUV444SP:           return "nv24";
    case YUV444I:            return "vu24";
    case YUV422P:            return "yu16";
    case YUV422SP:           return "nv16";
    case YUV420P:            return "yu12";
    case YUV420SP:           return "nv12";
    case YUV400:             return "gray";
    case RGB_101010LSB:      return "rgb101010l";
    case RGB_PLANAR10LSB:    return "rgb10l_planar";
    case YUV444P_10LSB:      return "yuv444p10l";
    case YUV444SP_10LSB:     return "yuv444sp10l";
    case YUV444I_10LSB:      return "yuv444i10l";
    case YUV422P_10LSB:      return "yuv422p10l";
    case YUV422SP_10LSB:     return "yuv422sp10l";
    case YUV420P_10LSB:      return "yuv420p10l";
    case YUV420SP_10LSB:     return "yuv420sp10l";
    case YUV400_10LSB:       return "gray10l";
    case RGB_10PACKED:       return "rgb10bp";
    case RGBA_1010102:       return "rgba1010102";
    case RGB_PLANAR10PACKED: return "rgb10bp_planar";
    case YUV444P_10PACKED:   return "yuv444p10bp";
    case YUV444SP_10PACKED:  return "nv30";
    case YUV444I_10PACKED:   return "yuv444i10bp";
    case YUV422P_10PACKED:   return "yuv422p10bp";
    case YUV422SP_10PACKED:  return "nv20";
    case YUV420P_10PACKED:   return "yuv420p10bp";
    case YUV420SP_10PACKED:  return "nv15";
    case YUV400_10PACKED:    return "gray10bp";
    case YUV420SP_TILE4X4:   return "yuv420sp_tile4x4";
    case YUV422SP_TILE4X4:   return "yuv422sp_tile4x4";
    case YUV444SP_TILE4X4:   return "yuv444sp_tile4x4";
    default:                 return "UnknownImgFmt";
    }
}

const char *common_verify_imgfmt_exten_str(int fmt)
{
    // valid range now: [0, 29]
    if (fmt <= PQVF_IMG_FMT_MAX_CODE) {
        return common_verify_imgfmt_is_rgb(fmt) ? "rgb" : "yuv";
    }
    LOGE("%s: UnknownImgFmt: %#x!\n", __func__, fmt);
    return "bin";
}

int common_verify_imgfmt_depth(int fmt)
{
    if (fmt <= 0xF)
        return 8;
    if (fmt <= 0x2F)
        return 10;
    if (fmt <= 0x3F)
        return 8;
    if (fmt <= 0x4F)
        return 10;
    return 0;
}

int common_verify_imgfmt_bpp(int fmt)
{
    switch (fmt) {
    case RGBA8888:
    case RGBA_1010102:       return 32;
    case RGB888:
    case RGB_PLANAR:
    case YUV444P:
    case YUV444SP:
    case YUV444I:            return 24;
    case YUV422P:
    case YUV422SP:           return 16;
    case YUV420P:
    case YUV420SP:           return 12;
    case RGB_101010LSB:
    case RGB_PLANAR10LSB:
    case YUV444P_10LSB:
    case YUV444SP_10LSB:
    case YUV444I_10LSB:      return 48; // 24*2
    case YUV422P_10LSB:
    case YUV422SP_10LSB:     return 32; // 16*2
    case YUV420P_10LSB:
    case YUV420SP_10LSB:     return 24; // 12*2
    case RGB_10PACKED:
    case RGB_PLANAR10PACKED:
    case YUV444P_10PACKED:
    case YUV444SP_10PACKED:
    case YUV444I_10PACKED:   return 30; // 24/4*5
    case YUV422P_10PACKED:
    case YUV422SP_10PACKED:  return 20; // 16/4*5
    case YUV420P_10PACKED:
    case YUV420SP_10PACKED:  return 15; // 12/4*5
    case YUV400_10LSB:       return 16;
    case YUV400_10PACKED:    return 10;
    case YUV400:             return 8;
    case YUV420SP_TILE4X4:   return 12; // 4x4 tile: 16B Y + 8B UV = 24B for 16 pixels
    case YUV422SP_TILE4X4:   return 16; // 4x4 tile: 16B Y + 16B UV = 32B for 16 pixels
    case YUV444SP_TILE4X4:   return 24; // 4x4 tile: 16B Y + 32B UV = 48B for 16 pixels
    default:                 LOGE("%s: UnknownImgFmt: %#x!\n", __func__, fmt); return 0;
    }
}

float common_verify_imgfmt_pitch_ratio(int fmt)
{
    switch (fmt) {
    case RGB888:
    case YUV444I:            return 3.f;
    case RGBA8888:           return 4.f;
    case RGB_PLANAR:
    case YUV444P:
    case YUV444SP:
    case YUV422P:
    case YUV422SP:
    case YUV420P:
    case YUV420SP:
    case YUV400:             return 1.f;
    case RGB_101010LSB:
    case YUV444I_10LSB:      return 3 * 2.f;
    case RGB_PLANAR10LSB:
    case YUV444P_10LSB:
    case YUV444SP_10LSB:
    case YUV422P_10LSB:
    case YUV422SP_10LSB:
    case YUV420P_10LSB:
    case YUV420SP_10LSB:
    case YUV400_10LSB:       return 2.f;
    case RGB_10PACKED:
    case YUV444I_10PACKED:   return 3 * 5 / 4.f;
    case RGBA_1010102:       return 4.f;
    case RGB_PLANAR10PACKED:
    case YUV444P_10PACKED:
    case YUV444SP_10PACKED:
    case YUV422P_10PACKED:
    case YUV422SP_10PACKED:
    case YUV420P_10PACKED:
    case YUV420SP_10PACKED:
    case YUV400_10PACKED:    return 5 / 4.f;
    case YUV420SP_TILE4X4:
    case YUV422SP_TILE4X4:
    case YUV444SP_TILE4X4:   return 1.0f; // TODO: not pitch support!
    default:                 LOGE("%s: unsupported image format %#x for now!\n", __func__, fmt); return 0.f;
    }
}

float common_verify_imgfmt_framesize_ratio(int fmt)
{
    switch (fmt) {
    case RGB888:
    case RGBA8888:
    case RGB_101010LSB:
    case RGB_10PACKED:
    case RGBA_1010102:
    case YUV400:
    case YUV400_10LSB:
    case YUV400_10PACKED:
    case YUV444I:
    case YUV444I_10LSB:
    case YUV444I_10PACKED:   return 1.f;
    case RGB_PLANAR:
    case RGB_PLANAR10LSB:
    case RGB_PLANAR10PACKED:
    case YUV444P:
    case YUV444SP:
    case YUV444P_10LSB:
    case YUV444SP_10LSB:
    case YUV444P_10PACKED:
    case YUV444SP_10PACKED:  return 3.f;
    case YUV422P:
    case YUV422SP:
    case YUV422P_10LSB:
    case YUV422SP_10LSB:
    case YUV422P_10PACKED:
    case YUV422SP_10PACKED:  return 2.f;
    case YUV420P:
    case YUV420SP:
    case YUV420P_10LSB:
    case YUV420SP_10LSB:
    case YUV420P_10PACKED:
    case YUV420SP_10PACKED:
    case YUV420SP_TILE4X4:   return 1.5f; // 24 bytes for 16 pixels = 1.0 bytes per pixel
    case YUV422SP_TILE4X4:   return 2.0f; // 32 bytes for 16 pixels = 2.0 bytes per pixel
    case YUV444SP_TILE4X4:   return 3.0f; // 48 bytes for 16 pixels = 3.0 bytes per pixel
    default:                 LOGE("%s: unsupported image format %#x for now!\n", __func__, fmt); return 0.f;
    }
}

int common_verify_imgfmt_get_def_planar(int fmt, int depth)
{
    switch (fmt) {
    case RGBA8888:
    case RGB888:
    case RGB_PLANAR:         return depth <= 8 ? RGB_PLANAR : RGB_PLANAR10LSB;
    case YUV444P:
    case YUV444SP:
    case YUV444I:            return depth <= 8 ? YUV444P : YUV444P_10LSB;
    case YUV422P:
    case YUV422SP:           return depth <= 8 ? YUV422P : YUV422P_10LSB;
    case YUV420P:
    case YUV420SP:           return depth <= 8 ? YUV420P : YUV420P_10LSB;
    // 10bit formats
    case RGB_101010LSB:
    case RGB_PLANAR10LSB:
    case RGBA_1010102:
    case RGB_10PACKED:
    case RGB_PLANAR10PACKED: return RGB_PLANAR10LSB;
    case YUV444P_10LSB:
    case YUV444SP_10LSB:
    case YUV444I_10LSB:
    case YUV444P_10PACKED:
    case YUV444SP_10PACKED:
    case YUV444I_10PACKED:   return YUV444P_10LSB;
    case YUV422P_10LSB:
    case YUV422SP_10LSB:
    case YUV422P_10PACKED:
    case YUV422SP_10PACKED:  return YUV422P_10LSB;
    case YUV420P_10LSB:
    case YUV420SP_10LSB:
    case YUV420P_10PACKED:
    case YUV420SP_10PACKED:  return YUV420P_10LSB;
    // yuv400 formats
    case YUV400:             return depth <= 8 ? YUV400 : YUV400_10LSB;
    case YUV400_10LSB:
    case YUV400_10PACKED:    return YUV400_10LSB;
    // tile4x4 formats
    case YUV420SP_TILE4X4:   return YUV420P;
    case YUV422SP_TILE4X4:   return YUV422P;
    case YUV444SP_TILE4X4:   return YUV444P;
    default:                 LOGE("%s: unsupported image format %#x for now!\n", __func__, fmt); return -1;
    }
}

int common_verify_pixfmt_colorspace_to_kernel_encoding(pixfmt_colorspcae_e clrspc)
{
    switch (clrspc) {
    case PIXFMT_CLRSPC_UNKNOWN: return -2;
    case PIXFMT_CLRSPC_BT601:   return 0;
    case PIXFMT_CLRSPC_BT709:   return 1;
    case PIXFMT_CLRSPC_BT2020:  return 2;
    default:                    LOGE("%s: UnknownClrspc=%d!\n", __func__, clrspc); return -1;
    }
}

const char *common_verify_imgfmt_full_name(int fmt)
{
    return common_verify_imgfmt_name(fmt);
}

/* ========== pixfmt migration adapter implementation ========== */
typedef struct legacy_imgfmt_map {
    int                  code;
    pixfmt_e             fmt;
    pixfmt_layout_type_e layout;
} legacy_imgfmt_map_t;

static const legacy_imgfmt_map_t g_legacy_imgfmt_map[] = {
    {RGB888,                    PIXFMT_RGB888,        PIXFMT_LAYOUT_TYPE_RASTER},
    {RGBA8888,                  PIXFMT_RGBA8888,      PIXFMT_LAYOUT_TYPE_RASTER},
    {RGB_PLANAR,                PIXFMT_RGB888_P,      PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV444P,                   PIXFMT_YUV444P_YU24,  PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV444SP,                  PIXFMT_YUV444SP_NV24, PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV444I,                   PIXFMT_YUV444I_VU24,  PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV422P,                   PIXFMT_YUV422P_YU16,  PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV422SP,                  PIXFMT_YUV422SP_NV16, PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV420P,                   PIXFMT_YUV420P_YU12,  PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV420SP,                  PIXFMT_YUV420SP_NV12, PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV400,                    PIXFMT_YUV400_R8,     PIXFMT_LAYOUT_TYPE_RASTER},

    {RGB_101010LSB,             PIXFMT_RGB_10L,       PIXFMT_LAYOUT_TYPE_RASTER},
    {RGB_PLANAR10LSB,           PIXFMT_RGB_10LP,      PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV444P_10LSB,             PIXFMT_YUV444P_10L,   PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV444SP_10LSB,            PIXFMT_YUV444SP_10L,  PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV444I_10LSB,             PIXFMT_YUV444I_10L,   PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV422P_10LSB,             PIXFMT_YUV422P_10L,   PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV422SP_10LSB,            PIXFMT_YUV422SP_10L,  PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV420P_10LSB,             PIXFMT_YUV420P_10L,   PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV420SP_10LSB,            PIXFMT_YUV420SP_10L,  PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV400_10LSB,              PIXFMT_YUV400_R10,    PIXFMT_LAYOUT_TYPE_RASTER},

    {RGBA_1010102,              PIXFMT_ABGR2101010,   PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV444SP_10PACKED,         PIXFMT_YUV444SP_NV30, PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV444I_10PACKED,          PIXFMT_YUV444I_VU30,  PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV422SP_10PACKED,         PIXFMT_YUV422SP_NV20, PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV420SP_10PACKED,         PIXFMT_YUV420SP_NV15, PIXFMT_LAYOUT_TYPE_RASTER},
    {YUV400_10PACKED,           PIXFMT_YUV400_Y10BP,  PIXFMT_LAYOUT_TYPE_RASTER},

    {YUV444SP_TILE4X4,          PIXFMT_YUV444SP_NV24, PIXFMT_LAYOUT_TYPE_TILE  },
    {YUV422SP_TILE4X4,          PIXFMT_YUV422SP_NV16, PIXFMT_LAYOUT_TYPE_TILE  },
    {YUV420SP_TILE4X4,          PIXFMT_YUV420SP_NV12, PIXFMT_LAYOUT_TYPE_TILE  },
    {YUV400_TILE4X4,            PIXFMT_YUV400_R8,     PIXFMT_LAYOUT_TYPE_TILE  },
    {YUV444SP_TILE4X4_10PACKED, PIXFMT_YUV444SP_NV30, PIXFMT_LAYOUT_TYPE_TILE  },
    {YUV422SP_TILE4X4_10PACKED, PIXFMT_YUV422SP_NV20, PIXFMT_LAYOUT_TYPE_TILE  },
    {YUV420SP_TILE4X4_10PACKED, PIXFMT_YUV420SP_NV15, PIXFMT_LAYOUT_TYPE_TILE  },
};

static const legacy_imgfmt_map_t *verify_imgfmt_find_by_code(int code)
{
    for (size_t i = 0; i < sizeof(g_legacy_imgfmt_map) / sizeof(g_legacy_imgfmt_map[0]); i++) {
        if (g_legacy_imgfmt_map[i].code == code)
            return &g_legacy_imgfmt_map[i];
    }
    return NULL;
}

static bool verify_imgfmt_name_eq(const char *lhs, const char *rhs)
{
    if (!lhs || !rhs)
        return false;
    return strcmp(lhs, rhs) == 0;
}

static bool verify_imgfmt_alias_match(const char *alias, const char *name)
{
    if (!alias || !name)
        return false;
    const char *p = alias;
    while (*p) {
        const char *comma = strchr(p, ',');
        size_t      len   = comma ? (size_t)(comma - p) : strlen(p);
        if (len == strlen(name) && strncmp(p, name, len) == 0)
            return true;
        if (!comma)
            break;
        p = comma + 1;
    }
    return false;
}

static pixfmt_e verify_imgfmt_find_pixfmt_by_name(const char *name)
{
    if (!name || !*name)
        return PIXFMT_INVALID;

    for (int i = 0; i < PIXFMT_NB_COUNT; i++) {
        const pixfmt_attr_t *attr = &g_pixfmt_attr_table[i];
        if (!attr->full_name)
            continue;
        if (verify_imgfmt_name_eq(attr->full_name, name) ||
            verify_imgfmt_name_eq(attr->short_name, name) || verify_imgfmt_alias_match(attr->alias, name))
            return (pixfmt_e)i;
    }
    return PIXFMT_INVALID;
}

/**
 * @brief: Convert a legacy common_verify_imgfmt code to a pixfmt descriptor
 */
int common_verify_imgfmt_to_pixfmt(int code, verify_imgfmt_desc_t *desc)
{
    if (!desc)
        return -1;
    memset(desc, 0, sizeof(*desc));
    const legacy_imgfmt_map_t *map = verify_imgfmt_find_by_code(code);
    if (!map) {
        LOGE("%s: unsupported legacy imgfmt code %#x!\n", __func__, code);
        return -1;
    }
    desc->fmt    = map->fmt;
    desc->layout = map->layout;
    if (desc->layout == PIXFMT_LAYOUT_TYPE_TILE) {
        desc->tile.tile_w = 4;
        desc->tile.tile_h = 4;
    }
    return 0;
}

/**
 * @brief: Convert a pixfmt format + layout back to a legacy common_verify_imgfmt code
 */
int common_verify_imgfmt_from_pixfmt(pixfmt_e fmt, pixfmt_layout_type_e layout)
{
    for (size_t i = 0; i < sizeof(g_legacy_imgfmt_map) / sizeof(g_legacy_imgfmt_map[0]); i++) {
        if (g_legacy_imgfmt_map[i].fmt == fmt && g_legacy_imgfmt_map[i].layout == layout)
            return g_legacy_imgfmt_map[i].code;
    }
    return -1;
}

/**
 * @brief: Parse a CLI image format string: legacy numeric code, pixfmt name, optional layout suffix
 */
int common_verify_imgfmt_parse(const char *text, verify_imgfmt_desc_t *desc)
{
    if (!text || !desc)
        return -1;
    memset(desc, 0, sizeof(*desc));

    char   buf[128];
    size_t len = strlen(text);
    if (len == 0 || len >= sizeof(buf)) {
        LOGE("%s: invalid imgfmt string '%s'!\n", __func__, text ? text : "(null)");
        return -1;
    }

    /* trim spaces and normalize to lowercase */
    const char *src = text;
    while (*src && isspace((unsigned char)*src))
        src++;
    const char *end_src = src + strlen(src);
    while (end_src > src && isspace((unsigned char)end_src[-1]))
        end_src--;
    size_t out_len = (size_t)(end_src - src);
    if (out_len == 0 || out_len >= sizeof(buf)) {
        LOGE("%s: invalid imgfmt string '%s'!\n", __func__, text);
        return -1;
    }
    for (size_t i = 0; i < out_len; i++)
        buf[i] = (char)tolower((unsigned char)src[i]);
    buf[out_len] = '\0';

    bool                 has_layout = false;
    verify_imgfmt_desc_t layout_desc;
    memset(&layout_desc, 0, sizeof(layout_desc));

    char *suffix_sep = strrchr(buf, '_');
    if (suffix_sep && suffix_sep[1]) {
        const char *suf = suffix_sep + 1;
        if (strcmp(suf, "tile4x4") == 0) {
            has_layout              = true;
            layout_desc.layout      = PIXFMT_LAYOUT_TYPE_TILE;
            layout_desc.tile.tile_w = 4;
            layout_desc.tile.tile_h = 4;
            *suffix_sep             = '\0';
        }
        else {
            unsigned bw = 0, bh = 0;
            int      consumed = 0;
            if (sscanf(suf, "fbc%ux%u%n", &bw, &bh, &consumed) == 2 &&
                consumed == (int)strlen(suf) && bw > 0 && bh > 0 && bw <= 255 && bh <= 255)
            {
                has_layout              = true;
                layout_desc.layout      = PIXFMT_LAYOUT_TYPE_FBC;
                layout_desc.fbc.block_w = (uint8_t)bw;
                layout_desc.fbc.block_h = (uint8_t)bh;
                if (bw == 64 && bh == 4)
                    layout_desc.fbc.version = PIXFMT_FBC_RKFBC;
                else if (bw == 32 && bh == 8)
                    layout_desc.fbc.version = PIXFMT_FBC_AFBC_V2;
                else
                    layout_desc.fbc.version = PIXFMT_FBC_AFBC_V1;
                *suffix_sep = '\0';
            }
        }
    }

    pixfmt_e fmt     = PIXFMT_INVALID;
    bool     numeric = false;
    char    *endptr  = NULL;
    long     code    = strtol(buf, &endptr, 0);
    if (endptr != buf && *endptr == '\0') {
        numeric                        = true;
        const legacy_imgfmt_map_t *map = verify_imgfmt_find_by_code((int)code);
        if (!map) {
            LOGE("%s: unsupported legacy imgfmt code '%s'!\n", __func__, text);
            return -1;
        }
        fmt = map->fmt;
    }
    else {
        fmt = verify_imgfmt_find_pixfmt_by_name(buf);
        if (fmt == PIXFMT_INVALID) {
            for (int code_iter = 0; code_iter <= 0x5F; code_iter++) {
                const char *legacy_name = common_verify_imgfmt_name(code_iter);
                if (strcmp(legacy_name, "UnknownImgFmt") == 0)
                    continue;
                if (strcmp(legacy_name, buf) == 0) {
                    const legacy_imgfmt_map_t *map = verify_imgfmt_find_by_code(code_iter);
                    if (map) {
                        fmt = map->fmt;
                        break;
                    }
                }
            }
        }
        if (fmt == PIXFMT_INVALID) {
            LOGE("%s: unknown imgfmt '%s'!\n", __func__, text);
            return -1;
        }
    }

    desc->fmt = fmt;
    if (has_layout) {
        if (!pixfmt_is_layout_supported(fmt, layout_desc.layout)) {
            LOGE("%s: layout %d is not supported by format %s!\n", __func__, layout_desc.layout,
                 pixfmt_short_name(fmt));
            return -1;
        }
        desc->layout = layout_desc.layout;
        desc->tile   = layout_desc.tile;
        desc->fbc    = layout_desc.fbc;
    }
    else {
        /* no suffix (including legacy numeric input) defaults to raster layout */
        desc->layout = PIXFMT_LAYOUT_TYPE_RASTER;
    }
    (void)numeric;
    return 0;
}

const char *common_verify_imgfmt_display_name(pixfmt_e fmt, pixfmt_layout_type_e layout)
{
    static char name_buf[128];
    int         legacy      = common_verify_imgfmt_from_pixfmt(fmt, layout);
    const char *short_name  = pixfmt_short_name(fmt);
    const char *base        = short_name;

    if (legacy >= 0) {
        const char *legacy_name = common_verify_imgfmt_name(legacy);
        bool        collides    = false;
        if (strcmp(legacy_name, short_name) != 0) {
            for (int i = 0; i < PIXFMT_NB_COUNT; i++) {
                if (i == (int)fmt)
                    continue;
                const char *other = pixfmt_short_name((pixfmt_e)i);
                if (other && strcmp(other, legacy_name) == 0) {
                    collides = true;
                    break;
                }
            }
        }
        if (!collides)
            base = legacy_name;
    }

    if (layout == PIXFMT_LAYOUT_TYPE_TILE)
        snprintf(name_buf, sizeof(name_buf), "%s_tile4x4", base);
    else if (layout == PIXFMT_LAYOUT_TYPE_FBC)
        snprintf(name_buf, sizeof(name_buf), "%s_fbc", base);
    else
        snprintf(name_buf, sizeof(name_buf), "%s", base);
    return name_buf;
}

const char *common_verify_imgfmt_exten_pixfmt(pixfmt_e fmt)
{
    return pixfmt_is_rgb(fmt) ? "rgb" : "yuv";
}

float common_verify_imgfmt_pitch_ratio_pixfmt(pixfmt_e fmt)
{
    int legacy = common_verify_imgfmt_from_pixfmt(fmt, PIXFMT_LAYOUT_TYPE_RASTER);
    if (legacy >= 0)
        return common_verify_imgfmt_pitch_ratio(legacy);

    const pixfmt_attr_t *attr = pixfmt_get_attr(fmt);
    if (!attr)
        return 0.f;
    if (attr->base_type == PIXFMT_TYPE_RGB) {
        if (attr->desc.rgb && attr->desc.rgb->is_planar)
            return 1.f;
        return attr->bpp / 8.f;
    }
    if (attr->base_type == PIXFMT_TYPE_YUV) {
        if (attr->desc.yuv && attr->desc.yuv->layout == PIXFMT_YUV_LAYOUT_INTERLEAVED)
            return attr->bpp / 8.f;
        return (attr->depth > 8) ? 2.f : 1.f;
    }
    return 0.f;
}

pixfmt_e common_verify_imgfmt_default_dst_fmt(pixfmt_e fmt)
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

pixfmt_e common_verify_imgfmt_get_def_planar_pixfmt(pixfmt_e fmt, int depth)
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
