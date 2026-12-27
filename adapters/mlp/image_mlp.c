#include "image_mlp.h"
#include "vmar_mlp/mlp.h"
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
struct vmar_image_mlp { vmar_mlp_model *native; };
vmar_image_mlp *vmar_image_mlp_open(const size_t *w,size_t n,const int *a,
    const double *p,size_t count) {
    if(!w||!a||!p||n<2||n>64) return NULL;
    for(size_t i=0;i<n;i++) if(!w[i]||w[i]>65536) return NULL;
    vmar_activation acts[63];
    for(size_t i=0;i<n-1;i++) {
        if(a[i]<VMAR_ACT_TANH||a[i]>VMAR_ACT_LEAKY_RELU) return NULL;
        acts[i]=(vmar_activation)a[i];
    }
    /* Bound allocation before invoking the upstream constructor. */
    size_t required=0;
    for(size_t i=1;i<n;i++) {
        if(w[i-1]>(SIZE_MAX-w[i])/w[i]) return NULL;
        size_t part=w[i-1]*w[i]+w[i];
        if(required>10000000 || part>10000000-required) return NULL;
        required+=part;
    }
    if(required!=count) return NULL;
    for(size_t i=0;i<count;i++) if(!isfinite(p[i])) return NULL;
    vmar_mlp_model *m=vmar_mlp_create(w,n,acts,0);
    if(!m) return NULL;
    if(vmar_mlp_parameter_count(m)!=count) {vmar_mlp_free(m);return NULL;}
    memcpy(vmar_mlp_parameters(m),p,count*sizeof(double));
    vmar_image_mlp *box=malloc(sizeof(*box));
    if(!box) {vmar_mlp_free(m);return NULL;}
    box->native=m;return box;
}
void vmar_image_mlp_close(vmar_image_mlp *m) {
    if(m) {vmar_mlp_free(m->native);free(m);}
}
size_t vmar_image_mlp_input_dim(const vmar_image_mlp *m) {
    return m?vmar_mlp_input_width(m->native):0;
}
size_t vmar_image_mlp_output_dim(const vmar_image_mlp *m) {
    return m?vmar_mlp_output_width(m->native):0;
}
vmar_image_status vmar_image_mlp_project(const vmar_image_mlp *m,
    const double *in,size_t ic,size_t n,size_t is,double *out,size_t oc,
    size_t os,size_t *done) {
    if(!done) return VMAR_IMAGE_ERR_ARGUMENT;
    *done=0;
    if(!m||!in||!out||!n) return VMAR_IMAGE_ERR_ARGUMENT;
    size_t x=vmar_image_mlp_input_dim(m),y=vmar_image_mlp_output_dim(m);
    if(is<x||os<y||!is||!os||(n-1)>(SIZE_MAX-x)/is||
       (n-1)>(SIZE_MAX-y)/os||(n-1)*is+x>ic||(n-1)*os+y>oc)
        return VMAR_IMAGE_ERR_CAPACITY;
    size_t ib=(n-1)*is+x,ob=(n-1)*os+y;
    if(ib>SIZE_MAX/sizeof(double)||ob>SIZE_MAX/sizeof(double))
        return VMAR_IMAGE_ERR_CAPACITY;
    uintptr_t a=(uintptr_t)in,b=(uintptr_t)out;
    ib*=sizeof(double);ob*=sizeof(double);
    if(ib>UINTPTR_MAX-a||ob>UINTPTR_MAX-b||(a<b+ob&&b<a+ib))
        return VMAR_IMAGE_ERR_ARGUMENT;
    for(size_t i=0;i<n;i++) {
        for(size_t j=0;j<x;j++) if(!isfinite(in[i*is+j])) return VMAR_IMAGE_ERR_NUMERIC;
        if(vmar_mlp_predict(m->native,in+i*is,out+i*os)!=VMAR_OK)
            return VMAR_IMAGE_ERR_NUMERIC;
        *done=i+1;
    }
    return VMAR_IMAGE_OK;
}
