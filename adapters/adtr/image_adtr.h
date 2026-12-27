#ifndef VMAR_IMAGE_ADTR_H
#define VMAR_IMAGE_ADTR_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct vmar_image_audit vmar_image_audit;
vmar_image_audit *vmar_image_audit_open(void);
void vmar_image_audit_close(vmar_image_audit *audit);
/* Values are actual measured descriptors/metrics, not invented training traces.
 * Strings are copied. predecessor may be NULL. Returns 0 on success. */
int vmar_image_audit_append(vmar_image_audit *audit,const char *record_id,
    const char *run_id,const char *schema,const char *unit,double time,
    const double *values,size_t count,const char *predecessor);
int vmar_image_audit_norm(const double *values,size_t count,double *norm);
/* Creates a new file only. Returns nonzero on failure. */
int vmar_image_audit_export(const vmar_image_audit *audit,const char *path);
#ifdef __cplusplus
}
#endif
#endif
