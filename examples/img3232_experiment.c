/* End-to-end IMG-F2: image transport, training-only MinMax, held-out test.
 * The only mathematical learning/score/predict engine is vMAR.Prototypes. */
#include "vmar_image/dataset3232.h"
#include "vmar_image/evaluation.h"
#include "vmar_prototypes/prototypes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static vmar_image3232_representation parse_rep(const char *name) {
    if (!strcmp(name,"pixeles")) return VMAR_IMAGE3232_PIXELS_RAW;
    if (!strcmp(name,"color_resumen")) return VMAR_IMAGE3232_COLOR_SUMMARY;
    if (!strcmp(name,"espacial_resumen")) return VMAR_IMAGE3232_SPATIAL_SUMMARY;
    if (!strcmp(name,"pixeles_color_resumen")) return VMAR_IMAGE3232_PIXELS_COLOR;
    if (!strcmp(name,"mixta")) return VMAR_IMAGE3232_MIXED;
    return 0;
}

int main(int argc,char **argv) {
    vmar_image3232_manifest dataset={sizeof(dataset),NULL,0,0,0,0};
    vmar_image3232_minmax scaler={sizeof(scaler),0,"",NULL,NULL};
    vmar_image3232_representation rep;
    vmar_proto_model *model=NULL;
    uint32_t *catalog=NULL,*train_y=NULL,*test_y=NULL,*predictions=NULL;
    double *features=NULL,*train_x=NULL,*test_x=NULL,*distances=NULL;
    double *scores=NULL,*normalized=NULL,*workspace=NULL;
    unsigned char *ties=NULL;
    size_t *confusion=NULL;
    size_t dim=0,k=0;
    char schema[96];
    int rc=1;
    vmar_image_status ist;
    vmar_proto_status pst;

    if (argc<3 || argc>5) {
        fprintf(stderr,"usage: %s manifest.csv images_root [representation] [minmax_save.txt]\n",argv[0]);
        return 2;
    }
    rep=parse_rep(argc>=4?argv[3]:"color_resumen");
    if (!rep || vmar_image3232_feature_dim(rep,&dim)!=VMAR_IMAGE_OK) {
        fprintf(stderr,"IMG-F2: unsupported representation\n");return 2;
    }
    ist=vmar_image3232_manifest_read(argv[1],&dataset);
    if (ist!=VMAR_IMAGE_OK) {
        fprintf(stderr,"IMG-F2 manifest: %s\n",vmar_image_status_string(ist));goto done;
    }
    features=malloc(dataset.count*dim*sizeof(*features));
    train_x=malloc(dataset.train_count*dim*sizeof(*train_x));
    test_x=malloc(dataset.test_count*dim*sizeof(*test_x));
    catalog=malloc(dataset.train_count*sizeof(*catalog));
    train_y=malloc(dataset.train_count*sizeof(*train_y));
    test_y=malloc(dataset.test_count*sizeof(*test_y));
    predictions=malloc(dataset.test_count*sizeof(*predictions));
    ties=malloc(dataset.test_count*sizeof(*ties));
    if (!features || !train_x || !test_x || !catalog || !train_y ||
        !test_y || !predictions || !ties) goto done;
    ist=vmar_image3232_manifest_extract(&dataset,argv[2],rep,features,dim,dataset.count*dim);
    if (ist!=VMAR_IMAGE_OK) {
        fprintf(stderr,"IMG-F2 PNG/feature extraction: %s\n",vmar_image_status_string(ist));goto done;
    }
    size_t t=0;
    for(size_t i=0;i<dataset.count;++i) {
        if (dataset.records[i].split!=VMAR_IMAGE3232_TRAIN) continue;
        memcpy(train_x+t*dim,features+i*dim,dim*sizeof(*train_x));
        uint32_t id=dataset.records[i].class_id;
        size_t found=0;
        while(found<k && catalog[found]!=id) ++found;
        if (found==k) catalog[k++]=id;
        train_y[t++]=id;
    }
    ist=vmar_image3232_minmax_fit(&scaler,train_x,dataset.train_count,dim,dim,
                                  vmar_image3232_schema_id(rep));
    if (ist!=VMAR_IMAGE_OK) goto done;
    if (argc==5 && vmar_image3232_minmax_save(&scaler,argv[4])!=VMAR_IMAGE_OK) {
        fprintf(stderr,"IMG-F2: cannot save scaler\n");goto done;
    }
    /* Apply exactly the same learned training scaler to both partitions. */
    ist=vmar_image3232_minmax_apply(&scaler,train_x,dataset.train_count,dim,
                                    train_x,dim,dataset.train_count*dim);
    if (ist!=VMAR_IMAGE_OK) goto done;
    size_t e=0;
    for(size_t i=0;i<dataset.count;++i) {
        if (dataset.records[i].split!=VMAR_IMAGE3232_TEST) continue;
        memcpy(test_x+e*dim,features+i*dim,dim*sizeof(*test_x));
        test_y[e++]=dataset.records[i].class_id;
    }
    ist=vmar_image3232_minmax_apply(&scaler,test_x,dataset.test_count,dim,
                                    test_x,dim,dataset.test_count*dim);
    if (ist!=VMAR_IMAGE_OK) goto done;
    if (vmar_image3232_minmax_model_schema(&scaler,schema,sizeof(schema))!=VMAR_IMAGE_OK)
        goto done;
    vmar_proto_config cfg={sizeof(cfg),dim,k,catalog,schema,1.0};
    vmar_proto_dataset_view train={sizeof(train),train_x,train_y,dataset.train_count,dim,dim,schema};
    pst=vmar_proto_fit_new(&cfg,&train,&model);
    if (pst!=VMAR_PROTO_OK) {
        fprintf(stderr,"IMG-F2 vMAR.Prototypes train: %s\n",vmar_proto_status_string(pst));goto done;
    }
    distances=malloc(dataset.test_count*k*sizeof(*distances));
    scores=malloc(dataset.test_count*k*sizeof(*scores));
    normalized=malloc(dataset.test_count*k*sizeof(*normalized));
    workspace=malloc(dataset.test_count*k*3u*sizeof(*workspace));
    confusion=calloc(k*k,sizeof(*confusion));
    if(!distances || !scores || !normalized || !workspace || !confusion) goto done;
    vmar_proto_matrix_view query={sizeof(query),test_x,dataset.test_count,dim,dim,schema};
    vmar_proto_output_view out={sizeof(out),distances,scores,normalized,
                                 predictions,ties,dataset.test_count*k,dataset.test_count};
    pst=vmar_proto_predict_batch(model,&query,&out,workspace,dataset.test_count*k*3u);
    if (pst!=VMAR_PROTO_OK) {
        fprintf(stderr,"IMG-F2 vMAR.Prototypes predict: %s\n",vmar_proto_status_string(pst));goto done;
    }
    vmar_image_evaluation metrics={sizeof(metrics),0,0,0};
    ist=vmar_image_evaluate(catalog,k,test_y,predictions,dataset.test_count,
                            confusion,k*k,&metrics);
    if (ist!=VMAR_IMAGE_OK) goto done;
    printf("IMG-F2 PASS: train=%zu cal=%zu test=%zu classes=%zu dim=%zu schema=%s\n",
           dataset.train_count,dataset.calibration_count,dataset.test_count,k,dim,schema);
    printf("IMG-F2 accuracy=%.17g macro_f1=%.17g (cal reserved, NOT used)\n",
           metrics.accuracy,metrics.macro_f1);
    printf("IMG-F2 confusion: rows=actual columns=predicted\n");
    for(size_t i=0;i<k;++i) {
        printf("  true=%u",catalog[i]);
        for(size_t j=0;j<k;++j) printf(" pred_%u=%zu",catalog[j],confusion[i*k+j]);
        putchar('\n');
    }
    rc=0;
done:
    if (rc) fprintf(stderr,"IMG-F2 experiment FAIL\n");
    vmar_proto_model_destroy(model);
    vmar_image3232_minmax_destroy(&scaler);
    vmar_image3232_manifest_destroy(&dataset);
    free(catalog);free(train_y);free(test_y);free(predictions);
    free(features);free(train_x);free(test_x);
    free(distances);free(scores);free(normalized);free(workspace);
    free(ties);free(confusion);
    return rc;
}
