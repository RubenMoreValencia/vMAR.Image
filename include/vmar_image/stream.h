#ifndef VMAR_IMAGE_STREAM_H
#define VMAR_IMAGE_STREAM_H
#include "vmar_image/multires.h"
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* RGB8/BGR8, interleaved rows. byte_capacity includes all accessible bytes.
 * Conversion writes normalized HWC doubles; no ownership is transferred. */
typedef enum { VMAR_IMAGE_RGB8=1, VMAR_IMAGE_BGR8=2 } vmar_image_color8;
typedef enum { VMAR_IMAGE_STRETCH=1, VMAR_IMAGE_LETTERBOX=2 } vmar_image_resize_mode;
typedef struct {
    size_t struct_size;
    const uint8_t *data;
    size_t width,height,row_stride_bytes,byte_capacity;
    vmar_image_color8 color;
} vmar_image_view8;
/* Bilinear sampling at pixel centers, clamped edges. Letterbox uses black
 * padding, nearest integer fitted size and centered placement. side=16,32,128.
 * Input and output may not overlap. Output is unchanged on validation failure. */
vmar_image_status vmar_image_resize_rgb8(const vmar_image_view8 *view,
    uint32_t side,vmar_image_resize_mode mode,double *out,size_t capacity);
/* Rows must share side and representation. completed counts successful rows;
 * earlier rows remain committed if a later row fails. */
vmar_image_status vmar_image_multi_extract_batch(const vmar_image_multires_view *views,
    size_t count,vmar_image_representation rep,double *out,size_t stride,
    size_t capacity,size_t *completed);
/* Caller supplies 2*dim doubles for previous and EMA. No allocation.
 * Init before use. State is tied to a single episode and schema. */
typedef struct {
    size_t struct_size,dim;
    double *previous,*ema;
    double last_time, time_constant, max_gap;
    int initialized;
} vmar_image_temporal;
vmar_image_status vmar_image_temporal_init(vmar_image_temporal *state,
    size_t dim,double time_constant,double max_gap,double *storage,size_t capacity);
void vmar_image_temporal_reset(vmar_image_temporal *state);
/* time is in the same units as time_constant and max_gap. First sample or
 * gap > max_gap resets the filter; non-increasing time is rejected.
 * change is mean absolute difference from previous raw descriptor.
 * No semantic labels or rewards are inferred. */
vmar_image_status vmar_image_temporal_step(vmar_image_temporal *state,
    const double *features,size_t dim,double time,double *change,int *restarted);
/* Flat ABI for R .C consumers. Status is returned through the final pointer. */
void vmar_image_resize_rgb8_bridge(const unsigned char *data,const int *width,
    const int *height,const int *stride,const int *bytes,const int *side,
    const int *mode,double *out,const int *capacity,int *status);
#ifdef __cplusplus
}
#endif
#endif
