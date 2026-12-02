#define _POSIX_C_SOURCE 200809L
#include "vmar_image/checkpoint.h"
#include "vmar_prototypes/detail/persistence_wire.h"
struct vmar_image_model {
    uint32_t side; vmar_image_representation rep; char weights[VMAR_IMAGE_WEIGHT_NAME_MAX];
    char provenance[VMAR_IMAGE_PROVENANCE_MAX]; char schema[VMAR_PROTO_SCHEMA_MAX];
    vmar_image_policy policy; vmar_image3232_minmax scaler; double *factors;
    vmar_proto_model *model; vmar_proto_calibration *cal; uint64_t identity;
};
static int custom(const char *name,double out[3]){
    unsigned a,b,c;char canon[32];
    if(sscanf(name,"custom_%3u_%3u_%3u",&a,&b,&c)!=3||a<25||a>400||b<25||b>400||c<25||c>400)return 0;
    snprintf(canon,sizeof(canon),"custom_%03u_%03u_%03u",a,b,c);if(strcmp(canon,name))return 0;
    out[0]=a/100.;out[1]=b/100.;out[2]=c/100.;return 1;
}
vmar_image_status vmar_image_weight_plan(uint32_t side,vmar_image_representation rep,const char *weights,const char *scaled,double *factors,size_t cap,char *schema,size_t sc){
    size_t d=0;char tmp[96];
    if(!weights||!scaled||!*scaled||strlen(scaled)>=sizeof(tmp)||!factors||!schema)return VMAR_IMAGE_ERR_ARGUMENT;
    if(vmar_image_multi_feature_dim(side,rep,&d)||!d)return VMAR_IMAGE_ERR_DIMENSION;
    if(cap<d)return VMAR_IMAGE_ERR_CAPACITY;
    if(!strcmp(weights,"legacy")){if(strlen(scaled)+1>sc)return VMAR_IMAGE_ERR_CAPACITY;for(size_t i=0;i<d;i++)factors[i]=1.;strcpy(schema,scaled);return VMAR_IMAGE_OK;}
    if(rep==VMAR_IMAGE_REP_NATURAL64||rep==VMAR_IMAGE_REP_NATURAL_RGB112){
        vmar_image_natural_weights nw={.struct_size=sizeof(nw)};
        vmar_image_status s=vmar_image_natural_weights_parse(rep,weights,&nw);if(s)return s;
        s=vmar_image_natural_weight_schema(rep,&nw,scaled,tmp,sizeof(tmp));if(s)return s;
        if(strlen(tmp)+1>sc)return VMAR_IMAGE_ERR_CAPACITY;
        s=vmar_image_natural_weight_factors(rep,&nw,factors,cap);if(s)return s;strcpy(schema,tmp);return VMAR_IMAGE_OK;
    }
    if(!((side==128&&rep==VMAR_IMAGE_REP_MIXED_MULTISCALE)||(side!=128&&rep==VMAR_IMAGE_REP_MIXED)))return VMAR_IMAGE_ERR_UNSUPPORTED;
    double mult[3]={1,1,1};int iscustom=custom(weights,mult);
    if(!iscustom&&strcmp(weights,"balanced")&&strcmp(weights,"color_focus")&&strcmp(weights,"structure_focus"))return VMAR_IMAGE_ERR_ARGUMENT;
    int n=snprintf(tmp,sizeof(tmp),"%s_w%s_v1",scaled,weights);if(n<0||(size_t)n>=sizeof(tmp)||(size_t)n>=sc)return VMAR_IMAGE_ERR_CAPACITY;
    size_t block[4],family[4],nb=side==128?4:3;
    if(side==128){block[0]=22;block[1]=10;block[2]=48;block[3]=192;family[0]=1;family[1]=2;family[2]=family[3]=0;}
    else {block[0]=(size_t)side*side*3;block[1]=side==16?33:22;block[2]=side==16?12:10;family[0]=0;family[1]=1;family[2]=2;}
    double norm=0.;for(size_t b=0;b<nb;b++)norm+=mult[family[b]]*mult[family[b]];
    size_t pos=0;for(size_t b=0;b<nb;b++){
        double f=iscustom?mult[family[b]]*sqrt((double)d/(norm*block[b])):sqrt((double)d/(nb*block[b]));
        if(!iscustom&&!strcmp(weights,"color_focus")&&family[b]==1)f*=2.;
        if(!iscustom&&!strcmp(weights,"structure_focus")&&(family[b]==2||(side==128&&family[b]==0)))f*=2.;
        for(size_t j=0;j<block[b];j++)factors[pos++]=f;
    }
    strcpy(schema,tmp);return VMAR_IMAGE_OK;
}
static vmar_image_status verify(uint32_t side,vmar_image_representation rep,const char *weights,const vmar_image_policy *p,const vmar_image3232_minmax *scaler,const vmar_proto_model *m,const vmar_proto_calibration *cal,const double *stored,double *expected,char schema[96],uint64_t *id){
    if(vmar_image_policy_validate(p)||!scaler||!m||!weights||!expected||!schema||!id)return VMAR_IMAGE_ERR_ARGUMENT;
    size_t d=0;const char *source=vmar_image_multi_schema_id(side,rep);
    if(!source||vmar_image_multi_feature_dim(side,rep,&d)||d!=scaler->feature_dim||!memchr(scaler->source_schema,0,sizeof(scaler->source_schema))||strcmp(source,scaler->source_schema))return VMAR_IMAGE_ERR_DIMENSION;
    char scaled[96];vmar_image_status st=vmar_image3232_minmax_model_schema(scaler,scaled,sizeof(scaled));if(st)return st;
    st=vmar_image_weight_plan(side,rep,weights,scaled,expected,d,schema,96);if(st)return st;
    if(stored)for(size_t i=0;i<d;i++)if(!isfinite(stored[i])||stored[i]<0||(expected[i]==0?stored[i]!=0:fabs(stored[i]-expected[i])>8*DBL_EPSILON*fabs(expected[i])))return VMAR_IMAGE_ERR_INTEGRITY;
    vmar_proto_description desc={.struct_size=sizeof(desc)};
    if(vmar_proto_model_describe(m,&desc)||desc.feature_dim!=d||strcmp(desc.schema_id,schema)||desc.temperature!=p->temperature)return VMAR_IMAGE_ERR_STATE;
    if(cal){vmar_proto_calibration_config cfg={.struct_size=sizeof(cfg)};
        if(vmar_proto_snapshot_calibration_config(m,cal,&cfg)||cfg.score_quantile!=p->score_quantile||cfg.margin_quantile!=p->margin_quantile||cfg.radius_quantile!=p->radius_quantile||cfg.min_correct!=p->min_correct||cfg.allow_cautious!=p->allow_cautious)return VMAR_IMAGE_ERR_STATE;
    }
    if(vmar_proto_snapshot_identity(m,cal,id))return VMAR_IMAGE_ERR_STATE;
    return VMAR_IMAGE_OK;
}
static vmar_image_status write_exact(FILE *f,uint32_t side,vmar_image_representation rep,const char *weights,const vmar_image_policy *p,const vmar_image3232_minmax *s,const vmar_proto_model *m,const vmar_proto_calibration *cal,const char *provenance,const double *stored){
    if(!f||!weights||strlen(weights)>=VMAR_IMAGE_WEIGHT_NAME_MAX||!provenance||strlen(provenance)>=VMAR_IMAGE_PROVENANCE_MAX||!s)return VMAR_IMAGE_ERR_ARGUMENT;
    size_t d=0;if(vmar_image_multi_feature_dim(side,rep,&d)||!d)return VMAR_IMAGE_ERR_DIMENSION;
    double *factors=malloc(d*sizeof(double));if(!factors)return VMAR_IMAGE_ERR_ALLOC;
    uint64_t id;char schema[96];vmar_image_status st=verify(side,rep,weights,p,s,m,cal,stored,factors,schema,&id);
    if(st){free(factors);return st;}
    vmar_wire w=vw_init(f);vw_put(&w,"VMARIM01",8);vw_u(&w,side);vw_u(&w,rep);vw_u(&w,d);vw_s(&w,weights);vw_s(&w,provenance);vw_s(&w,s->source_schema);vw_s(&w,schema);
    vw_d(&w,p->temperature);vw_d(&w,p->score_quantile);vw_d(&w,p->margin_quantile);vw_d(&w,p->radius_quantile);vw_d(&w,p->lambda);vw_u(&w,p->min_correct);vw_u(&w,p->allow_cautious);vw_u(&w,id);
    for(size_t i=0;i<d;i++){vw_d(&w,s->minima[i]);vw_d(&w,s->maxima[i]);vw_d(&w,stored?stored[i]:factors[i]);}
    vw_finish(&w);int ok=!w.failed&&!vmar_proto_snapshot_write(f,m,cal);free(factors);
    return ok?VMAR_IMAGE_OK:VMAR_IMAGE_ERR_IO;
}
static vmar_image_status save_exact(const char *path,uint32_t side,vmar_image_representation rep,const char *weights,const vmar_image_policy *p,const vmar_image3232_minmax *s,const vmar_proto_model *m,const vmar_proto_calibration *cal,const char *provenance,const double *stored){
    char *tmp=NULL;FILE *f=vw_open_atomic(path,&tmp);if(!f)return VMAR_IMAGE_ERR_IO;
    vmar_image_status st=write_exact(f,side,rep,weights,p,s,m,cal,provenance,stored);
    return vw_close_atomic(f,tmp,path,!st)?VMAR_IMAGE_OK:st?st:VMAR_IMAGE_ERR_IO;
}
vmar_image_status vmar_image_model_save(const char *path,uint32_t side,vmar_image_representation rep,const char *weights,const vmar_image_policy *p,const vmar_image3232_minmax *s,const vmar_proto_model *m,const vmar_proto_calibration *cal,const char *provenance){return save_exact(path,side,rep,weights,p,s,m,cal,provenance,NULL);}
void vmar_image_model_destroy(vmar_image_model *m){if(!m)return;vmar_image3232_minmax_destroy(&m->scaler);vmar_proto_calibration_destroy(m->cal);vmar_proto_model_destroy(m->model);free(m->factors);free(m);}
static vmar_image_status read_exact(FILE *f,vmar_image_model **out){
    if(!out)return VMAR_IMAGE_ERR_ARGUMENT;
    *out=NULL;
    if(!f)return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_status st=VMAR_IMAGE_ERR_INTEGRITY;vmar_image_model *m=calloc(1,sizeof(*m));double *expected=NULL;
    if(!m)return VMAR_IMAGE_ERR_ALLOC;
    m->scaler.struct_size=sizeof(m->scaler);m->policy.struct_size=sizeof(m->policy);
    vmar_wire w=vw_init(f);if(!vw_magic(&w,"VMARIM01",8))goto done;
    uint64_t side=vw_read_u(&w),rep=vw_read_u(&w),d=vw_read_u(&w);size_t dim=0;
    if(w.failed||side>UINT32_MAX||rep<1||rep>VMAR_IMAGE_REP_NATURAL_RGB112||vmar_image_multi_feature_dim((uint32_t)side,(vmar_image_representation)rep,&dim)||d!=dim||!d)goto done;
    m->side=(uint32_t)side;m->rep=(vmar_image_representation)rep;m->scaler.feature_dim=dim;
    if(!vw_read_s(&w,m->weights,sizeof(m->weights))||!vw_read_s(&w,m->provenance,sizeof(m->provenance))||!vw_read_s(&w,m->scaler.source_schema,sizeof(m->scaler.source_schema))||!vw_read_s(&w,m->schema,sizeof(m->schema)))goto done;
    m->policy.temperature=vw_read_d(&w);m->policy.score_quantile=vw_read_d(&w);m->policy.margin_quantile=vw_read_d(&w);m->policy.radius_quantile=vw_read_d(&w);m->policy.lambda=vw_read_d(&w);
    uint64_t min=vw_read_u(&w),cautious=vw_read_u(&w);m->identity=vw_read_u(&w);if(w.failed||min>SIZE_MAX||cautious>1)goto done;m->policy.min_correct=(size_t)min;m->policy.allow_cautious=(unsigned char)cautious;
    m->scaler.minima=malloc(dim*sizeof(double));m->scaler.maxima=malloc(dim*sizeof(double));m->factors=malloc(dim*sizeof(double));expected=malloc(dim*sizeof(double));
    if(!m->scaler.minima||!m->scaler.maxima||!m->factors||!expected){st=VMAR_IMAGE_ERR_ALLOC;goto done;}
    for(size_t i=0;i<dim;i++){m->scaler.minima[i]=vw_read_d(&w);m->scaler.maxima[i]=vw_read_d(&w);m->factors[i]=vw_read_d(&w);if(w.failed)goto done;}
    if(!vw_check(&w)||vmar_proto_snapshot_read(f,&m->model,&m->cal))goto done;
    uint64_t id;char schema[96];if(verify(m->side,m->rep,m->weights,&m->policy,&m->scaler,m->model,m->cal,m->factors,expected,schema,&id)||id!=m->identity||strcmp(schema,m->schema))goto done;
    st=VMAR_IMAGE_OK;
done: free(expected);if(st)vmar_image_model_destroy(m);else *out=m;return st;
}
vmar_image_status vmar_image_model_load(const char *path,vmar_image_model **out){
    if(!out)return VMAR_IMAGE_ERR_ARGUMENT;
    *out=NULL;if(!path)return VMAR_IMAGE_ERR_ARGUMENT;
    FILE *f=fopen(path,"rb");if(!f)return VMAR_IMAGE_ERR_IO;
    vmar_image_status st=read_exact(f,out);
    if(!st&&(fgetc(f)!=EOF||ferror(f)))st=VMAR_IMAGE_ERR_INTEGRITY;
    if(fclose(f)!=0&&!st)st=VMAR_IMAGE_ERR_IO;
    if(st){vmar_image_model_destroy(*out);*out=NULL;}return st;
}
vmar_image_status vmar_image_model_describe(const vmar_image_model *m,vmar_image_model_description *out){if(!m||!out||out->struct_size!=sizeof(*out))return VMAR_IMAGE_ERR_ARGUMENT;*out=(vmar_image_model_description){sizeof(*out),m->side,m->rep,m->weights,m->factors,m->provenance,m->policy,&m->scaler,m->model,m->cal,m->identity};return VMAR_IMAGE_OK;}
vmar_image_status vmar_image_model_save_loaded(const char *path,const vmar_image_model *m){if(!m)return VMAR_IMAGE_ERR_ARGUMENT;return save_exact(path,m->side,m->rep,m->weights,&m->policy,&m->scaler,m->model,m->cal,m->provenance,m->factors);}
vmar_image_status vmar_image_model_save_lambda(const char *path,const vmar_image_model *m,double lambda,const char *provenance){
    if(!m||!provenance||!*provenance||!isfinite(lambda)||lambda<0)return VMAR_IMAGE_ERR_ARGUMENT;
    if(!m->cal)return VMAR_IMAGE_ERR_STATE;
    vmar_image_policy policy=m->policy;policy.lambda=lambda;
    return save_exact(path,m->side,m->rep,m->weights,&policy,&m->scaler,m->model,m->cal,provenance,m->factors);
}

