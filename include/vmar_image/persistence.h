#ifndef VMAR_IMAGE_PERSISTENCE_H
#define VMAR_IMAGE_PERSISTENCE_H
#include "vmar_image/exploration.h"
#include "vmar_image/dataset3232.h"
#include "vmar_prototypes/persistence.h"
#ifdef __cplusplus
extern "C" {
#endif
#define VMAR_IMAGE_WEIGHT_NAME_MAX 64
#define VMAR_IMAGE_PROVENANCE_MAX 2048
/* Immutable loaded snapshot. No refit, no automatic promotion. */
typedef struct vmar_image_model vmar_image_model;
typedef struct vmar_image_model_description {
    size_t struct_size;
    uint32_t side;
    vmar_image_representation representation;
    const char *weights;
    const double *weight_factors; /* feature_dim entries, exact fitted transform */
    const char *provenance; /* caller-declared opaque UTF-8, not a verified attestation */
    vmar_image_policy policy;
    const vmar_image3232_minmax *scaler;
    const vmar_proto_model *prototypes;
    const vmar_proto_calibration *calibration; /* NULL if model-only */
    uint64_t native_identity; /* noncryptographic content fingerprint */
} vmar_image_model_description;
/* Canonical weighting contract for all existing experimental profiles.
 * Computes exact per-coordinate multipliers and corresponding model schema.
 * Caller passes fitted MinMax schema; no data-dependent fitting here. */
vmar_image_status vmar_image_weight_plan(uint32_t side,vmar_image_representation rep,const char *weights,const char *scaled_schema,double *factors,size_t capacity,char *model_schema,size_t schema_capacity);
/* Save complete visual model, optional matched static calibration, and caller
 * provenance. Atomic no-overwrite on POSIX filesystem. No raw C structs.
 * Model-only snapshots permit native predictions after transform but not
 * calibrated decision. The static snapshot is NOT an incremental checkpoint. */
vmar_image_status vmar_image_model_save(const char *path,uint32_t side,vmar_image_representation rep,const char *weights,const vmar_image_policy *policy,const vmar_image3232_minmax *scaler,const vmar_proto_model *model,const vmar_proto_calibration *calibration,const char *provenance);
vmar_image_status vmar_image_model_load(const char *path,vmar_image_model **out);
vmar_image_status vmar_image_model_describe(const vmar_image_model *model,vmar_image_model_description *out);
/* Re-save recovered exact state without recomputing factors. */
vmar_image_status vmar_image_model_save_loaded(const char *path,const vmar_image_model *model);
/* Same preprocessor as the training pipeline. Atomic output on failure. */
vmar_image_status vmar_image_model_transform(const vmar_image_model *model,const vmar_image_multires_view *image,double *features,size_t capacity);
vmar_image_status vmar_image_model_decide(const vmar_image_model *model,const vmar_image_multires_view *image,vmar_proto_decision *out);
/* Evaluate an explicit alternative geometric gate without mutation or fitting.
 * lambda=0 uses legacy decision (no geometric gate); positive finite values
 * use the native Prototypes gate. Other policy fields remain unchanged. */
vmar_image_status vmar_image_model_decide_lambda(const vmar_image_model *model,const vmar_image_multires_view *image,double lambda,vmar_proto_decision *out);
/* Persist explicitly chosen geometric policy with exact recovered factors.
 * Caller supplies provenance; no mutation, recalibration or refit.
 * Requires a calibrated snapshot; atomic no-overwrite. */
vmar_image_status vmar_image_model_save_lambda(const char *path,const vmar_image_model *model,double lambda,const char *provenance);
void vmar_image_model_destroy(vmar_image_model *model);
#ifdef __cplusplus
}
#endif
#endif
