#include "vmar_image/exploration.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

vmar_image_status vmar_image_policy_validate(const vmar_image_policy *p) {
    if(!p || p->struct_size!=sizeof(*p) || !p->min_correct || p->allow_cautious>1) return VMAR_IMAGE_ERR_ARGUMENT;
    if(!isfinite(p->temperature)||p->temperature<=0||!isfinite(p->lambda)||p->lambda<0)return VMAR_IMAGE_ERR_NUMERIC;
    const double q[]={p->score_quantile,p->margin_quantile,p->radius_quantile};
    for(size_t i=0;i<3;i++)if(!isfinite(q[i])||q[i]<0||q[i]>1)return VMAR_IMAGE_ERR_NUMERIC;
    return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_policy_preset(const char *id,vmar_image_policy *out) {
    if(!id||!out||out->struct_size!=sizeof(*out))return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_policy p={sizeof(p),.5,.25,.25,.9,.7375,4,1};
    if(!strcmp(id,"o2_0073")){}
    else if(!strcmp(id,"o2_0058"))p.lambda=.775;
    else if(!strcmp(id,"o2_0041")){p.radius_quantile=.95;p.lambda=.85;}
    else if(!strcmp(id,"r2_base")){p.temperature=1;p.lambda=0;}
    else return VMAR_IMAGE_ERR_UNSUPPORTED;
    *out=p;return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_reference_profile(uint32_t side,const char *intent,vmar_image_representation *rep,vmar_image_policy *policy){
    if(!intent||!rep||!policy||policy->struct_size!=sizeof(*policy))return VMAR_IMAGE_ERR_ARGUMENT;
    if(side!=16&&side!=32&&side!=128)return VMAR_IMAGE_ERR_DIMENSION;
    vmar_image_representation r;const char *id;
    if(!strcmp(intent,"reference")){r=side==128?VMAR_IMAGE_REP_NATURAL_RGB112:VMAR_IMAGE_REP_NATURAL64;id="o2_0058";}
    else if(!strcmp(intent,"selective")){r=side==128?VMAR_IMAGE_REP_MIXED_MULTISCALE:VMAR_IMAGE_REP_MIXED;id="o2_0073";}
    else if(!strcmp(intent,"coverage")){r=VMAR_IMAGE_REP_NATURAL64;id="o2_0041";}
    else return VMAR_IMAGE_ERR_UNSUPPORTED;
    vmar_image_policy p={.struct_size=sizeof(p)};vmar_image_status s=vmar_image_policy_preset(id,&p);if(s)return s;
    *rep=r;*policy=p;return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_policy_calibration(const vmar_image_policy *p,vmar_proto_calibration_config *out){
    if(!out||out->struct_size!=sizeof(*out))return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_status s=vmar_image_policy_validate(p);if(s)return s;
    *out=(vmar_proto_calibration_config){sizeof(*out),p->score_quantile,p->margin_quantile,p->radius_quantile,p->min_correct,p->allow_cautious};return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_policy_model_config(const vmar_image_policy *p,size_t dim,size_t classes,const uint32_t *catalog,const char *schema,vmar_proto_config *out){
    if(!out||out->struct_size!=sizeof(*out)||!dim||classes<2||!catalog||!schema||!*schema)return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_status s=vmar_image_policy_validate(p);if(s)return s;
    *out=(vmar_proto_config){sizeof(*out),dim,classes,catalog,schema,p->temperature};return VMAR_IMAGE_OK;
}
vmar_proto_status vmar_image_policy_decide(const vmar_image_policy *p,const vmar_proto_model *m,const vmar_proto_calibration *c,const vmar_proto_matrix_view *q,vmar_proto_decision *out){
    if(vmar_image_policy_validate(p))return VMAR_PROTO_ERR_ARGUMENT;
    return p->lambda>0?vmar_proto_decide_geometric(m,c,q,p->lambda,out):vmar_proto_decide(m,c,q,out);
}
static size_t natural_dim(vmar_image_representation rep){return rep==VMAR_IMAGE_REP_NATURAL64?64:rep==VMAR_IMAGE_REP_NATURAL_RGB112?112:0;}
static int valid(vmar_image_representation rep,const vmar_image_natural_weights *w){
    size_t d=natural_dim(rep);return d&&w&&w->struct_size==sizeof(*w)&&w->mean<=400&&w->deviation<=400&&w->horizontal<=400&&w->vertical<=400&&w->rgb<=400&&(d==112||w->rgb==0)&&(w->mean||w->deviation||w->horizontal||w->vertical||w->rgb);
}
static int name_of(const vmar_image_natural_weights *w,char *out,size_t n){return snprintf(out,n,"nw_%03u_%03u_%03u_%03u_%03u",w->mean,w->deviation,w->horizontal,w->vertical,w->rgb);}
vmar_image_status vmar_image_natural_weights_parse(vmar_image_representation rep,const char *profile,vmar_image_natural_weights *out){
    if(!profile||!out||out->struct_size!=sizeof(*out))return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_natural_weights w={sizeof(w),0,0,0,0,0};char canon[32];
    if(sscanf(profile,"nw_%3u_%3u_%3u_%3u_%3u",&w.mean,&w.deviation,&w.horizontal,&w.vertical,&w.rgb)!=5||!valid(rep,&w))return VMAR_IMAGE_ERR_ARGUMENT;
    name_of(&w,canon,sizeof(canon));if(strcmp(canon,profile))return VMAR_IMAGE_ERR_ARGUMENT;
    *out=w;return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_natural_weight_factors(vmar_image_representation rep,const vmar_image_natural_weights *w,double *out,size_t cap){
    if(!valid(rep,w)||!out)return VMAR_IMAGE_ERR_ARGUMENT;
    size_t d=natural_dim(rep);if(cap<d)return VMAR_IMAGE_ERR_CAPACITY;
    double m[]={w->mean,w->deviation,w->horizontal,w->vertical,w->rgb};double norm=0;
    for(size_t i=0;i<5;i++)norm+=m[i]*m[i];
    for(size_t i=0;i<d;i++){size_t j=i<64?i%4:4;out[i]=m[j]*sqrt((double)d/((j==4?48.:16.)*norm));}
    return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_natural_weight_apply(vmar_image_representation rep,const vmar_image_natural_weights *w,double *data,size_t rows,size_t stride,size_t cap){
    double f[112];vmar_image_status s=vmar_image_natural_weight_factors(rep,w,f,112);if(s)return s;
    size_t d=natural_dim(rep);if(!data||!rows||stride<d)return VMAR_IMAGE_ERR_ARGUMENT;
    if(rows-1>(SIZE_MAX-d)/stride||(rows-1)*stride+d>cap)return VMAR_IMAGE_ERR_CAPACITY;
    for(size_t i=0;i<rows;i++)for(size_t j=0;j<d;j++)if(!isfinite(data[i*stride+j])||!isfinite(data[i*stride+j]*f[j]))return VMAR_IMAGE_ERR_NUMERIC;
    for(size_t i=0;i<rows;i++)for(size_t j=0;j<d;j++)data[i*stride+j]*=f[j];
    return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_natural_weight_schema(vmar_image_representation rep,const vmar_image_natural_weights *w,const char *schema,char *out,size_t cap){
    if(!valid(rep,w)||!schema||!*schema||!out)return VMAR_IMAGE_ERR_ARGUMENT;
    char tmp[96],name[32];name_of(w,name,sizeof(name));int n=snprintf(tmp,sizeof(tmp),"%s_%s_v1",schema,name);
    if(n<0||(size_t)n>=sizeof(tmp)||(size_t)n>=cap)return VMAR_IMAGE_ERR_CAPACITY;
    memcpy(out,tmp,(size_t)n+1);return VMAR_IMAGE_OK;
}
