/* Installed CLI: load a single image snapshot, never fit or recalibrate. */
#include "vmar_image/interpretation.h"
#include "vmar_image/png_multi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <math.h>
#include <errno.h>
/* Read-only explanation of the native Euclidean geometry. No fitting. */
static int explain(const vmar_image_model *m,const vmar_image_model_description *d,const vmar_proto_description *p,const char *path){
    size_t n=(size_t)d->side*d->side*3,D=p->feature_dim,K=p->class_count;
    double *pixels=malloc(n*sizeof(double));vmar_image_class_explanation *rows=calloc(K,sizeof(*rows));int ret=1;
    if(!pixels||!rows)goto done;
    if(vmar_image_multi_png_read(path,d->side,pixels,n))goto done;
    vmar_image_multires_view view={sizeof(view),pixels,n,d->side,VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    vmar_image_explanation e={.struct_size=sizeof(e)};if(vmar_image_model_explain(m,&view,rows,K,&e))goto done;
    static const char *names[]={"intensity","variability","horizontal","vertical","rgb"};
    printf("O5 EXPLAIN side=%u dim=%zu predicted=%u calibrated=%d tie=%u\n",d->side,D,e.predicted_class_id,(int)e.calibrated,(unsigned)e.tie);
    for(size_t k=0;k<K;k++){
        const vmar_image_class_explanation *r=&rows[k];double total=r->squared_distance;
        printf("O5 CLASS class=%u distance=%.17g score=%.17g squared_distance=%.17g\n",r->class_id,r->distance,r->score,total);
        for(size_t g=0;g<r->family_count;g++)printf("O5 FAMILY class=%u family=%s squared_distance=%.17g fraction=%.17g\n",r->class_id,names[g],r->family_squared_distance[g],total>0?r->family_squared_distance[g]/total:0.);
    }
    for(size_t a=0;a<K;a++)for(size_t b=a+1;b<K;b++){
        vmar_image_separation sep={.struct_size=sizeof(sep)};
        if(vmar_image_explanation_separation(rows,K,rows[a].class_id,rows[b].class_id,&sep))goto done;
        printf("O5 SEPARATION first=%u second=%u squared_difference=%.17g\n",sep.first_class,sep.second_class,sep.squared_difference);
        for(size_t g=0;g<sep.family_count;g++)printf("O5 SEPARATION_FAMILY first=%u second=%u family=%s difference=%.17g\n",sep.first_class,sep.second_class,names[g],sep.family_difference[g]);
    }
    if(e.calibrated){const vmar_proto_decision *r=&e.decision;printf("O5 EXPLAIN_DECISION predicted=%u decision=%d reason=%d score=%.17g margin=%.17g distance=%.17g radius=%.17g lambda=%.17g\n",r->predicted_class_id,r->kind,r->reason,r->best_score,r->margin,r->winning_distance,r->winning_radius,d->policy.lambda);}
    ret=0;
 done:free(pixels);free(rows);if(ret)fprintf(stderr,"O5 explain: invalid query or native prediction failed\n");return ret;
}
static void detail(const vmar_image_model_description *d,const vmar_proto_description *p){
    for(size_t j=0;j<p->feature_dim;j++)printf("O5 FEATURE index=%zu min=%.17g max=%.17g weight=%.17g\n",j,d->scaler->minima[j],d->scaler->maxima[j],d->weight_factors[j]);
    for(size_t k=0;k<p->class_count;k++)for(size_t j=0;j<p->feature_dim;j++)printf("O5 CENTROID class=%u index=%zu value=%.17g\n",p->class_ids[k],j,p->centroids[k*p->feature_dim+j]);
}
int main(int argc,char **argv){
    if(argc<3||(!strcmp(argv[1],"save-lambda")&&argc!=6)||(!strcmp(argv[1],"decide-lambda")&&argc<5)||(!strcmp(argv[1],"explain")&&argc!=4)||(!strcmp(argv[1],"detail")&&argc!=3)||(!strcmp(argv[1],"inspect")&&argc!=3)||(!strcmp(argv[1],"decide")&&argc<4)||(!strcmp(argv[1],"copy")&&argc!=4)||(strcmp(argv[1],"inspect")&&strcmp(argv[1],"decide")&&strcmp(argv[1],"copy")&&strcmp(argv[1],"explain")&&strcmp(argv[1],"detail")&&strcmp(argv[1],"decide-lambda")&&strcmp(argv[1],"save-lambda"))){fprintf(stderr,"usage: %s inspect snapshot | decide snapshot png [png ...] | decide-lambda snapshot lambda png [png ...] | save-lambda snapshot lambda new_snapshot provenance | copy snapshot new_snapshot | detail snapshot | explain snapshot png\n",argv[0]);return 2;}
    vmar_image_model *m=NULL;vmar_image_status st=vmar_image_model_load(argv[2],&m);
    if(st){fprintf(stderr,"O5 load: %s\n",vmar_image_status_string(st));return 1;}
    vmar_image_model_description d={.struct_size=sizeof(d)};vmar_proto_description p={.struct_size=sizeof(p)};
    if(vmar_image_model_describe(m,&d)||vmar_proto_model_describe(d.prototypes,&p)){vmar_image_model_destroy(m);return 1;}
    if(!strcmp(argv[1],"explain")){int r=explain(m,&d,&p,argv[3]);vmar_image_model_destroy(m);return r;}
    if(!strcmp(argv[1],"detail")){detail(&d,&p);vmar_image_model_destroy(m);return 0;}
    if(!strcmp(argv[1],"save-lambda")){
        char *end=NULL;errno=0;double lambda=strtod(argv[3],&end);
        if(errno||end==argv[3]||*end||!isfinite(lambda)||lambda<0){vmar_image_model_destroy(m);return 2;}
        st=vmar_image_model_save_lambda(argv[4],m,lambda,argv[5]);if(st)fprintf(stderr,"O5 save-lambda: %s\n",vmar_image_status_string(st));
    }else if(!strcmp(argv[1],"copy")){
        st=vmar_image_model_save_loaded(argv[3],m);if(st)fprintf(stderr,"O5 copy: %s\n",vmar_image_status_string(st));
    }else if(!strcmp(argv[1],"inspect")){
        printf("O5 INSPECT side=%u rep=%u dim=%zu classes=%zu train=%zu calibrated=%d schema=%s weights=%s native_identity=%016" PRIx64 "\n",d.side,(unsigned)d.representation,p.feature_dim,p.class_count,p.trained_samples,d.calibration!=NULL,p.schema_id,d.weights,d.native_identity);
        printf("temperature=%.17g score_quantile=%.17g margin_quantile=%.17g radius_quantile=%.17g lambda=%.17g min_correct=%zu allow_cautious=%u\n",d.policy.temperature,d.policy.score_quantile,d.policy.margin_quantile,d.policy.radius_quantile,d.policy.lambda,d.policy.min_correct,d.policy.allow_cautious);
        printf("provenance=%s\n",d.provenance);
        for(size_t i=0;i<p.class_count;i++)printf("class=%u count=%zu\n",p.class_ids[i],p.class_counts[i]);
        if(d.calibration){vmar_proto_calibration_description c={.struct_size=sizeof(c)};if(vmar_proto_calibration_describe(d.calibration,&c)){vmar_image_model_destroy(m);return 1;}printf("score_floor=%.17g margin_floor=%.17g correct_cal=%zu cal=%zu\n",c.score_floor,c.margin_floor,c.correct_calibration_rows,c.calibration_rows);for(size_t i=0;i<c.class_count;i++)printf("class=%u radius=%.17g\n",p.class_ids[i],c.class_radii[i]);}
    }else{
        size_t n=(size_t)d.side*d.side*3;double *pixels=malloc(n*sizeof(double));if(!pixels){vmar_image_model_destroy(m);return 1;}
        int start=3;double lambda=d.policy.lambda;
        if(!strcmp(argv[1],"decide-lambda")){char *end=NULL;errno=0;lambda=strtod(argv[3],&end);if(errno||end==argv[3]||*end||!isfinite(lambda)||lambda<0){free(pixels);vmar_image_model_destroy(m);return 2;}start=4;}
        for(int i=start;i<argc;i++){
            vmar_proto_decision r={.struct_size=sizeof(r)};st=vmar_image_multi_png_read(argv[i],d.side,pixels,n);
            vmar_image_multires_view view={sizeof(view),pixels,n,d.side,VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};if(!st)st=vmar_image_model_decide_lambda(m,&view,lambda,&r);
            if(st){fprintf(stderr,"O5 decide: %s\n",vmar_image_status_string(st));break;}
            printf("O5 DECISION index=%d predicted=%u decision=%d reason=%d score=%.17g margin=%.17g distance=%.17g radius=%.17g\n",i-start,r.predicted_class_id,r.kind,r.reason,r.best_score,r.margin,r.winning_distance,r.winning_radius);
        }
        free(pixels);
    }
    vmar_image_model_destroy(m);return st?1:0;
}
