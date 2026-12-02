#include "vmar_image/features3232.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PIX 3072u
#define TEST(check) do {++assertions; if (!(check)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #check); return 1; \
}} while (0)
#define NEAR(a,b) (fabs((a)-(b)) <= 1e-12)

static int assertions = 0;

static void uniform(double *pixels, double value) {
    for (size_t i = 0; i < PIX; ++i) pixels[i] = value;
}

int main(void) {
    double pixels[PIX], output[3104], compare[3104];
    const vmar_image3232_representation reps[] = {
        VMAR_IMAGE3232_PIXELS_RAW, VMAR_IMAGE3232_COLOR_SUMMARY,
        VMAR_IMAGE3232_SPATIAL_SUMMARY, VMAR_IMAGE3232_PIXELS_COLOR,
        VMAR_IMAGE3232_MIXED
    };
    const size_t dims[] = {3072,22,10,3094,3104};
    for (size_t j = 0; j < 5; ++j) {
        size_t dim = 0;
        TEST(vmar_image3232_feature_dim(reps[j],&dim) == VMAR_IMAGE_OK);
        TEST(dim == dims[j]);
        TEST(vmar_image3232_schema_id(reps[j]) != NULL);
        TEST(strlen(vmar_image3232_schema_id(reps[j])) < 96);
    }
    TEST(vmar_image3232_feature_dim((vmar_image3232_representation)88,NULL)
         == VMAR_IMAGE_ERR_ARGUMENT);
    TEST(vmar_image3232_schema_id((vmar_image3232_representation)88) == NULL);

    uniform(pixels,1.0);
    vmar_image3232_view image = {sizeof(image),pixels,PIX,
                                 VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    TEST(vmar_image3232_extract(&image,VMAR_IMAGE3232_COLOR_SUMMARY,output,22)
         == VMAR_IMAGE_OK);
    for (size_t j=0;j<3;++j) {
        TEST(NEAR(output[j],1.0));
        TEST(NEAR(output[3+j],0.0));
        TEST(NEAR(output[6+j],1.0));
        TEST(NEAR(output[9+j],1.0));
        TEST(NEAR(output[12+j],0.0));
        TEST(NEAR(output[19+j],1.0/3.0));
    }
    TEST(NEAR(output[18],1.0));
    TEST(vmar_image3232_extract(&image,VMAR_IMAGE3232_SPATIAL_SUMMARY,output,10)
         == VMAR_IMAGE_OK);
    for (size_t j=0;j<10;++j) TEST(output[j]==0.0);

    uniform(pixels,0.0);
    TEST(vmar_image3232_extract(&image,VMAR_IMAGE3232_SPATIAL_SUMMARY,output,10)
         == VMAR_IMAGE_OK);
    TEST(NEAR(output[0],16.5/32.0));
    TEST(NEAR(output[1],16.5/32.0));
    TEST(NEAR(output[2],1.0));
    for (size_t j=3;j<=6;++j) TEST(NEAR(output[j],1.0));
    TEST(NEAR(output[9],124.0/1024.0));

    uniform(pixels,1.0);
    pixels[0]=0.0; pixels[1024]=0.0; pixels[2048]=0.0;
    TEST(vmar_image3232_extract(&image,VMAR_IMAGE3232_SPATIAL_SUMMARY,output,10)
         == VMAR_IMAGE_OK);
    TEST(NEAR(output[0],1.0/32.0));
    TEST(NEAR(output[1],1.0/32.0));
    TEST(NEAR(output[2],1.0/1024.0));
    TEST(NEAR(output[3],1.0/256.0));
    TEST(NEAR(output[4],0.0));
    TEST(NEAR(output[5],0.0));
    TEST(NEAR(output[6],0.0));
    TEST(NEAR(output[7],0.0));
    TEST(NEAR(output[8],0.0));
    TEST(NEAR(output[9],1.0/1024.0));

    /* Equivalent planes/interleaved image must yield all five same features. */
    double planar[PIX], interleaved[PIX];
    for (size_t y=0;y<32;++y) for(size_t x=0;x<32;++x) {
        double rgb[3]={(double)y/31.0,(double)x/31.0,(double)(y+x)/62.0};
        for(size_t c=0;c<3;++c){
            planar[c*1024+x*32+y]=rgb[c];
            interleaved[(y*32+x)*3+c]=rgb[c];
        }
    }
    vmar_image3232_view rview={sizeof(rview),planar,PIX,
                                VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    vmar_image3232_view hview={sizeof(hview),interleaved,PIX,
                                VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR};
    for(size_t j=0;j<5;++j) {
        TEST(vmar_image3232_extract(&rview,reps[j],output,dims[j])==VMAR_IMAGE_OK);
        TEST(vmar_image3232_extract(&hview,reps[j],compare,dims[j])==VMAR_IMAGE_OK);
        for(size_t i=0;i<dims[j];++i) TEST(NEAR(output[i],compare[i]));
    }

    /* Byte conversion verifies standard PNG-decoder RGB transport order. */
    unsigned char rgb8[PIX]; double converted[PIX];
    for (size_t i=0;i<PIX;++i) rgb8[i]=(unsigned char)(i%256);
    TEST(vmar_image3232_rgb8_to_rplanar(rgb8,PIX,converted,PIX)==VMAR_IMAGE_OK);
    TEST(NEAR(converted[0],(double)rgb8[0]/255.0));
    TEST(NEAR(converted[1024],(double)rgb8[1]/255.0));
    TEST(NEAR(converted[1],(double)rgb8[96]/255.0));

    /* A failing second row cannot partially overwrite any output row. */
    double two[PIX*2],batch_out[22*2];
    memcpy(two,planar,sizeof(planar));memcpy(two+PIX,planar,sizeof(planar));
    for(size_t j=0;j<44;++j)batch_out[j]=1234.0;
    two[PIX+5]=NAN;
    vmar_image3232_batch_view batch={sizeof(batch),two,2,PIX,PIX*2,
                                      VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    TEST(vmar_image3232_extract_batch(&batch,VMAR_IMAGE3232_COLOR_SUMMARY,
                                     batch_out,22,44)==VMAR_IMAGE_ERR_NUMERIC);
    for(size_t j=0;j<44;++j)TEST(batch_out[j]==1234.0);
    two[PIX+5]=planar[5];
    TEST(vmar_image3232_extract_batch(&batch,VMAR_IMAGE3232_COLOR_SUMMARY,
                                     batch_out,22,44)==VMAR_IMAGE_OK);
    for(size_t j=0;j<22;++j)TEST(NEAR(batch_out[j],batch_out[22+j]));
    TEST(vmar_image3232_extract_batch(&batch,VMAR_IMAGE3232_COLOR_SUMMARY,
                                     batch_out,22,43)==VMAR_IMAGE_ERR_CAPACITY);

    output[0]=1234.0;
    planar[0]=INFINITY;
    TEST(vmar_image3232_extract(&rview,VMAR_IMAGE3232_PIXELS_RAW,
                                output,3072)==VMAR_IMAGE_ERR_NUMERIC);
    TEST(output[0]==1234.0);
    planar[0]=0.5;
    rview.pixel_count=PIX-1;
    TEST(vmar_image3232_extract(&rview,VMAR_IMAGE3232_PIXELS_RAW,
                                output,3072)==VMAR_IMAGE_ERR_DIMENSION);
    rview.pixel_count=PIX;
    rview.layout=(vmar_image3232_layout)99;
    TEST(vmar_image3232_extract(&rview,VMAR_IMAGE3232_PIXELS_RAW,
                                output,3072)==VMAR_IMAGE_ERR_LAYOUT);
    TEST(vmar_image3232_extract(&image,VMAR_IMAGE3232_COLOR_SUMMARY,
                                (double*)image.pixels,22)==VMAR_IMAGE_ERR_ARGUMENT);
    printf("IMG-F1 C23 feature contract PASS: assertions=%d\n",assertions);
    return 0;
}
