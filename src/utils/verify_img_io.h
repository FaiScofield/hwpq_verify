/**
 * @copyright: Copyright (c) Rockchip Electronics Co., Ltd. 2026-. All rights reserved.
 * @bref:      verify_img_io.h
 * @author:    vance.wu@rock-chips.com
 * @create:    2026-06-05
 * @modifier:  vance.wu@rock-chips.com
 * @modify:    2026-06-05
 */
#ifndef __VERIFY_IMG_IO_H__
#define __VERIFY_IMG_IO_H__

#include "verify_com.h"
#include "pixfmt_cvt.h"

#ifdef __cplusplus
extern "C" {
#endif

/********** Frame-based image IO functions **********/

// read raw frame data from fp into frame->bos[].addr
int image_read_frame(FILE *fp, pixfmt_frame_t *frame, int frmidx);
// write raw frame data from frame->bos[].addr to fp
int image_write_frame(FILE *fp, const pixfmt_frame_t *frame, int frmidx);

// convert a frame into a planar raster frame
int imgcvt_to_planar_frame(const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int dither);
// convert a planar raster frame into a destination frame
int imgcvt_from_planar_frame(const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int dither);

// read one raw frame from fp and convert it into a planar frame
int image_read_to_planar_frame(
    FILE *fp, const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int frmidx, int dither);
// convert a planar frame and write the destination frame to fp
int image_write_from_planar_frame(
    FILE *fp, const pixfmt_frame_t *src_frame, pixfmt_frame_t *dst_frame, int frmidx, int dither);

/********** RAW file image IO functions **********/

// read image data from fp
int image_read(FILE *fp, void *p_buf, int frmidx, int w, int h, pixfmt_e fmt);
// write image data to fp
int image_write(FILE *fp, void *p_buf, int frmidx, int w, int h, pixfmt_e fmt);

// read image data from fp, then convert to planar intermediate format
int image_read_to_planar(FILE     *fp,
                         void     *p_buf,
                         int       frmidx,
                         int       w,
                         int       h,
                         int       wstrd,
                         int       hstrd,
                         pixfmt_e  src_fmt,
                         int       depth,
                         int       dither);
// write image data to fp from planar intermediate format
int image_write_from_plannar(FILE     *fp,
                             void     *p_buf,
                             int       frmidx,
                             int       w,
                             int       h,
                             int       wstrd,
                             int       hstrd,
                             pixfmt_e  dst_fmt,
                             int       depth,
                             int       dither);

// read image data from fp to 10bit planar intermediate format
int image_read_to_10bit_planar(FILE     *fp,
                               void     *p_buf,
                               int       frmidx,
                               int       w,
                               int       h,
                               int       wstrd,
                               int       hstrd,
                               pixfmt_e  src_fmt,
                               int       dither);
// write 10bit image data to fp from 10bit planar intermediate format
int image_write_from_10bit_plannar(FILE     *fp,
                                   void     *p_buf,
                                   int       frmidx,
                                   int       w,
                                   int       h,
                                   int       wstrd,
                                   int       hstrd,
                                   pixfmt_e  dst_fmt,
                                   int       dither);

/* pixfmt-based conversion interfaces for migrated tools */
int imgcvt_to_planar_8bit_pixfmt(uint8_t const *p_src,
                                 uint8_t       *p_dst,
                                 int            w,
                                 int            h,
                                 int            sw_strd,
                                 int            sh_strd,
                                 int            dw_strd,
                                 int            dh_strd,
                                 pixfmt_e       src_fmt,
                                 bool           keep_alpha,
                                 int            dither);
int imgcvt_to_planar_10bit_pixfmt(uint8_t const *p_src,
                                  uint16_t      *p_dst,
                                  int            w,
                                  int            h,
                                  int            sw_strd,
                                  int            sh_strd,
                                  int            dw_strd,
                                  int            dh_strd,
                                  pixfmt_e       src_fmt,
                                  bool           has_alpha,
                                  int            dither);
int imgcvt_from_planar_8bit_pixfmt(uint8_t const *p_src,
                                   uint8_t       *p_dst,
                                   int            w,
                                   int            h,
                                   int            sw_strd,
                                   int            sh_strd,
                                   int            dw_strd,
                                   int            dh_strd,
                                   pixfmt_e       dst_fmt,
                                   bool           has_alpha,
                                   int            dither);
int imgcvt_from_planar_10bit_pixfmt(uint16_t const *p_src,
                                    uint8_t        *p_dst,
                                    int             w,
                                    int             h,
                                    int             sw_strd,
                                    int             sh_strd,
                                    int             dw_strd,
                                    int             dh_strd,
                                    pixfmt_e        dst_fmt,
                                    bool            has_alpha,
                                    int             dither);
int image_read_to_planar_pixfmt(FILE                *fp,
                                void                *p_buf,
                                int                  frmidx,
                                int                  w,
                                int                  h,
                                int                  wstrd,
                                int                  hstrd,
                                pixfmt_e             src_fmt,
                                pixfmt_layout_type_e layout,
                                int                  depth,
                                int                  dither);
int image_write_from_planar_pixfmt(FILE                *fp,
                                   void                *p_buf,
                                   int                  frmidx,
                                   int                  w,
                                   int                  h,
                                   int                  wstrd,
                                   int                  hstrd,
                                   pixfmt_e             src_fmt,
                                   pixfmt_e             dst_fmt,
                                   pixfmt_layout_type_e layout,
                                   int                  depth,
                                   int                  dither);


/********** STB image IO functions **********/
bool     is_stb_image(const char *filename);
uint8_t *read_stb_image_auto(
    const char *filename, int *width, int *height, int *channel, int reqChannel); // memory allocated!
int write_stb_image_auto(const char *filename, int width, int height, int channel, const void *data, int pitch);
void free_stb_image_auto(uint8_t *data); // free memory allocated by read_stb_image_auto()

#ifdef __cplusplus
}
#endif

#endif /* __VERIFY_IMG_IO_H__ */