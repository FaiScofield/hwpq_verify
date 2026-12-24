/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @brief:     Image frame definition
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-04-18
 */

#ifndef PIXFMT_FRAME_H
#define PIXFMT_FRAME_H

#include "pixfmt.h"

#include <stddef.h>

#define PIXFMT_MAX_PLANES (4)
#define PIXFMT_MAX_BOS    (2)

typedef enum pixfmt_colorspcae {
    PIXFMT_CLRSPC_UNKNOWN = -1,
    PIXFMT_CLRSPC_BT709   = 0,
    PIXFMT_CLRSPC_BT601   = 1,
    PIXFMT_CLRSPC_BT2020  = 2,
} pixfmt_colorspcae_e;
const char *pixfmt_colorspace_str(pixfmt_colorspcae_e clrspc);

typedef enum pixfmt_colorrange {
    PIXFMT_CLRRNG_AUTO  = 0,
    PIXFMT_CLRRNG_LIMIT = 1,
    PIXFMT_CLRRNG_FULL  = 2,
} pixfmt_colorrange_e;
const char *pixfmt_colorrange_str(pixfmt_colorrange_e clrrng);

/**
 * Frame memory layout type enumeration
 */
typedef enum pixfmt_layout_type {
    PIXFMT_LAYOUT_TYPE_RASTER = 0,
    PIXFMT_LAYOUT_TYPE_TILE,
    PIXFMT_LAYOUT_TYPE_FBC,
    PIXFMT_LAYOUT_TYPE_MAX
} pixfmt_layout_type_e;

/**
 * @brief: Describes one raster plane
 */
typedef struct pixfmt_plane {
    uint8_t  plane_idx;    /* plane index in frame */
    uint8_t  bo_idx;       /* index into frame->bos[] */
    uint8_t  elements;     /* number of elements */
    uint8_t  reserved0;    /* reserved */
    uint32_t width;        /* plane valid width, pixel */
    uint32_t height;       /* plane valid height, pixel */
    uint32_t row_pitch;    /* byte */
    uint32_t vir_height;   /* pixel */
    size_t   plane_offset; /* offset inside its bos, byte */
    size_t   plane_size;   /* byte */
    uint8_t  reserved1[4];
} pixfmt_plane_t;

/**
 * @brief: Raster layout description
 */
typedef struct pixfmt_layout_raster {
    uint32_t       nb_planes;                 /* [o] 1..PIXFMT_MAX_PLANES */
    pixfmt_plane_t planes[PIXFMT_MAX_PLANES]; /* [o] */
} pixfmt_layout_raster_t;

/**
 * @brief: Tile layout description
 */
typedef struct pixfmt_layout_tile {
    /* [i] 0 = default filled by fill() */
    uint32_t tile_w;         /* default 4 */
    uint32_t tile_h;         /* default 4 */
    uint32_t tile_bytes;     /* default tile_w*tile_h*bpp/8 (4x4: 48/32/24) */
    uint32_t tile_uv_offset; /* default tile_w*tile_h*depth/8 (4x4 8bit: 16) */
    uint32_t tile_row_align; /* 0 = none */
    // uint32_t flags;       /* PIXFMT_TILE_FLAG_* */
    uint32_t reserved[3];
    /* [o] */
    uint32_t nb_tile_w;      /* ceil(wid / tile_w) */
    uint32_t nb_tile_h;      /* ceil(hgt / tile_h) */
    uint32_t tile_row_bytes; /* ALIGN_UP(nb_tile_w * tile_bytes, tile_row_align) */
    uint32_t total_size;     /* total buffer size */
} pixfmt_layout_tile_t;

/**
 * @brief: FBC version enumeration
 */
typedef enum pixfmt_fbc_ver {
    PIXFMT_FBC_NONE    = 0,
    PIXFMT_FBC_AFBC_V1 = 1, /* ISP output: header first */
    PIXFMT_FBC_AFBC_V2 = 2, /* decoder output: payload offset = 0 */
    PIXFMT_FBC_RKFBC   = 3, /* Rockchip FBC: payload offset = 0 */
} pixfmt_fbc_ver_e;

/**
 * @brief: FBC layout description
 */
typedef struct pixfmt_layout_fbc {
    /* [i] */
    uint8_t  version;             /* pixfmt_fbc_ver_e */
    uint8_t  block_w;             /* 16/32/64, 0 = derive from version */
    uint8_t  block_h;             /* 16/8/4, 0 = derive from version */
    uint8_t  reserved0;
    uint32_t flags;               /* PIXFMT_FBC_FLAG_* */
    uint32_t header_align;        /* 0 = 64 */
    uint32_t payload_align;       /* 0 = 4096 */
    uint32_t header_stride_align; /* 0 = 16 */
    uint32_t size_align;          /* 0 = 4096 */
    uint32_t reserved1[2];
    /* [o] */
    uint32_t header_stride;
    uint32_t header_size;
    uint32_t payload_offset;
    size_t   payload_size;
    uint32_t reserved2[2];
} pixfmt_layout_fbc_t;

