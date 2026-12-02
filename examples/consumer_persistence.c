/* Public API-only standalone consumer: fit -> save -> destroy -> restore -> inspect/decide. */
/* Darwin exposes mkdtemp under its full feature namespace in strict C23. */
#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _POSIX_C_SOURCE 200809L
#include "vmar_image/interpretation.h"
#include "vmar_image/checkpoint.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"O5 consumer error line %d\n",__LINE__);return 1;}}while(0)
int main(void){
    const uint32_t side=16;const vmar_image_representation rep=VMAR_IMAGE_REP_NATURAL64;const size_t d=64;
    double raw[8*64],x[8*64],f[64],pixels[16*16*3];uint32_t catalog[]={20,10},labels[]={20,20,10,10};uint64_t train_ids[]={1,2,3,4},cal_ids[]={5,6,7,8};
    /* Controlled raw feature rows; no image labels inferred. */
    for(size_t i=0;i<8;i++)for(size_t j=0;j<d;j++)raw[i*d+j]=(i%4<2?.1:.8)+(i%2)*.02+(i>=4?.005:0);
    vmar_image3232_minmax scaler={.struct_size=sizeof(scaler)};CHECK(!vmar_image3232_minmax_fit(&scaler,raw,4,d,d,vmar_image_multi_schema_id(side,rep)));
    char base[96],schema[96];const char *w="nw_100_100_100_000_000";CHECK(!vmar_image3232_minmax_model_schema(&scaler,base,sizeof(base)));CHECK(!vmar_image_weight_plan(side,rep,w,base,f,d,schema,sizeof(schema)));
    CHECK(!vmar_image3232_minmax_apply(&scaler,raw,8,d,x,d,8*d));for(size_t i=0;i<8;i++)for(size_t j=0;j<d;j++)x[i*d+j]*=f[j];
    vmar_image_policy policy={.struct_size=sizeof(policy)};CHECK(!vmar_image_policy_preset("o2_0058",&policy));vmar_proto_config cfg={.struct_size=sizeof(cfg)};vmar_proto_calibration_config pc={.struct_size=sizeof(pc)};
    CHECK(!vmar_image_policy_model_config(&policy,d,2,catalog,schema,&cfg));CHECK(!vmar_image_policy_calibration(&policy,&pc));
    vmar_proto_dataset_view train={sizeof(train),x,labels,4,d,d,schema},cal={sizeof(cal),x+4*d,labels,4,d,d,schema};vmar_proto_partition_view t={sizeof(t),train,train_ids},c={sizeof(c),cal,cal_ids};vmar_proto_model *m=NULL;vmar_proto_calibration *k=NULL;CHECK(!vmar_proto_fit_new(&cfg,&train,&m));CHECK(!vmar_proto_calibrate_new(m,&t,&c,&pc,&k));
    char dir[]="/tmp/vmar_o5_consumer_XXXXXX";CHECK(mkdtemp(dir));char path[256],bad[256];snprintf(path,sizeof(path),"%s/model.vmar",dir);snprintf(bad,sizeof(bad),"%s/bad.vmar",dir);
    vmar_image_policy invalid=policy;invalid.score_quantile=.9;CHECK(vmar_image_model_save(bad,side,rep,w,&invalid,&scaler,m,k,"mismatch")!=VMAR_IMAGE_OK&&access(bad,F_OK)!=0);
    CHECK(vmar_image_model_save(bad,side,rep,"legacy",&policy,&scaler,m,k,"wrong weights")!=VMAR_IMAGE_OK&&access(bad,F_OK)!=0);
    CHECK(!vmar_image_model_save(path,side,rep,w,&policy,&scaler,m,k,"public API example; synthetic"));CHECK(vmar_image_model_save(path,side,rep,w,&policy,&scaler,m,k,"overwrite")!=VMAR_IMAGE_OK);
    for(size_t i=0;i<sizeof(pixels)/sizeof(*pixels);i++)pixels[i]=.2+(double)(i%16)/32.;
    vmar_image_multires_view view={sizeof(view),pixels,sizeof(pixels)/sizeof(*pixels),side,VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR};double query[64],loaded_features[64];CHECK(!vmar_image_multi_extract(&view,rep,query,d));CHECK(!vmar_image3232_minmax_apply(&scaler,query,1,d,query,d,d));for(size_t j=0;j<d;j++)query[j]*=f[j];
    vmar_proto_matrix_view q={sizeof(q),query,1,d,d,schema};vmar_proto_decision a={.struct_size=sizeof(a)},b={.struct_size=sizeof(b)};CHECK(!vmar_image_policy_decide(&policy,m,k,&q,&a));
    vmar_proto_calibration_destroy(k);vmar_proto_model_destroy(m);vmar_image3232_minmax_destroy(&scaler);vmar_image_model *saved=NULL;CHECK(!vmar_image_model_load(path,&saved));
    vmar_image_model_description desc={.struct_size=sizeof(desc)};CHECK(!vmar_image_model_describe(saved,&desc)&&desc.side==side&&desc.representation==rep&&desc.calibration&&strcmp(desc.weights,w)==0);
    CHECK(!vmar_image_model_transform(saved,&view,loaded_features,d)&&!memcmp(query,loaded_features,sizeof(query)));CHECK(!vmar_image_model_decide(saved,&view,&b));
    CHECK(a.kind==b.kind&&a.reason==b.reason&&a.predicted_class_id==b.predicted_class_id&&a.best_score==b.best_score&&a.margin==b.margin&&a.winning_distance==b.winning_distance&&a.winning_radius==b.winning_radius);
    vmar_image_class_explanation rows[2]={{0}};vmar_image_explanation explanation={.struct_size=sizeof(explanation)};
    CHECK(vmar_image_model_explain(saved,&view,rows,1,&explanation)==VMAR_IMAGE_ERR_CAPACITY && explanation.class_count==0 && rows[0].class_id==0);
    CHECK(!vmar_image_model_explain(saved,&view,rows,2,&explanation)&&explanation.calibrated&&explanation.class_count==2&&explanation.predicted_class_id==b.predicted_class_id&&explanation.decision.kind==b.kind);
    for(size_t k2=0;k2<2;k2++){double sum=0;CHECK(rows[k2].family_count==4&&rows[k2].class_id==catalog[k2]&&rows[k2].family_squared_distance[3]==0);for(size_t g=0;g<4;g++)sum+=rows[k2].family_squared_distance[g];CHECK(fabs(sum-rows[k2].squared_distance)<1e-12&&fabs(rows[k2].distance*rows[k2].distance-sum)<1e-12);}
    vmar_image_separation sep={.struct_size=sizeof(sep)};CHECK(!vmar_image_explanation_separation(rows,2,catalog[0],catalog[1],&sep)&&sep.family_count==4&&sep.family_difference[3]==0);CHECK(fabs(sep.squared_difference-(rows[1].squared_distance-rows[0].squared_distance))<1e-12);
    vmar_proto_incremental_state *init=NULL,*updated=NULL,*restored=NULL;vmar_proto_revision_calibration *restored_cal=NULL;vmar_proto_incremental_receipt rec={.struct_size=sizeof(rec)};
    CHECK(!vmar_image_incremental_begin(saved,train_ids,cal_ids,4,&init));uint64_t reviewed=9;uint32_t reviewed_label=20;
    CHECK(!vmar_image_incremental_update(saved,init,&view,&reviewed_label,&reviewed,1,1,&updated,&rec)&&rec.new_revision==1);
    char checkpoint[256];snprintf(checkpoint,sizeof(checkpoint),"%s/revision.vmei",dir);CHECK(!vmar_image_checkpoint_save(checkpoint,saved,updated,NULL,"synthetic revision"));
    vmar_image_model *restored_visual=NULL;CHECK(!vmar_image_checkpoint_load(checkpoint,&restored_visual,&restored,&restored_cal)&&!restored_cal);
    CHECK(vmar_image_model_decide(restored_visual,&view,&b)==VMAR_IMAGE_ERR_STATE);vmar_proto_ledger ledger={.struct_size=sizeof(ledger)};CHECK(!vmar_proto_incremental_ledger(restored,&ledger)&&ledger.origin_count==5&&ledger.event_count==1&&ledger.event_sizes[0]==1);
    vmar_proto_incremental_state *bad_update=NULL;CHECK(vmar_image_incremental_update(restored_visual,restored,&view,&reviewed_label,&reviewed,1,2,&bad_update,&rec)!=VMAR_IMAGE_OK&&!bad_update);
    vmar_image_model_destroy(restored_visual);vmar_proto_incremental_destroy(restored);vmar_proto_incremental_destroy(updated);vmar_proto_incremental_destroy(init);unlink(checkpoint);puts("O5 E public visual incremental checkpoint and separation PASS");
    char variant[256];snprintf(variant,sizeof(variant),"%s/alternative.vmar",dir);
    CHECK(vmar_image_model_save_lambda(bad,saved,NAN,"invalid")!=VMAR_IMAGE_OK&&access(bad,F_OK)!=0);
    CHECK(!vmar_image_model_save_lambda(variant,saved,.625,"explicit alternative"));
    CHECK(vmar_image_model_save_lambda(variant,saved,.7,"overwrite")!=VMAR_IMAGE_OK);
    vmar_image_model *alt=NULL;CHECK(!vmar_image_model_load(variant,&alt));
    vmar_image_model_description ad={.struct_size=sizeof(ad)};CHECK(!vmar_image_model_describe(alt,&ad)&&ad.native_identity==desc.native_identity&&ad.policy.lambda==.625&&desc.policy.lambda==policy.lambda);
    CHECK(!vmar_image_model_decide_lambda(saved,&view,.625,&a)&&!vmar_image_model_decide(alt,&view,&b));
    CHECK(a.kind==b.kind&&a.reason==b.reason&&a.predicted_class_id==b.predicted_class_id&&a.best_score==b.best_score&&a.margin==b.margin&&a.winning_distance==b.winning_distance&&a.winning_radius==b.winning_radius);
    vmar_image_model_destroy(alt);unlink(variant);puts("O5 F56 public immutable policy persistence PASS");
    puts("O5 C/D public native explanation PASS");
    vmar_image_model_destroy(saved);unlink(path);rmdir(dir);puts("O5 public visual persistence consumer PASS: save/load/inspect/transform/decide, mismatched policy/schema refused, no overwrite");return 0;
}
