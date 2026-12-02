/* Contract fixtures and machine-readable output for independent oracles. */
#include "vmar_image/multires.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"O3 contract failure at line %d\n",__LINE__);return 1;}}while(0)
static double pixel(size_t s,size_t r,size_t c,size_t ch,int pattern) {
    if(pattern==0)return 1;
    if(pattern==1)return (double)c/(s-1);
    if(pattern==2)return (double)r/(s-1);
    if(pattern==3)return (double)((r+c)%2);
    if(pattern==4)return (double)((13*r+7*c+51*ch+3*r*c)%256)/255.0;
    return (double)(ch+1)/4;
}
int main(void) {
    puts("side,pattern,index,value");
    for(unsigned s=16;s<=128;s*=2) {
        if(s==64)continue;
        size_t n=(size_t)s*s*3,d=0;
        double *p=malloc(n*sizeof(double)),*h=malloc(n*sizeof(double));
        CHECK(p&&h);
        double x[112],y[112],z[64];
        vmar_image_multires_view a={sizeof(a),p,n,s,VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
        vmar_image_multires_view b={sizeof(b),h,n,s,VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR};
        CHECK(vmar_image_multi_feature_dim(s,VMAR_IMAGE_REP_NATURAL64,&d)==0&&d==64);
        CHECK(vmar_image_multi_feature_dim(s,VMAR_IMAGE_REP_NATURAL_RGB112,&d)==0&&d==112);
        CHECK(vmar_image_multi_schema_id(s,VMAR_IMAGE_REP_NATURAL64)!=NULL);
        CHECK(strcmp(vmar_image_multi_schema_id(s,VMAR_IMAGE_REP_NATURAL64),vmar_image_multi_schema_id(s,VMAR_IMAGE_REP_NATURAL_RGB112)));
        for(int t=0;t<6;++t) {
            for(size_t r=0;r<s;++r)for(size_t c=0;c<s;++c)for(size_t ch=0;ch<3;++ch) {
                double v=pixel(s,r,c,ch,t);p[ch*s*s+c*s+r]=v;h[(r*s+c)*3+ch]=v;
            }
            CHECK(vmar_image_multi_extract(&a,VMAR_IMAGE_REP_NATURAL_RGB112,x,112)==0);
            CHECK(vmar_image_multi_extract(&b,VMAR_IMAGE_REP_NATURAL_RGB112,y,112)==0);
            CHECK(vmar_image_multi_extract(&a,VMAR_IMAGE_REP_NATURAL64,z,64)==0);
            CHECK(memcmp(x,y,sizeof(x))==0 && memcmp(x,z,sizeof(z))==0);
            for(size_t j=0;j<112;++j) {CHECK(isfinite(x[j])&&x[j]>=-1e-14&&x[j]<=1+1e-14);printf("%u,%d,%zu,%.17g\n",s,t,j+1,x[j]);}
            for(size_t k=0;k<16;++k) {
                if(t==0||t==5)CHECK(x[4*k+1]==0&&x[4*k+2]==0&&x[4*k+3]==0);
                if(t==1)CHECK(fabs(x[4*k+2]-1.0/(s-1))<1e-14&&x[4*k+3]==0);
                if(t==2)CHECK(fabs(x[4*k+3]-1.0/(s-1))<1e-14&&x[4*k+2]==0);
                if(t==3)CHECK(x[4*k]==.5&&x[4*k+1]==.5&&x[4*k+2]==1&&x[4*k+3]==1);
            }
        }
        for(size_t i=0;i<112;++i)y[i]=-42;
        CHECK(vmar_image_multi_extract(&a,VMAR_IMAGE_REP_NATURAL_RGB112,y,111)==VMAR_IMAGE_ERR_CAPACITY);
        p[0]=NAN;CHECK(vmar_image_multi_extract(&a,VMAR_IMAGE_REP_NATURAL_RGB112,y,112)==VMAR_IMAGE_ERR_NUMERIC);
        p[0]=1;CHECK(vmar_image_multi_extract(&a,VMAR_IMAGE_REP_NATURAL64,p,64)==VMAR_IMAGE_ERR_ARGUMENT);
        for(size_t i=0;i<112;++i)CHECK(y[i]==-42);
        free(p);free(h);
    }
    fprintf(stderr,"O3 natural contracts PASS: 18 images, layouts, prefix, bounds, atomic failure\n");
    return 0;
}
