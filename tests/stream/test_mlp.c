#include "image_mlp.h"
#include <stdio.h>
#include <math.h>
#define CHECK(x) do { if(!(x)) {fprintf(stderr,"failed %d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(void) {
    size_t widths[]={2,1}; int act[]={3}; double p[]={2,3,1};
    vmar_image_mlp *m=vmar_image_mlp_open(widths,2,act,p,3);
    CHECK(m); double x[]={1,2,3,4},out[2]={0};size_t done=0;
    CHECK(vmar_image_mlp_project(m,x,4,2,2,out,2,1,&done)==0);
    CHECK(done==2 && fabs(out[0]-9)<1e-12 && fabs(out[1]-19)<1e-12);
    CHECK(vmar_image_mlp_project(m,x,3,2,2,out,2,1,&done)==VMAR_IMAGE_ERR_CAPACITY);
    CHECK(!vmar_image_mlp_open(widths,2,act,p,2));
    vmar_image_mlp_close(m);return 0;
}
