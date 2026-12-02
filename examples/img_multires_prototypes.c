/* IMG-F4 end-to-end transport/representation/learning smoke for 16 and 128.
 * Prototypes owns ALL centroid fitting and predictions. The R oracle is a
 * separate gate; no scientific generalization claims follow from this corpus. */
#include "vmar_image/png_multi.h"
#include "vmar_image/dataset3232.h"
#include "vmar_prototypes/prototypes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_COLOR 33u
#define MAX_PIXELS (128u*128u*3u)

static int experiment(const char *directory,unsigned side) {
    static const char *training[4]={
        "train_red_a","train_blue_a","train_red_b","train_blue_b"};
    static const char *testing[2]={"test_red","test_blue"};
    static const uint32_t labels[4]={10u,20u,10u,20u};
    static const uint32_t catalog[2]={10u,20u};
    vmar_image3232_minmax scaler={.struct_size=sizeof(scaler)};
    vmar_proto_model *model=NULL;
    char schema[96]={0},path[4096]={0};
    double *pixels=NULL;
    double training_x[4u*MAX_COLOR]={0},testing_x[2u*MAX_COLOR]={0};
    size_t dim=0,needed=0,correct=0;
    int status=1;
    const char *source=vmar_image_multi_schema_id(side,VMAR_IMAGE_REP_COLOR);
    if(!source || vmar_image_multi_feature_dim(side,VMAR_IMAGE_REP_COLOR,&dim) ||
       dim>MAX_COLOR)goto done;
    pixels=malloc((size_t)side*(size_t)side*3u*sizeof(double));
    if(!pixels)goto done;
    for(size_t i=0;i<6;++i) {
        const char *name=i<4?training[i]:testing[i-4u];
        double *feature=i<4?training_x+i*dim:testing_x+(i-4u)*dim;
        int n=snprintf(path,sizeof(path),"%s/img%u_%s.png",directory,side,name);
        if(n<0 || (size_t)n>=sizeof(path) ||
           vmar_image_multi_png_read(path,side,pixels,(size_t)side*side*3u))
            goto done;
        vmar_image_multires_view view={sizeof(view),pixels,(size_t)side*side*3u,
             side,VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
        if(vmar_image_multi_extract(&view,VMAR_IMAGE_REP_COLOR,feature,dim))goto done;
    }
    if(vmar_image3232_minmax_fit(&scaler,training_x,4u,dim,dim,source) ||
       vmar_image3232_minmax_model_schema(&scaler,schema,sizeof(schema)))goto done;
    if(vmar_image3232_minmax_apply(&scaler,training_x,4u,dim,
                                   training_x,dim,4u*dim) ||
       vmar_image3232_minmax_apply(&scaler,testing_x,2u,dim,
                                   testing_x,dim,2u*dim))goto done;

    vmar_proto_config cfg={sizeof(cfg),dim,2u,catalog,schema,1.0};
    vmar_proto_dataset_view train={sizeof(train),training_x,labels,4u,dim,dim,schema};
    if(vmar_proto_fit_new(&cfg,&train,&model)!=VMAR_PROTO_OK)goto done;
    vmar_proto_matrix_view query={sizeof(query),testing_x,2u,dim,dim,schema};
    double distances[4]={0},scores[4]={0},normalized[4]={0};
    uint32_t predicted[2]={0};
    unsigned char ties[2]={0};
    vmar_proto_output_view out={sizeof(out),distances,scores,normalized,predicted,
                                ties,4u,2u};
    if(vmar_proto_workspace_required(model,2u,&needed)!=VMAR_PROTO_OK ||
       needed>32u)goto done;
    double scratch[32]={0};
    if(vmar_proto_predict_batch(model,&query,&out,scratch,needed)!=VMAR_PROTO_OK)
        goto done;
    if(predicted[0]==10u)++correct;
    if(predicted[1]==20u)++correct;
    if(correct!=2u)goto done;
    printf("IMG-F4 Image -> Prototypes PASS: side=%u train=4 cal_reserved=4 "
           "test=2 correct=%zu dim=%zu schema=%s\n",side,correct,dim,schema);
    status=0;
done:
    if(status)fprintf(stderr,"IMG-F4 prototype scenario FAIL: side=%u\n",side);
    vmar_proto_model_destroy(model);
    vmar_image3232_minmax_destroy(&scaler);
    free(pixels);
    return status;
}

int main(int argc,char **argv) {
    if(argc!=2) {
        fprintf(stderr,"usage: %s img_f4_fixture_dir\n",argv[0]);
        return 2;
    }
    return experiment(argv[1],16u) || experiment(argv[1],128u);
}
