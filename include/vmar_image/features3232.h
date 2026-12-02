#ifndef VMAR_IMAGE_FEATURES3232_H
#define VMAR_IMAGE_FEATURES3232_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VMAR_IMAGE_VERSION_MAJOR 0
#define VMAR_IMAGE_VERSION_MINOR 4
#define VMAR_IMAGE_VERSION_PATCH 8
#define VMAR_IMAGE3232_WIDTH 32u
#define VMAR_IMAGE3232_HEIGHT 32u
#define VMAR_IMAGE3232_CHANNELS 3u
#define VMAR_IMAGE3232_PIXELS 3072u

typedef enum vmar_image_status {
    VMAR_IMAGE_OK = 0,
    VMAR_IMAGE_ERR_ARGUMENT = 1,
    VMAR_IMAGE_ERR_DIMENSION = 2,
    VMAR_IMAGE_ERR_CAPACITY = 3,
    VMAR_IMAGE_ERR_NUMERIC = 4,
    VMAR_IMAGE_ERR_LAYOUT = 5,
    VMAR_IMAGE_ERR_IO = 6,
    VMAR_IMAGE_ERR_FORMAT = 7,
    VMAR_IMAGE_ERR_UNSUPPORTED = 8,
    VMAR_IMAGE_ERR_ALLOC = 9,
    VMAR_IMAGE_ERR_INTEGRITY = 10,
    VMAR_IMAGE_ERR_STATE = 11,
    VMAR_IMAGE_ERR_REVIEW = 12
} vmar_image_status;

/* Input layout only. Every extracted pixel vector uses R's column-major,
 * channel-planar ordering, independently of the input layout. */
typedef enum vmar_image3232_layout {
    VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR = 1,
    VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR = 2
} vmar_image3232_layout;

typedef enum vmar_image3232_representation {
    VMAR_IMAGE3232_PIXELS_RAW = 1,
    VMAR_IMAGE3232_COLOR_SUMMARY = 2,
    VMAR_IMAGE3232_SPATIAL_SUMMARY = 3,
    VMAR_IMAGE3232_PIXELS_COLOR = 4,
    VMAR_IMAGE3232_MIXED = 5
} vmar_image3232_representation;

/* All inputs are finite, normalized doubles in [0,1]; never raw 0..255.
 * pixel_count must be exactly VMAR_IMAGE3232_PIXELS. */
typedef struct vmar_image3232_view {
    size_t struct_size;
    const double *pixels;
    size_t pixel_count;
    vmar_image3232_layout layout;
} vmar_image3232_view;

/* Batch input stride/capacity are expressed in doubles. Each output row
 * contains feature_dim doubles, possibly followed by caller-owned padding. */
typedef struct vmar_image3232_batch_view {
    size_t struct_size;
    const double *pixels;
    size_t sample_count;
    size_t image_stride_doubles;
    size_t pixel_capacity_doubles;
    vmar_image3232_layout layout;
} vmar_image3232_batch_view;

const char *vmar_image_status_string(vmar_image_status status);

/* Returns NULL for an invalid representation; stable schema IDs are <= 95
 * bytes, satisfying vMAR.Prototypes' VMAR_PROTO_SCHEMA_MAX. */
const char *vmar_image3232_schema_id(vmar_image3232_representation representation);

vmar_image_status vmar_image3232_feature_dim(
    vmar_image3232_representation representation,
    size_t *out_dimension);

/* Atomic output on any validation failure. Input/output memory must not
 * overlap. No model fitting or centroid calculation occurs in vMAR.Image. */
vmar_image_status vmar_image3232_extract(
    const vmar_image3232_view *image,
    vmar_image3232_representation representation,
    double *out_features,
    size_t feature_capacity_doubles);

vmar_image_status vmar_image3232_extract_batch(
    const vmar_image3232_batch_view *images,
    vmar_image3232_representation representation,
    double *out_features,
    size_t output_stride_doubles,
    size_t output_capacity_doubles);

/* Optional transport conversion: 32x32x3 uint8 HWC RGB -> normalized
 * R-planar/column-major doubles. This is not a PNG decoder. */
vmar_image_status vmar_image3232_rgb8_to_rplanar(
    const unsigned char *rgb_interleaved,
    size_t input_bytes,
    double *out_pixels,
    size_t output_capacity_doubles);

#ifdef __cplusplus
}
#endif

#endif
