#include "vmar_image/evaluation.h"
#include <stdlib.h>
#include <string.h>

static size_t locate(const uint32_t *catalog,size_t k,uint32_t key) {
    for(size_t j=0;j<k;++j) if (catalog[j]==key) return j;
    return k;
}

vmar_image_status vmar_image_evaluate(
    const uint32_t *class_catalog,size_t class_count,
    const uint32_t *true_classes,const uint32_t *predicted_classes,
    size_t sample_count,size_t *out_confusion,size_t confusion_capacity,
    vmar_image_evaluation *out_metrics) {
    size_t entries,correct=0;
    size_t *tmp;
    double macro=0.0;
    if (!class_catalog || !class_count || !true_classes || !predicted_classes ||
        !sample_count || !out_confusion || !out_metrics ||
        out_metrics->struct_size!=sizeof(*out_metrics) ||
        class_count>SIZE_MAX/class_count) return VMAR_IMAGE_ERR_ARGUMENT;
    entries=class_count*class_count;
    if (confusion_capacity<entries || entries>SIZE_MAX/sizeof(*tmp))
        return VMAR_IMAGE_ERR_CAPACITY;
    for(size_t j=0;j<class_count;++j)
        for(size_t i=0;i<j;++i)
            if (class_catalog[j]==class_catalog[i]) return VMAR_IMAGE_ERR_ARGUMENT;
    tmp=calloc(entries,sizeof(*tmp));
    if (!tmp) return VMAR_IMAGE_ERR_ALLOC;
    for(size_t i=0;i<sample_count;++i) {
        size_t t=locate(class_catalog,class_count,true_classes[i]);
        size_t p=locate(class_catalog,class_count,predicted_classes[i]);
        if (t==class_count || p==class_count) {
            free(tmp);return VMAR_IMAGE_ERR_ARGUMENT;
        }
        ++tmp[t*class_count+p];
        if(t==p) ++correct;
    }
    for(size_t c=0;c<class_count;++c) {
        size_t tp=tmp[c*class_count+c], row=0,col=0;
        for(size_t k=0;k<class_count;++k) {
            row+=tmp[c*class_count+k];
            col+=tmp[k*class_count+c];
        }
        if (row+col) macro+=2.0*(double)tp/(double)(row+col);
    }
    memcpy(out_confusion,tmp,entries*sizeof(*tmp));
    out_metrics->evaluated=sample_count;
    out_metrics->accuracy=(double)correct/(double)sample_count;
    out_metrics->macro_f1=macro/(double)class_count;
    free(tmp);
    return VMAR_IMAGE_OK;
}
