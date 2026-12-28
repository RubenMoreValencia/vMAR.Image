#ifndef VMAR_IMAGE_BOUNDARY_EVIDENCE_H
#define VMAR_IMAGE_BOUNDARY_EVIDENCE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Experimental B01 contract. Distances and scores come from the caller's engine.
 * No probability, action or class acceptance is inferred here. */
typedef struct {
    uint32_t class_id;
    double distance;
    double score;
} vmar_image_boundary_class_row;
typedef struct {
    size_t struct_size, class_count;
    uint32_t candidate_id, nearest_id, second_id;
    double nearest_distance, second_distance, separation, ratio;
    unsigned char has_second, has_ratio, nearest_tied, calibrated;
} vmar_image_boundary_evidence;
typedef enum {
    VMAR_IMAGE_BOUNDARY_OK=0, VMAR_IMAGE_BOUNDARY_INVALID=1, VMAR_IMAGE_BOUNDARY_NUMERIC=2, VMAR_IMAGE_BOUNDARY_DUPLICATE=3, VMAR_IMAGE_BOUNDARY_NO_CANDIDATE=4
} vmar_image_boundary_status;
/* Caller owns arrays. IDs must be nonzero and unique. Distances finite >=0,
 * scores finite. Output unchanged on error. One class: no second/ratio.
 * Exact distance ties are ordered by class ID; candidate remains engine supplied.
 * calibrated indicates caller-reported availability, not probability validity. */
vmar_image_boundary_status vmar_image_boundary_evidence_build(const vmar_image_boundary_class_row *rows,size_t n,
    uint32_t candidate_id,unsigned char calibrated,vmar_image_boundary_evidence *out);
#ifdef __cplusplus
}
#endif
#endif
