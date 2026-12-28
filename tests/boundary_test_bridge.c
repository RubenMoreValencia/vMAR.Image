#include "vmar_image/boundary.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    vmar_image_class_explanation rows[2]={{.class_id=9,.distance=2,.score=.3},
                                          {.class_id=4,.distance=1,.score=.7}};
    vmar_image_explanation x={.struct_size=sizeof(x),.class_count=2,.predicted_class_id=4,.calibrated=1};
    vmar_image_boundary_class_row scratch[2]; vmar_image_boundary_evidence e={.struct_size=sizeof(e)};
    assert(vmar_image_boundary_from_explanation(rows,2,&x,scratch,2,&e)==VMAR_IMAGE_BOUNDARY_OK);
    assert(e.nearest_id==4 && e.second_id==9 && e.calibrated && e.ratio==.5);
    assert(vmar_image_boundary_from_explanation(rows,2,&x,scratch,1,&e)==VMAR_IMAGE_BOUNDARY_INVALID);
    puts("B01 Image bridge fixture PASS");
}