vmar_image_status vmar_image_model_transform(const vmar_image_model *m,const vmar_image_multires_view *image,double *out,size_t cap){
    if(!m||!image||!out)return VMAR_IMAGE_ERR_ARGUMENT;
    if(image->side!=m->side)return VMAR_IMAGE_ERR_DIMENSION;
    size_t d=m->scaler.feature_dim;
    if(cap<d)return VMAR_IMAGE_ERR_CAPACITY;
    double *x=malloc(d*sizeof(double));if(!x)return VMAR_IMAGE_ERR_ALLOC;
    vmar_image_status st=vmar_image_multi_extract(image,m->rep,x,d);if(!st)st=vmar_image3232_minmax_apply(&m->scaler,x,1,d,x,d,d);
    if(!st)for(size_t i=0;i<d;i++){x[i]*=m->factors[i];if(!isfinite(x[i])){st=VMAR_IMAGE_ERR_NUMERIC;break;}}
    if(!st)memcpy(out,x,d*sizeof(double));
    free(x);return st;
}
vmar_image_status vmar_image_model_decide_lambda(const vmar_image_model *m,const vmar_image_multires_view *image,double lambda,vmar_proto_decision *out){
    if(!m||!image||!out||out->struct_size!=sizeof(*out))return VMAR_IMAGE_ERR_ARGUMENT;
    if(!m->cal)return VMAR_IMAGE_ERR_STATE;
    if(!isfinite(lambda)||lambda<0)return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_policy policy=m->policy;policy.lambda=lambda;
    size_t d=m->scaler.feature_dim;double *x=malloc(d*sizeof(double));if(!x)return VMAR_IMAGE_ERR_ALLOC;vmar_image_status st=vmar_image_model_transform(m,image,x,d);
    if(!st){vmar_proto_matrix_view q={sizeof(q),x,1,d,d,m->schema};if(vmar_image_policy_decide(&policy,m->model,m->cal,&q,out))st=VMAR_IMAGE_ERR_STATE;}
    free(x);return st;
}

