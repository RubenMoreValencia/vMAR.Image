#include "vmar_image/boundary_adtr.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
 vmar_adtr_trajectory *t=NULL;
 assert(vmar_adtr_trajectory_create(&t)==VMAR_ADTR_OK);
 vmar_image_boundary_result r={.action=VMAR_IMAGE_BOUNDARY_DEFER,
    .state=VMAR_IMAGE_BOUNDARY_AMBIGUOUS,.candidate=1};
 assert(vmar_image_boundary_adtr_append(t,"e1","p","run",NULL,0,&r,0,"m","p","s")==VMAR_ADTR_OK);
 r.action=VMAR_IMAGE_BOUNDARY_ACCEPT;r.state=VMAR_IMAGE_BOUNDARY_SUPPORTED;r.accepted=1;
 assert(vmar_image_boundary_adtr_append(t,"e2","p","run","e1",1,&r,1,"m","p","s")==VMAR_ADTR_OK);
 int precedes=0;
 assert(vmar_adtr_trajectory_precedes(t,"e1","e2",&precedes)==VMAR_ADTR_OK && precedes);
 assert(vmar_image_boundary_adtr_append(t,"e2","p","run","e1",1,&r,1,"m","p","s")!=VMAR_ADTR_OK);
 vmar_adtr_trajectory_release(t);puts("Boundary ADTR PASS");return 0;
}
