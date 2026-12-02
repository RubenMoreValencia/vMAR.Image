#ifndef VMAR_IMAGE_EVALUATION_H
#define VMAR_IMAGE_EVALUATION_H

#include "vmar_image/features3232.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vmar_image_evaluation {
    size_t struct_size;
    size_t evaluated;
    double accuracy;
    double macro_f1;
} vmar_image_evaluation;

/* Confusion C[true_class_index * K + predicted_class_index].
 * Undefined precision/recall/F1 counts as zero. Macro-F1 averages all K
 * catalog classes. No training or probability calculations happen here. */
vmar_image_status vmar_image_evaluate(
    const uint32_t *class_catalog, size_t class_count,
    const uint32_t *true_classes, const uint32_t *predicted_classes,
    size_t sample_count,
    size_t *out_confusion, size_t confusion_capacity,
    vmar_image_evaluation *out_metrics);

#ifdef __cplusplus
}
#endif

#endif
