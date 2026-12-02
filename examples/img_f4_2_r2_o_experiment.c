/* IMG-F4.2-R2-O: exploration ONLY, across three resolution schemas.
 * ONLY vMAR.Prototypes fits, calibrates and decides. No model mathematics,
 * automatic splitting or label inference is implemented in Image. */
#include "vmar_image/png_multi.h"
#include "vmar_image/exploration.h"
#include "vmar_image/persistence.h"
#include "vmar_image/dataset3232.h"
#include "vmar_image/decision3232.h"
#include "vmar_prototypes/calibration.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { F42_MAX_ROWS=50000, F42_MAX_PATH=4096 };
typedef enum f42_split {
    F42_TRAIN=1,F42_CAL=2,F42_TEST=3,F42_NOVELTY=4,
    F42_DEV=5,F42_NOVELTY_DEV=6
} f42_split;
typedef struct f42_row {
    unsigned side;
    f42_split split;
    uint32_t class_id;
    char sample_id[96];
    char origin_id[96];
    char png_path[1024];
    char sha256[65];
    char source_id[96];
} f42_row;
typedef struct f42_manifest {f42_row *rows;size_t count,capacity;} f42_manifest;
typedef struct f42_key {
    const char *value;
    f42_split split;
    uint32_t class_id;
} f42_key;

static int compare_keys(const void *left,const void *right) {
    const f42_key *a=left,*b=right;
    return strcmp(a->value,b->value);
}
static int compare_ledger(const void *left,const void *right) {
    uint64_t a=*(const uint64_t *)left,b=*(const uint64_t *)right;
    return (a>b)-(a<b);
}

/* Defense in depth: even a hand-edited audited TSV cannot introduce duplicate
 * sample/hash IDs or cross-split source/origin leakage without being rejected. */
static int verify_manifest(const f42_manifest *manifest) {
    f42_key *keys=malloc(manifest->count*sizeof(*keys));
    uint64_t *ledger=malloc(manifest->count*sizeof(*ledger));
    if(!keys || !ledger){free(keys);free(ledger);return 1;}
    for(size_t i=0;i<manifest->count;i++) {
        ledger[i]=vmar_image3232_sample_ledger_id(manifest->rows[i].sample_id);
        if(!ledger[i])goto failed;
    }
    qsort(ledger,manifest->count,sizeof(*ledger),compare_ledger);
    for(size_t i=1;i<manifest->count;i++)
        if(ledger[i]==ledger[i-1])goto failed;
    for(size_t mode=0;mode<4;mode++) {
        for(size_t i=0;i<manifest->count;i++) {
            const f42_row *r=&manifest->rows[i];
            keys[i]=(f42_key){
                mode==0?r->sample_id:mode==1?r->origin_id:
                mode==2?r->source_id:r->sha256,
                r->split,r->class_id};
        }
        qsort(keys,manifest->count,sizeof(*keys),compare_keys);
        for(size_t i=1;i<manifest->count;i++) {
            if(strcmp(keys[i].value,keys[i-1].value))continue;
            if(mode==0 || mode==3 || keys[i].split!=keys[i-1].split ||
               (mode==1 && keys[i].class_id!=keys[i-1].class_id))goto failed;
        }
    }
    free(keys);free(ledger);return 0;
failed:
    fprintf(stderr,"IMG-F4.2 rejected global ledger, duplicate, origin or source collision\n");
    free(keys);free(ledger);return 1;
}

