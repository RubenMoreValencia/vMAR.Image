#include "vmar_image/decision3232.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static unsigned int assertions=0;
#define CHECK(x) do {++assertions;if(!(x)){fprintf(stderr,"IMG-F3 FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)

int main(void) {
    vmar_image3232_record rows[3]={{"a","g1","a.png",10,VMAR_IMAGE3232_TRAIN},
                                    {"b","g2","b.png",20,VMAR_IMAGE3232_CALIBRATION},
                                    {"c","g3","c.png",10,VMAR_IMAGE3232_TEST}};
    vmar_image3232_manifest manifest={sizeof(manifest),rows,3,1,1,1};
    uint64_t ids[3]={0};
    CHECK(vmar_image3232_manifest_ledger_ids(&manifest,ids,3)==VMAR_IMAGE_OK);
    CHECK(ids[0] && ids[1] && ids[2]);
    CHECK(ids[0]!=ids[1] && ids[0]!=ids[2] && ids[1]!=ids[2]);
    CHECK(vmar_image3232_sample_ledger_id("a")==ids[0]);
    CHECK(vmar_image3232_sample_ledger_id("")==0);
    CHECK(vmar_image3232_manifest_ledger_ids(&manifest,ids,2)==VMAR_IMAGE_ERR_CAPACITY);
    strcpy(rows[2].sample_id,"a");
    CHECK(vmar_image3232_manifest_ledger_ids(&manifest,ids,3)==VMAR_IMAGE_ERR_STATE);
    strcpy(rows[2].sample_id,"c");

    vmar_proto_decision decisions[5]={0};
    const unsigned char known[5]={1,1,1,0,0};
    const uint32_t real[5]={10,20,20,0,0};
    for(size_t i=0;i<5;++i) decisions[i].struct_size=sizeof(decisions[i]);
    decisions[0].kind=VMAR_PROTO_ACCEPT;decisions[0].predicted_class_id=10;
    decisions[1].kind=VMAR_PROTO_ACCEPT;decisions[1].predicted_class_id=10;
    decisions[2].kind=VMAR_PROTO_CAUTIOUS_ACCEPT;decisions[2].predicted_class_id=20;
    decisions[3].kind=VMAR_PROTO_REJECT;
    decisions[4].kind=VMAR_PROTO_REJECT;
    vmar_image3232_decision_report report={.struct_size=sizeof(report)};
    CHECK(vmar_image3232_evaluate_decisions(decisions,known,real,5,&report)==VMAR_IMAGE_OK);
    CHECK(report.known_count==3 && report.unknown_count==2);
    CHECK(report.known_confident==2 && report.known_cautious==1);
    CHECK(report.unknown_rejected==2 && report.correctly_confident_known==1);
    CHECK(fabs(report.known_confident_coverage-2.0/3.0)<1e-14);
    CHECK(report.novelty_rejection_rate==1.0);
    CHECK(report.selective_accuracy==0.5);
    decisions[4].kind=VMAR_PROTO_CAUTIOUS_ACCEPT;
    CHECK(vmar_image3232_evaluate_decisions(decisions,known,real,5,&report)==VMAR_IMAGE_OK);
    CHECK(report.unknown_cautious==1 && report.unknown_rejected==1);
    CHECK(report.novelty_rejection_rate==0.5);
    decisions[4].kind=VMAR_PROTO_NOT_OPERATIONAL;
    CHECK(vmar_image3232_evaluate_decisions(decisions,known,real,5,&report)==VMAR_IMAGE_ERR_STATE);

    /* Reject unreviewed rows *before* calling the learning engine. */
    const uint32_t labels[2]={10,20};
    const double x[4]={0,0,1,1};
    const uint64_t origins[2]={100,200};
    vmar_proto_config cfg={sizeof(cfg),2,2,labels,"f3_test_v1",1.0};
    vmar_proto_dataset_view train={sizeof(train),x,labels,2,2,2,"f3_test_v1"};
    vmar_proto_model *base=NULL;
    CHECK(vmar_proto_fit_new(&cfg,&train,&base)==VMAR_PROTO_OK);
    vmar_proto_incremental_init init={sizeof(init),base,origins,NULL,0};
    vmar_proto_incremental_state *s0=NULL;
    CHECK(vmar_proto_incremental_from_model(&init,&s0)==VMAR_PROTO_OK);
    const double promoted[2]={0.15,0.15};
    const uint32_t promo_label[1]={10};
    const uint64_t promo_id[1]={500};
    vmar_proto_dataset_view newdata={sizeof(newdata),promoted,promo_label,1,2,2,"f3_test_v1"};
    vmar_proto_incremental_batch batch={sizeof(batch),newdata,promo_id,9};
    vmar_proto_incremental_state *s1=NULL;
    vmar_proto_incremental_receipt receipt={.struct_size=sizeof(receipt)};
    vmar_proto_status engine_status=VMAR_PROTO_OK;
    const unsigned char not_reviewed[1]={0};
    const char *candidate_groups[1]={"new_source"};
    const char *blocked_groups[2]={"old_train","old_cal"};
    CHECK(vmar_image3232_reviewed_incremental_update_new(s0,&batch,not_reviewed,
        candidate_groups,blocked_groups,2,&s1,
        &receipt,&engine_status)==VMAR_IMAGE_ERR_REVIEW);
    CHECK(s1==NULL);
    const unsigned char reviewed[1]={1};
    candidate_groups[0]="old_cal";
    CHECK(vmar_image3232_reviewed_incremental_update_new(s0,&batch,reviewed,
        candidate_groups,blocked_groups,2,&s1,
        &receipt,&engine_status)==VMAR_IMAGE_ERR_STATE);
    CHECK(s1==NULL);
    const double two_x[4]={0.15,0.15,0.2,0.2};
    const uint32_t two_y[2]={10,10};
    const uint64_t two_id[2]={500,501};
    const char *duplicate_groups[2]={"new_source","new_source"};
    const unsigned char two_reviews[2]={1,1};
    vmar_proto_dataset_view two_data={sizeof(two_data),two_x,two_y,2,2,2,"f3_test_v1"};
    vmar_proto_incremental_batch two_batch={sizeof(two_batch),two_data,two_id,10};
    CHECK(vmar_image3232_reviewed_incremental_update_new(s0,&two_batch,two_reviews,
        duplicate_groups,blocked_groups,2,&s1,
        &receipt,&engine_status)==VMAR_IMAGE_ERR_STATE);
    CHECK(s1==NULL);
    candidate_groups[0]="new_source";
    CHECK(vmar_image3232_reviewed_incremental_update_new(s0,&batch,reviewed,
        candidate_groups,blocked_groups,2,&s1,
        &receipt,&engine_status)==VMAR_IMAGE_OK);
    CHECK(engine_status==VMAR_PROTO_OK && s1!=NULL);
    CHECK(receipt.new_revision==1 && receipt.calibration_state==VMAR_PROTO_INCREMENTAL_STALE);
    vmar_proto_incremental_description description={.struct_size=sizeof(description)};
    CHECK(vmar_proto_incremental_describe(s1,&description)==VMAR_PROTO_OK);
    CHECK(description.trained_samples==3 && description.revision==1);
    vmar_proto_incremental_state *replayed=NULL;
    CHECK(vmar_image3232_reviewed_incremental_update_new(s1,&batch,reviewed,
        candidate_groups,blocked_groups,2,&replayed,
        &receipt,&engine_status)==VMAR_IMAGE_ERR_STATE);
    CHECK(engine_status==VMAR_PROTO_ERR_STATE && replayed==NULL);
    vmar_proto_incremental_destroy(s1);
    vmar_proto_incremental_destroy(s0);
    vmar_proto_model_destroy(base);
    printf("IMG-F3 domain decision/review/ledger PASS: assertions=%u\n",assertions);
    return 0;
}
