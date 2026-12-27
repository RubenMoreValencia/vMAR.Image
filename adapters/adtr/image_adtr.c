#include "image_adtr.h"
#include "vmar_adtr/trajectory.h"
#include "vmar_ml/metrics.h"
#include <stdlib.h>
#include <stdio.h>
struct vmar_image_audit { vmar_adtr_trajectory *trajectory; };
vmar_image_audit *vmar_image_audit_open(void) {
    vmar_image_audit *a=calloc(1,sizeof(*a));
    if(!a) return NULL;
    if(vmar_adtr_trajectory_create(&a->trajectory)!=VMAR_ADTR_OK) {free(a);return NULL;}
    return a;
}
void vmar_image_audit_close(vmar_image_audit *a) {
    if(a) {vmar_adtr_trajectory_release(a->trajectory);free(a);}
}
int vmar_image_audit_append(vmar_image_audit *a,const char *id,const char *run,
    const char *schema,const char *unit,double t,const double *values,size_t n,
    const char *prev) {
    if(!a||!id||!run||!schema||!unit||!values||!n) return -1;
    const char *parents[1]={prev};
    vmar_adtr_observation o={0};
    o.record_id=id;o.namespace_id="vmar.image";o.point_id=run;
    o.object_id=run;o.run_id=run;o.context="visual-stream";
    o.representation="numeric-vector";o.role="observation";
    o.function="measurement";o.nature="observed";
    o.kind=VMAR_ADTR_RECORD_OBSERVATION;o.coordinate_kind=VMAR_ADTR_COORD_TIME;
    o.coordinate=t;o.schema=schema;o.unit=unit;o.values=values;o.value_count=n;
    o.source="vMAR.Image";o.route="image_audit_append";
    o.justification="consumer supplied measurement";
    o.predecessors=prev?parents:NULL;o.predecessor_count=prev?1:0;
    return (int)vmar_adtr_trajectory_append(a->trajectory,&o);
}
int vmar_image_audit_norm(const double *v,size_t n,double *norm) {
    return (int)vmar_ml_norm2(v,n,norm);
}
int vmar_image_audit_export(const vmar_image_audit *a,const char *path) {
    if(!a||!path) return -1;
    FILE *f=fopen(path,"wx");if(!f) return -1;
    int result=(int)vmar_adtr_trajectory_export(a->trajectory,f);
    if(fclose(f)!=0) return -1;
    return result;
}
