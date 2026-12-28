#include "vmar_image/decision3232.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  {
    uint32_t ids[]={1,2},y[]={1,1,2,2},yn[]={1};
    uint64_t origins[]={1,2,3,4},reserved[]={5,7},newid[]={6};
    double x[]={0,.1,5,5.1},xn[]={.2};
    vmar_proto_config cfg={sizeof(cfg),1,2,ids,"ib-test-v1",1};
    vmar_proto_dataset_view ds={sizeof(ds),x,y,4,1,1,"ib-test-v1"};
    vmar_proto_model *model=NULL;
    assert(vmar_proto_fit_new(&cfg,&ds,&model)==VMAR_PROTO_OK);
    vmar_proto_incremental_init init={sizeof(init),model,origins,reserved,2};
    vmar_proto_incremental_state *old=NULL,*next=NULL;
    assert(vmar_proto_incremental_from_model(&init,&old)==VMAR_PROTO_OK);
    vmar_proto_incremental_batch batch={.struct_size=sizeof(batch),
        .data={sizeof(batch.data),xn,yn,1,1,1,"ib-test-v1"},.origin_ids=newid,.event_id=10};
    unsigned char reviewed[]={0};const char *groups[]={"new"},*excluded[]={"old"};
    vmar_proto_incremental_receipt receipt={.struct_size=sizeof(receipt)};
    vmar_proto_status st=VMAR_PROTO_OK;
    assert(vmar_image3232_reviewed_incremental_update_new(old,&batch,reviewed,groups,excluded,1,&next,&receipt,&st)==VMAR_IMAGE_ERR_REVIEW && !next);
    reviewed[0]=1;groups[0]="old";
    assert(vmar_image3232_reviewed_incremental_update_new(old,&batch,reviewed,groups,excluded,1,&next,&receipt,&st)!=VMAR_IMAGE_OK && !next);
    groups[0]="new";
    assert(vmar_image3232_reviewed_incremental_update_new(old,&batch,reviewed,groups,excluded,1,&next,&receipt,&st)==VMAR_IMAGE_OK);
    assert(next && receipt.new_revision==1 && receipt.calibration_state==VMAR_PROTO_INCREMENTAL_STALE);
    /* Recalibrate only with full training references and reserved calibration. */
    double xt[]={0,.1,5,5.1,.2},xc[]={.05,5.05};
    uint32_t yt[]={1,1,2,2,1},yc[]={1,2};
    uint64_t it[]={1,2,3,4,6};
    vmar_proto_dataset_view td={sizeof(td),xt,yt,5,1,1,"ib-test-v1"};
    vmar_proto_dataset_view cd={sizeof(cd),xc,yc,2,1,1,"ib-test-v1"};
    vmar_proto_partition_view tp={sizeof(tp),td,it},cp={sizeof(cp),cd,reserved};
    vmar_proto_calibration_config cfgcal={sizeof(cfgcal),.05,.05,.95,1,1};
    vmar_proto_revision_calibration *rc=NULL;
    assert(vmar_proto_incremental_recalibrate_new(next,&tp,&cp,&cfgcal,&rc)==VMAR_PROTO_OK);
    vmar_proto_matrix_view query={sizeof(query),xn,1,1,1,"ib-test-v1"};
    vmar_proto_decision decision={.struct_size=sizeof(decision)};
    assert(vmar_proto_incremental_decide_calibrated(next,rc,&query,&decision)==VMAR_PROTO_OK);
    assert(vmar_proto_incremental_decide_calibrated(old,rc,&query,&decision)!=VMAR_PROTO_OK);
    vmar_proto_revision_calibration_destroy(rc);
    puts("B07 native revision-bound recalibration PASS");
    vmar_proto_incremental_destroy(next);vmar_proto_incremental_destroy(old);
    vmar_proto_model_destroy(model);puts("B07 native reviewed update PASS");
 }
}
