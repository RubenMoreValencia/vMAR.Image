#ifndef VMAR_IMAGE_MULTIRES_H
#define VMAR_IMAGE_MULTIRES_H

#include "vmar_image/features3232.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* IMG-F4: faithful, resolution-specific scientific contracts. Dimensions and
 * feature meanings are NOT interchangeable across 16, 32 and 128 pixels. */
typedef enum vmar_image_representation {
    VMAR_IMAGE_REP_PIXELS = 1,
    VMAR_IMAGE_REP_COLOR = 2,
    VMAR_IMAGE_REP_SPATIAL = 3,
    VMAR_IMAGE_REP_PIXELS_COLOR = 4,
    VMAR_IMAGE_REP_MIXED = 5,
    VMAR_IMAGE_REP_BLOCKS4 = 6,
    VMAR_IMAGE_REP_BLOCKS8 = 7,
    VMAR_IMAGE_REP_DOWNSAMPLE32 = 8,
    VMAR_IMAGE_REP_DOWNSAMPLE32_COLOR = 9,
    VMAR_IMAGE_REP_MIXED_MULTISCALE = 10,
    /* O.3: new mask-free natural photograph contracts (not R legacy). */
    VMAR_IMAGE_REP_NATURAL64 = 11,
    VMAR_IMAGE_REP_NATURAL_RGB112 = 12
} vmar_image_representation;

typedef struct vmar_image_multires_view {
    size_t struct_size;
    const double *pixels;
    size_t pixel_count;
    uint32_t side;
    vmar_image3232_layout layout;
} vmar_image_multires_view;

/* Side must be exactly 16, 32 or 128; pixel_count=side*side*3. The five
 * IMG-F1 representations at side 32 are delegated to their frozen C23 API.
 * Input values must be finite RGB doubles [0,1], either R planar column-major
 * or HWC interleaved row-major. Output follows the original R order for legacy representations;
 * O.3 uses row-major block order (4 x 4), documented in IMG-F4_2_R2_O3_SPEC.es.md.
 * Results are atomic on failure: output is never partially changed. */
vmar_image_status vmar_image_multi_feature_dim(
    uint32_t side,vmar_image_representation rep,size_t *dimension);

/* Immutable schema IDs identify both the spatial resolution and the original
 * R mathematical definition. Never train one resolution under another ID. */
const char *vmar_image_multi_schema_id(
    uint32_t side,vmar_image_representation rep);

vmar_image_status vmar_image_multi_extract(
    const vmar_image_multires_view *view,vmar_image_representation rep,
    double *out,size_t capacity_doubles);

#ifdef __cplusplus
}
#endif
#endif
