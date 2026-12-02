#include "vmar_image/png3232.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#define PNG_INPUT_LIMIT (4u * 1024u * 1024u)
#define PNG_IDAT_LIMIT (2u * 1024u * 1024u)
#define SIDE 32u
#define PLANE 1024u
#define RAW_LIMIT (SIDE * (1u + SIDE * 4u))

static uint32_t be32(const unsigned char *p) {
    return ((uint32_t)p[0] << 24u) | ((uint32_t)p[1] << 16u) |
           ((uint32_t)p[2] << 8u) | p[3];
}

static int is_type(const unsigned char *p, const char *type) {
    return memcmp(p, type, 4) == 0;
}

static unsigned char paeth(unsigned char a, unsigned char b, unsigned char c) {
    int p=(int)a+(int)b-(int)c, da=abs(p-(int)a), db=abs(p-(int)b), dc=abs(p-(int)c);
    return da<=db && da<=dc ? a : db<=dc ? b : c;
}

vmar_image_status vmar_image3232_png_decode(
    const unsigned char *png, size_t png_bytes,
    double *out_rplanar, size_t output_capacity_doubles) {
    static const unsigned char signature[8]={137,80,78,71,13,10,26,10};
    unsigned char palette[768]={0}, transparency[256]={0}, *idat=NULL;
    unsigned char raw[RAW_LIMIT], recon[4u*PLANE];
    double result[3u*PLANE];
    size_t pos=8, idat_size=0, palette_count=0, transparency_count=0;
    size_t nbytes=0, stride=0, bpp=0;
    int saw_ihdr=0, saw_iend=0, saw_idat=0, after_idat=0, trns_gray=-1;
    int trns_rgb[3]={-1,-1,-1};
    unsigned int color_type=0;
    vmar_image_status status=VMAR_IMAGE_ERR_FORMAT;

    if (!png || !out_rplanar) return VMAR_IMAGE_ERR_ARGUMENT;
    if (output_capacity_doubles < 3u*PLANE) return VMAR_IMAGE_ERR_CAPACITY;
    if (png_bytes < 8 || png_bytes > PNG_INPUT_LIMIT || memcmp(png,signature,8)!=0)
        return VMAR_IMAGE_ERR_FORMAT;
    idat=(unsigned char*)malloc(PNG_IDAT_LIMIT);
    if (!idat) return VMAR_IMAGE_ERR_ALLOC;

    while (pos+12u <= png_bytes) {
        size_t chunk_size=be32(png+pos);
        const unsigned char *type=png+pos+4u, *data=png+pos+8u;
        uLong crc;
        if (chunk_size > png_bytes-pos-12u) goto done;
        crc=crc32(0L,Z_NULL,0);
        crc=crc32(crc,type,4);
        crc=crc32(crc,data,(uInt)chunk_size);
        if ((uint32_t)crc != be32(data+chunk_size)) {
            status=VMAR_IMAGE_ERR_INTEGRITY;
            goto done;
        }
        if (!saw_ihdr && !is_type(type,"IHDR")) goto done;
        if (is_type(type,"IHDR")) {
            if (saw_ihdr || chunk_size!=13 || be32(data)!=SIDE || be32(data+4)!=SIDE)
                { status=VMAR_IMAGE_ERR_DIMENSION; goto done; }
            saw_ihdr=1;
            color_type=data[9];
            if (data[8]!=8 || data[10]!=0 || data[11]!=0 || data[12]!=0) {
                status=VMAR_IMAGE_ERR_UNSUPPORTED;goto done;
            }
            switch(color_type) {
                case 0: bpp=1;break;
                case 2: bpp=3;break;
                case 3: bpp=1;break;
                case 4: bpp=2;break;
                case 6: bpp=4;break;
                default: status=VMAR_IMAGE_ERR_UNSUPPORTED;goto done;
            }
            stride=SIDE*bpp;
            nbytes=SIDE*(stride+1u);
        } else if (is_type(type,"PLTE")) {
            if (saw_idat || palette_count || !chunk_size || chunk_size>768 || chunk_size%3)
                goto done;
            palette_count=chunk_size/3u;
            memcpy(palette,data,chunk_size);
        } else if (is_type(type,"tRNS")) {
            if (saw_idat || transparency_count || trns_gray>=0 || trns_rgb[0]>=0)
                goto done;
            if (color_type==3 && palette_count && chunk_size <= palette_count && chunk_size) {
                transparency_count=chunk_size;
                memcpy(transparency,data,chunk_size);
            } else if (color_type==0 && chunk_size==2 && data[0]==0) {
                trns_gray=data[1];
            } else if (color_type==2 && chunk_size==6 && data[0]==0 && data[2]==0 && data[4]==0) {
                for(size_t c=0;c<3;++c) trns_rgb[c]=data[2*c+1];
            } else goto done;
        } else if (is_type(type,"IDAT")) {
            if (after_idat || (color_type==3 && !palette_count) ||
                chunk_size > PNG_IDAT_LIMIT-idat_size) goto done;
            saw_idat=1;
            memcpy(idat+idat_size,data,chunk_size);
            idat_size+=chunk_size;
        } else if (is_type(type,"IEND")) {
            if (chunk_size!=0 || !saw_idat || pos+12u!=png_bytes) goto done;
            saw_iend=1;
            break;
        } else if (!(type[0]&0x20u)) {
            status=VMAR_IMAGE_ERR_UNSUPPORTED;goto done;
        }
        if (saw_idat && !is_type(type,"IDAT")) after_idat=1;
        pos+=chunk_size+12u;
    }
    if (!saw_ihdr || !saw_iend || !idat_size) goto done;
    {
        uLongf decompressed=nbytes;
        if (uncompress(raw,&decompressed,idat,(uLong)idat_size)!=Z_OK || decompressed!=nbytes)
            {status=VMAR_IMAGE_ERR_INTEGRITY;goto done;}
    }
    for (size_t y=0;y<SIDE;++y) {
        const unsigned char *line=raw+y*(stride+1u)+1u;
        unsigned char *dst=recon+y*stride;
        unsigned char filter=raw[y*(stride+1u)];
        if (filter>4) goto done;
        for (size_t i=0;i<stride;++i) {
            unsigned char left=i>=bpp?dst[i-bpp]:0;
            unsigned char above=y>0?recon[(y-1u)*stride+i]:0;
            unsigned char upperleft=y>0 && i>=bpp?recon[(y-1u)*stride+i-bpp]:0;
            unsigned char predictor=0;
            switch(filter) {
                case 1:predictor=left;break;
                case 2:predictor=above;break;
                case 3:predictor=(unsigned char)(((unsigned int)left+above)/2u);break;
                case 4:predictor=paeth(left,above,upperleft);break;
                default:break;
            }
            dst[i]=(unsigned char)(line[i]+predictor);
        }
    }
    for (size_t y=0;y<SIDE;++y) for (size_t x=0;x<SIDE;++x) {
        const unsigned char *p=recon+(y*SIDE+x)*bpp;
        unsigned char rgb[3]={0,0,0}, alpha=255;
        switch(color_type) {
            case 0:
                rgb[0]=rgb[1]=rgb[2]=p[0];
                if (trns_gray>=0 && p[0]==trns_gray) alpha=0;
                break;
            case 2:
                rgb[0]=p[0];rgb[1]=p[1];rgb[2]=p[2];
                if (trns_rgb[0]>=0 && p[0]==trns_rgb[0] &&
                    p[1]==trns_rgb[1] && p[2]==trns_rgb[2]) alpha=0;
                break;
            case 3:
                if (p[0]>=palette_count) goto done;
                for(size_t c=0;c<3;++c) rgb[c]=palette[3u*p[0]+c];
                if (p[0]<transparency_count) alpha=transparency[p[0]];
                break;
            case 4:
                rgb[0]=rgb[1]=rgb[2]=p[0];alpha=p[1];break;
            case 6:
                rgb[0]=p[0];rgb[1]=p[1];rgb[2]=p[2];alpha=p[3];break;
            default:goto done;
        }
        double a=(double)alpha/255.0;
        for (size_t c=0;c<3;++c) {
            double v=(double)rgb[c]/255.0;
            result[c*PLANE+x*SIDE+y]=v*a+1.0*(1.0-a);
        }
    }
    memcpy(out_rplanar,result,sizeof(result));
    status=VMAR_IMAGE_OK;
done:
    free(idat);
    return status;
}