vmar_image_status vmar_image_model_decide(const vmar_image_model *m,const vmar_image_multires_view *image,vmar_proto_decision *out){
    if(!m)return VMAR_IMAGE_ERR_ARGUMENT;
    return vmar_image_model_decide_lambda(m,image,m->policy.lambda,out);
}

vmar_image_status vmar_image_incremental_begin(const vmar_image_model *m,const uint64_t *train,const uint64_t *reserved,size_t count,vmar_proto_incremental_state **out){
    if(!out)return VMAR_IMAGE_ERR_ARGUMENT;
    *out=NULL;if(!m)return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_proto_incremental_init i={sizeof(i),m->model,train,reserved,count};
    return vmar_proto_incremental_from_model(&i,out)?VMAR_IMAGE_ERR_STATE:VMAR_IMAGE_OK;
}
static int compatible(const vmar_image_model *m,const vmar_proto_incremental_state *s,vmar_proto_incremental_description *d){
    vmar_proto_description base={.struct_size=sizeof(base)};
    return m&&s&&!vmar_proto_model_describe(m->model,&base)&&!vmar_proto_incremental_describe(s,d)&&d->feature_dim==base.feature_dim&&d->class_count==base.class_count&&d->temperature==base.temperature&&!strcmp(d->schema_id,base.schema_id)&&!memcmp(d->class_ids,base.class_ids,d->class_count*sizeof(uint32_t));
}
vmar_image_status vmar_image_incremental_update(const vmar_image_model *m,const vmar_proto_incremental_state *s,const vmar_image_multires_view *images,const uint32_t *labels,const uint64_t *origins,size_t count,uint64_t event,vmar_proto_incremental_state **out,vmar_proto_incremental_receipt *receipt){
    if(!out)return VMAR_IMAGE_ERR_ARGUMENT;
    *out=NULL;if(!images||!labels||!origins||!count||!receipt)return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_proto_incremental_description d={.struct_size=sizeof(d)};if(!compatible(m,s,&d))return VMAR_IMAGE_ERR_STATE;
    if(count>SIZE_MAX/sizeof(double)/d.feature_dim)return VMAR_IMAGE_ERR_CAPACITY;
    double *x=malloc(count*d.feature_dim*sizeof(double));if(!x)return VMAR_IMAGE_ERR_ALLOC;
    vmar_image_status st=VMAR_IMAGE_OK;for(size_t i=0;i<count;i++){st=vmar_image_model_transform(m,&images[i],x+i*d.feature_dim,d.feature_dim);if(st)break;}
    if(!st){vmar_proto_dataset_view data={sizeof(data),x,labels,count,d.feature_dim,d.feature_dim,d.schema_id};vmar_proto_incremental_batch b={sizeof(b),data,origins,event};if(vmar_proto_incremental_update_new(s,&b,out,receipt))st=VMAR_IMAGE_ERR_STATE;}
    free(x);return st;
}
vmar_image_status vmar_image_incremental_recalibrate(const vmar_image_model *m,const vmar_proto_incremental_state *s,const vmar_proto_partition_view *train,const vmar_proto_partition_view *cal,vmar_proto_revision_calibration **out){
    if(!out)return VMAR_IMAGE_ERR_ARGUMENT;
    *out=NULL;vmar_proto_incremental_description d={.struct_size=sizeof(d)};vmar_proto_calibration_config cfg={.struct_size=sizeof(cfg)};
    if(!compatible(m,s,&d)||vmar_image_policy_calibration(&m->policy,&cfg))return VMAR_IMAGE_ERR_STATE;
    return vmar_proto_incremental_recalibrate_new(s,train,cal,&cfg,out)?VMAR_IMAGE_ERR_STATE:VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_checkpoint_save(const char *path,const vmar_image_model *m,const vmar_proto_incremental_state *s,const vmar_proto_revision_calibration *c,const char *provenance){
    vmar_proto_incremental_description d={.struct_size=sizeof(d)};if(!compatible(m,s,&d))return VMAR_IMAGE_ERR_STATE;
    vmar_proto_model *p=NULL;vmar_proto_calibration *k=NULL;if(vmar_proto_incremental_project(s,c,&p,&k))return VMAR_IMAGE_ERR_STATE;
    char *tmp=NULL;FILE *f=vw_open_atomic(path,&tmp);vmar_image_status st=VMAR_IMAGE_ERR_IO;
    if(f){vmar_wire w=vw_init(f);vw_put(&w,"VMARIE01",8);vw_finish(&w);
        st=w.failed?VMAR_IMAGE_ERR_IO:write_exact(f,m->side,m->rep,m->weights,&m->policy,&m->scaler,p,k,provenance,m->factors);
        if(!st&&vmar_proto_checkpoint_write(f,s,c))st=VMAR_IMAGE_ERR_STATE;
        if(!vw_close_atomic(f,tmp,path,!st)&&!st)st=VMAR_IMAGE_ERR_IO;
    }
    vmar_proto_model_destroy(p);vmar_proto_calibration_destroy(k);return st;
}
vmar_image_status vmar_image_checkpoint_load(const char *path,vmar_image_model **out,vmar_proto_incremental_state **s,vmar_proto_revision_calibration **c){
    if(!out||!s||!c)return VMAR_IMAGE_ERR_ARGUMENT;
    *out=NULL;*s=NULL;*c=NULL;if(!path)return VMAR_IMAGE_ERR_ARGUMENT;
    FILE *f=fopen(path,"rb");if(!f)return VMAR_IMAGE_ERR_IO;
    vmar_wire w=vw_init(f);vmar_image_status st=VMAR_IMAGE_ERR_INTEGRITY;
    vmar_proto_model *p=NULL;vmar_proto_calibration *k=NULL;uint64_t id=0;
    if(vw_magic(&w,"VMARIE01",8)&&vw_check(&w)&&!read_exact(f,out)&&!vmar_proto_checkpoint_read(f,s,c)&&fgetc(f)==EOF&&!ferror(f)&&!vmar_proto_incremental_project(*s,*c,&p,&k)&&!vmar_proto_snapshot_identity(p,k,&id)&&id==(*out)->identity)st=VMAR_IMAGE_OK;
    if(fclose(f)!=0&&!st)st=VMAR_IMAGE_ERR_IO;
    vmar_proto_model_destroy(p);vmar_proto_calibration_destroy(k);
    if(st){vmar_image_model_destroy(*out);vmar_proto_incremental_destroy(*s);vmar_proto_revision_calibration_destroy(*c);*out=NULL;*s=NULL;*c=NULL;}return st;
}

vmar_image_status vmar_image_incremental_export(const char *path,const vmar_image_model *m,const vmar_proto_incremental_state *s,const vmar_proto_revision_calibration *c,const char *provenance){
    vmar_proto_incremental_description d={.struct_size=sizeof(d)};if(!compatible(m,s,&d))return VMAR_IMAGE_ERR_STATE;
    vmar_proto_model *p=NULL;vmar_proto_calibration *k=NULL;if(vmar_proto_incremental_project(s,c,&p,&k))return VMAR_IMAGE_ERR_STATE;
    vmar_image_status st=save_exact(path,m->side,m->rep,m->weights,&m->policy,&m->scaler,p,k,provenance,m->factors);
    vmar_proto_model_destroy(p);vmar_proto_calibration_destroy(k);return st;
}
