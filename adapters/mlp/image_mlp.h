#ifndef VMAR_IMAGE_MLP_H
#define VMAR_IMAGE_MLP_H
#include <stddef.h>
#include "vmar_image/multires.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct vmar_image_mlp vmar_image_mlp;
/* Frozen projection. Caller supplies the complete parameters exported by MLP.
 * activations has width_count-1 values. Returns NULL on invalid input. */
vmar_image_mlp *vmar_image_mlp_open(const size_t *widths,size_t width_count,
    const int *activations,const double *parameters,size_t parameter_count);
void vmar_image_mlp_close(vmar_image_mlp *model);
size_t vmar_image_mlp_input_dim(const vmar_image_mlp *model);
size_t vmar_image_mlp_output_dim(const vmar_image_mlp *model);
/* Row-major, strides in doubles. On failure completed counts committed rows.
 * A model must not be mutated or closed during prediction. */
vmar_image_status vmar_image_mlp_project(const vmar_image_mlp *model,
    const double *input,size_t input_capacity,size_t count,size_t input_stride,
    double *output,size_t output_capacity,size_t output_stride,size_t *completed);
#ifdef __cplusplus
}
#endif
#endif