static int bounded_copy(char *dest,size_t cap,const char *src) {
    size_t length=strlen(src);
    if(!length || length>=cap)return 1;
    memcpy(dest,src,length+1);
    return 0;
}
static int read_manifest(const char *path,f42_manifest *manifest) {
    static const char header[]="side\tsplit\tsample_id\torigin_id\tclass_id\tpng_path\tsha256\tsource_id";
    FILE *fp=fopen(path,"rb");
    char line[4096];
    if(!fp){perror(path);return 1;}
    if(!fgets(line,sizeof(line),fp)){fclose(fp);return 1;}
    line[strcspn(line,"\r\n")]=0;
    if(strcmp(line,header)){fprintf(stderr,"IMG-F4.2 invalid audited TSV header\n");fclose(fp);return 1;}
    size_t number=1;
    while(fgets(line,sizeof(line),fp)) {
        ++number;
        if(manifest->count==F42_MAX_ROWS || !strchr(line,'\n'))goto failed;
        line[strcspn(line,"\r\n")]=0;
        char *part[8];char *cursor=line;
        for(size_t j=0;j<8;j++) {
            part[j]=cursor;
            if(j<7) {
                char *tab=strchr(cursor,'\t');
                if(!tab)goto failed;
                *tab=0;cursor=tab+1;
            }
        }
        if(strchr(part[7],'\t'))goto failed;
        if(manifest->count==manifest->capacity) {
            size_t next=manifest->capacity?manifest->capacity*2:64;
            f42_row *replacement=realloc(manifest->rows,next*sizeof(*replacement));
            if(!replacement)goto failed;
            manifest->rows=replacement;manifest->capacity=next;
        }
        f42_row *r=&manifest->rows[manifest->count];
        memset(r,0,sizeof(*r));
        char *end=NULL;
        errno=0;unsigned long side=strtoul(part[0],&end,10);
        if(errno || !end || *end || (side!=16 && side!=32 && side!=128))goto failed;
        r->side=(unsigned)side;
        r->split=!strcmp(part[1],"train")?F42_TRAIN:
                 !strcmp(part[1],"cal")?F42_CAL:
                 !strcmp(part[1],"test")?F42_TEST:
                 !strcmp(part[1],"novelty")?F42_NOVELTY:
                 !strcmp(part[1],"dev")?F42_DEV:
                 !strcmp(part[1],"novelty_dev")?F42_NOVELTY_DEV:0;
        if(!r->split)goto failed;
        errno=0;unsigned long label=strtoul(part[4],&end,10);
        if(errno || !end || *end || !label || label>UINT32_MAX)goto failed;
        r->class_id=(uint32_t)label;
        if(bounded_copy(r->sample_id,sizeof(r->sample_id),part[2]) ||
           bounded_copy(r->origin_id,sizeof(r->origin_id),part[3]) ||
           bounded_copy(r->png_path,sizeof(r->png_path),part[5]) ||
           bounded_copy(r->sha256,sizeof(r->sha256),part[6]) ||
           bounded_copy(r->source_id,sizeof(r->source_id),part[7]))goto failed;
        ++manifest->count;
    }
    if(ferror(fp) || !manifest->count)goto failed;
    fclose(fp);return 0;
failed:
    fprintf(stderr,"IMG-F4.2 malformed TSV at row %zu; run provenance audit first\n",number);
    fclose(fp);return 1;
}

typedef struct f42_part {
    double *x;
    uint32_t *y;
    uint64_t *ledger;
    const f42_row **records;
    size_t n;
} f42_part;
static void free_part(f42_part *p) {
    free(p->x);free(p->y);free(p->ledger);free(p->records);
    memset(p,0,sizeof(*p));
}
static int alloc_part(f42_part *p,size_t count,size_t dim) {
    if(!count || count>F42_MAX_ROWS || dim>SIZE_MAX/count)return 1;
    p->x=calloc(count*dim,sizeof(double));
    p->y=calloc(count,sizeof(uint32_t));
    p->ledger=calloc(count,sizeof(uint64_t));
    p->records=calloc(count,sizeof(*p->records));
    return !p->x || !p->y || !p->ledger || !p->records;
}

/* Canonical experimental relative multipliers (content, color, spatial).
 * Integer hundredths ensure a stable, locale-independent schema suffix. */
static int custom_weights(const char *mode, double out[3]) {
    unsigned a=0,b=0,c=0;
    char canonical[32];
    if(sscanf(mode,"custom_%3u_%3u_%3u",&a,&b,&c)!=3 ||
       a<25 || a>400 || b<25 || b>400 || c<25 || c>400)return 0;
    snprintf(canonical,sizeof(canonical),"custom_%03u_%03u_%03u",a,b,c);
    if(strcmp(mode,canonical))return 0;
    out[0]=a/100.0;out[1]=b/100.0;out[2]=c/100.0;
    return 1;
}

