#include "vmar_image/multires.h"
#include "vmar_image/png_multi.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t assertions=0;
#define CHECK(condition) do {++assertions;if(!(condition)) {\
  fprintf(stderr,"IMG-F4 contract FAIL line %d: %s\n",__LINE__,#condition);\
  return 1;}}while(0)
static int close_enough(double x,double y,double tolerance) {
    return isfinite(x) && fabs(x-y)<=tolerance;
}
static void fill_pattern(double *pixels,size_t side,double r,double g,double b) {
    size_t plane=side*side;
    for(size_t y=0;y<side;++y)for(size_t x=0;x<side;++x) {
        int object=y>=side/4 && y<3u*side/4 && x>=side/4 && x<3u*side/4;
        double rgb[3]={object?r:1.0,object?g:1.0,object?b:1.0};
        for(size_t c=0;c<3;++c)pixels[c*plane+x*side+y]=rgb[c];
    }
}
static int check_dimensions(void) {
    const size_t dims16[]={768,33,12,801,813};
    const size_t dims128[]={49152,22,10,0,0,48,192,3072,3094,272};
    const size_t dims32[]={3072,22,10,3094,3104};
    size_t dim=999;
    for(unsigned i=0;i<5;++i) {
        CHECK(vmar_image_multi_feature_dim(16,(vmar_image_representation)(i+1),&dim)==VMAR_IMAGE_OK);
        CHECK(dim==dims16[i]);
        CHECK(vmar_image_multi_schema_id(16,(vmar_image_representation)(i+1))!=NULL);
        CHECK(vmar_image_multi_feature_dim(32,(vmar_image_representation)(i+1),&dim)==VMAR_IMAGE_OK);
        CHECK(dim==dims32[i]);
        CHECK(!strcmp(vmar_image_multi_schema_id(32,(vmar_image_representation)(i+1)),
             vmar_image3232_schema_id((vmar_image3232_representation)(i+1))));
    }
    for(unsigned i=0;i<10;++i) {
        if(i==3 || i==4) {
            CHECK(!vmar_image_multi_schema_id(128,(vmar_image_representation)(i+1)));
            CHECK(vmar_image_multi_feature_dim(128,(vmar_image_representation)(i+1),&dim)==VMAR_IMAGE_ERR_UNSUPPORTED);
        } else {
            CHECK(vmar_image_multi_feature_dim(128,(vmar_image_representation)(i+1),&dim)==VMAR_IMAGE_OK);
            CHECK(dim==dims128[i]);
            CHECK(vmar_image_multi_schema_id(128,(vmar_image_representation)(i+1))!=NULL);
        }
    }
    CHECK(vmar_image_multi_feature_dim(8,VMAR_IMAGE_REP_COLOR,&dim)==VMAR_IMAGE_ERR_DIMENSION);
    CHECK(vmar_image_multi_feature_dim(16,VMAR_IMAGE_REP_BLOCKS4,&dim)==VMAR_IMAGE_ERR_UNSUPPORTED);
    CHECK(vmar_image_multi_feature_dim(32,VMAR_IMAGE_REP_BLOCKS8,&dim)==VMAR_IMAGE_ERR_UNSUPPORTED);
    CHECK(vmar_image_multi_feature_dim(128,VMAR_IMAGE_REP_COLOR,NULL)==VMAR_IMAGE_ERR_ARGUMENT);
    CHECK(vmar_image_multi_schema_id(96,VMAR_IMAGE_REP_COLOR)==NULL);
    return 0;
}
static int check_sixteen(void) {
    double pixels[768],interleaved[768],color[33],spatial[12],mixed[813],sentinel[813];
    fill_pattern(pixels,16,.8,.1,.2);
    vmar_image_multires_view view={sizeof(view),pixels,768,16,
        VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_COLOR,color,33)==VMAR_IMAGE_OK);
    CHECK(close_enough(color[0],.8,1e-14));
    CHECK(close_enough(color[1],.1,1e-14));
    CHECK(close_enough(color[2],.2,1e-14));
    CHECK(close_enough(color[24],.8,1e-14));
    CHECK(close_enough(color[27],.8,1e-14));
    CHECK(close_enough(color[21],1,1e-14));
    CHECK(close_enough(color[22],0,1e-14));
    CHECK(close_enough(color[32],.25,1e-14));
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_SPATIAL,spatial,12)==VMAR_IMAGE_OK);
    CHECK(close_enough(spatial[0],.25,1e-14));
    CHECK(close_enough(spatial[1],.53125,1e-14));
    CHECK(close_enough(spatial[2],.53125,1e-14));
    CHECK(close_enough(spatial[5],1,1e-14));
    CHECK(close_enough(spatial[6],1,1e-14));
    CHECK(close_enough(spatial[7],1,1e-14));
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_MIXED,mixed,813)==VMAR_IMAGE_OK);
    for(size_t row=0;row<16;++row)for(size_t col=0;col<16;++col)
        for(size_t channel=0;channel<3;++channel)
            interleaved[(row*16u+col)*3u+channel]=pixels[channel*256u+col*16u+row];
    vmar_image_multires_view hwc={sizeof(hwc),interleaved,768,16,
        VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR};
    CHECK(vmar_image_multi_extract(&hwc,VMAR_IMAGE_REP_MIXED,sentinel,813)==VMAR_IMAGE_OK);
    for(size_t i=0;i<813;++i)CHECK(close_enough(sentinel[i],mixed[i],1e-14));
    for(size_t i=0;i<33;++i)CHECK(close_enough(mixed[768+i],color[i],1e-15));
    for(size_t i=0;i<12;++i)CHECK(close_enough(mixed[801+i],spatial[i],1e-15));
    for(size_t i=0;i<813;++i)sentinel[i]=-44;
    view.pixel_count=767;
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_MIXED,sentinel,813)==VMAR_IMAGE_ERR_DIMENSION);
    view.pixel_count=768;
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_MIXED,sentinel,812)==VMAR_IMAGE_ERR_CAPACITY);
    for(size_t i=0;i<813;++i)CHECK(sentinel[i]==-44);
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_PIXELS,pixels,768)==VMAR_IMAGE_ERR_ARGUMENT);
    for(size_t i=0;i<768;++i)pixels[i]=1;
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_SPATIAL,sentinel,813)==VMAR_IMAGE_ERR_STATE);
    CHECK(sentinel[0]==-44);
    pixels[0]=0.2;
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_COLOR,sentinel,813)==VMAR_IMAGE_ERR_STATE);
    CHECK(sentinel[0]==-44);
    return 0;
}
static int check_onehundredtwentyeight(void) {
    double *pixels=malloc(49152u*sizeof(double));
    double *raw=malloc(49152u*sizeof(double));
    CHECK(pixels && raw);
    fill_pattern(pixels,128,.8,.1,.2);
    vmar_image_multires_view view={sizeof(view),pixels,49152,128,
        VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    double color[22],spatial[10],blocks[48],downsample[3072],mixed[272];
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_COLOR,color,22)==VMAR_IMAGE_OK);
    CHECK(close_enough(color[0],.95,1e-13));
    CHECK(close_enough(color[1],.775,1e-13));
    CHECK(close_enough(color[2],.8,1e-13));
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_SPATIAL,spatial,10)==VMAR_IMAGE_OK);
    CHECK(close_enough(spatial[0],.25,1e-14));
    CHECK(close_enough(spatial[1],.50390625,1e-14));
    CHECK(close_enough(spatial[2],.50390625,1e-14));
    CHECK(close_enough(spatial[3],.5,1e-14));
    CHECK(close_enough(spatial[4],.5,1e-14));
    CHECK(close_enough(spatial[5],1,1e-14));
    CHECK(close_enough(spatial[9],1,1e-14));
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_BLOCKS4,blocks,48)==VMAR_IMAGE_OK);
    CHECK(close_enough(blocks[0],1,1e-14));
    CHECK(close_enough(blocks[15],.8,2e-13));
    CHECK(close_enough(blocks[16],.1,2e-13));
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_DOWNSAMPLE32,downsample,3072)==VMAR_IMAGE_OK);
    CHECK(close_enough(downsample[0],1,1e-14));
    CHECK(close_enough(downsample[16u*32u+16u],.8,1e-14));
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_MIXED_MULTISCALE,mixed,272)==VMAR_IMAGE_OK);
    for(size_t i=0;i<22;++i)CHECK(close_enough(mixed[i],color[i],1e-14));
    for(size_t i=0;i<10;++i)CHECK(close_enough(mixed[22u+i],spatial[i],1e-14));
    for(size_t i=0;i<48;++i)CHECK(close_enough(mixed[32u+i],blocks[i],1e-14));
    double *interleaved=malloc(49152u*sizeof(double));
    CHECK(interleaved);
    for(size_t row=0;row<128;++row)for(size_t col=0;col<128;++col)
        for(size_t channel=0;channel<3;++channel)
            interleaved[(row*128u+col)*3u+channel]=
                pixels[channel*16384u+col*128u+row];
    vmar_image_multires_view hwc={sizeof(hwc),interleaved,49152,128,
        VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR};
    double mixed_hwc[272];
    CHECK(vmar_image_multi_extract(&hwc,VMAR_IMAGE_REP_MIXED_MULTISCALE,mixed_hwc,272)==VMAR_IMAGE_OK);
    for(size_t i=0;i<272;++i)CHECK(close_enough(mixed[i],mixed_hwc[i],1e-13));
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_PIXELS,raw,49152)==VMAR_IMAGE_OK);
    for(size_t i=0;i<49152;++i)CHECK(raw[i]==pixels[i]);
    pixels[0]=NAN;
    raw[0]=-22;
    CHECK(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_PIXELS,raw,49152)==VMAR_IMAGE_ERR_NUMERIC);
    CHECK(raw[0]==-22);
    free(interleaved);free(raw);free(pixels);
    return 0;
}
static int check_thirtytwo_proxy(void) {
    double pixels[3072],native[3104],legacy[3104];
    fill_pattern(pixels,32,.7,.3,.5);
    vmar_image_multires_view mv={sizeof(mv),pixels,3072,32,
        VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    vmar_image3232_view lv={sizeof(lv),pixels,3072,
        VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    CHECK(vmar_image_multi_extract(&mv,VMAR_IMAGE_REP_MIXED,native,3104)==VMAR_IMAGE_OK);
    CHECK(vmar_image3232_extract(&lv,VMAR_IMAGE3232_MIXED,legacy,3104)==VMAR_IMAGE_OK);
    CHECK(!memcmp(native,legacy,sizeof(native)));
    return 0;
}
int main(void) {
    if(check_dimensions() || check_sixteen() ||
       check_onehundredtwentyeight() || check_thirtytwo_proxy())return 1;
    printf("IMG-F4 multires native feature contracts PASS: assertions=%zu sizes=16,32,128\n",assertions);
    return 0;
}
