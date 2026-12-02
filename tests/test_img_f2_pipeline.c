#include "vmar_image/png3232.h"
#include "vmar_image/dataset3232.h"
#include "vmar_image/evaluation.h"
#include <zlib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned int assertions=0;
#define CHECK(x) do {++assertions;if(!(x)){fprintf(stderr,"IMG-F2 FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)

static size_t append_be32(unsigned char *b,size_t p,unsigned int v) {
    b[p++]=(unsigned char)(v>>24);b[p++]=(unsigned char)(v>>16);
    b[p++]=(unsigned char)(v>>8);b[p++]=(unsigned char)v;return p;
}
static size_t chunk(unsigned char *b,size_t p,const char *type,
                    const unsigned char *bytes,size_t n) {
    p=append_be32(b,p,(unsigned int)n);
    memcpy(b+p,type,4);p+=4;
    if(n) {memcpy(b+p,bytes,n);p+=n;}
    uLong crc=crc32(0L,Z_NULL,0);
    crc=crc32(crc,b+p-n-4,(uInt)(n+4));
    return append_be32(b,p,(unsigned int)crc);
}
static unsigned char paeth(unsigned char a,unsigned char b,unsigned char c) {
    int p=(int)a+(int)b-(int)c,da=abs(p-a),db=abs(p-b),dc=abs(p-c);
    return da<=db&&da<=dc?a:db<=dc?b:c;
}
/* All PNG filters, all supported color types, no external test fixtures. */
static size_t make_png(unsigned char *out,unsigned int color,int filter) {
    static const unsigned char sig[8]={137,80,78,71,13,10,26,10};
    unsigned char header[13]={0},plte[6]={10,20,30,220,230,240},trans[2]={128,255};
    unsigned char raw[32u*129u],unfiltered[4096u],compressed[16000];
    size_t channels=color==0||color==3?1:color==2?3:color==4?2:4;
    size_t rowlen=32u*channels;
    memset(unfiltered,0,sizeof(unfiltered));
    for(size_t y=0;y<32;++y) for(size_t x=0;x<32;++x) {
        size_t i=(y*32u+x)*channels;
        switch(color) {
            case 0:unfiltered[i]=(unsigned char)(30+x);break;
            case 2:unfiltered[i]=10;unfiltered[i+1]=60;unfiltered[i+2]=180;break;
            case 3:unfiltered[i]=(unsigned char)(x%2);break;
            case 4:unfiltered[i]=100;unfiltered[i+1]=128;break;
            case 6:unfiltered[i]=10;unfiltered[i+1]=60;
                unfiltered[i+2]=180;unfiltered[i+3]=128;break;
        }
    }
    for(size_t y=0;y<32;++y) {
        raw[y*(rowlen+1u)]=(unsigned char)filter;
        for(size_t i=0;i<rowlen;++i) {
            unsigned char v=unfiltered[y*rowlen+i];
            unsigned char a=i>=channels?unfiltered[y*rowlen+i-channels]:0;
            unsigned char b=y?unfiltered[(y-1u)*rowlen+i]:0;
            unsigned char c=y&&i>=channels?unfiltered[(y-1u)*rowlen+i-channels]:0;
            unsigned char predictor=filter==1?a:filter==2?b:filter==3?
                (unsigned char)(((unsigned int)a+b)/2u):filter==4?paeth(a,b,c):0;
            raw[y*(rowlen+1u)+i+1u]=(unsigned char)(v-predictor);
        }
    }
    uLongf compressed_len=sizeof(compressed);
    if(compress(compressed,&compressed_len,raw,(uLong)(32u*(rowlen+1u)))!=Z_OK)
        return 0;
    memcpy(out,sig,8);
    size_t p=8;
    append_be32(header,0,32);append_be32(header,4,32);
    header[8]=8;header[9]=(unsigned char)color;
    p=chunk(out,p,"IHDR",header,sizeof(header));
    if (color==3) {
        p=chunk(out,p,"PLTE",plte,sizeof(plte));
        p=chunk(out,p,"tRNS",trans,sizeof(trans));
    }
    p=chunk(out,p,"IDAT",compressed,(size_t)compressed_len);
    p=chunk(out,p,"IEND",NULL,0);
    return p;
}