static int save_requested(unsigned side,vmar_image_representation rep,const char *weights,
                          const vmar_image_policy *p,const vmar_image3232_minmax *scaler,
                          const vmar_proto_model *m,const vmar_proto_calibration *c) {
    const char *dir=getenv("VMAR_IMAGE_SNAPSHOT_DIR");if(!dir||!*dir)return 0;
    const char *provenance=getenv("VMAR_IMAGE_SNAPSHOT_PROVENANCE");if(!provenance)provenance="unattested";
    char path[F42_MAX_PATH];int n=snprintf(path,sizeof(path),"%s/side_%u.vmar",dir,side);
    if(n<0||(size_t)n>=sizeof(path)||vmar_image_model_save(path,side,rep,weights,p,scaler,m,c,provenance)){
        fprintf(stderr,"O5 snapshot save FAILED side=%u\n",side);return 1;
    }
    printf("O5 SNAPSHOT side=%u calibrated=%d\n",side,c!=NULL);return 0;
}

static int run_side(const f42_manifest *manifest,const char *root,
                    unsigned side,vmar_image_representation rep,
                    int development,const vmar_proto_calibration_config *policy,
                    const char *representation, const char *weights, double temperature, double lambda) {
    f42_part part[7]={{0}};
    size_t counts[7]={0},dim=0,k=0;
    uint32_t *catalog=NULL;
    double *pixels=NULL, *weight_vector=NULL;
    vmar_proto_decision *decisions=NULL;
    unsigned char *known=NULL;
    uint32_t *actual=NULL;
    vmar_proto_model *model=NULL;
    vmar_proto_calibration *calibration=NULL;
    vmar_image3232_minmax scaler={.struct_size=sizeof(scaler)};
    char schema[96]={0};
    const char *source=vmar_image_multi_schema_id(side,rep);
    int status=1;
    f42_split known_split=development?F42_DEV:F42_TEST;
    f42_split novelty_split=development?F42_NOVELTY_DEV:F42_NOVELTY;
    const char *phase=development?"dev":"test";
    for(size_t i=0;i<manifest->count;i++)
        if(manifest->rows[i].side==side)counts[manifest->rows[i].split]++;
    if(!counts[F42_TRAIN] && !counts[F42_CAL] &&
       !counts[known_split] && !counts[novelty_split])return 0;
    if(!source || vmar_image_multi_feature_dim(side,rep,&dim) || !dim ||
       !counts[F42_TRAIN] || !counts[F42_CAL] || !counts[known_split] ||
       !counts[novelty_split])goto cleanup;
    const f42_split active[4]={F42_TRAIN,F42_CAL,known_split,novelty_split};
    for(size_t index=0;index<4;index++) {
        size_t split=active[index];
        if(alloc_part(&part[split],counts[split],dim))goto cleanup;
    }
    catalog=calloc(counts[F42_TRAIN],sizeof(*catalog));
    pixels=malloc((size_t)side*side*3u*sizeof(double));
    if(!catalog || !pixels)goto cleanup;
    for(size_t i=0;i<manifest->count;i++) {
        const f42_row *r=&manifest->rows[i];
        if(r->side!=side)continue;
        if(r->split!=F42_TRAIN && r->split!=F42_CAL &&
           r->split!=known_split && r->split!=novelty_split)continue;
        f42_part *p=&part[r->split];size_t n=p->n++;
        char path[F42_MAX_PATH];
        int chars=snprintf(path,sizeof(path),"%s/%s",root,r->png_path);
        if(chars<0 || (size_t)chars>=sizeof(path) ||
           vmar_image_multi_png_read(path,side,pixels,(size_t)side*side*3u)) {
            fprintf(stderr,"IMG-F4.2 failed to read %s\n",r->sample_id);goto cleanup;
        }
        vmar_image_multires_view view={sizeof(view),pixels,(size_t)side*side*3u,
                                       side,VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
        if(vmar_image_multi_extract(&view,rep,p->x+n*dim,dim))goto cleanup;
        p->y[n]=r->class_id;
        p->ledger[n]=vmar_image3232_sample_ledger_id(r->sample_id);
        p->records[n]=r;
        if(!p->ledger[n])goto cleanup;
        if(r->split==F42_TRAIN) {
            size_t j=0;
            while(j<k && catalog[j]!=r->class_id)j++;
            if(j==k)catalog[k++]=r->class_id;
        }
    }
    if(k<2)goto cleanup;
    for(size_t index=1;index<4;index++) {
        size_t split=active[index];
        for(size_t i=0;i<part[split].n;i++) {
            size_t c=0;
            while(c<k && catalog[c]!=part[split].y[i])c++;
            if((split==(size_t)novelty_split && c!=k) ||
               (split!=(size_t)novelty_split && c==k))goto cleanup;
        }
    }
    if(vmar_image3232_minmax_fit(&scaler,part[F42_TRAIN].x,counts[F42_TRAIN],
                                 dim,dim,source) ||
       vmar_image3232_minmax_model_schema(&scaler,schema,sizeof(schema)))goto cleanup;
    vmar_image_natural_weights nw={.struct_size=sizeof(nw)};
    int natural_custom=!strncmp(weights,"nw_",3);
    if(natural_custom && vmar_image_natural_weights_parse(rep,weights,&nw))goto cleanup;
    size_t block[4]={0}, start=0, nb=1;
    const char *names[4]={representation,NULL,NULL,NULL};
    block[0]=dim;
    if(!strcmp(representation,"mixed")) {
        if(side==128) {
            nb=4;block[0]=22;block[1]=10;block[2]=48;block[3]=192;
            names[0]="color";names[1]="spatial";names[2]="blocks4";names[3]="blocks8";
        } else {
            nb=3;block[0]=(size_t)side*side*3;block[1]=side==16?33:22;block[2]=side==16?12:10;
            names[0]="pixels";names[1]="color";names[2]="spatial";
        }
    }
    if(!strcmp(representation,"natural_rgb")) {
        nb=2;block[0]=64;block[1]=48;names[0]="natural";names[1]="rgb_blocks";
    }
    weight_vector=malloc(dim*sizeof(*weight_vector));
    if(!weight_vector)goto cleanup;
    char weighted_schema[96];
    if(vmar_image_weight_plan(side,rep,weights,schema,weight_vector,dim,weighted_schema,sizeof(weighted_schema)))goto cleanup;
    strcpy(schema,weighted_schema);
    size_t sum=0;
    for(size_t b=0;b<nb;b++) {
        sum+=block[b];
        size_t constant=0,near=0;
        for(size_t j=start;j<start+block[b];j++) {
            double span=scaler.maxima[j]-scaler.minima[j];
            if(span==0)constant++;
            else if(span<=1e-12*fmax(1.0,fmax(fabs(scaler.maxima[j]),fabs(scaler.minima[j]))))near++;
        }
        if(!natural_custom)printf("IMG-F4.2-R2-O BLOCK side=%u rep=%s mode=%s family=%s dim=%zu constant=%zu near_constant=%zu factor=%.17g\n",
               side,representation,weights,names[b],block[b],constant,near,weight_vector[start]);
        start+=block[b];
    }
    if(sum!=dim)goto cleanup;
    if(natural_custom) {
        const char *families[]={"mean","deviation","horizontal","vertical","rgb"};
        for(size_t b=0;b<(dim==112?5u:4u);b++){
            size_t constant=0,near=0;
            for(size_t j=0;j<dim;j++)if((j<64?j%4:4)==b){
                double span=scaler.maxima[j]-scaler.minima[j];
                if(span==0)constant++;
                else if(span<=1e-12*fmax(1.,fmax(fabs(scaler.maxima[j]),fabs(scaler.minima[j]))))near++;
            }
            printf("IMG-F4.2-R2-O FAMILY side=%u rep=%s mode=%s family=%s dim=%u constant=%zu near_constant=%zu factor=%.17g\n",side,representation,weights,families[b],b==4?48u:16u,constant,near,weight_vector[b==4?64:b]);
        }
    }
    for(size_t index=0;index<4;index++) {
        size_t split=active[index];
        if(vmar_image3232_minmax_apply(&scaler,part[split].x,part[split].n,dim,
                                       part[split].x,dim,part[split].n*dim))goto cleanup;
        for(size_t i=0;i<part[split].n;i++)for(size_t j=0;j<dim;j++) {
            double *x=&part[split].x[i*dim+j];*x*=weight_vector[j];if(!isfinite(*x))goto cleanup;
        }
    }
    /* Exact equality of actual normalized and weighted vectors, not inferred
       from equality of distances. Only development samples are inspected. */
    for(size_t ix=0;ix<4;ix++) {
        f42_part *p=&part[active[ix]];
        size_t unique=0,cross_class_pairs=0;
        if(p->n>2000){printf("IMG-F4.2-R2-O VECTOR side=%u split=%u SKIPPED rows=%zu (quadratic audit limit)\n",side,(unsigned)active[ix],p->n);continue;}
        for(size_t i=0;i<p->n;i++) {
            int seen=0;
            for(size_t j=0;j<i;j++) {
                size_t z=0;
                while(z<dim && p->x[i*dim+z]==p->x[j*dim+z])z++;
                if(z==dim){seen=1;if(p->y[i]!=p->y[j])cross_class_pairs++;}
            }
            if(!seen)unique++;
        }
        printf("IMG-F4.2-R2-O VECTOR side=%u rep=%s mode=%s split=%u rows=%zu distinct=%zu cross_class_pairs=%zu\n",
               side,representation,weights,(unsigned)active[ix],p->n,unique,cross_class_pairs);
    }
    vmar_image_policy active_policy={sizeof(active_policy),temperature,policy->score_quantile,policy->margin_quantile,policy->radius_quantile,lambda,policy->min_correct,policy->allow_cautious};
    vmar_proto_config config={.struct_size=sizeof(config)};
    if(vmar_image_policy_model_config(&active_policy,dim,k,catalog,schema,&config))goto cleanup;
    vmar_proto_dataset_view train_data={sizeof(train_data),part[F42_TRAIN].x,
        part[F42_TRAIN].y,part[F42_TRAIN].n,dim,dim,schema};
    vmar_proto_dataset_view cal_data={sizeof(cal_data),part[F42_CAL].x,
        part[F42_CAL].y,part[F42_CAL].n,dim,dim,schema};
    vmar_proto_partition_view training={sizeof(training),train_data,part[F42_TRAIN].ledger};
    vmar_proto_partition_view cal={sizeof(cal),cal_data,part[F42_CAL].ledger};
    vmar_proto_status st=vmar_proto_fit_new(&config,&train_data,&model);
    if(st!=VMAR_PROTO_OK) {
        fprintf(stderr,"IMG-F4.2 fit: %s\n",vmar_proto_status_string(st));goto cleanup;
    }
    st=vmar_proto_calibrate_new(model,&training,&cal,policy,&calibration);
    if(st!=VMAR_PROTO_OK) {
        if(st==VMAR_PROTO_ERR_STATE && save_requested(side,rep,weights,&active_policy,&scaler,model,NULL))goto cleanup;
        fprintf(stderr,"IMG-F4.2 calibration: %s (need >=%zu correct CAL rows)\n",
                vmar_proto_status_string(st),policy->min_correct);goto cleanup;
    }
    size_t evaluated=counts[known_split]+counts[novelty_split];
    decisions=calloc(evaluated,sizeof(*decisions));
    known=calloc(evaluated,sizeof(*known));
    actual=calloc(evaluated,sizeof(*actual));
    if(!decisions || !known || !actual)goto cleanup;
    size_t index=0;
    for(size_t index_split=2;index_split<4;index_split++) {
        size_t split=active[index_split];
        f42_part *p=&part[split];
        for(size_t i=0;i<p->n;i++) {
            vmar_proto_matrix_view query={sizeof(query),p->x+i*dim,1,dim,dim,schema};
            decisions[index].struct_size=sizeof(*decisions);
            st=vmar_image_policy_decide(&active_policy,model,calibration,&query,&decisions[index]);
            if(st!=VMAR_PROTO_OK)goto cleanup;
            known[index]=split==(size_t)known_split?1:0;
            actual[index]=p->y[i];
            const f42_row *record=p->records[i];
            if(!record)goto cleanup;
            printf("IMG-F4.2-R2-O CASE side=%u rep=%s phase=%s id=%s origin=%s "
                   "split=%s true=%u predicted=%u decision=%d reason=%d "
                   "score=%.17g margin=%.17g distance=%.17g radius=%.17g\n",
                   side,representation,phase,record->sample_id,record->origin_id,
                   split==(size_t)known_split?"known":"novelty",p->y[i],
                   decisions[index].predicted_class_id,(int)decisions[index].kind,
                   (int)decisions[index].reason,decisions[index].best_score,
                   decisions[index].margin,decisions[index].winning_distance,
                   decisions[index].winning_radius);
            index++;
        }
    }
    vmar_image3232_decision_report report={.struct_size=sizeof(report)};
    if(vmar_image3232_evaluate_decisions(decisions,known,actual,evaluated,&report))
        goto cleanup;
    for(size_t c=0;c<k;c++) {
        size_t total=0,correct=0,wrong=0,cautious=0,rejected=0;
        for(size_t i=0;i<part[known_split].n;i++) {
            if(actual[i]!=catalog[c])continue;
            total++;
            if(decisions[i].kind==VMAR_PROTO_ACCEPT) {
                if(decisions[i].predicted_class_id==catalog[c])correct++;
                else wrong++;
            } else if(decisions[i].kind==VMAR_PROTO_CAUTIOUS_ACCEPT)cautious++;
            else rejected++;
        }
        printf("IMG-F4.2-R2-O CLASS side=%u rep=%s phase=%s class=%u total=%zu "
               "correct_confident=%zu wrong_confident=%zu cautious=%zu rejected=%zu\n",
               side,representation,phase,catalog[c],total,correct,wrong,cautious,rejected);
    }
    /* Known-class confusion among confident accepted decisions, plus explicit
     * class assignments of accepted unknown images. The other outcomes remain
     * visible in CLASS and REPORT and must not be silently misclassified. */
    for(size_t a=0;a<k;a++) {
        for(size_t b=0;b<k;b++) {
            size_t count=0;
            for(size_t i=0;i<part[known_split].n;i++) {
                if(actual[i]==catalog[a] &&
                   decisions[i].kind==VMAR_PROTO_ACCEPT &&
                   decisions[i].predicted_class_id==catalog[b])count++;
            }
            printf("IMG-F4.2-R2-O CONFUSION side=%u rep=%s phase=%s "
                   "true=%u predicted=%u confident=%zu\n",
                   side,representation,phase,catalog[a],catalog[b],count);
        }
    }
    for(size_t b=0;b<k;b++) {
        size_t count=0;
        for(size_t i=part[known_split].n;i<evaluated;i++) {
            if(decisions[i].kind==VMAR_PROTO_ACCEPT &&
               decisions[i].predicted_class_id==catalog[b])count++;
        }
        printf("IMG-F4.2-R2-O UNKNOWN_ASSIGN side=%u rep=%s phase=%s "
               "predicted=%u confident=%zu\n",
               side,representation,phase,catalog[b],count);
    }
    printf("IMG-F4.2-R2-O REPORT side=%u rep=%s phase=%s train=%zu cal=%zu known=%zu "
           "novelty=%zu classes=%zu dim=%zu known_confident=%zu "
           "correct_confident_known=%zu known_cautious=%zu known_rejected=%zu "
           "unknown_confident=%zu unknown_cautious=%zu unknown_rejected=%zu "
           "confident_coverage=%.17g novelty_rejection=%.17g "
           "selective_accuracy=%.17g schema=%s\n",
           side,representation,phase,counts[F42_TRAIN],counts[F42_CAL],
           counts[known_split],counts[novelty_split],k,dim,report.known_confident,
           report.correctly_confident_known,report.known_cautious,report.known_rejected,
           report.unknown_confident,report.unknown_cautious,report.unknown_rejected,
           report.known_confident_coverage,report.novelty_rejection_rate,
           report.selective_accuracy,schema);
    if(save_requested(side,rep,weights,&active_policy,&scaler,model,calibration))goto cleanup;
    status=0;
cleanup:
    if(status)fprintf(stderr,"IMG-F4.2-R2 FAILED side=%u rep=%s phase=%s\n",side,representation,phase);
    free(actual);free(known);free(decisions);
    free(catalog);free(pixels);free(weight_vector);
    vmar_proto_calibration_destroy(calibration);
    vmar_proto_model_destroy(model);
    vmar_image3232_minmax_destroy(&scaler);
    for(size_t split=1;split<=6;split++)free_part(&part[split]);
    return status;
}

int main(int argc,char **argv) {
    if(argc!=11 && argc!=13) {
        fprintf(stderr,"usage: %s audited.tsv png_root [color|spatial|mixed|natural|natural_rgb] "
                "dev score_quantile margin_quantile radius_quantile weights temperature lambda(0=legacy) [min_correct allow_cautious]\n",argv[0]);
        return 2;
    }
    if(strcmp(argv[3],"color") && strcmp(argv[3],"spatial") &&
       strcmp(argv[3],"mixed") && strcmp(argv[3],"natural") && strcmp(argv[3],"natural_rgb"))return 2;
    int development=!strcmp(argv[4],"dev");
    if(!development)return 2;
    const char *weights=argv[8];
    double custom[3];
    int natural_mode=!strcmp(argv[3],"natural") || !strcmp(argv[3],"natural_rgb");
    vmar_image_natural_weights nw={.struct_size=sizeof(nw)};
    int natural_custom=natural_mode && !vmar_image_natural_weights_parse(!strcmp(argv[3],"natural")?VMAR_IMAGE_REP_NATURAL64:VMAR_IMAGE_REP_NATURAL_RGB112,weights,&nw);
    if(!natural_custom && strcmp(weights,"legacy") && strcmp(weights,"balanced") && strcmp(weights,"color_focus") && strcmp(weights,"structure_focus") && !custom_weights(weights,custom))return 2;
    if(!natural_custom && strcmp(argv[3],"mixed") && strcmp(weights,"legacy"))return 2;
    char *end=NULL;
    double temperature=strtod(argv[9],&end);
    if(end==argv[9] || *end || !isfinite(temperature) || temperature<=0)return 2;
    double lambda=strtod(argv[10],&end);
    if(end==argv[10] || *end || !isfinite(lambda) || lambda<0)return 2;
    double quantile[3]={0};
    for(size_t i=0;i<3;i++) {
        char *end=NULL;
        errno=0;
        quantile[i]=strtod(argv[5+i],&end);
        if(errno || !end || *end || !isfinite(quantile[i]) ||
           quantile[i]<0.0 || quantile[i]>1.0)return 2;
    }
    size_t min_correct=4;unsigned char allow=1;
    if(argc==13){
        char *e=NULL;errno=0;unsigned long x=strtoul(argv[11],&e,10);
        if(errno||e==argv[11]||*e||!x||x>F42_MAX_ROWS||(strcmp(argv[12],"0")&&strcmp(argv[12],"1")))return 2;
        min_correct=x;allow=(unsigned char)(argv[12][0]-'0');
    }
    vmar_image_policy cfg={sizeof(cfg),temperature,quantile[0],quantile[1],quantile[2],lambda,min_correct,allow};
    vmar_proto_calibration_config policy={.struct_size=sizeof(policy)};
    if(vmar_image_policy_calibration(&cfg,&policy))return 2;
    f42_manifest manifest={0};
    if(read_manifest(argv[1],&manifest) || verify_manifest(&manifest)){
        free(manifest.rows);return 2;
    }
    for(size_t i=0;i<manifest.count;i++) {
        if(manifest.rows[i].split==F42_TEST || manifest.rows[i].split==F42_NOVELTY){
            fprintf(stderr,"R2-O refuses final partitions\n");free(manifest.rows);return 2;
        }
    }
    int status=0;
    for(size_t side=16;side<=128;side*=2) {
        if(side==64)continue;
        vmar_image_representation rep=!strcmp(argv[3],"color")?VMAR_IMAGE_REP_COLOR:
            !strcmp(argv[3],"spatial")?VMAR_IMAGE_REP_SPATIAL:
            !strcmp(argv[3],"natural")?VMAR_IMAGE_REP_NATURAL64:
            !strcmp(argv[3],"natural_rgb")?VMAR_IMAGE_REP_NATURAL_RGB112:
            side==128?VMAR_IMAGE_REP_MIXED_MULTISCALE:VMAR_IMAGE_REP_MIXED;
        if(run_side(&manifest,argv[2],(unsigned)side,rep,development,&policy,argv[3],weights,temperature,lambda))status=1;
    }
    free(manifest.rows);
    if(!status)printf("IMG-F4.2-R2 %s COMPLETED: math=vMAR.Prototypes "
                      "(dev policy search MUST NOT use final test)\n",
                      development?"DEVELOPMENT":"FROZEN TEST");
    return status;
}
