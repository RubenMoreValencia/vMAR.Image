#ifndef VMAR_IMAGE_BOUNDARY_ADTR_H
#define VMAR_IMAGE_BOUNDARY_ADTR_H
#include "vmar_image/boundary.h"
#include "vmar_adtr/trajectory.h"
/* Link vmar_image::boundary_adtr when built with VMAR_IMAGE_WITH_ADTR=ON. */
vmar_adtr_status vmar_image_boundary_adtr_append(vmar_adtr_trajectory *t,const char *id,
 const char *point,const char *run,const char *prev,double time,
 const vmar_image_boundary_result *r,int revision,const char *model_id,
 const char *policy_id,const char *feature_schema);
#endif
