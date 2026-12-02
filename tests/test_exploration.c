#include "vmar_image/exploration.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %d\n",__LINE__);return 1;}}while(0)
int main(int argc,char **argv){
 if(argc==2&&!strcmp(argv[1],"--emit")){
  puts("rep,index,mean,deviation,horizontal,vertical,rgb,factor");
  for(int rep=11;rep<=12;rep++){
   vmar_image_natural_weights w={sizeof(w),100,200,0,125,rep==12?50u:0u};double f[112];
   CHECK(!vmar_image_natural_weight_factors((vmar_image_representation)rep,&w,f,112));
   for(size_t i=0;i<(rep==11?64u:112u);i++)printf("%d,%zu,%u,%u,%u,%u,%u,%.17g\n",rep,i,w.mean,w.deviation,w.horizontal,w.vertical,w.rgb,f[i]);
  }return 0;
 }
 vmar_image_policy p={.struct_size=sizeof(p)};
 CHECK(!vmar_image_policy_preset("o2_0073",&p)&&p.lambda==.7375);
 CHECK(!vmar_image_policy_preset("o2_0058",&p)&&p.lambda==.775);
 CHECK(!vmar_image_policy_preset("o2_0041",&p)&&p.radius_quantile==.95);
 CHECK(!vmar_image_policy_preset("r2_base",&p)&&p.lambda==0);
 CHECK(vmar_image_policy_preset("bad",&p)&&p.lambda==0);
 vmar_image_representation rep=VMAR_IMAGE_REP_PIXELS;
 CHECK(!vmar_image_reference_profile(16,"reference",&rep,&p)&&rep==VMAR_IMAGE_REP_NATURAL64&&p.lambda==.775);
 CHECK(!vmar_image_reference_profile(128,"reference",&rep,&p)&&rep==VMAR_IMAGE_REP_NATURAL_RGB112&&p.lambda==.775);
 CHECK(!vmar_image_reference_profile(128,"selective",&rep,&p)&&rep==VMAR_IMAGE_REP_MIXED_MULTISCALE&&p.lambda==.7375);
 CHECK(!vmar_image_reference_profile(32,"coverage",&rep,&p)&&rep==VMAR_IMAGE_REP_NATURAL64&&p.lambda==.85);
 CHECK(vmar_image_reference_profile(64,"reference",&rep,&p)&&rep==VMAR_IMAGE_REP_NATURAL64&&p.lambda==.85);
 p.lambda=.8;p.min_correct=6;p.allow_cautious=0;
 vmar_proto_calibration_config c={.struct_size=sizeof(c)};
 CHECK(!vmar_image_policy_calibration(&p,&c)&&c.min_correct==6&&!c.allow_cautious);
 uint32_t catalog[]={10,20};vmar_proto_config model_cfg={.struct_size=sizeof(model_cfg)};
 CHECK(!vmar_image_policy_model_config(&p,64,2,catalog,"test",&model_cfg));
 CHECK(model_cfg.temperature==p.temperature);
 p.temperature=NAN;CHECK(vmar_image_policy_validate(&p));
 vmar_image_natural_weights w={.struct_size=sizeof(w)};
 CHECK(!vmar_image_natural_weights_parse(VMAR_IMAGE_REP_NATURAL64,"nw_100_200_000_100_000",&w));
 double f[112],x[224];char schema[96];
 CHECK(!vmar_image_natural_weight_factors(VMAR_IMAGE_REP_NATURAL64,&w,f,112));
 double sum=0;for(size_t i=0;i<64;i++){sum+=f[i]*f[i];CHECK(fabs(f[i]-((double[]){1,2,0,1}[i%4])*sqrt(64./96.))<1e-14);}
 CHECK(fabs(sum-64)<1e-12);
 CHECK(!vmar_image_natural_weight_schema(VMAR_IMAGE_REP_NATURAL64,&w,"scaled",schema,96)&&!strcmp(schema,"scaled_nw_100_200_000_100_000_v1"));
 CHECK(vmar_image_natural_weights_parse(VMAR_IMAGE_REP_NATURAL64,"nw_100_100_100_100_100",&w));
 CHECK(vmar_image_natural_weights_parse(VMAR_IMAGE_REP_NATURAL64,"nw_000_000_000_000_000",&w));
 CHECK(!vmar_image_natural_weights_parse(VMAR_IMAGE_REP_NATURAL_RGB112,"nw_100_100_100_100_100",&w));
 CHECK(!vmar_image_natural_weight_factors(VMAR_IMAGE_REP_NATURAL_RGB112,&w,f,112));
 sum=0;for(size_t i=0;i<112;i++){sum+=f[i]*f[i];CHECK(fabs(f[i]-sqrt(112./(5.*(i<64?16.:48.))))<1e-14);}
 CHECK(fabs(sum-112)<1e-12);
 for(size_t i=0;i<224;i++)x[i]=.5;
 x[223]=NAN;CHECK(vmar_image_natural_weight_apply(VMAR_IMAGE_REP_NATURAL_RGB112,&w,x,2,112,224)&&x[0]==.5);
 x[223]=.5;CHECK(!vmar_image_natural_weight_apply(VMAR_IMAGE_REP_NATURAL_RGB112,&w,x,2,112,224));
 for(size_t i=0;i<224;i++)CHECK(fabs(x[i]-.5*f[i%112])<1e-14);
 puts("O4 public exploration API PASS: presets, weights, canonical schemas, atomic validation");return 0;
}
