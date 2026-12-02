/* IMG-F3 visual scenario (strictly synthetic QA corpus): baseline calibration,
 * unknown rejection, human-reviewed known-class update, revision recalibration.
 * ALL learning / quantiles / distances / policy logic: vMAR.Prototypes C23. */
#include "vmar_image/decision3232.h"
#include "vmar_image/png3232.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DIM 22u
#define MAX_ROWS 32u

#define IMG(call) do {vmar_image_status _st=(call);if(_st!=VMAR_IMAGE_OK){\
    fprintf(stderr,"IMG-F3 Image error line %d: %s\n",__LINE__,\
        vmar_image_status_string(_st));goto cleanup;}}while(0)
#define PROTO(call) do {vmar_proto_status _st=(call);if(_st!=VMAR_PROTO_OK){\
    fprintf(stderr,"IMG-F3 Prototypes error line %d: %s\n",__LINE__,\
        vmar_proto_status_string(_st));goto cleanup;}}while(0)

static vmar_image_status image_features(const char *root,const char *name,
   const vmar_image3232_minmax *scaler,double out[DIM]) {
    char path[4096];
    double pixels[3072];
    int n=snprintf(path,sizeof(path),"%s/%s.png",root,name);
    if(n<0||(size_t)n>=sizeof(path))return VMAR_IMAGE_ERR_CAPACITY;
    vmar_image_status st=vmar_image3232_png_read(path,pixels,3072);
    if(st!=VMAR_IMAGE_OK)return st;
    vmar_image3232_view view={sizeof(view),pixels,3072,
        VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    st=vmar_image3232_extract(&view,VMAR_IMAGE3232_COLOR_SUMMARY,out,DIM);
    if(st!=VMAR_IMAGE_OK)return st;
    return vmar_image3232_minmax_apply(scaler,out,1,DIM,out,DIM,DIM);
}

static void print_decision(const char *name,const vmar_proto_decision *d,
                           const char *phase) {
    printf("IMG-F3 decision phase=%s sample=%s kind=%d reason=%d predicted=%u score=%.17g margin=%.17g distance=%.17g radius=%.17g\n",
           phase,name,(int)d->kind,(int)d->reason,d->predicted_class_id,
           d->best_score,d->margin,d->winning_distance,d->winning_radius);
}

int main(int argc,char **argv) {
    vmar_image3232_manifest man={.struct_size=sizeof(man)};
    vmar_image3232_minmax scaler={.struct_size=sizeof(scaler)};
    vmar_proto_model *model=NULL;
    vmar_proto_calibration *calibration=NULL;
    vmar_proto_incremental_state *s0=NULL,*s1=NULL,*s2=NULL;
    vmar_proto_revision_calibration *recalibrated=NULL;
    uint64_t ledger[MAX_ROWS]={0},train_ids[MAX_ROWS]={0};
    uint64_t cal_ids[MAX_ROWS]={0},reserved_ids[MAX_ROWS]={0};
    const char *excluded_groups[MAX_ROWS+5u]={0};
    size_t excluded_group_n=0;
    uint32_t train_y[MAX_ROWS]={0},cal_y[MAX_ROWS]={0};
    uint32_t catalog[MAX_ROWS]={0},test_y[MAX_ROWS]={0};
    double raw[MAX_ROWS*DIM]={0},train_x[MAX_ROWS*DIM]={0};
    double cal_x[MAX_ROWS*DIM]={0},test_x[MAX_ROWS*DIM]={0};
    double full_train_x[MAX_ROWS*DIM]={0};
    uint32_t full_train_y[MAX_ROWS]={0};
    uint64_t full_train_ids[MAX_ROWS]={0};
    double novelty[2*DIM]={0},promotion[2*DIM]={0},second[DIM]={0};
    vmar_proto_decision decisions[4]={0};
    const unsigned char known[4]={1,1,0,0};
    uint32_t actual[4]={0};
    const char *probe_names[2]={"novel_mid_a","novel_mid_b"};
    const char *review_names[2]={"review_dark","review_bright"};
    size_t train_n=0,cal_n=0,test_n=0,reserved_n=0,k=0;
    char schema[96]={0};
    vmar_proto_calibration_config policy={sizeof(policy),.25,.25,.90,4,1};
    int rc=1;
    if(argc!=3) {
        fprintf(stderr,"usage: %s manifest.csv images_root (generated IMG-F3 QA corpus)\n",argv[0]);
        return 2;
    }
    IMG(vmar_image3232_manifest_read(argv[1],&man));
    if(man.count>MAX_ROWS-5u || man.train_count!=4 || man.calibration_count!=4 ||
       man.test_count!=2) {
        fprintf(stderr,"IMG-F3 example requires QA fixture train=4 cal=4 test=2\n");goto cleanup;
    }
    IMG(vmar_image3232_manifest_ledger_ids(&man,ledger,MAX_ROWS));
    IMG(vmar_image3232_manifest_extract(&man,argv[2],VMAR_IMAGE3232_COLOR_SUMMARY,
                                        raw,DIM,MAX_ROWS*DIM));
    for(size_t i=0;i<man.count;++i) {
        const vmar_image3232_record *r=&man.records[i];
        excluded_groups[excluded_group_n++]=r->origin_id;
        if(r->split==VMAR_IMAGE3232_TRAIN) {
            memcpy(train_x+train_n*DIM,raw+i*DIM,DIM*sizeof(double));
            train_y[train_n]=r->class_id;train_ids[train_n]=ledger[i];
            size_t pos=0;
            while(pos<k && catalog[pos]!=r->class_id)++pos;
            if(pos==k)catalog[k++]=r->class_id;
            ++train_n;
        } else {
            reserved_ids[reserved_n++]=ledger[i];
            if(r->split==VMAR_IMAGE3232_CALIBRATION) {
                memcpy(cal_x+cal_n*DIM,raw+i*DIM,DIM*sizeof(double));
                cal_y[cal_n]=r->class_id;cal_ids[cal_n]=ledger[i];
                ++cal_n;
            } else if(r->split==VMAR_IMAGE3232_TEST) {
                memcpy(test_x+test_n*DIM,raw+i*DIM,DIM*sizeof(double));
                test_y[test_n]=r->class_id;++test_n;
            }
        }
    }
    /* QA corpus must exercise meaningful feature dispersion. Uniform grayscale
     * can yield SD ranges near floating-point roundoff; MinMax would magnify
     * such noise and invalidate a stringent independent R/C23 parity gate.
     * This audits test data only; the Image and Prototypes APIs are unchanged. */
    double min_feature_span=1.0e300;
    for(size_t j=0;j<DIM;++j) {
        double mn=train_x[j],mx=train_x[j];
        for(size_t i=1;i<train_n;++i) {
            double v=train_x[i*DIM+j];
            if(v<mn)mn=v;
            if(v>mx)mx=v;
        }
        double span=mx-mn;
        if(span<min_feature_span)min_feature_span=span;
    }
    if(min_feature_span<1.0e-4) {
        fprintf(stderr,"IMG-F3 ill-conditioned QA corpus: min train feature span=%.17g\n",
                min_feature_span);
        goto cleanup;
    }
    printf("IMG-F3 conditioning PASS train_columns=%u min_feature_span=%.17g\n",
           (unsigned)DIM,min_feature_span);
    IMG(vmar_image3232_minmax_fit(&scaler,train_x,train_n,DIM,DIM,
                                   vmar_image3232_schema_id(VMAR_IMAGE3232_COLOR_SUMMARY)));
    IMG(vmar_image3232_minmax_model_schema(&scaler,schema,sizeof(schema)));
    IMG(vmar_image3232_minmax_apply(&scaler,train_x,train_n,DIM,train_x,DIM,train_n*DIM));
    IMG(vmar_image3232_minmax_apply(&scaler,cal_x,cal_n,DIM,cal_x,DIM,cal_n*DIM));
    IMG(vmar_image3232_minmax_apply(&scaler,test_x,test_n,DIM,test_x,DIM,test_n*DIM));
    vmar_proto_config config={sizeof(config),DIM,k,catalog,schema,1.0};
    vmar_proto_dataset_view tdata={sizeof(tdata),train_x,train_y,train_n,DIM,DIM,schema};
    vmar_proto_partition_view train={sizeof(train),tdata,train_ids};
    vmar_proto_dataset_view cdata={sizeof(cdata),cal_x,cal_y,cal_n,DIM,DIM,schema};
    vmar_proto_partition_view cal={sizeof(cal),cdata,cal_ids};
    PROTO(vmar_proto_fit_new(&config,&tdata,&model));
    PROTO(vmar_proto_calibrate_new(model,&train,&cal,&policy,&calibration));
    vmar_proto_calibration_description cd={.struct_size=sizeof(cd)};
    PROTO(vmar_proto_calibration_describe(calibration,&cd));
    printf("IMG-F3 calibration PASS train=%zu cal=%zu correct=%zu score_floor=%.17g margin_floor=%.17g schema=%s\n",
           train_n,cal_n,cd.correct_calibration_rows,cd.score_floor,cd.margin_floor,schema);
    for(size_t i=0;i<2;++i) {
        IMG(image_features(argv[2],probe_names[i],&scaler,novelty+i*DIM));
        reserved_ids[reserved_n++]=vmar_image3232_sample_ledger_id(probe_names[i]);
        if(!reserved_ids[reserved_n-1])goto cleanup;
    }
    const char *names[4]={"test_dark","test_bright","novel_mid_a","novel_mid_b"};
    for(size_t i=0;i<4;++i) {
        const double *x=i<2?test_x+i*DIM:novelty+(i-2)*DIM;
        vmar_proto_matrix_view q={sizeof(q),x,1,DIM,DIM,schema};
        decisions[i].struct_size=sizeof(decisions[i]);
        PROTO(vmar_proto_decide(model,calibration,&q,&decisions[i]));
        print_decision(names[i],&decisions[i],"base");
        if(i<2)actual[i]=test_y[i];
    }
    vmar_image3232_decision_report report={.struct_size=sizeof(report)};
    IMG(vmar_image3232_evaluate_decisions(decisions,known,actual,4,&report));
    printf("IMG-F3 held-out: known_coverage=%.17g novelty_rejection=%.17g selective_accuracy=%.17g cautious_known=%zu cautious_novelty=%zu\n",
           report.known_confident_coverage,report.novelty_rejection_rate,
           report.selective_accuracy,report.known_cautious,report.unknown_cautious);
    if(report.known_confident+report.known_cautious!=2 || report.unknown_rejected!=2 ||
       report.selective_accuracy!=1.0) {
        fprintf(stderr,"IMG-F3 synthetic acceptance gate did not meet known/novelty expectation\n");
        goto cleanup;
    }
    /* A reviewed same-class correction is never a new class. Novel probes are
     * in the reserved (unseen) ledger and must not become training data. */
    vmar_proto_incremental_init init={sizeof(init),model,train_ids,reserved_ids,reserved_n};
    PROTO(vmar_proto_incremental_from_model(&init,&s0));
    for(size_t i=0;i<2;++i) IMG(image_features(argv[2],review_names[i],&scaler,promotion+i*DIM));
    const uint32_t promotion_y[2]={10,20};
    const uint64_t promotion_ids[2]={
        vmar_image3232_sample_ledger_id("review_dark"),
        vmar_image3232_sample_ledger_id("review_bright")};
    vmar_proto_dataset_view pdata={sizeof(pdata),promotion,promotion_y,2,DIM,DIM,schema};
    vmar_proto_incremental_batch batch={sizeof(batch),pdata,promotion_ids,3001};
    vmar_proto_incremental_receipt receipt={.struct_size=sizeof(receipt)};
    vmar_proto_status engine_status=VMAR_PROTO_ERR_ARGUMENT;
    unsigned char reviewer_flags[2]={1,0};
    const char *promotion_groups[2]={"review_dark_source","review_bright_source"};
    if(vmar_image3232_reviewed_incremental_update_new(s0,&batch,reviewer_flags,
       promotion_groups,excluded_groups,excluded_group_n,
       &s1,&receipt,&engine_status)!=VMAR_IMAGE_ERR_REVIEW || s1) goto cleanup;
    reviewer_flags[1]=1;
    const char *contaminated_groups[2]={"test_bright_source","review_bright_source"};
    if(vmar_image3232_reviewed_incremental_update_new(s0,&batch,reviewer_flags,
       contaminated_groups,excluded_groups,excluded_group_n,
       &s1,&receipt,&engine_status)!=VMAR_IMAGE_ERR_STATE || s1)goto cleanup;
    /* A confirmed unknown class is NOT automatically added to catalog. */
    uint32_t unknown_labels[2]={10,99};
    vmar_proto_dataset_view bad_data=pdata;bad_data.class_ids=unknown_labels;
    vmar_proto_incremental_batch bad_batch=batch;bad_batch.data=bad_data;
    if(vmar_image3232_reviewed_incremental_update_new(s0,&bad_batch,reviewer_flags,
       promotion_groups,excluded_groups,excluded_group_n,
       &s1,&receipt,&engine_status)!=VMAR_IMAGE_ERR_STATE ||
       engine_status!=VMAR_PROTO_ERR_CLASS || s1) goto cleanup;
    IMG(vmar_image3232_reviewed_incremental_update_new(s0,&batch,reviewer_flags,
       promotion_groups,excluded_groups,excluded_group_n,
       &s1,&receipt,&engine_status));
    if(receipt.old_revision!=0 || receipt.new_revision!=1 ||
       receipt.calibration_state!=VMAR_PROTO_INCREMENTAL_STALE)goto cleanup;
    vmar_proto_incremental_description d1={.struct_size=sizeof(d1)};
    PROTO(vmar_proto_incremental_describe(s1,&d1));
    if(d1.trained_samples!=6 || d1.calibration_state!=VMAR_PROTO_INCREMENTAL_STALE)goto cleanup;
    /* Reconstruct the *exact* updated training reference for PT-F3-F2. */
    memcpy(full_train_x,train_x,train_n*DIM*sizeof(double));
    memcpy(full_train_x+train_n*DIM,promotion,2*DIM*sizeof(double));
    memcpy(full_train_y,train_y,train_n*sizeof(uint32_t));
    memcpy(full_train_y+train_n,promotion_y,2*sizeof(uint32_t));
    memcpy(full_train_ids,train_ids,train_n*sizeof(uint64_t));
    memcpy(full_train_ids+train_n,promotion_ids,2*sizeof(uint64_t));
    vmar_proto_dataset_view updated={sizeof(updated),full_train_x,full_train_y,train_n+2,DIM,DIM,schema};
    vmar_proto_partition_view updated_reference={sizeof(updated_reference),updated,full_train_ids};
    PROTO(vmar_proto_incremental_recalibrate_new(s1,&updated_reference,&cal,
                                                  &policy,&recalibrated));
    vmar_proto_revision_calibration_description desc={.struct_size=sizeof(desc)};
    PROTO(vmar_proto_revision_calibration_describe(recalibrated,&desc));
    if(desc.bound_revision!=1 || desc.training_rows!=6 || desc.correct_calibration_rows!=4)
        goto cleanup;
    printf("IMG-F3 recalibration PASS revision=1 score_floor=%.17g margin_floor=%.17g correct=%zu\n",
           desc.score_floor,desc.margin_floor,desc.correct_calibration_rows);
    vmar_proto_matrix_view query={sizeof(query),test_x,1,DIM,DIM,schema};
    vmar_proto_decision after={.struct_size=sizeof(after)};
    PROTO(vmar_proto_incremental_decide_calibrated(s1,recalibrated,&query,&after));
    print_decision("test_dark",&after,"revision1");
    printf("IMG-F3 reviewed incremental PASS: revision=%llu trained=%zu calibration_state=%d recalibrated_revision=%llu\n",
           (unsigned long long)receipt.new_revision,d1.trained_samples,
           (int)d1.calibration_state,(unsigned long long)desc.bound_revision);
    /* Replay of event 3001 is rejected. The original state remains valid. */
    vmar_proto_incremental_state *replay=NULL;
    if(vmar_image3232_reviewed_incremental_update_new(s1,&batch,reviewer_flags,
       promotion_groups,excluded_groups,excluded_group_n,
       &replay,&receipt,&engine_status)!=VMAR_IMAGE_ERR_STATE ||
       engine_status!=VMAR_PROTO_ERR_STATE || replay) goto cleanup;
    excluded_groups[excluded_group_n++]=promotion_groups[0];
    excluded_groups[excluded_group_n++]=promotion_groups[1];
    IMG(image_features(argv[2],"review_dark2",&scaler,second));
    const uint32_t label2[1]={10};
    const uint64_t id2[1]={vmar_image3232_sample_ledger_id("review_dark2")};
    vmar_proto_dataset_view data2={sizeof(data2),second,label2,1,DIM,DIM,schema};
    vmar_proto_incremental_batch batch2={sizeof(batch2),data2,id2,3002};
    const unsigned char reviewed2[1]={1};
    const char *group2[1]={"review_dark2_source"};
    IMG(vmar_image3232_reviewed_incremental_update_new(s1,&batch2,reviewed2,
        group2,excluded_groups,excluded_group_n,
        &s2,&receipt,&engine_status));
    if(receipt.new_revision!=2 || receipt.calibration_state!=VMAR_PROTO_INCREMENTAL_STALE)
        goto cleanup;
    vmar_proto_decision stale={.struct_size=sizeof(stale)};
    if(vmar_proto_incremental_decide_calibrated(s2,recalibrated,&query,&stale)!=
       VMAR_PROTO_ERR_STATE)goto cleanup;
    printf("IMG-F3 stale revision guard PASS: revision=2 previous_calibration_rev=1 rejected\n");
    printf("IMG-F3 FINAL PASS: calibrated decision, novelty gate, reviewed update, recalibration, provenance and stale-policy rejection\n");
    rc=0;
cleanup:
    if(rc)fprintf(stderr,"IMG-F3 scenario FAIL\n");
    vmar_proto_revision_calibration_destroy(recalibrated);
    vmar_proto_incremental_destroy(s2);
    vmar_proto_incremental_destroy(s1);
    vmar_proto_incremental_destroy(s0);
    vmar_proto_calibration_destroy(calibration);
    vmar_proto_model_destroy(model);
    vmar_image3232_minmax_destroy(&scaler);
    vmar_image3232_manifest_destroy(&man);
    return rc;
}
