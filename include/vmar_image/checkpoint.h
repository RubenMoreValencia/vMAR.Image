#ifndef VMAR_IMAGE_CHECKPOINT_H
#define VMAR_IMAGE_CHECKPOINT_H
#include "vmar_image/persistence.h"
#include "vmar_prototypes/checkpoint.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Bootstrap requires actual training/reserved origin IDs from provenance.
 * No implicit conversion of a V1 static model into an incremental history. */
vmar_image_status vmar_image_incremental_begin(const vmar_image_model *,const uint64_t *train_ids,const uint64_t *reserved_ids,size_t reserved_count,vmar_proto_incremental_state **);
/* Transform reviewed images with frozen preprocessor; delegate update to native
 * copy-on-write engine. Caller declares labels/origin IDs/event. */
vmar_image_status vmar_image_incremental_update(const vmar_image_model *,const vmar_proto_incremental_state *,const vmar_image_multires_view *images,const uint32_t *labels,const uint64_t *origins,size_t count,uint64_t event,vmar_proto_incremental_state **,vmar_proto_incremental_receipt *);
/* Recalibration uses original plus added training references and separate
 * reserved calibration reference, already transformed by the frozen model. */
vmar_image_status vmar_image_incremental_recalibrate(const vmar_image_model *,const vmar_proto_incremental_state *,const vmar_proto_partition_view *,const vmar_proto_partition_view *,vmar_proto_revision_calibration **);
/* Atomic single file VMARIE01 with exact V1 projection and native checkpoint.
 * On load, all outputs are NULL on failure; destroy each independently.
 * V1 export is explicit and does not contain incremental ledger. */
vmar_image_status vmar_image_checkpoint_save(const char *,const vmar_image_model *transform,const vmar_proto_incremental_state *,const vmar_proto_revision_calibration *,const char *provenance);
/* Exact static projection of a revision, no ledger. */
vmar_image_status vmar_image_incremental_export(const char *,const vmar_image_model *,const vmar_proto_incremental_state *,const vmar_proto_revision_calibration *,const char *);
vmar_image_status vmar_image_checkpoint_load(const char *,vmar_image_model **,vmar_proto_incremental_state **,vmar_proto_revision_calibration **);
#ifdef __cplusplus
}
#endif
#endif
