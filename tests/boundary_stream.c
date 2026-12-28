#include "vmar_image/stream.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void) {
 unsigned char rgb[]={255,0,0,0,255,0,0,0,255,255,255,255};
 vmar_image_view8 view={sizeof(view),rgb,2,2,6,12,VMAR_IMAGE_RGB8};
 double out[16*16*3];
 assert(!vmar_image_resize_rgb8(&view,16,VMAR_IMAGE_STRETCH,out,16*16*3));
 assert(out[0]==1 && out[1]==0 && out[2]==0);
 view.byte_capacity=3;
 assert(vmar_image_resize_rgb8(&view,16,VMAR_IMAGE_STRETCH,out,16*16*3)==VMAR_IMAGE_ERR_CAPACITY);
 double store[4],a[]={1,2},b[]={3,4},change;int reset;
 vmar_image_temporal t={0};
 assert(!vmar_image_temporal_init(&t,2,1,3,store,4));
 assert(!vmar_image_temporal_step(&t,a,2,0,&change,&reset) && reset && change==0);
 assert(!vmar_image_temporal_step(&t,b,2,1,&change,&reset) && !reset && change==2);
 assert(fabs(t.ema[0]-(1+2*(1-exp(-1))))<1e-12);
 assert(vmar_image_temporal_step(&t,b,2,1,&change,&reset)==VMAR_IMAGE_ERR_ARGUMENT);
 assert(!vmar_image_temporal_step(&t,a,2,5,&change,&reset) && reset);
 puts("Visual stream PASS");return 0;
}
