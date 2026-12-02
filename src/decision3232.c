#include "vmar_image/decision3232.h"

#include <stdlib.h>
#include <string.h>

static int compare_id(const void *a,const void *b) {
    uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b;
    return (x>y)-(x<y);
}

uint64_t vmar_image3232_sample_ledger_id(const char *id) {
    static const char prefix[]="vmar.image.imgf3.sample.v1:";
    uint64_t h=UINT64_C(14695981039346656037);
    if (!id || !id[0]) return 0;
    for(const unsigned char *p=(const unsigned char*)prefix;*p;++p) {
        h^=*p;h*=UINT64_C(1099511628211);
    }
    for(const unsigned char *p=(const unsigned char*)id;*p;++p) {
        h^=*p;h*=UINT64_C(1099511628211);
    }
    return h;
}

vmar_image_status vmar_image3232_manifest_ledger_ids(
    const vmar_image3232_manifest *manifest,
    uint64_t *out_ids,size_t capacity) {
    uint64_t *ids=NULL;
    if (!manifest || manifest->struct_size!=sizeof(*manifest) ||
        !manifest->records || !manifest->count || !out_ids)
        return VMAR_IMAGE_ERR_ARGUMENT;
    if (capacity<manifest->count || manifest->count>SIZE_MAX/sizeof(uint64_t))
        return VMAR_IMAGE_ERR_CAPACITY;
    ids=malloc(manifest->count*sizeof(*ids));
    if (!ids) return VMAR_IMAGE_ERR_ALLOC;
    for(size_t i=0;i<manifest->count;++i) {
        ids[i]=vmar_image3232_sample_ledger_id(manifest->records[i].sample_id);
        if (!ids[i]) {free(ids);return VMAR_IMAGE_ERR_STATE;}
    }
    qsort(ids,manifest->count,sizeof(*ids),compare_id);
    for(size_t i=1;i<manifest->count;++i) if (ids[i]==ids[i-1]) {
        free(ids);return VMAR_IMAGE_ERR_STATE;
    }
    /* Keep the manifest's original row order, not the QA sort order. */
    for(size_t i=0;i<manifest->count;++i)
        out_ids[i]=vmar_image3232_sample_ledger_id(manifest->records[i].sample_id);
    free(ids);
    return VMAR_IMAGE_OK;
}

vmar_image_status vmar_image3232_evaluate_decisions(
    const vmar_proto_decision *decisions,const unsigned char *known,
    const uint32_t *actual_classes,size_t sample_count,
    vmar_image3232_decision_report *out_report) {
    vmar_image3232_decision_report r={.struct_size=sizeof(r)};
    if (!decisions || !known || !actual_classes || !sample_count ||
        !out_report || out_report->struct_size!=sizeof(*out_report))
        return VMAR_IMAGE_ERR_ARGUMENT;
    for(size_t i=0;i<sample_count;++i) {
        if (decisions[i].struct_size!=sizeof(vmar_proto_decision) || known[i]>1)
            return VMAR_IMAGE_ERR_ARGUMENT;
        if (decisions[i].kind!=VMAR_PROTO_ACCEPT &&
            decisions[i].kind!=VMAR_PROTO_CAUTIOUS_ACCEPT &&
            decisions[i].kind!=VMAR_PROTO_REJECT)
            return VMAR_IMAGE_ERR_STATE;
        if (known[i]) {
            ++r.known_count;
            if (decisions[i].kind==VMAR_PROTO_ACCEPT) {
                ++r.known_confident;
                if (decisions[i].predicted_class_id==actual_classes[i])
                    ++r.correctly_confident_known;
            } else if (decisions[i].kind==VMAR_PROTO_CAUTIOUS_ACCEPT)
                ++r.known_cautious;
            else ++r.known_rejected;
        } else {
            ++r.unknown_count;
            if (decisions[i].kind==VMAR_PROTO_ACCEPT) ++r.unknown_confident;
            else if (decisions[i].kind==VMAR_PROTO_CAUTIOUS_ACCEPT) ++r.unknown_cautious;
            else ++r.unknown_rejected;
        }
    }
    r.known_confident_coverage=r.known_count?
        (double)r.known_confident/(double)r.known_count:0.0;
    r.novelty_rejection_rate=r.unknown_count?
        (double)r.unknown_rejected/(double)r.unknown_count:0.0;
    size_t accepted=r.known_confident+r.unknown_confident;
    r.selective_accuracy=accepted?
        (double)r.correctly_confident_known/(double)accepted:0.0;
    *out_report=r;
    return VMAR_IMAGE_OK;
}

vmar_image_status vmar_image3232_reviewed_incremental_update_new(
    const vmar_proto_incremental_state *prior,
    const vmar_proto_incremental_batch *batch,
    const unsigned char *reviewed_flags,
    const char *const *candidate_origin_groups,
    const char *const *excluded_origin_groups,
    size_t excluded_origin_group_count,
    vmar_proto_incremental_state **out_next,
    vmar_proto_incremental_receipt *receipt,
    vmar_proto_status *out_engine_status) {
    if (!out_next || !out_engine_status) return VMAR_IMAGE_ERR_ARGUMENT;
    *out_next=NULL;
    *out_engine_status=VMAR_PROTO_ERR_ARGUMENT;
    if (!prior || !batch || batch->struct_size!=sizeof(*batch) ||
        !reviewed_flags || !candidate_origin_groups ||
        (excluded_origin_group_count && !excluded_origin_groups) ||
        !batch->data.sample_count || !receipt ||
        receipt->struct_size!=sizeof(*receipt)) return VMAR_IMAGE_ERR_ARGUMENT;
    for(size_t i=0;i<batch->data.sample_count;++i) {
        if (reviewed_flags[i]!=1u) return VMAR_IMAGE_ERR_REVIEW;
        const char *group=candidate_origin_groups[i];
        if (!group || !group[0]) return VMAR_IMAGE_ERR_STATE;
        for(size_t j=0;j<i;++j)
            if (!strcmp(group,candidate_origin_groups[j])) return VMAR_IMAGE_ERR_STATE;
        for(size_t j=0;j<excluded_origin_group_count;++j) {
            const char *excluded=excluded_origin_groups[j];
            if (!excluded || !excluded[0] || !strcmp(group,excluded))
                return VMAR_IMAGE_ERR_STATE;
        }
    }
    *out_engine_status=vmar_proto_incremental_update_new(prior,batch,out_next,receipt);
    return *out_engine_status==VMAR_PROTO_OK?VMAR_IMAGE_OK:VMAR_IMAGE_ERR_STATE;
}
