#define _POSIX_C_SOURCE 200809L
#include "vmar_image/checkpoint.h"
#include "vmar_image/png_multi.h"
#include "vmar_image/interpretation.h"
#include <inttypes.h>
#include <sys/types.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct row {int role;uint64_t id;uint32_t label;char *path;} row;
/* roles: 0=train, -1=cal, -2=held-out/reserved, positive=reviewed event. */
static row *read_plan(const char *path,size_t *n){
    FILE *f=fopen(path,"r");if(!f)return NULL;row *r=NULL;char *line=NULL;size_t cap=0;ssize_t len;*n=0;
    while((len=getline(&line,&cap,f))>=0){while(len&&(line[len-1]=='\n'||line[len-1]=='\r'))line[--len]=0;int role=0,off=0;uint64_t id=0;uint32_t label=0;
        if(sscanf(line,"%d\t%" SCNu64 "\t%" SCNu32 "\t%n",&role,&id,&label,&off)!=3||!off||!id||role< -2||role>1000000||!line[off]||*n>=1000000)goto fail;
        for(size_t i=0;i<*n;i++)if(r[i].id==id)goto fail;
        row *next=realloc(r,(*n+1)*sizeof(*r));if(!next)goto fail;r=next;r[*n]=(row){role,id,label,strdup(line+off)};if(!r[*n].path)goto fail;(*n)++;
    }free(line);fclose(f);return r;
fail:for(size_t i=0;i<*n;i++)free(r[i].path);free(r);free(line);fclose(f);return NULL;
}
static int features(const vmar_image_model *m,const vmar_image_model_description *d,const row *r,double *pixels,double *out,size_t D){size_t n=(size_t)d->side*d->side*3;vmar_image_multires_view v={sizeof(v),pixels,n,d->side,VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};return vmar_image_multi_png_read(r->path,d->side,pixels,n)||vmar_image_model_transform(m,&v,out,D);}
static void receipt(const vmar_proto_incremental_state *s,const vmar_proto_revision_calibration *c){vmar_proto_incremental_description d={.struct_size=sizeof(d)};vmar_proto_ledger l={.struct_size=sizeof(l)};vmar_proto_incremental_describe(s,&d);vmar_proto_incremental_ledger(s,&l);printf("O5E revision=%" PRIu64 " train=%zu origins=%zu reserved=%zu events=%zu ledger=%016" PRIx64 " calibrated=%d\n",d.revision,d.trained_samples,l.origin_count,l.reserved_count,l.event_count,l.identity,c!=NULL);for(size_t i=0;i<l.event_count;i++)printf("O5E EVENT id=%" PRIu64 " added=%zu\n",l.events[i],l.event_sizes[i]);for(size_t i=0;i<d.class_count;i++)printf("O5E CLASS id=%u count=%zu\n",d.class_ids[i],d.class_counts[i]);}
static int step(const char *input,const char *plan,int stage,const char *dest,const char *preview,const char *provenance){
    vmar_image_model *m=NULL;vmar_proto_incremental_state *s=NULL,*next=NULL;vmar_proto_revision_calibration *old=NULL,*cal=NULL;size_t n=0;row *r=read_plan(plan,&n);int rc=1;double *x=NULL,*pixels=NULL;uint32_t *labels=NULL;uint64_t *ids=NULL,*reserved=NULL;size_t t=0,c=0,b=0,rv=0;
    if(!r||!n)goto done;
    if(stage==0){if(vmar_image_model_load(input,&m))goto done;}else if(vmar_image_checkpoint_load(input,&m,&s,&old))goto done;
    vmar_image_model_description d={.struct_size=sizeof(d)};vmar_proto_description p={.struct_size=sizeof(p)};if(vmar_image_model_describe(m,&d)||vmar_proto_model_describe(d.prototypes,&p))goto done;
    size_t D=p.feature_dim;if(n>SIZE_MAX/sizeof(double)/D)goto done;
    x=malloc(n*D*sizeof(double));pixels=malloc((size_t)d.side*d.side*3*sizeof(double));labels=malloc(n*sizeof(*labels));ids=malloc(n*sizeof(*ids));reserved=malloc(n*sizeof(*reserved));if(!x||!pixels||!labels||!ids||!reserved)goto done;
    for(size_t i=0;i<n;i++)if(r[i].role<0)reserved[rv++]=r[i].id;
    /* Train reference in base order followed by event order; calibrate separately. */
    for(int k=0;k<=stage;k++)for(size_t i=0;i<n;i++)if(r[i].role==k){if(features(m,&d,&r[i],pixels,x+t*D,D))goto done;ids[t]=r[i].id;labels[t++]=r[i].label;if(k==stage)b++;}
    if(!t||!b)goto done;
    for(size_t i=0;i<n;i++)if(r[i].role==-1){if(features(m,&d,&r[i],pixels,x+(t+c)*D,D))goto done;ids[t+c]=r[i].id;labels[t+c++]=r[i].label;}
    if(!c)goto done;
    if(!stage){if(t!=p.trained_samples||vmar_image_incremental_begin(m,ids,reserved,rv,&s))goto done;}
    else{vmar_proto_incremental_description prior={.struct_size=sizeof(prior)};vmar_proto_ledger ledger={.struct_size=sizeof(ledger)};if(vmar_proto_incremental_describe(s,&prior)||vmar_proto_incremental_ledger(s,&ledger)||prior.revision!=(uint64_t)(stage-1)||ledger.origin_count!=t-b||ledger.reserved_count!=rv||memcmp(ledger.origins,ids,(t-b)*sizeof(uint64_t))||memcmp(ledger.reserved,reserved,rv*sizeof(uint64_t)))goto done;
        vmar_proto_dataset_view bd={sizeof(bd),x+(t-b)*D,labels+t-b,b,D,D,p.schema_id};vmar_proto_incremental_batch batch={sizeof(batch),bd,ids+t-b,(uint64_t)stage};vmar_proto_incremental_receipt rec={.struct_size=sizeof(rec)};if(vmar_proto_incremental_update_new(s,&batch,&next,&rec))goto done;
        /* Check the stale guard on a real transformed row before recalibrating. */
        if(old){vmar_proto_matrix_view q={sizeof(q),x,1,D,D,p.schema_id};vmar_proto_decision dec={.struct_size=sizeof(dec)};if(vmar_proto_incremental_decide_calibrated(next,old,&q,&dec)==VMAR_PROTO_OK)goto done;}
        vmar_proto_incremental_destroy(s);s=next;next=NULL;
    }
    vmar_proto_dataset_view td={sizeof(td),x,labels,t,D,D,p.schema_id},cd={sizeof(cd),x+t*D,labels+t,c,D,D,p.schema_id};vmar_proto_partition_view tr={sizeof(tr),td,ids},ca={sizeof(ca),cd,ids+t};
    if(vmar_image_incremental_recalibrate(m,s,&tr,&ca,&cal)){fprintf(stderr,"O5E recalibration failed; parent preserved\n");goto done;}
    for(size_t i=0;i<t+c;i++){printf("O5E VECTOR id=%" PRIu64 " label=%u split=%s values=",ids[i],labels[i],i<t?"train":"cal");for(size_t j=0;j<D;j++)printf("%s%.17g",j?",":"",x[i*D+j]);putchar('\n');}
    if(vmar_image_checkpoint_save(dest,m,s,cal,provenance)||vmar_image_incremental_export(preview,m,s,cal,provenance))goto done;
    receipt(s,cal);rc=0;
done:free(x);free(pixels);free(labels);free(ids);free(reserved);if(r){for(size_t i=0;i<n;i++)free(r[i].path);free(r);}vmar_image_model_destroy(m);vmar_proto_incremental_destroy(s);vmar_proto_incremental_destroy(next);vmar_proto_revision_calibration_destroy(old);vmar_proto_revision_calibration_destroy(cal);if(rc)fprintf(stderr,"O5E step failed; verify declared references, revision, calibration and paths\n");return rc;
}
int main(int argc,char **argv){
    if(argc==8&&!strcmp(argv[1],"step")){char *end=NULL;errno=0;long n=strtol(argv[4],&end,10);if(errno||*end||n<0||n>1000000)return 2;return step(argv[2],argv[3],(int)n,argv[5],argv[6],argv[7]);}
    if((argc==3&&!strcmp(argv[1],"inspect"))||(argc==4&&!strcmp(argv[1],"export"))){vmar_image_model *m=NULL;vmar_proto_incremental_state *s=NULL;vmar_proto_revision_calibration *c=NULL;int rc=vmar_image_checkpoint_load(argv[2],&m,&s,&c)!=VMAR_IMAGE_OK;if(!rc){receipt(s,c);if(argc==4)rc=vmar_image_model_save_loaded(argv[3],m)!=VMAR_IMAGE_OK;}vmar_image_model_destroy(m);vmar_proto_incremental_destroy(s);vmar_proto_revision_calibration_destroy(c);return rc;}
    fprintf(stderr,"usage: %s step input plan.tsv revision checkpoint preview.vmar provenance | inspect checkpoint | export checkpoint output.vmar\n",argv[0]);return 2;
}
