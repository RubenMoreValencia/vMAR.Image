#ifndef VMAR_IMAGE_INTERPRETATION_H
#define VMAR_IMAGE_INTERPRETATION_H
#include "vmar_image/persistence.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Family indices: intensity, variability, horizontal, vertical, RGB.
 * For non-natural representations family_count=0 (no invented grouping).
 * Distances and scores are native; family terms are squared-distance
 * contributions in the learned weighted feature space, not causal importance. */
typedef struct vmar_image_class_explanation {
    uint32_t class_id;
    double distance;
    double score;
    double squared_distance;
    size_t family_count;
    double family_squared_distance[5];
} vmar_image_class_explanation;
typedef struct vmar_image_explanation {
    size_t struct_size;
    size_t class_count;
    uint32_t predicted_class_id;
    unsigned char tie;
    unsigned char calibrated;
    vmar_proto_decision decision; /* valid only when calibrated != 0 */
} vmar_image_explanation;
/* Read-only, no fit or calibration. Caller owns rows and result; buffers must
 * not overlap. Capacity is in class rows; no output changes on failure.
 * A model-only snapshot supports candidate explanation, not calibrated decision. */
vmar_image_status vmar_image_model_explain(const vmar_image_model *model,
    const vmar_image_multires_view *image, vmar_image_class_explanation *rows,
    size_t capacity, vmar_image_explanation *result);
/* Signed distance difference: second minus first. Positive favors first. */
typedef struct vmar_image_separation {
    size_t struct_size, family_count;
    uint32_t first_class, second_class;
    double squared_difference, family_difference[5];
} vmar_image_separation;
vmar_image_status vmar_image_explanation_separation(const vmar_image_class_explanation *,size_t,uint32_t,uint32_t,vmar_image_separation *);
#ifdef __cplusplus
}
#endif
#endif
