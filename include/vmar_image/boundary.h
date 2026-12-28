#ifndef VMAR_IMAGE_BOUNDARY_H
#define VMAR_IMAGE_BOUNDARY_H
#include "vmar_image/boundary_evidence.h"
#include "vmar_image/interpretation.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Experimental additive API. Caller owns all storage. No global state. */
typedef enum { VMAR_IMAGE_BOUNDARY_ACCEPT=1, VMAR_IMAGE_BOUNDARY_DEFER=2, VMAR_IMAGE_BOUNDARY_REJECT=3 } vmar_image_boundary_action;
typedef enum { VMAR_IMAGE_BOUNDARY_SUPPORTED=1, VMAR_IMAGE_BOUNDARY_AMBIGUOUS=2, VMAR_IMAGE_BOUNDARY_DISTANT=3,
               VMAR_IMAGE_BOUNDARY_INSUFFICIENT=4, VMAR_IMAGE_BOUNDARY_CONFLICT=5 } vmar_image_boundary_state;
typedef struct {
    double accept_radius, reject_radius, min_separation, max_ratio;
    unsigned char allow_cautious;
} vmar_image_boundary_policy;
/* Named experimental reference settings from the B09 development grid.
 * These are not validated universal defaults. No automatic promotion. */
vmar_image_boundary_status vmar_image_boundary_policy_preset(const char *name,
 vmar_image_boundary_policy *out);
typedef struct {
    vmar_image_boundary_action action; vmar_image_boundary_state state;
    uint32_t candidate, accepted;
    unsigned char cautious;
    double normalized_distance;
    unsigned char has_normalized_distance;
} vmar_image_boundary_result;
/* radius belongs to nearest_id. Zero radius: zero distance -> q=0;
 * positive distance -> distant. No decision when uncalibrated. */
vmar_image_boundary_status vmar_image_boundary_decide(const vmar_image_boundary_evidence *e,double radius,const vmar_image_boundary_policy *p,vmar_image_boundary_result *out);
/* Type 7 quantile, sorted internally in caller scratch; finite nonnegative inputs. */
vmar_image_boundary_status vmar_image_boundary_quantile(const double *x,size_t n,double q,double *scratch,size_t cap,double *out);
typedef struct { size_t known,unknown,accepted,correct_accepted,unknown_accepted,deferred,rejected; } vmar_image_boundary_counts;
vmar_image_boundary_status vmar_image_boundary_count(vmar_image_boundary_counts *counts,const vmar_image_boundary_result *decision,uint32_t truth); /* truth 0=unknown */
/* Compare predeclared policies on development only. Maximize correct known
 * count subject to unknown FAR <= max_far and correct coverage >= min_cov.
 * Ties: fewer unknown accepts, then first policy. No feasible -> VMAR_IMAGE_BOUNDARY_NO_CANDIDATE. */
typedef struct { vmar_image_boundary_evidence evidence; double radius; uint32_t truth; } vmar_image_boundary_dev_row;
vmar_image_boundary_status vmar_image_boundary_select(const vmar_image_boundary_dev_row *rows,size_t n,const vmar_image_boundary_policy *policies,size_t k,
                    double max_far,double min_cov,size_t *selected,vmar_image_boundary_counts *counts);
typedef struct {
    int initialized; double last_time,max_gap; uint32_t candidate; size_t streak; vmar_image_boundary_action last_action; vmar_image_boundary_state last_state;
} vmar_image_boundary_temporal;
typedef struct { vmar_image_boundary_result decision; int revised, restarted; } vmar_image_boundary_temporal_result;
vmar_image_boundary_status vmar_image_boundary_temporal_init(vmar_image_boundary_temporal *s,double max_gap);
vmar_image_boundary_status vmar_image_boundary_temporal_step(vmar_image_boundary_temporal *s,double time,const vmar_image_boundary_result *raw,size_t required,
                          vmar_image_boundary_temporal_result *out);
/* B08: externally calibrated probabilities of correct candidate, wrong known
 * class, unknown. L[action-1][outcome] is nonnegative finite. */
vmar_image_boundary_status vmar_image_boundary_risk_action(const double probabilities[3],const double loss[3][3],
                         vmar_image_boundary_action *action,double *risk);
/* Convert a native Image explanation into boundary evidence. Caller supplies
 * scratch of at least n rows. No fitting or decision is performed. */
vmar_image_boundary_status vmar_image_boundary_from_explanation(
 const vmar_image_class_explanation *rows,size_t n,const vmar_image_explanation *explanation,
 vmar_image_boundary_class_row *scratch,size_t capacity,vmar_image_boundary_evidence *out);
/* Evaluate the actual Image snapshot and obtain the matching radius internally.
 * Caller supplies rows and scratch of class_count entries. On failure output
 * evidence/result are unchanged; scratch buffers may have been written. */
vmar_image_status vmar_image_model_boundary_decide(const vmar_image_model *model,
 const vmar_image_multires_view *image,const vmar_image_boundary_policy *policy,
 vmar_image_class_explanation *rows,vmar_image_boundary_class_row *scratch,size_t capacity,
 vmar_image_boundary_evidence *evidence,vmar_image_boundary_result *result);
#ifdef __cplusplus
}
#endif
#endif
