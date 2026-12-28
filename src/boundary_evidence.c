#include "vmar_image/boundary_evidence.h"
#include <math.h>
static int before(vmar_image_boundary_class_row a, vmar_image_boundary_class_row b) {
    return a.distance < b.distance || (a.distance == b.distance && a.class_id < b.class_id);
}
vmar_image_boundary_status vmar_image_boundary_evidence_build(const vmar_image_boundary_class_row *rows,size_t n,uint32_t candidate,
                            unsigned char calibrated,vmar_image_boundary_evidence *out) {
    if (!rows || !out || out->struct_size!=sizeof(*out) || !n || !candidate || calibrated>1)
        return VMAR_IMAGE_BOUNDARY_INVALID;
    int found=0;
    size_t first=0,second=0;
    for(size_t i=0;i<n;i++) {
        if(!rows[i].class_id) return VMAR_IMAGE_BOUNDARY_INVALID;
        if(!isfinite(rows[i].distance) || rows[i].distance<0 || !isfinite(rows[i].score))
            return VMAR_IMAGE_BOUNDARY_NUMERIC;
        for(size_t j=0;j<i;j++) if(rows[i].class_id==rows[j].class_id) return VMAR_IMAGE_BOUNDARY_DUPLICATE;
        if(rows[i].class_id==candidate) found=1;
        if(i==0) {first=0; continue;}
        if(i==1) {second=1; if(before(rows[second],rows[first])) {size_t t=first;first=second;second=t;} continue;}
        if(before(rows[i],rows[first])) {second=first;first=i;}
        else if(before(rows[i],rows[second])) second=i;
    }
    if(!found) return VMAR_IMAGE_BOUNDARY_NO_CANDIDATE;
    vmar_image_boundary_evidence e={0};
    e.struct_size=sizeof(e); e.class_count=n; e.candidate_id=candidate;
    e.nearest_id=rows[first].class_id; e.nearest_distance=rows[first].distance;
    e.calibrated=calibrated;
    if(n>1) {
        e.has_second=1; e.second_id=rows[second].class_id;
        e.second_distance=rows[second].distance;
        e.separation=e.second_distance-e.nearest_distance;
        e.nearest_tied=(e.separation==0);
        if(e.second_distance>0) {e.has_ratio=1;e.ratio=e.nearest_distance/e.second_distance;}
    }
    *out=e; return VMAR_IMAGE_BOUNDARY_OK;
}
