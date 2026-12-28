#include "vmar_image/boundary.h"
vmar_image_boundary_status vmar_image_boundary_from_explanation(const vmar_image_class_explanation *rows,
    size_t n,const vmar_image_explanation *explanation,vmar_image_boundary_class_row *scratch,
    size_t capacity,vmar_image_boundary_evidence *out) {
    if(!rows || !explanation || !scratch || !out ||
       explanation->struct_size!=sizeof(*explanation) ||
       explanation->class_count!=n || capacity<n || !n || explanation->calibrated>1)
        return VMAR_IMAGE_BOUNDARY_INVALID;
    for(size_t i=0;i<n;i++) {
        scratch[i].class_id=rows[i].class_id;
        scratch[i].distance=rows[i].distance;
        scratch[i].score=rows[i].score;
    }
    return vmar_image_boundary_evidence_build(scratch,n,explanation->predicted_class_id,
                             explanation->calibrated,out);
}

vmar_image_status vmar_image_model_boundary_decide(const vmar_image_model *model,
 const vmar_image_multires_view *image,const vmar_image_boundary_policy *policy,
 vmar_image_class_explanation *rows,vmar_image_boundary_class_row *scratch,size_t capacity,
 vmar_image_boundary_evidence *evidence,vmar_image_boundary_result *result) {
    if(!model||!image||!policy||!rows||!scratch||!evidence||!result||
       evidence->struct_size!=sizeof(*evidence)) return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_explanation ex={.struct_size=sizeof(ex)};
    vmar_image_status st=vmar_image_model_explain(model,image,rows,capacity,&ex);
    if(st!=VMAR_IMAGE_OK)return st;
    vmar_image_boundary_evidence e={.struct_size=sizeof(e)};
    if(vmar_image_boundary_from_explanation(rows,ex.class_count,&ex,scratch,capacity,&e)!=VMAR_IMAGE_BOUNDARY_OK)
        return VMAR_IMAGE_ERR_STATE;
    double radius=0;
    if(ex.calibrated) {
        vmar_image_model_description d={.struct_size=sizeof(d)};
        vmar_proto_description p={.struct_size=sizeof(p)};
        vmar_proto_calibration_description c={.struct_size=sizeof(c)};
        if(vmar_image_model_describe(model,&d)||!d.calibration||
           vmar_proto_model_describe(d.prototypes,&p)||
           vmar_proto_calibration_describe(d.calibration,&c)||
           p.class_count!=c.class_count)return VMAR_IMAGE_ERR_STATE;
        size_t i=0;
        while(i<p.class_count && p.class_ids[i]!=e.nearest_id)i++;
        if(i==p.class_count)return VMAR_IMAGE_ERR_STATE;
        radius=c.class_radii[i];
    }
    vmar_image_boundary_result r;
    vmar_image_boundary_status bs=vmar_image_boundary_decide(&e,radius,policy,&r);
    if(bs!=VMAR_IMAGE_BOUNDARY_OK)
        return bs==VMAR_IMAGE_BOUNDARY_NUMERIC?VMAR_IMAGE_ERR_NUMERIC:VMAR_IMAGE_ERR_ARGUMENT;
    *evidence=e;*result=r;return VMAR_IMAGE_OK;
}
