#include "vmar_image/stream.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) {fprintf(stderr,"failed %d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(void) {
    unsigned char rgb[]={255,0,0,0,255,0};double out[16*16*3];
    vmar_image_view8 v={sizeof(v),rgb,2,1,6,6,VMAR_IMAGE_RGB8};
    CHECK(vmar_image_resize_rgb8(&v,16,VMAR_IMAGE_LETTERBOX,out,768)==0);
    CHECK(out[0]==0 && out[(4*16)*3]==1);
    CHECK(vmar_image_resize_rgb8(&v,16,VMAR_IMAGE_STRETCH,out,768)==0);
    CHECK(out[0]==1 && out[1]==0 && out[15*3+1]==1);
    v.color=VMAR_IMAGE_BGR8;
    CHECK(vmar_image_resize_rgb8(&v,16,VMAR_IMAGE_STRETCH,out,768)==0);
    CHECK(out[2]==1);
    v.byte_capacity=5;
    CHECK(vmar_image_resize_rgb8(&v,16,VMAR_IMAGE_STRETCH,out,768)==VMAR_IMAGE_ERR_CAPACITY);
    double storage[4],f[]={0,1},change;int reset;
    vmar_image_temporal t;
    CHECK(vmar_image_temporal_init(&t,2,1,3,storage,4)==0);
    CHECK(vmar_image_temporal_step(&t,f,2,0,&change,&reset)==0 && reset);
    f[0]=1;f[1]=0;
    CHECK(vmar_image_temporal_step(&t,f,2,1,&change,&reset)==0 && !reset && change==1);
    CHECK(fabs(t.ema[0]-(1-exp(-1)))<1e-12);
    CHECK(vmar_image_temporal_step(&t,f,2,1,&change,&reset)==VMAR_IMAGE_ERR_ARGUMENT);
    CHECK(vmar_image_temporal_step(&t,f,2,5,&change,&reset)==0 && reset && change==0);
    vmar_image_temporal_reset(&t);
    CHECK(vmar_image_temporal_step(&t,f,2,0,&change,&reset)==0 && reset);
    double pixels[32*32*3]={0},features[224];size_t done=0;
    vmar_image_multires_view views[2]={{sizeof(views[0]),pixels,3072,32,2},{sizeof(views[0]),pixels,3072,32,2}};
    CHECK(vmar_image_multi_extract_batch(views,2,VMAR_IMAGE_REP_NATURAL_RGB112,features,112,224,&done)==0 && done==2);
    CHECK(vmar_image_multi_extract_batch(views,2,VMAR_IMAGE_REP_NATURAL_RGB112,features,112,223,&done)==VMAR_IMAGE_ERR_CAPACITY && done==0);
    return 0;
}