vmar_image_status vmar_image3232_png_read(
    const char *png_path, double *out_rplanar, size_t output_capacity_doubles) {
    FILE *file;
    long len;
    unsigned char *bytes;
    vmar_image_status status;
    if (!png_path || !out_rplanar) return VMAR_IMAGE_ERR_ARGUMENT;
    if (output_capacity_doubles<3u*PLANE) return VMAR_IMAGE_ERR_CAPACITY;
    file=fopen(png_path,"rb");
    if (!file) return VMAR_IMAGE_ERR_IO;
    if (fseek(file,0,SEEK_END)!=0 || (len=ftell(file))<0 ||
        len>PNG_INPUT_LIMIT || fseek(file,0,SEEK_SET)!=0) {
        fclose(file);return VMAR_IMAGE_ERR_IO;
    }
    bytes=(unsigned char*)malloc((size_t)len ? (size_t)len : 1u);
    if (!bytes) {fclose(file);return VMAR_IMAGE_ERR_ALLOC;}
    size_t got=fread(bytes,1,(size_t)len,file);
    int closed=fclose(file);
    if (got!=(size_t)len || closed!=0) {
        free(bytes);return VMAR_IMAGE_ERR_IO;
    }
    status=vmar_image3232_png_decode(bytes,(size_t)len,out_rplanar,output_capacity_doubles);
    free(bytes);
    return status;
}
