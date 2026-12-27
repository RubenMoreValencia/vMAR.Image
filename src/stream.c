#include "vmar_image/stream.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

static int overlaps(const void *a,size_t an,const void *b,size_t bn) {
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    if(an>UINTPTR_MAX-x || bn>UINTPTR_MAX-y) return 1;
    return x<y+bn && y<x+an;
}
vmar_image_status vmar_image_resize_rgb8(const vmar_image_view8 *v,
    uint32_t side,vmar_image_resize_mode mode,double *out,size_t cap) {
    if(!v || v->struct_size!=sizeof(*v) || !v->data || !out ||
       (mode!=VMAR_IMAGE_STRETCH && mode!=VMAR_IMAGE_LETTERBOX))
        return VMAR_IMAGE_ERR_ARGUMENT;
    if((side!=16 && side!=32 && side!=128) || !v->width || !v->height ||
       v->width>1048576 || v->height>1048576 ||
       (v->color!=VMAR_IMAGE_RGB8 && v->color!=VMAR_IMAGE_BGR8))
        return VMAR_IMAGE_ERR_DIMENSION;
    size_t row=v->width*3, n=(size_t)side*side*3;
    if(v->row_stride_bytes<row ||
       (v->height-1)>(SIZE_MAX-row)/v->row_stride_bytes)
        return VMAR_IMAGE_ERR_CAPACITY;
    size_t bytes=(v->height-1)*v->row_stride_bytes+row;
    if(bytes>v->byte_capacity || cap<n) return VMAR_IMAGE_ERR_CAPACITY;
    if(overlaps(v->data,bytes,out,n*sizeof(double))) return VMAR_IMAGE_ERR_ARGUMENT;
    size_t w=side,h=side;
    if(mode==VMAR_IMAGE_LETTERBOX) {
        double scale=fmin((double)side/v->width,(double)side/v->height);
        w=(size_t)fmax(1.0,floor(v->width*scale+0.5));
        h=(size_t)fmax(1.0,floor(v->height*scale+0.5));
    }
    size_t ox=(side-w)/2,oy=(side-h)/2;
    for(size_t y=0;y<side;y++) for(size_t x=0;x<side;x++) {
        size_t o=(y*side+x)*3;
        if(x<ox || y<oy || x>=ox+w || y>=oy+h) {
            out[o]=out[o+1]=out[o+2]=0;continue;
        }
        double sx=fmax(0.0,((double)(x-ox)+0.5)*v->width/w-0.5);
        double sy=fmax(0.0,((double)(y-oy)+0.5)*v->height/h-0.5);
        sx=fmin(sx,(double)(v->width-1));sy=fmin(sy,(double)(v->height-1));
        size_t x0=(size_t)sx,y0=(size_t)sy;
        size_t x1=x0+1<v->width?x0+1:x0,y1=y0+1<v->height?y0+1:y0;
        double fx=sx-x0,fy=sy-y0;
        for(size_t c=0;c<3;c++) {
            size_t k=v->color==VMAR_IMAGE_RGB8?c:2-c;
            double a=v->data[y0*v->row_stride_bytes+3*x0+k]*(1-fx)
                     +v->data[y0*v->row_stride_bytes+3*x1+k]*fx;
            double b=v->data[y1*v->row_stride_bytes+3*x0+k]*(1-fx)
                     +v->data[y1*v->row_stride_bytes+3*x1+k]*fx;
            out[o+c]=(a*(1-fy)+b*fy)/255.0;
        }
    }
    return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_multi_extract_batch(const vmar_image_multires_view *v,
    size_t count,vmar_image_representation rep,double *out,size_t stride,
    size_t cap,size_t *completed) {
    if(!completed) return VMAR_IMAGE_ERR_ARGUMENT;
    *completed=0;
    if(!v || !out || !count) return VMAR_IMAGE_ERR_ARGUMENT;
    size_t dim=0;
    vmar_image_status st=vmar_image_multi_feature_dim(v[0].side,rep,&dim);
    if(st!=VMAR_IMAGE_OK) return st;
    if(stride<dim || (count-1)>(SIZE_MAX-dim)/stride ||
       (count-1)*stride+dim>cap) return VMAR_IMAGE_ERR_CAPACITY;
    for(size_t i=0;i<count;i++) {
        size_t d=0;
        st=vmar_image_multi_feature_dim(v[i].side,rep,&d);
        if(st!=VMAR_IMAGE_OK || d!=dim || v[i].side!=v[0].side) return VMAR_IMAGE_ERR_DIMENSION;
        st=vmar_image_multi_extract(&v[i],rep,out+i*stride,dim);
        if(st!=VMAR_IMAGE_OK) return st;
        *completed=i+1;
    }
    return VMAR_IMAGE_OK;
}
vmar_image_status vmar_image_temporal_init(vmar_image_temporal *s,size_t dim,
    double tau,double gap,double *storage,size_t cap) {
    if(!s || !storage || !dim || dim>SIZE_MAX/(2*sizeof(double)) ||
       !isfinite(tau) || !isfinite(gap) || tau<=0 || gap<=0)
        return VMAR_IMAGE_ERR_ARGUMENT;
    if(cap<2*dim) return VMAR_IMAGE_ERR_CAPACITY;
    *s=(vmar_image_temporal){sizeof(*s),dim,storage,storage+dim,0,tau,gap,0};
    return VMAR_IMAGE_OK;
}
void vmar_image_temporal_reset(vmar_image_temporal *s) {
    if(s && s->struct_size==sizeof(*s)) s->initialized=0;
}
vmar_image_status vmar_image_temporal_step(vmar_image_temporal *s,
    const double *f,size_t dim,double time,double *change,int *restarted) {
    if(!s || s->struct_size!=sizeof(*s) || !s->previous || !s->ema ||
       !f || !change || !restarted || dim!=s->dim || !isfinite(time))
        return VMAR_IMAGE_ERR_ARGUMENT;
    size_t bytes=dim*sizeof(double);
    if(overlaps(f,bytes,s->previous,bytes) || overlaps(f,bytes,s->ema,bytes))
        return VMAR_IMAGE_ERR_ARGUMENT;
    double dt=s->initialized?time-s->last_time:0;
    if(s->initialized && (!isfinite(dt) || dt<=0)) return VMAR_IMAGE_ERR_ARGUMENT;
    int reset=!s->initialized || dt>s->max_gap;
    double alpha=reset?1.0:-expm1(-dt/s->time_constant);
    long double diff=0;
    for(size_t i=0;i<dim;i++) {
        if(!isfinite(f[i]) || fabs(f[i])>1e100) return VMAR_IMAGE_ERR_NUMERIC;
        if(!reset) diff+=fabsl((long double)f[i]-s->previous[i])/dim;
    }
    for(size_t i=0;i<dim;i++) {
        s->ema[i]=reset?f[i]:(1-alpha)*s->ema[i]+alpha*f[i];
        s->previous[i]=f[i];
    }
    s->last_time=time;s->initialized=1;
    *change=(double)diff;*restarted=reset;
    return VMAR_IMAGE_OK;
}
void vmar_image_resize_rgb8_bridge(const unsigned char *data,const int *w,
    const int *h,const int *stride,const int *bytes,const int *side,
    const int *mode,double *out,const int *cap,int *status) {
    if(!status) return;
    *status=VMAR_IMAGE_ERR_ARGUMENT;
    if(!w||!h||!stride||!bytes||!side||!mode||!cap||
       *w<=0||*h<=0||*stride<=0||*bytes<=0||*side<=0||*cap<=0) return;
    vmar_image_view8 v={sizeof(v),data,(size_t)*w,(size_t)*h,(size_t)*stride,
        (size_t)*bytes,VMAR_IMAGE_RGB8};
    *status=vmar_image_resize_rgb8(&v,(uint32_t)*side,(vmar_image_resize_mode)*mode,out,(size_t)*cap);
}
