#include "image_adtr.h"
#include <math.h>
#include <stdio.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"failed %d: %s\n",__LINE__,#x);return 1;}} while(0)
int main(void) {
    vmar_image_audit *a=vmar_image_audit_open();CHECK(a);
    double v[]={3,4},norm=0;
    CHECK(vmar_image_audit_norm(v,2,&norm)==0 && fabs(norm-5)<1e-12);
    CHECK(vmar_image_audit_append(a,"r1","episode1","rgb2","normalized",0,v,2,NULL)==0);
    CHECK(vmar_image_audit_append(a,"r2","episode1","rgb2","normalized",1,v,2,"r1")==0);
    CHECK(vmar_image_audit_append(a,"r2","episode1","rgb2","normalized",1,v,2,"r1")!=0);
    CHECK(vmar_image_audit_append(a,"r3","episode1","rgb2","normalized",2,v,2,"missing")!=0);
    vmar_image_audit_close(a);return 0;
}
