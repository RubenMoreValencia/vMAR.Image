#include "vmar_image/boundary.h"
#include <stdio.h>
int main(void) {
 vmar_image_boundary_class_row rows[]={{1,.5,.7},{2,2,.3}};
 vmar_image_boundary_evidence e={.struct_size=sizeof(e)};
 vmar_image_boundary_policy p;
 vmar_image_boundary_result r;
 if(vmar_image_boundary_policy_preset("b09_2",&p)!=VMAR_IMAGE_BOUNDARY_OK ||
    vmar_image_boundary_evidence_build(rows,2,1,1,&e)!=VMAR_IMAGE_BOUNDARY_OK ||
    vmar_image_boundary_decide(&e,1,&p,&r)!=VMAR_IMAGE_BOUNDARY_OK)return 1;
 printf("candidate=%u action=%d state=%d accepted=%u\n",r.candidate,r.action,r.state,r.accepted);
 return r.action==VMAR_IMAGE_BOUNDARY_ACCEPT?0:1;
}
