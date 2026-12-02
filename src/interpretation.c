#include "vmar_image/interpretation.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

vmar_image_status vmar_image_model_explain(const vmar_image_model *model,
    const vmar_image_multires_view *image, vmar_image_class_explanation *rows,
    size_t capacity, vmar_image_explanation *result){
    if(!model||!image||!rows||!result||result->struct_size!=sizeof(*result))return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_model_description d={.struct_size=sizeof(d)};
    vmar_proto_description p={.struct_size=sizeof(p)};
    if(vmar_image_model_describe(model,&d)||vmar_proto_model_describe(d.prototypes,&p))return VMAR_IMAGE_ERR_STATE;
    size_t D=p.feature_dim,K=p.class_count,need=0;
    if(capacity<K)return VMAR_IMAGE_ERR_CAPACITY;
    if(vmar_proto_workspace_required(d.prototypes,1,&need))return VMAR_IMAGE_ERR_STATE;
    if(D>SIZE_MAX/sizeof(double)||K>SIZE_MAX/sizeof(vmar_image_class_explanation)||need>SIZE_MAX/sizeof(double))return VMAR_IMAGE_ERR_CAPACITY;
    double *x=malloc(D*sizeof(double)),*work=malloc(need*sizeof(double)),*dist=malloc(K*sizeof(double)),*scores=malloc(K*sizeof(double)),*norm=malloc(K*sizeof(double));
    vmar_image_class_explanation *tmp=calloc(K,sizeof(*tmp));
    vmar_image_status st=VMAR_IMAGE_ERR_ALLOC;
    if(!x||!work||!dist||!scores||!norm||!tmp)goto done;
    st=vmar_image_model_transform(model,image,x,D);if(st)goto done;
    vmar_image_explanation answer={.struct_size=sizeof(answer),.class_count=K,.calibrated=d.calibration!=NULL};
    vmar_proto_matrix_view q={sizeof(q),x,1,D,D,p.schema_id};
    vmar_proto_output_view out={sizeof(out),dist,scores,norm,&answer.predicted_class_id,&answer.tie,K,1};
    if(vmar_proto_predict_batch(d.prototypes,&q,&out,work,need)){st=VMAR_IMAGE_ERR_NUMERIC;goto done;}
    size_t groups=d.representation==VMAR_IMAGE_REP_NATURAL64?4u:d.representation==VMAR_IMAGE_REP_NATURAL_RGB112?5u:0u;
    for(size_t k=0;k<K;k++){
        tmp[k].class_id=p.class_ids[k];tmp[k].distance=dist[k];tmp[k].score=norm[k];tmp[k].family_count=groups;
        for(size_t j=0;j<D;j++){double diff=x[j]-p.centroids[k*D+j],sq=diff*diff;tmp[k].squared_distance+=sq;if(groups)tmp[k].family_squared_distance[j<64?j%4:4]+=sq;}
        if(!isfinite(tmp[k].squared_distance)){st=VMAR_IMAGE_ERR_NUMERIC;goto done;}
    }
    answer.decision.struct_size=sizeof(answer.decision);
    if(answer.calibrated){st=vmar_image_model_decide(model,image,&answer.decision);if(st)goto done;}
    memcpy(rows,tmp,K*sizeof(*tmp));*result=answer;st=VMAR_IMAGE_OK;
 done:free(x);free(work);free(dist);free(scores);free(norm);free(tmp);return st;
}
vmar_image_status vmar_image_explanation_separation(const vmar_image_class_explanation *rows,size_t n,uint32_t first,uint32_t second,vmar_image_separation *out){
    if(!rows||!n||first==second||!out||out->struct_size!=sizeof(*out))return VMAR_IMAGE_ERR_ARGUMENT;
    const vmar_image_class_explanation *a=NULL,*b=NULL;
    for(size_t i=0;i<n;i++){if(rows[i].class_id==first){if(a)return VMAR_IMAGE_ERR_STATE;a=&rows[i];}if(rows[i].class_id==second){if(b)return VMAR_IMAGE_ERR_STATE;b=&rows[i];}}
    if(!a||!b||a->family_count!=b->family_count||a->family_count>5)return VMAR_IMAGE_ERR_STATE;
    vmar_image_separation r={.struct_size=sizeof(r),.family_count=a->family_count,.first_class=first,.second_class=second,.squared_difference=b->squared_distance-a->squared_distance};
    if(!isfinite(r.squared_difference)||a->squared_distance<0||b->squared_distance<0)return VMAR_IMAGE_ERR_NUMERIC;
    for(size_t i=0;i<r.family_count;i++){r.family_difference[i]=b->family_squared_distance[i]-a->family_squared_distance[i];if(!isfinite(r.family_difference[i])||a->family_squared_distance[i]<0||b->family_squared_distance[i]<0)return VMAR_IMAGE_ERR_NUMERIC;}
    *out=r;return VMAR_IMAGE_OK;
}
