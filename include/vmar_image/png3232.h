#ifndef VMAR_IMAGE_PNG3232_H
#define VMAR_IMAGE_PNG3232_H

#include "vmar_image/features3232.h"

#ifdef __cplusplus
extern "C" {
#endif

/* IMG-F2: PNG transport only, not a learning motor. Strict non-interlaced
 * 32x32, 8-bit PNG. RGB, RGBA, gray, gray+alpha and palette (+tRNS)
 * are supported. Alpha is composited on WHITE, as in Img3232 R.
 * On failure out_rplanar is unchanged. Values are doubles [0,1] in
 * the original R column-major, channel-planar pixel order.
 * CRC32 on every PNG chunk and Adler32 via zlib are verified. */
vmar_image_status vmar_image3232_png_decode(
    const unsigned char *png, size_t png_bytes,
    double *out_rplanar, size_t output_capacity_doubles);

vmar_image_status vmar_image3232_png_read(
    const char *png_path,
    double *out_rplanar, size_t output_capacity_doubles);

#ifdef __cplusplus
}
#endif

#endif
