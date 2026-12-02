#include "vmar_image/png_multi.h"
#include "vmar_image/png3232.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

/* Preserve IMG-F2 32x32 transport bounds; allow larger bounded PNGs for 128. */
#define SMALL_INPUT (4u*1024u*1024u)
#define LARGE_INPUT (32u*1024u*1024u)
#define SMALL_IDAT (2u*1024u*1024u)
#define LARGE_IDAT (16u*1024u*1024u)

static int valid_side(uint32_t s) {return s==16u || s==32u || s==128u;}
static uint32_t be32(const unsigned char *p) {
    return ((uint32_t)p[0]<<24u)|((uint32_t)p[1]<<16u)|
           ((uint32_t)p[2]<<8u)|p[3];
}
static int named(const unsigned char *p,const char *name) {
    return memcmp(p,name,4)==0;
}
static unsigned char paeth(unsigned char a,unsigned char b,unsigned char c) {
    int p=(int)a+(int)b-(int)c;
    int da=abs(p-(int)a),db=abs(p-(int)b),dc=abs(p-(int)c);
    return da<=db && da<=dc?a:db<=dc?b:c;
}

vmar_image_status vmar_image_multi_png_decode(
    const unsigned char *png,size_t png_bytes,uint32_t side,
    double *out,size_t capacity) {
    static const unsigned char signature[8]={137,80,78,71,13,10,26,10};
    unsigned char palette[768]={0},transparency[256]={0};
    unsigned char *idat=NULL,*raw=NULL,*recon=NULL;
    double *converted=NULL;
    size_t pos=8,idat_size=0,palette_count=0,transparency_count=0;
    size_t nbytes=0,stride=0,bpp=0,plane=(size_t)side*(size_t)side;
    size_t input_limit=side==32u?SMALL_INPUT:LARGE_INPUT;
    size_t idat_limit=side==32u?SMALL_IDAT:LARGE_IDAT;
    int saw_ihdr=0,saw_idat=0,saw_iend=0,after_idat=0,trns_gray=-1;
    int trns_rgb[3]={-1,-1,-1};
    unsigned int color_type=0;
    vmar_image_status status=VMAR_IMAGE_ERR_FORMAT;

    if(!png || !out)return VMAR_IMAGE_ERR_ARGUMENT;
    if(!valid_side(side))return VMAR_IMAGE_ERR_DIMENSION;
    if(capacity<3u*plane)return VMAR_IMAGE_ERR_CAPACITY;
    /* The IMG-F2 transport is frozen and independently audited in R. */
    if(side==32u)return vmar_image3232_png_decode(png,png_bytes,out,capacity);
    if(png_bytes<8u || png_bytes>input_limit || memcmp(png,signature,8u))
        return VMAR_IMAGE_ERR_FORMAT;

    while(pos+12u<=png_bytes) {
        size_t chunk_size=be32(png+pos);
        if(chunk_size>png_bytes-pos-12u)goto done;
        const unsigned char *type=png+pos+4u,*data=png+pos+8u;
        uLong crc=crc32(0L,Z_NULL,0);
        crc=crc32(crc,type,4);
        crc=crc32(crc,data,(uInt)chunk_size);
        if((uint32_t)crc!=be32(data+chunk_size)) {
            status=VMAR_IMAGE_ERR_INTEGRITY;goto done;
        }
        if(!saw_ihdr && !named(type,"IHDR"))goto done;
        if(named(type,"IHDR")) {
            if(saw_ihdr || chunk_size!=13u || be32(data)!=side || be32(data+4u)!=side) {
                status=VMAR_IMAGE_ERR_DIMENSION;goto done;
            }
            saw_ihdr=1;color_type=data[9];
            if(data[8]!=8 || data[10]!=0 || data[11]!=0 || data[12]!=0) {
                status=VMAR_IMAGE_ERR_UNSUPPORTED;goto done;
            }
            switch(color_type) {
                case 0:bpp=1u;break;
                case 2:bpp=3u;break;
                case 3:bpp=1u;break;
                case 4:bpp=2u;break;
                case 6:bpp=4u;break;
                default:status=VMAR_IMAGE_ERR_UNSUPPORTED;goto done;
            }
            stride=(size_t)side*bpp;
            nbytes=(size_t)side*(stride+1u);
            raw=malloc(nbytes);
            recon=malloc(plane*bpp);
            converted=malloc(3u*plane*sizeof(double));
            if(!raw || !recon || !converted) {
                status=VMAR_IMAGE_ERR_ALLOC;goto done;
            }
        } else if(named(type,"PLTE")) {
            if(saw_idat || palette_count || !chunk_size || chunk_size>768u || chunk_size%3u)
                goto done;
            palette_count=chunk_size/3u;
            memcpy(palette,data,chunk_size);
        } else if(named(type,"tRNS")) {
            if(saw_idat || transparency_count || trns_gray>=0 || trns_rgb[0]>=0)
                goto done;
            if(color_type==3 && palette_count && chunk_size<=palette_count && chunk_size) {
                transparency_count=chunk_size;
                memcpy(transparency,data,chunk_size);
            } else if(color_type==0 && chunk_size==2u && data[0]==0) {
                trns_gray=data[1];
            } else if(color_type==2 && chunk_size==6u &&
                      data[0]==0 && data[2]==0 && data[4]==0) {
                for(size_t c=0;c<3;++c)trns_rgb[c]=data[2u*c+1u];
            } else goto done;
        } else if(named(type,"IDAT")) {
            if(after_idat || (color_type==3 && !palette_count) ||
               chunk_size>idat_limit-idat_size)goto done;
            saw_idat=1;
            if(chunk_size) {
                unsigned char *more=realloc(idat,idat_size+chunk_size);
                if(!more) {status=VMAR_IMAGE_ERR_ALLOC;goto done;}
                idat=more;
                memcpy(idat+idat_size,data,chunk_size);
                idat_size+=chunk_size;
            }
        } else if(named(type,"IEND")) {
            if(chunk_size!=0 || !saw_idat || pos+12u!=png_bytes)goto done;
            saw_iend=1;break;
        } else if(!(type[0]&0x20u)) {
            status=VMAR_IMAGE_ERR_UNSUPPORTED;goto done;
        }
        if(saw_idat && !named(type,"IDAT"))after_idat=1;
        pos+=chunk_size+12u;
    }
    if(!saw_ihdr || !saw_iend || !idat_size)goto done;
    {
        uLongf out_bytes=(uLongf)nbytes;
        if(uncompress(raw,&out_bytes,idat,(uLong)idat_size)!=Z_OK || out_bytes!=nbytes) {
            status=VMAR_IMAGE_ERR_INTEGRITY;goto done;
        }
    }
    for(size_t row=0;row<side;++row) {
        const unsigned char *src=raw+row*(stride+1u)+1u;
        unsigned char *dst=recon+row*stride;
        unsigned char filter=raw[row*(stride+1u)];
        if(filter>4)goto done;
        for(size_t j=0;j<stride;++j) {
            unsigned char left=j>=bpp?dst[j-bpp]:0;
            unsigned char above=row?recon[(row-1u)*stride+j]:0;
            unsigned char corner=row && j>=bpp?recon[(row-1u)*stride+j-bpp]:0;
            unsigned char predictor=0;
            switch(filter) {
                case 1:predictor=left;break;
                case 2:predictor=above;break;
                case 3:predictor=(unsigned char)(((unsigned int)left+above)/2u);break;
                case 4:predictor=paeth(left,above,corner);break;
                default:break;
            }
            dst[j]=(unsigned char)(src[j]+predictor);
        }
    }
    for(size_t row=0;row<side;++row)for(size_t col=0;col<side;++col) {
        const unsigned char *p=recon+(row*(size_t)side+col)*bpp;
        unsigned char rgb[3]={0},alpha=255;
        switch(color_type) {
            case 0:
                rgb[0]=rgb[1]=rgb[2]=p[0];
                if(trns_gray>=0 && p[0]==trns_gray)alpha=0;
                break;
            case 2:
                rgb[0]=p[0];rgb[1]=p[1];rgb[2]=p[2];
                if(trns_rgb[0]>=0 && p[0]==trns_rgb[0] &&
                   p[1]==trns_rgb[1] && p[2]==trns_rgb[2])alpha=0;
                break;
            case 3:
                if(p[0]>=palette_count)goto done;
                for(size_t c=0;c<3;++c)rgb[c]=palette[3u*p[0]+c];
                if(p[0]<transparency_count)alpha=transparency[p[0]];
                break;
            case 4:
                rgb[0]=rgb[1]=rgb[2]=p[0];alpha=p[1];break;
            case 6:
                rgb[0]=p[0];rgb[1]=p[1];rgb[2]=p[2];alpha=p[3];break;
            default:goto done;
        }
        double a=(double)alpha/255.0;
        for(size_t c=0;c<3;++c) {
            double value=(double)rgb[c]/255.0;
            converted[c*plane+col*(size_t)side+row]=value*a+1.0*(1.0-a);
        }
    }
    memcpy(out,converted,3u*plane*sizeof(double));
    status=VMAR_IMAGE_OK;
done:
    free(converted);free(recon);free(raw);free(idat);
    return status;
}

