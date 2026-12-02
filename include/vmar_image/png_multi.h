#ifndef VMAR_IMAGE_PNG_MULTI_H
#define VMAR_IMAGE_PNG_MULTI_H

#include "vmar_image/multires.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One PNG transport implementation for the F1–F4 image family. Supports
 * strict noninterlaced PNG8, grayscale/RGB/palette with alpha composited on
 * white; validates CRC and zlib. Returns R-planar normalized doubles.
 * No learning engine or external image framework is used. */
vmar_image_status vmar_image_multi_png_decode(
    const unsigned char *png,size_t png_bytes,uint32_t side,
    double *out_rplanar,size_t capacity_doubles);
vmar_image_status vmar_image_multi_png_read(
    const char *path,uint32_t side,double *out_rplanar,
    size_t capacity_doubles);

#ifdef __cplusplus
}
#endif
#endif
