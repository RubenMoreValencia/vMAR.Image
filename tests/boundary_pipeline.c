#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _POSIX_C_SOURCE 200809L
#include "vmar_image/boundary.h"
#include "vmar_image/stream.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(void) {
    const size_t d=64;uint32_t catalog[]={1,2},labels[]={1,1,2,2};
    uint64_t ti[]={1,2,3,4},ci[]={5,6,7,8};
    double raw[512],x[512],f[64],pixels[768];
    for(size_t i=0;i<8;i++) for(size_t j=0;j<d;j++)
      raw[i*d+j]=(i%4<2?.1:.8)+(i%2)*.02+(i>=4?.005:0);
    vmar_image3232_minmax scaler={.struct_size=sizeof(scaler)};
    vmar_image_representation rep=VMAR_IMAGE_REP_NATURAL64;
    assert(!vmar_image3232_minmax_fit(&scaler,raw,4,d,d,vmar_image_multi_schema_id(16,rep)));
    char base[96],schema[96];const char *w="nw_100_100_100_000_000";
    assert(!vmar_image3232_minmax_model_schema(&scaler,base,sizeof(base)));
    assert(!vmar_image_weight_plan(16,rep,w,base,f,d,schema,sizeof(schema)));
    assert(!vmar_image3232_minmax_apply(&scaler,raw,8,d,x,d,8*d));
    for(size_t i=0;i<8;i++)for(size_t j=0;j<d;j++)x[i*d+j]*=f[j];
    vmar_image_policy policy={.struct_size=sizeof(policy)};
    assert(!vmar_image_policy_preset("o2_0058",&policy));
    vmar_proto_config cfg={.struct_size=sizeof(cfg)};
    vmar_proto_calibration_config pc={.struct_size=sizeof(pc)};
    assert(!vmar_image_policy_model_config(&policy,d,2,catalog,schema,&cfg));
    assert(!vmar_image_policy_calibration(&policy,&pc));
    vmar_proto_dataset_view train={sizeof(train),x,labels,4,d,d,schema};
    vmar_proto_dataset_view cal={sizeof(cal),x+4*d,labels,4,d,d,schema};
    vmar_proto_partition_view t={sizeof(t),train,ti},c={sizeof(c),cal,ci};
    vmar_proto_model *m=NULL;vmar_proto_calibration *k=NULL;
    assert(!vmar_proto_fit_new(&cfg,&train,&m));
    assert(!vmar_proto_calibrate_new(m,&t,&c,&pc,&k));
    char dir[]="/tmp/vmar_image_boundary_image_XXXXXX",path[256];assert(mkdtemp(dir));
    snprintf(path,sizeof(path),"%s/model.vmar",dir);
    assert(!vmar_image_model_save(path,16,rep,w,&policy,&scaler,m,k,"synthetic B09"));
    vmar_image_model *model=NULL;assert(!vmar_image_model_load(path,&model));
    for(size_t i=0;i<768;i++)pixels[i]=.2+(double)(i%16)/32.;
    vmar_image_multires_view v={sizeof(v),pixels,768,16,VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR};
    vmar_image_class_explanation rows[2];vmar_image_explanation ex={.struct_size=sizeof(ex)};
    assert(!vmar_image_model_explain(model,&v,rows,2,&ex));
    vmar_image_boundary_class_row scratch[2];vmar_image_boundary_evidence ev={.struct_size=sizeof(ev)};
    assert(vmar_image_boundary_from_explanation(rows,2,&ex,scratch,2,&ev)==VMAR_IMAGE_BOUNDARY_OK && ev.calibrated);
    vmar_image_model_description desc={.struct_size=sizeof(desc)};
    assert(!vmar_image_model_describe(model,&desc));
    vmar_proto_calibration_description caldesc={.struct_size=sizeof(caldesc)};
    assert(!vmar_proto_calibration_describe(desc.calibration,&caldesc));
    double radius=0;
    for(size_t i=0;i<caldesc.class_count;i++)
      if(catalog[i]==ev.nearest_id)radius=caldesc.class_radii[i];
    vmar_image_boundary_policy p={1,2,.01,.95,1};vmar_image_boundary_result result;
    assert(vmar_image_boundary_decide(&ev,radius,&p,&result)==VMAR_IMAGE_BOUNDARY_OK);
    vmar_image_boundary_evidence integrated={.struct_size=sizeof(integrated)};
    vmar_image_boundary_result actual;
    assert(!vmar_image_model_boundary_decide(model,&v,&p,rows,scratch,2,&integrated,&actual));
    assert(actual.action==result.action && actual.candidate==result.candidate);
    assert(integrated.nearest_id==ev.nearest_id);
    assert(vmar_image_model_boundary_decide(model,&v,&p,rows,scratch,1,&integrated,&actual)==VMAR_IMAGE_ERR_CAPACITY);
    double storage[128],features[64],change;int restarted;
    vmar_image_temporal stream={0};
    assert(!vmar_image_temporal_init(&stream,64,1,3,storage,128));
    assert(!vmar_image_model_transform(model,&v,features,64));
    assert(!vmar_image_temporal_step(&stream,features,64,0,&change,&restarted) && restarted);
    assert(!vmar_image_temporal_step(&stream,features,64,1,&change,&restarted) && change==0);
    vmar_image_model_destroy(model);vmar_proto_calibration_destroy(k);
    vmar_proto_model_destroy(m);vmar_image3232_minmax_destroy(&scaler);
    unlink(path);rmdir(dir);
    puts("B09 Image real inference + B01 bridge + B05 native stream PASS");
}