int main(void) {
    unsigned char png[20000];
    double out[3072];
    const unsigned int types[]={0,2,3,4,6};
    for(size_t t=0;t<sizeof(types)/sizeof(types[0]);++t) for(int filter=0;filter<=4;++filter) {
        size_t n=make_png(png,types[t],filter);
        CHECK(n>0);
        for(size_t i=0;i<3072;++i)out[i]=-42.0;
        CHECK(vmar_image3232_png_decode(png,n,out,3072)==VMAR_IMAGE_OK);
        double expected=types[t]==0?30.0/255.0:
            types[t]==2?10.0/255.0:
            types[t]==3?(10.0/255.0)*(128.0/255.0)+1.0-128.0/255.0:
            types[t]==4?(100.0/255.0)*(128.0/255.0)+1.0-128.0/255.0:
            (10.0/255.0)*(128.0/255.0)+1.0-128.0/255.0;
        CHECK(fabs(out[0]-expected)<1e-14);
        CHECK(isfinite(out[3071]));
        CHECK(out[3071]>=0.0 && out[3071]<=1.0);
        /* Decoder cannot partially corrupt caller memory on CRC errors. */
        out[0]=42.0;
        png[n-6]^=1;
        CHECK(vmar_image3232_png_decode(png,n,out,3072)==VMAR_IMAGE_ERR_INTEGRITY);
        CHECK(out[0]==42.0);
    }
    CHECK(vmar_image3232_png_decode(png,7,out,3072)==VMAR_IMAGE_ERR_FORMAT);
    CHECK(vmar_image3232_png_decode(png,50,out,3072)==VMAR_IMAGE_ERR_INTEGRITY ||
          vmar_image3232_png_decode(png,50,out,3072)==VMAR_IMAGE_ERR_FORMAT);

    vmar_image3232_minmax mm={sizeof(mm),0,"",NULL,NULL};
    const double train[6]={1,100,3,100,5,100};
    double query[4]={2,200,0,-900};
    CHECK(vmar_image3232_minmax_fit(&mm,train,3,2,2,"img3232_test_v1")==VMAR_IMAGE_OK);
    CHECK(mm.minima[0]==1 && mm.maxima[0]==5);
    CHECK(mm.minima[1]==100 && mm.maxima[1]==100);
    char normalized_schema[96];
    CHECK(vmar_image3232_minmax_model_schema(&mm,normalized_schema,sizeof(normalized_schema))==VMAR_IMAGE_OK);
    CHECK(strstr(normalized_schema,"img3232_test_v1_mm_")==normalized_schema);
    CHECK(vmar_image3232_minmax_save(&mm,"img_f2_minmax_qa.txt")==VMAR_IMAGE_OK);
    vmar_image3232_minmax reloaded={sizeof(reloaded),0,"",NULL,NULL};
    CHECK(vmar_image3232_minmax_load(&reloaded,"img_f2_minmax_qa.txt","img3232_test_v1",2)==VMAR_IMAGE_OK);
    char schema_reloaded[96];
    CHECK(vmar_image3232_minmax_model_schema(&reloaded,schema_reloaded,sizeof(schema_reloaded))==VMAR_IMAGE_OK);
    CHECK(strcmp(schema_reloaded,normalized_schema)==0);
    vmar_image3232_minmax_destroy(&reloaded);
    CHECK(remove("img_f2_minmax_qa.txt")==0);
    CHECK(vmar_image3232_minmax_apply(&mm,query,2,2,query,2,4)==VMAR_IMAGE_OK);
    CHECK(fabs(query[0]-0.25)<1e-14);
    CHECK(query[1]==1.0 && query[2]==0.0 && query[3]==0.0);
    /* Reject NaN atomically. */
    double bad[2]={NAN,5},untouched[2]={123,456};
    CHECK(vmar_image3232_minmax_apply(&mm,bad,1,2,untouched,2,2)==VMAR_IMAGE_ERR_NUMERIC);
    CHECK(untouched[0]==123 && untouched[1]==456);
    vmar_image3232_minmax_destroy(&mm);
    CHECK(mm.minima==NULL && mm.maxima==NULL);

    const uint32_t catalog[2]={10,20};
    const uint32_t actual[4]={10,10,20,20};
    const uint32_t predicted[4]={10,20,20,20};
    size_t confusion[4]={0};
    vmar_image_evaluation m={sizeof(m),0,0,0};
    CHECK(vmar_image_evaluate(catalog,2,actual,predicted,4,confusion,4,&m)==VMAR_IMAGE_OK);
    CHECK(confusion[0]==1 && confusion[1]==1 && confusion[2]==0 && confusion[3]==2);
    CHECK(m.accuracy==0.75);
    CHECK(fabs(m.macro_f1-(2.0/3.0+0.8)/2.0)<1e-14);
    printf("IMG-F2 transport/minmax/evaluation PASS: assertions=%u\n",assertions);
    return 0;
}