vmar_image_status vmar_image_multi_png_read(
    const char *path,uint32_t side,double *out,size_t capacity) {
    if(!path || !out)return VMAR_IMAGE_ERR_ARGUMENT;
    if(!valid_side(side))return VMAR_IMAGE_ERR_DIMENSION;
    if(capacity<(size_t)side*side*3u)return VMAR_IMAGE_ERR_CAPACITY;
    if(side==32u)return vmar_image3232_png_read(path,out,capacity);
    FILE *file=fopen(path,"rb");
    if(!file)return VMAR_IMAGE_ERR_IO;
    long length;
    size_t limit=side==32u?SMALL_INPUT:LARGE_INPUT;
    if(fseek(file,0,SEEK_END)!=0 || (length=ftell(file))<0 ||
       (unsigned long)length>limit || fseek(file,0,SEEK_SET)!=0) {
        fclose(file);return VMAR_IMAGE_ERR_IO;
    }
    unsigned char *bytes=malloc(length?(size_t)length:1u);
    if(!bytes) {fclose(file);return VMAR_IMAGE_ERR_ALLOC;}
    size_t read_count=fread(bytes,1,(size_t)length,file);
    int closed=fclose(file);
    if(read_count!=(size_t)length || closed!=0) {
        free(bytes);return VMAR_IMAGE_ERR_IO;
    }
    vmar_image_status status=vmar_image_multi_png_decode(
        bytes,(size_t)length,side,out,capacity);
    free(bytes);
    return status;
}
