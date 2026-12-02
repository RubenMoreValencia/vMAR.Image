/* Public consumer: persisted Image/Prototypes knowledge + native ML norm. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <vmar_image/png_multi.h>
#include <vmar_image/interpretation.h>
#include <vmar_ml/metrics.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Consumer failed at line %d\n",__LINE__); goto done; } } while (0)
int main(int argc,char **argv) {
    if(argc!=3){fprintf(stderr,"Usage: %s MODEL.vmar IMAGE.png\n",argv[0]);return 2;}
    int rc=1; vmar_image_model *m=NULL; double *pixels=NULL,*z=NULL; vmar_image_class_explanation *rows=NULL;
    vmar_image_model_description md={.struct_size=sizeof(md)};
    vmar_proto_description pd={.struct_size=sizeof(pd)};
    vmar_image_explanation ex={.struct_size=sizeof(ex)};
    CHECK(vmar_image_model_load(argv[1],&m)==0);
    CHECK(vmar_image_model_describe(m,&md)==0);
    CHECK(vmar_proto_model_describe(md.prototypes,&pd)==0);
    size_t n=(size_t)md.side*md.side*3,d=pd.feature_dim;
    pixels=calloc(n,sizeof(*pixels));z=calloc(d,sizeof(*z));rows=calloc(pd.class_count,sizeof(*rows));
    CHECK(pixels&&z&&rows);
    CHECK(vmar_image_multi_png_read(argv[2],md.side,pixels,n)==0);
    vmar_image_multires_view view={.struct_size=sizeof(view),.pixels=pixels,.pixel_count=n,.side=md.side,.layout=VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    CHECK(vmar_image_model_transform(m,&view,z,d)==0);
    CHECK(vmar_image_model_explain(m,&view,rows,pd.class_count,&ex)==0);
    printf("side=%u dimension=%zu native_identity=%016" PRIx64 " candidate=%u\n",md.side,d,md.native_identity,ex.predicted_class_id);
    for(size_t k=0;k<pd.class_count;k++){
        double *diff=calloc(d,sizeof(*diff)); CHECK(diff!=NULL);
        for(size_t j=0;j<d;j++)diff[j]=z[j]-pd.centroids[k*d+j];
        double norm=0; int st=vmar_ml_norm2(diff,d,&norm);free(diff);
        CHECK(st==0&&isfinite(norm));CHECK(rows[k].class_id==pd.class_ids[k]);
        CHECK(fabs(norm-rows[k].distance)<=1e-12*fmax(1.,norm));
        printf("class=%u distance=%.17g ml_norm=%.17g score=%.17g\n",rows[k].class_id,rows[k].distance,norm,rows[k].score);
    }
    if(ex.calibrated)printf("decision=%d reason=%d score=%.17g margin=%.17g radius=%.17g\n",(int)ex.decision.kind,(int)ex.decision.reason,ex.decision.best_score,ex.decision.margin,ex.decision.winning_radius);
    else puts("model-only: no calibrated decision");
    puts("Image + Prototypes + ML consumer PASS"); rc=0;
done:free(pixels);free(z);free(rows);vmar_image_model_destroy(m);return rc;
}
