#ifndef VMAR_IMAGE_EXPLORATION_H
#define VMAR_IMAGE_EXPLORATION_H
#include "vmar_image/multires.h"
#include "vmar_prototypes/calibration.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Reference profiles observed in O2/O3, not globally optimal policies.
 * All values are editable by the caller. lambda=0 denotes legacy policy. */
typedef struct vmar_image_policy {
    size_t struct_size;
    double temperature, score_quantile, margin_quantile, radius_quantile, lambda;
    size_t min_correct;
    unsigned char allow_cautious;
} vmar_image_policy;
vmar_image_status vmar_image_policy_preset(const char *id, vmar_image_policy *out);
/* O3 evidence-based starting profiles by resolution and intent:
 * "reference", "selective", "coverage". All use legacy weighting.
 * Outputs can be edited; no universal optimum or R3 promotion implied. */
vmar_image_status vmar_image_reference_profile(uint32_t side,const char *intent,vmar_image_representation *rep,vmar_image_policy *policy);
vmar_image_status vmar_image_policy_validate(const vmar_image_policy *policy);
vmar_image_status vmar_image_policy_calibration(const vmar_image_policy *policy, vmar_proto_calibration_config *out);
/* Borrowed catalog/schema, consumed by native vmar_proto_fit_new.
 * Use the same policy for model creation and calibration; changing T requires
 * refit/recalibration. Changing only lambda can reuse a calibrated model. */
vmar_image_status vmar_image_policy_model_config(const vmar_image_policy *policy,size_t dim,size_t classes,const uint32_t *catalog,const char *schema,vmar_proto_config *out);
/* Delegates to the native Prototypes decision engine. Does not fit a model.
 * Caller owns the matched fitted model and calibration. Only lambda is
 * applied here; temperature/quantiles are not retroactively modified. */
vmar_proto_status vmar_image_policy_decide(const vmar_image_policy *policy,const vmar_proto_model *model,const vmar_proto_calibration *calibration,const vmar_proto_matrix_view *query,vmar_proto_decision *out);
/* Natural feature weights in canonical integer hundredths: mean, sd, H, V, RGB.
 * Range 0..400, at least one active family. RGB must be 0 for natural64.
 * Zero means ablation. Applied AFTER train-only MinMax. For each family f,
 * factor = m_f * sqrt(D / (d_f * sum(m_j^2))). Sum of coordinate factors^2 = D.
 * RGB112 adds 48 color coordinates; other families have 16 each. */
typedef struct vmar_image_natural_weights {
    size_t struct_size;
    unsigned mean, deviation, horizontal, vertical, rgb;
} vmar_image_natural_weights;
vmar_image_status vmar_image_natural_weights_parse(vmar_image_representation rep,const char *profile,vmar_image_natural_weights *out);
vmar_image_status vmar_image_natural_weight_factors(vmar_image_representation rep,const vmar_image_natural_weights *weights,double *out,size_t capacity);
/* Atomic validation before in-place application; row stride is in doubles. */
vmar_image_status vmar_image_natural_weight_apply(vmar_image_representation rep,const vmar_image_natural_weights *weights,double *data,size_t rows,size_t stride,size_t capacity);
/* Construct canonical model schema from fitted MinMax schema and weights. */
vmar_image_status vmar_image_natural_weight_schema(vmar_image_representation rep,const vmar_image_natural_weights *weights,const char *scaled_schema,char *out,size_t capacity);
#ifdef __cplusplus
}
#endif
#endif