/**
 * @brief: Buffer object description
 */
typedef struct pixfmt_bufobj {
    int      fd;   /* [i] -1 when unused */
    void    *addr; /* [i] NULL when unused */
    size_t   size; /* [i/o] computed when 0 */
    size_t   offset;
    uint32_t handle;
} pixfmt_bufobj_t;

/**
 * @brief: Image frame structure
 * @note: the attributes marked as [i/o] can be filled by `pixfmt_frame_fill()`
 */
typedef struct pixfmt_frame {
    pixfmt_e            fmt;          /* [i] base pixel format */
    uint32_t            flags;        /* [i] reserved, must be 0 */
    pixfmt_colorspcae_e clrspc;       /* [i/o] */
    pixfmt_colorrange_e clrrng;       /* [i/o] */

    uint32_t wid;                     /* [i] pixel */
    uint32_t hgt;                     /* [i] pixel */

    pixfmt_layout_type_e layout_type; /* [i] raster(0 default) / tile / fbc */
    union {
        pixfmt_layout_raster_t raster;
        pixfmt_layout_tile_t   tile;
        pixfmt_layout_fbc_t    fbc;
    } u;

    uint32_t        nb_bos;     /* [i/o] 0..PIXFMT_MAX_BOS */
    pixfmt_bufobj_t bos[PIXFMT_MAX_BOS];
    size_t          frame_size; /* [o] sum of bos[].size */
} pixfmt_frame_t;

#ifdef __cplusplus
extern "C" {
#endif

/// @brief: Fill all derived geometry fields when given fmt/wid/hgt
extern bool pixfmt_frame_fill(pixfmt_frame_t *frame);

/// @brief: Initialize a frame descriptor and fill its geometry
extern int pixfmt_frame_init(pixfmt_frame_t *frame, pixfmt_e fmt, int wid, int hgt,
                             pixfmt_layout_type_e layout);

/// @brief: Allocate zero-filled bos buffers whose addr is NULL
extern int pixfmt_frame_alloc(pixfmt_frame_t *frame);

/// @brief: Free bos buffers whose addr is non-NULL
extern void pixfmt_frame_free(pixfmt_frame_t *frame);

/// @brief: Check if the frame attributes are valid
extern bool pixfmt_frame_check(const pixfmt_frame_t *frame);

/// @brief: Check whether two frames have the same color space and range
extern bool pixfmt_frame_is_same_color(const pixfmt_frame_t *a, const pixfmt_frame_t *b);

/// @brief: Check whether a format supports the given frame layout type
extern bool pixfmt_is_layout_supported(pixfmt_e fmt, pixfmt_layout_type_e type);

/// @brief: Get the plane address/size from given plane index
extern void *pixfmt_frame_get_addr(const pixfmt_frame_t *frame, int plane_idx, void **retPlaneAddrsx3);
extern size_t pixfmt_frame_get_size(const pixfmt_frame_t *frame, int plane_idx, size_t *retPlaneSizesx3);
extern int pixfmt_frame_get_align_width(pixfmt_e fmt, int wid, int *retAlign);
extern int pixfmt_frame_get_align_height(pixfmt_e fmt, int hgt, int *retAlign);
extern int pixfmt_frame_get_min_pitches(pixfmt_e fmt, int wid, int *retPitchesx3);

/// @brief: Dump the frame attributes
extern void pixfmt_frame_dump_info(const pixfmt_frame_t *frame);
extern void pixfmt_frame_dump_data(const pixfmt_frame_t *frame, const char *filename);

extern void pixfmt_frame_read(const char *filename, pixfmt_frame_t *frame);
extern void pixfmt_frame_write(const char *filename, pixfmt_frame_t *frame);

/**
 * @brief: Parsed pixel format descriptor (format + layout info)
 */
typedef struct pixfmt_desc {
    pixfmt_e             fmt;
    pixfmt_layout_type_e layout;
    pixfmt_layout_tile_t tile;
    pixfmt_layout_fbc_t  fbc;
} pixfmt_desc_t;

extern int         pixfmt_from_legacy_code(int code, pixfmt_desc_t *desc);
extern int         pixfmt_to_legacy_code(pixfmt_e fmt, pixfmt_layout_type_e layout);
extern int         pixfmt_parse_desc(const char *text, pixfmt_desc_t *desc);
extern const char *pixfmt_display_name(pixfmt_e fmt, pixfmt_layout_type_e layout);
extern int         pixfmt_colorspace_to_kernel_encoding(pixfmt_colorspcae_e clrspc);

#ifdef __cplusplus
}
#endif

#endif /* PIXFMT_FRAME_H */
