#ifndef VMAR_IMAGE_DECISION3232_H
#define VMAR_IMAGE_DECISION3232_H

#include "vmar_image/dataset3232.h"
#include "vmar_prototypes/recalibration.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Stable and nonzero per-row IDs for the Prototypes ledger. F2 origin_id
 * remains the human/group-level leakage key; F3 maps *sample_id* to 64-bit
 * unique ledger keys and checks for collisions. Never infer human review. */
vmar_image_status vmar_image3232_manifest_ledger_ids(
    const vmar_image3232_manifest *manifest,
    uint64_t *out_ids, size_t capacity);

/* Useful for new reviewed/probe images absent from the base F2 manifest.
 * Identifiers are salted, versioned, stable and nonzero. Collisions across
 * datasets MUST be checked by the caller / Prototypes ledger. */
uint64_t vmar_image3232_sample_ledger_id(const char *sample_id);

typedef struct vmar_image3232_decision_report {
    size_t struct_size;
    size_t known_count, unknown_count;
    size_t known_confident, known_cautious, known_rejected;
    size_t unknown_confident, unknown_cautious, unknown_rejected;
    size_t correctly_confident_known;
    double known_confident_coverage;
    double novelty_rejection_rate;
    double selective_accuracy;
} vmar_image3232_decision_report;

/* Metric-only visual experiment gate. 'known' is independent ground truth:
 * known[i] is 1 for a catalog class and 0 for a confirmed out-of-catalog
 * image. Rejection does NOT prove a novel class; R or human labels are needed.
 * Confident acceptance is distinct from cautious acceptance, which requires
 * human attention; selective_accuracy excludes cautious rows. */
vmar_image_status vmar_image3232_evaluate_decisions(
    const vmar_proto_decision *decisions,
    const unsigned char *known,
    const uint32_t *actual_classes,
    size_t sample_count,
    vmar_image3232_decision_report *out_report);

/* Human-reviewed known-class adaptation gate. Requires explicit group-level
 * exclusion (base manifest + prior promotions), separate from PT sample-ledger
 * exclusion. The caller MUST pass the complete historical group universe.
 * A review flag is a caller attestation, not cryptographic proof of identity.
 * All ledger/math/state updates are delegated to vMAR.Prototypes.
 * A new class_id must be handled by a future new-model/catalog protocol;
 * Prototypes PT-F3 does not create classes. */
vmar_image_status vmar_image3232_reviewed_incremental_update_new(
    const vmar_proto_incremental_state *prior,
    const vmar_proto_incremental_batch *batch,
    const unsigned char *reviewed_flags,
    const char *const *candidate_origin_groups,
    const char *const *excluded_origin_groups,
    size_t excluded_origin_group_count,
    vmar_proto_incremental_state **out_next,
    vmar_proto_incremental_receipt *out_receipt,
    vmar_proto_status *out_engine_status);

#ifdef __cplusplus
}
#endif

#endif
