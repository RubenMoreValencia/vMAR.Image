#include "vmar_image/exploration.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
 uint32_t ids[]={1,2},y[]={1,1,2,2};
 uint64_t ti[]={1,2,3,4},ci[]={5,6,7,8};
 double x[]={0,.1,5,5.1},xc[]={.02,.08,5.02,5.08},qv[]={-1};
 vmar_image_policy p={.struct_size=sizeof(p)};
 assert(!vmar_image_policy_preset("r2_base",&p));
 vmar_proto_config cfg={.struct_size=sizeof(cfg)};
 vmar_proto_calibration_config pc={.struct_size=sizeof(pc)};
 assert(!vmar_image_policy_model_config(&p,1,2,ids,"gate-test",&cfg));
 assert(!vmar_image_policy_calibration(&p,&pc));
 vmar_proto_dataset_view td={sizeof(td),x,y,4,1,1,"gate-test"};
 vmar_proto_dataset_view cd={sizeof(cd),xc,y,4,1,1,"gate-test"};
 vmar_proto_partition_view t={sizeof(t),td,ti},c={sizeof(c),cd,ci};
 vmar_proto_model *m=NULL;vmar_proto_calibration *cal=NULL;
 assert(!vmar_proto_fit_new(&cfg,&td,&m));
 assert(!vmar_proto_calibrate_new(m,&t,&c,&pc,&cal));
 vmar_proto_matrix_view q={sizeof(q),qv,1,1,1,"gate-test"};
 vmar_proto_decision base={.struct_size=sizeof(base)},gated={.struct_size=sizeof(gated)};
 assert(!vmar_image_policy_decide(&p,m,cal,&q,&base));
 p.lambda=1;
 assert(!vmar_image_policy_decide(&p,m,cal,&q,&gated));
 assert(base.kind==VMAR_PROTO_ACCEPT && gated.kind==VMAR_PROTO_REJECT);
 assert(gated.reason==VMAR_PROTO_REASON_GEOMETRIC_GATE);
 assert(base.predicted_class_id==gated.predicted_class_id);
 vmar_proto_calibration_destroy(cal);vmar_proto_model_destroy(m);
 puts("Native lambda gate PASS");return 0;
}
