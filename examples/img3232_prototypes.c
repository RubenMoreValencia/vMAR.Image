/* First vMAR.Image consumer: features are extracted here; mathematical
 * learning, scores and predictions are exclusively vMAR.Prototypes' API. */
#include "vmar_image/features3232.h"
#include "vmar_prototypes/prototypes.h"
#include <math.h>
#include <stdio.h>

int main(void) {
    const vmar_image3232_representation rep=VMAR_IMAGE3232_COLOR_SUMMARY;
    const char *schema=vmar_image3232_schema_id(rep);
    const uint32_t classes[2]={10,20}, labels[4]={10,10,20,20};
    const double grays[4]={0.05,0.15,0.85,0.95};
    double train_features[4*22],image[3072],query_features[22];
    for (size_t i=0;i<4;++i) {
        for(size_t j=0;j<3072;++j)image[j]=grays[i];
        vmar_image3232_view view={sizeof(view),image,3072,
            VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
        if(vmar_image3232_extract(&view,rep,train_features+i*22,22)!=VMAR_IMAGE_OK)
            return 1;
    }
    vmar_proto_config cfg={sizeof(cfg),22,2,classes,schema,1.0};
    vmar_proto_dataset_view data={sizeof(data),train_features,labels,4,22,22,schema};
    vmar_proto_model *model=NULL;
    if(vmar_proto_fit_new(&cfg,&data,&model)!=VMAR_PROTO_OK)return 2;
    for(size_t j=0;j<3072;++j)image[j]=0.1;
    vmar_image3232_view view={sizeof(view),image,3072,
        VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
    if(vmar_image3232_extract(&view,rep,query_features,22)!=VMAR_IMAGE_OK){
        vmar_proto_model_destroy(model);return 3;
    }
    vmar_proto_matrix_view q={sizeof(q),query_features,1,22,22,schema};
    double distances[2],scores[2],normalized[2],workspace[6];
    uint32_t prediction=0;unsigned char tie=0;
    vmar_proto_output_view out={sizeof(out),distances,scores,normalized,
                                &prediction,&tie,2,1};
    vmar_proto_status st=vmar_proto_predict_batch(model,&q,&out,workspace,6);
    int ok=st==VMAR_PROTO_OK && prediction==10 && tie==0 &&
        isfinite(normalized[0]) && normalized[0] > 0.5 && normalized[1] < 0.5;
    printf("IMG-F1 Image -> Prototypes %s: class=%u q=%.17g schema=%s\n",
           ok?"PASS":"FAIL",prediction,normalized[0],schema);
    vmar_proto_model_destroy(model);
    return ok?0:4;
}
