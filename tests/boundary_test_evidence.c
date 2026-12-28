#include "vmar_image/boundary_evidence.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void) {
    vmar_image_boundary_class_row r[]={{3,4,0.1},{1,1,0.7},{2,2,0.2}};
    vmar_image_boundary_evidence e={.struct_size=sizeof(e)};
    assert(vmar_image_boundary_evidence_build(r,3,1,1,&e)==VMAR_IMAGE_BOUNDARY_OK);
    assert(e.nearest_id==1 && e.second_id==2 && e.separation==1 && e.ratio==0.5);
    assert(vmar_image_boundary_evidence_build(r,1,3,0,&e)==VMAR_IMAGE_BOUNDARY_OK && !e.has_second && !e.has_ratio);
    r[0].distance=0; r[1].distance=0;
    assert(vmar_image_boundary_evidence_build(r,3,3,0,&e)==VMAR_IMAGE_BOUNDARY_OK && e.nearest_id==1 && e.nearest_tied && !e.has_ratio);
    r[0].distance=NAN;
    assert(vmar_image_boundary_evidence_build(r,3,3,0,&e)==VMAR_IMAGE_BOUNDARY_NUMERIC && e.nearest_id==1);
    r[0].distance=4; r[0].class_id=1;
    assert(vmar_image_boundary_evidence_build(r,3,1,0,&e)==VMAR_IMAGE_BOUNDARY_DUPLICATE);
    r[0].class_id=3;
    assert(vmar_image_boundary_evidence_build(r,3,8,0,&e)==VMAR_IMAGE_BOUNDARY_NO_CANDIDATE);
    assert(vmar_image_boundary_evidence_build(r,0,1,0,&e)==VMAR_IMAGE_BOUNDARY_INVALID);
    puts("B01 evidence tests PASS");
}
