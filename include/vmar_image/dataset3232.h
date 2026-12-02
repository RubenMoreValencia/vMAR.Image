#ifndef VMAR_IMAGE_DATASET3232_H
#define VMAR_IMAGE_DATASET3232_H

#include "vmar_image/features3232.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum vmar_image3232_split {
    VMAR_IMAGE3232_TRAIN = 1,
    VMAR_IMAGE3232_CALIBRATION = 2,
    VMAR_IMAGE3232_TEST = 3
} vmar_image3232_split;

typedef struct vmar_image3232_record {
    char sample_id[96];
    char origin_id[96];
    char png_path[1024];
    uint32_t class_id;
    vmar_image3232_split split;
} vmar_image3232_record;

typedef struct vmar_image3232_manifest {
    size_t struct_size;
    vmar_image3232_record *records;
    size_t count;
    size_t train_count;
    size_t calibration_count;
    size_t test_count;
} vmar_image3232_manifest;

/* CSV v1 exact header:
 * sample_id,origin_id,split,class_id,png_path
 * split = train|cal|test. Fields are unquoted ASCII/UTF-8 without commas.
 * Unique sample_id; one origin_id cannot cross splits; every evaluation
 * class must occur in training; train and test must be nonempty.
 * Records preserve file order and are never shuffled implicitly. */
vmar_image_status vmar_image3232_manifest_read(
    const char *csv_path, vmar_image3232_manifest *out_manifest);

void vmar_image3232_manifest_destroy(vmar_image3232_manifest *manifest);

/* Reads each CSV path relative to images_root, decodes and extracts the
 * requested IMG-F1 representation. Matrix is row-major [count][stride].
 * On failure previous rows may be populated; caller should discard batch. */
vmar_image_status vmar_image3232_manifest_extract(
    const vmar_image3232_manifest *manifest,
    const char *images_root,
    vmar_image3232_representation representation,
    double *out_features, size_t output_stride_doubles,
    size_t output_capacity_doubles);

/* The min/max vectors are immutable after fitting/loading. Fit must receive
 * ONLY the train matrix (no validation or test samples). No model learning,
 * distance, centroid or softmax belongs to this module. */
typedef struct vmar_image3232_minmax {
    size_t struct_size;
    size_t feature_dim;
    char source_schema[96];
    double *minima;
    double *maxima;
} vmar_image3232_minmax;

vmar_image_status vmar_image3232_minmax_fit(
    vmar_image3232_minmax *out_scaler, const double *train,
    size_t train_count, size_t feature_dim, size_t train_stride_doubles,
    const char *source_schema);

/* Matches R applying learned MinMax externally: zero spread -> denom=1,
 * and out-of-training-range values are clamped to [0,1].
 * Supports in-place transform if input == output and strides are equal. */
vmar_image_status vmar_image3232_minmax_apply(
    const vmar_image3232_minmax *scaler,
    const double *input, size_t sample_count, size_t input_stride_doubles,
    double *output, size_t output_stride_doubles,
    size_t output_capacity_doubles);

/* Cross-process, architecture-independent decimal serialization (v1).
 * Source schema and feature dimension are checked when loading. */
vmar_image_status vmar_image3232_minmax_save(
    const vmar_image3232_minmax *scaler, const char *path);
vmar_image_status vmar_image3232_minmax_load(
    vmar_image3232_minmax *out_scaler,
    const char *path, const char *expected_source_schema,
    size_t expected_feature_dim);
void vmar_image3232_minmax_destroy(vmar_image3232_minmax *scaler);

/* Schema for vMAR.Prototypes: source representation plus fingerprint of
 * the ACTUAL learned min/max values. Never reuses a raw-feature schema. */
vmar_image_status vmar_image3232_minmax_model_schema(
    const vmar_image3232_minmax *scaler,
    char *out_schema, size_t schema_capacity);

#ifdef __cplusplus
}
#endif

#endif
