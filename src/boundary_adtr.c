#include "vmar_image/boundary_adtr.h"
#include <math.h>
#include <stdio.h>
vmar_adtr_status vmar_image_boundary_adtr_append(vmar_adtr_trajectory *t,const char *id,
 const char *point,const char *run,const char *prev,double time,const vmar_image_boundary_result *r,int revision,
 const char *model_id,const char *policy_id,const char *feature_schema) {
    if(!t||!id||!point||!run||!r||!isfinite(time)||r->action<VMAR_IMAGE_BOUNDARY_ACCEPT||r->action>VMAR_IMAGE_BOUNDARY_REJECT||
       !r->candidate||(r->action==VMAR_IMAGE_BOUNDARY_ACCEPT ? r->accepted!=r->candidate : r->accepted!=0)||
       (r->has_normalized_distance && (!isfinite(r->normalized_distance)||r->normalized_distance<0))||
       (revision!=0 && revision!=1) || (revision && !prev) || !model_id || !*model_id ||
       !policy_id || !*policy_id || !feature_schema || !*feature_schema) return VMAR_ADTR_ERR_ARGUMENT;
    char justification[2048];
    int written=snprintf(justification,sizeof(justification),"model=%s;policy=%s;features=%s",model_id,policy_id,feature_schema);
    if(written<0 || (size_t)written>=sizeof(justification))return VMAR_ADTR_ERR_ARGUMENT;
    double v[7]={(double)r->candidate,(double)r->accepted,(double)r->action,(double)r->state,
       (double)r->cautious,r->has_normalized_distance?r->normalized_distance:0.,(double)r->has_normalized_distance};
    const char *parents[1]={prev};
    vmar_adtr_observation o={.record_id=id,.namespace_id="vmar.image.boundary",.point_id=point,
      .object_id=point,.run_id=run,.context="visual-boundary",.representation="numeric-vector",
      .role="decision",.function="policy-evaluation",.nature="derived",
      .kind=revision?VMAR_ADTR_RECORD_REVISION:VMAR_ADTR_RECORD_EVENT,
      .coordinate_kind=VMAR_ADTR_COORD_TIME,.coordinate=time,.schema="ib-decision-v1",
      .unit="mixed-schema-defined",.values=v,.value_count=7,.source="vMAR.Image.B",
      .route="vmar_image_boundary_adtr_append",.justification=justification,
      .predecessors=prev?parents:NULL,.predecessor_count=prev?1:0};
    return vmar_adtr_trajectory_append(t,&o);
}
