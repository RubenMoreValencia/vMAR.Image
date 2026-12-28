#include "vmar_image/boundary.h"
/* Flat R .C ABI. ids, distances and scores have length k; scalar arguments
 * are pointers. policy = [accept_radius,reject_radius,min_separation,max_ratio].
 * result = [action,state,candidate,accepted,cautious,has_q], q returned separately. */
void vmar_image_boundary_r_decide(const int *k,const int *ids,const double *dist,const double *scores,
 const int *candidate,const int *calibrated,const double *radius,const double *policy,
 const int *cautious,int *result,double *q,int *status) {
    *status=VMAR_IMAGE_BOUNDARY_INVALID;
    if(!k||*k<1||*k>4096||!ids||!dist||!scores||!candidate||*candidate<1||
       !calibrated||*calibrated<0||*calibrated>1||!radius||!policy||!cautious||
       *cautious<0||*cautious>1||!result||!q)return;
    /* Bounded R bridge stack allocation. */
    vmar_image_boundary_class_row rows[4096];
    for(int i=0;i<*k;i++){if(ids[i]<1)return;rows[i]=(vmar_image_boundary_class_row){(uint32_t)ids[i],dist[i],scores[i]};}
    vmar_image_boundary_evidence e={.struct_size=sizeof(e)};
    vmar_image_boundary_status st=vmar_image_boundary_evidence_build(rows,(size_t)*k,(uint32_t)*candidate,(unsigned char)*calibrated,&e);
    if(st){*status=st;return;}
    vmar_image_boundary_policy p={policy[0],policy[1],policy[2],policy[3],(unsigned char)*cautious};
    vmar_image_boundary_result r;
    st=vmar_image_boundary_decide(&e,*radius,&p,&r);*status=st;if(st)return;
    if(r.candidate>2147483647u||r.accepted>2147483647u){*status=VMAR_IMAGE_BOUNDARY_INVALID;return;}
    result[0]=r.action;result[1]=r.state;result[2]=(int)r.candidate;
    result[3]=(int)r.accepted;result[4]=r.cautious;result[5]=r.has_normalized_distance;
    *q=r.normalized_distance;
}
