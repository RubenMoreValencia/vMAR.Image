#include "vmar_image/dataset3232.h"
#include "vmar_image/png3232.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_MANIFEST_ROWS 1000000u

static int safe_product(size_t a, size_t b, size_t *out) {
    if (a && b>SIZE_MAX/a) return 0;
    *out=a*b;return 1;
}

static int valid_schema(const char *s) {
    size_t n;
    if (!s) return 0;
    for(n=0;n<96 && s[n];++n) {}
    if (!n || n>=96) return 0;
    for(size_t i=0;i<n;++i) {
        unsigned char c=(unsigned char)s[i];
        if (!(c>='a'&&c<='z') && !(c>='A'&&c<='Z') &&
            !(c>='0'&&c<='9') && c!='_' && c!='-') return 0;
    }
    return 1;
}

static int copy_field(char *dst, size_t capacity, const char *src) {
    size_t n=strlen(src);
    if (!n || n>=capacity) return 0;
    memcpy(dst,src,n+1u);
    return 1;
}

static int parse_csv_row(char *line, vmar_image3232_record *record) {
    char *fields[5], *p=line, *end;
    unsigned long cid;
    for(size_t i=0;i<5;++i) {
        fields[i]=p;
        if (i<4) {
            p=strchr(p,',');
            if (!p) return 0;
            *p++='\0';
        }
    }
    if (strchr(fields[4],',')) return 0;
    if (!copy_field(record->sample_id,sizeof(record->sample_id),fields[0]) ||
        !copy_field(record->origin_id,sizeof(record->origin_id),fields[1]) ||
        !copy_field(record->png_path,sizeof(record->png_path),fields[4])) return 0;
    if (strcmp(fields[2],"train")==0) record->split=VMAR_IMAGE3232_TRAIN;
    else if (strcmp(fields[2],"cal")==0) record->split=VMAR_IMAGE3232_CALIBRATION;
    else if (strcmp(fields[2],"test")==0) record->split=VMAR_IMAGE3232_TEST;
    else return 0;
    if (!*fields[3] || fields[3][0]=='-' || fields[3][0]=='+' ) return 0;
    errno=0;
    cid=strtoul(fields[3],&end,10);
    if (errno || *end || cid>UINT32_MAX) return 0;
    record->class_id=(uint32_t)cid;
    return 1;
}

static int compare_sample(const void *a, const void *b) {
    const vmar_image3232_record *aa=*(const vmar_image3232_record *const*)a;
    const vmar_image3232_record *bb=*(const vmar_image3232_record *const*)b;
    return strcmp(aa->sample_id,bb->sample_id);
}

static int compare_origin(const void *a, const void *b) {
    const vmar_image3232_record *aa=*(const vmar_image3232_record *const*)a;
    const vmar_image3232_record *bb=*(const vmar_image3232_record *const*)b;
    return strcmp(aa->origin_id,bb->origin_id);
}

static int compare_uint32(const void *a, const void *b) {
    uint32_t x=*(const uint32_t*)a,y=*(const uint32_t*)b;
    return (x>y)-(x<y);
}

void vmar_image3232_manifest_destroy(vmar_image3232_manifest *manifest) {
    if (!manifest || manifest->struct_size!=sizeof(*manifest)) return;
    free(manifest->records);
    manifest->records=NULL;
    manifest->count=manifest->train_count=manifest->calibration_count=manifest->test_count=0;
}

vmar_image_status vmar_image3232_manifest_read(
    const char *csv_path, vmar_image3232_manifest *out_manifest) {
    vmar_image3232_manifest work={sizeof(work),NULL,0,0,0,0};
    vmar_image3232_record **sorted=NULL;
    uint32_t *train_classes=NULL;
    FILE *f=NULL;
    char line[2048];
    size_t capacity=0;
    vmar_image_status status=VMAR_IMAGE_ERR_FORMAT;
    if (!csv_path || !out_manifest || out_manifest->struct_size!=sizeof(*out_manifest) ||
        out_manifest->records) return VMAR_IMAGE_ERR_ARGUMENT;
    f=fopen(csv_path,"rb");
    if (!f) return VMAR_IMAGE_ERR_IO;
    if (!fgets(line,sizeof(line),f)) goto done;
    size_t header_len=strlen(line);
    if (header_len && line[header_len-1u]=='\n') line[--header_len]='\0';
    if (header_len && line[header_len-1u]=='\r') line[--header_len]='\0';
    if (strcmp(line,"sample_id,origin_id,split,class_id,png_path")!=0) {
        /* Exact field names are intentional; LF and CRLF are accepted. */
        goto done;
    }
    while(fgets(line,sizeof(line),f)) {
        size_t n=strlen(line);
        if (!n || (line[n-1]!='\n' && !feof(f)) || work.count>=MAX_MANIFEST_ROWS) goto done;
        if (line[n-1]=='\n') line[--n]='\0';
        if (n && line[n-1]=='\r') line[n-1]='\0';
        if (!*line) goto done;
        if (work.count==capacity) {
            size_t next=capacity?capacity*2u:32u;
            if (next>MAX_MANIFEST_ROWS) next=MAX_MANIFEST_ROWS;
            vmar_image3232_record *newrows=realloc(work.records,next*sizeof(*newrows));
            if (!newrows) {status=VMAR_IMAGE_ERR_ALLOC;goto done;}
            work.records=newrows;capacity=next;
        }
        vmar_image3232_record record={0};
        if (!parse_csv_row(line,&record)) goto done;
        work.records[work.count++]=record;
        if (record.split==VMAR_IMAGE3232_TRAIN) ++work.train_count;
        else if (record.split==VMAR_IMAGE3232_CALIBRATION) ++work.calibration_count;
        else ++work.test_count;
    }
    if (ferror(f)) {status=VMAR_IMAGE_ERR_IO;goto done;}
    if (!work.train_count || !work.test_count) goto done;
    sorted=malloc(work.count*sizeof(*sorted));
    train_classes=malloc(work.train_count*sizeof(*train_classes));
    if (!sorted || !train_classes) {status=VMAR_IMAGE_ERR_ALLOC;goto done;}
    for(size_t i=0,j=0;i<work.count;++i) {
        sorted[i]=&work.records[i];
        if (work.records[i].split==VMAR_IMAGE3232_TRAIN)
            train_classes[j++]=work.records[i].class_id;
    }
    qsort(sorted,work.count,sizeof(*sorted),compare_sample);
    for(size_t i=1;i<work.count;++i)
        if (!strcmp(sorted[i-1]->sample_id,sorted[i]->sample_id)) goto done;
    qsort(sorted,work.count,sizeof(*sorted),compare_origin);
    for(size_t i=1;i<work.count;++i)
        if (!strcmp(sorted[i-1]->origin_id,sorted[i]->origin_id) &&
            sorted[i-1]->split!=sorted[i]->split) goto done;
    qsort(train_classes,work.train_count,sizeof(*train_classes),compare_uint32);
    for(size_t i=0;i<work.count;++i)
        if (work.records[i].split!=VMAR_IMAGE3232_TRAIN &&
            !bsearch(&work.records[i].class_id,train_classes,work.train_count,
                     sizeof(*train_classes),compare_uint32)) goto done;
    *out_manifest=work;
    work.records=NULL;
    status=VMAR_IMAGE_OK;
done:
    free(sorted);
    free(train_classes);
    free(work.records);
    if (fclose(f)!=0 && status==VMAR_IMAGE_OK) {
        vmar_image3232_manifest_destroy(out_manifest);
        status=VMAR_IMAGE_ERR_IO;
    }
    return status;
}

vmar_image_status vmar_image3232_manifest_extract(
    const vmar_image3232_manifest *manifest, const char *images_root,
    vmar_image3232_representation representation,
    double *out_features, size_t output_stride_doubles, size_t output_capacity_doubles) {
    size_t dim,total;
    double pixels[VMAR_IMAGE3232_PIXELS];
    char path[4096];
    if (!manifest || manifest->struct_size!=sizeof(*manifest) ||
        !manifest->records || !manifest->count || !images_root || !out_features)
        return VMAR_IMAGE_ERR_ARGUMENT;
    if (vmar_image3232_feature_dim(representation,&dim)!=VMAR_IMAGE_OK)
        return VMAR_IMAGE_ERR_ARGUMENT;
    if (output_stride_doubles<dim || !safe_product(manifest->count-1u,output_stride_doubles,&total) ||
        total>SIZE_MAX-dim || output_capacity_doubles<total+dim)
        return VMAR_IMAGE_ERR_CAPACITY;
    for(size_t i=0;i<manifest->count;++i) {
        int n=snprintf(path,sizeof(path),"%s/%s",images_root,manifest->records[i].png_path);
        if (n<0 || (size_t)n>=sizeof(path)) return VMAR_IMAGE_ERR_CAPACITY;
        vmar_image_status st=vmar_image3232_png_read(path,pixels,VMAR_IMAGE3232_PIXELS);
        if (st!=VMAR_IMAGE_OK) return st;
        vmar_image3232_view view={sizeof(view),pixels,VMAR_IMAGE3232_PIXELS,
                                  VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR};
        st=vmar_image3232_extract(&view,representation,out_features+i*output_stride_doubles,dim);
        if (st!=VMAR_IMAGE_OK) return st;
    }
    return VMAR_IMAGE_OK;
}

void vmar_image3232_minmax_destroy(vmar_image3232_minmax *scaler) {
    if (!scaler || scaler->struct_size!=sizeof(*scaler)) return;
    free(scaler->minima);free(scaler->maxima);
    scaler->minima=scaler->maxima=NULL;
    scaler->feature_dim=0;
    scaler->source_schema[0]='\0';
}

static int scaler_empty(const vmar_image3232_minmax *s) {
    return s && s->struct_size==sizeof(*s) && !s->minima && !s->maxima;
}

static int scaler_valid(const vmar_image3232_minmax *s) {
    if (!s || s->struct_size!=sizeof(*s) || !s->minima || !s->maxima ||
        !s->feature_dim || !valid_schema(s->source_schema)) return 0;
    for(size_t i=0;i<s->feature_dim;++i)
        if (!isfinite(s->minima[i]) || !isfinite(s->maxima[i]) ||
            s->minima[i]>s->maxima[i] || !isfinite(s->maxima[i]-s->minima[i])) return 0;
    return 1;
}

vmar_image_status vmar_image3232_minmax_fit(
    vmar_image3232_minmax *out_scaler,const double *train,
    size_t train_count,size_t feature_dim,size_t train_stride_doubles,
    const char *source_schema) {
    size_t total;
    double *mn=NULL,*mx=NULL;
    if (!scaler_empty(out_scaler) || !train || !train_count || !feature_dim ||
        !valid_schema(source_schema) || train_stride_doubles<feature_dim ||
        !safe_product(train_count-1u,train_stride_doubles,&total) ||
        total>SIZE_MAX-feature_dim || feature_dim>1000000u)
        return VMAR_IMAGE_ERR_ARGUMENT;
    mn=malloc(feature_dim*sizeof(*mn));mx=malloc(feature_dim*sizeof(*mx));
    if (!mn || !mx) {free(mn);free(mx);return VMAR_IMAGE_ERR_ALLOC;}
    for(size_t j=0;j<feature_dim;++j) mn[j]=INFINITY,mx[j]=-INFINITY;
    for(size_t i=0;i<train_count;++i) for(size_t j=0;j<feature_dim;++j) {
        double v=train[i*train_stride_doubles+j];
        if (!isfinite(v)) {free(mn);free(mx);return VMAR_IMAGE_ERR_NUMERIC;}
        if (v<mn[j]) mn[j]=v;
        if (v>mx[j]) mx[j]=v;
    }
    for(size_t j=0;j<feature_dim;++j)
        if (!isfinite(mx[j]-mn[j])) {free(mn);free(mx);return VMAR_IMAGE_ERR_NUMERIC;}
    out_scaler->feature_dim=feature_dim;
    memcpy(out_scaler->source_schema,source_schema,strlen(source_schema)+1u);
    out_scaler->minima=mn;out_scaler->maxima=mx;
    return VMAR_IMAGE_OK;
}

static uint64_t hash_u64(uint64_t hash,uint64_t value) {
    for(unsigned int j=0;j<8u;++j) {
        hash ^= (unsigned char)(value & UINT64_C(255));
        hash *= UINT64_C(1099511628211);
        value >>= 8u;
    }
    return hash;
}

vmar_image_status vmar_image3232_minmax_model_schema(
    const vmar_image3232_minmax *scaler,char *out_schema,size_t schema_capacity) {
    uint64_t hash=UINT64_C(14695981039346656037);
    char schema[96];
    int n;
    if (!scaler_valid(scaler) || !out_schema) return VMAR_IMAGE_ERR_ARGUMENT;
    for(const unsigned char *p=(const unsigned char*)scaler->source_schema;*p;++p) {
        hash^=*p;hash*=UINT64_C(1099511628211);
    }
    hash=hash_u64(hash,(uint64_t)scaler->feature_dim);
    for(size_t i=0;i<scaler->feature_dim;++i) {
        uint64_t bits;
        memcpy(&bits,&scaler->minima[i],sizeof(bits));hash=hash_u64(hash,bits);
        memcpy(&bits,&scaler->maxima[i],sizeof(bits));hash=hash_u64(hash,bits);
    }
    n=snprintf(schema,sizeof(schema),"%s_mm_%016llx_v1",
               scaler->source_schema,(unsigned long long)hash);
    if (n<0 || n>=96) return VMAR_IMAGE_ERR_CAPACITY;
    if (schema_capacity<(size_t)n+1u) return VMAR_IMAGE_ERR_CAPACITY;
    memcpy(out_schema,schema,(size_t)n+1u);
    return VMAR_IMAGE_OK;
}

vmar_image_status vmar_image3232_minmax_apply(
    const vmar_image3232_minmax *scaler,const double *input,
    size_t sample_count,size_t input_stride_doubles,
    double *output,size_t output_stride_doubles,size_t output_capacity_doubles) {
    size_t input_last,output_last;
    if (!scaler_valid(scaler) || !input || !output || !sample_count ||
        input_stride_doubles<scaler->feature_dim || output_stride_doubles<scaler->feature_dim ||
        !safe_product(sample_count-1u,output_stride_doubles,&output_last) ||
        output_last>SIZE_MAX-scaler->feature_dim ||
        !safe_product(sample_count-1u,input_stride_doubles,&input_last) ||
        input_last>SIZE_MAX-scaler->feature_dim ||
        (input==output && input_stride_doubles!=output_stride_doubles))
        return VMAR_IMAGE_ERR_ARGUMENT;
    if (output_capacity_doubles<output_last+scaler->feature_dim)
        return VMAR_IMAGE_ERR_CAPACITY;
    for(size_t i=0;i<sample_count;++i) for(size_t j=0;j<scaler->feature_dim;++j)
        if (!isfinite(input[i*input_stride_doubles+j])) return VMAR_IMAGE_ERR_NUMERIC;
    for(size_t i=0;i<sample_count;++i) for(size_t j=0;j<scaler->feature_dim;++j) {
        double den=scaler->maxima[j]-scaler->minima[j];
        double v=(input[i*input_stride_doubles+j]-scaler->minima[j])/(den==0.0?1.0:den);
        output[i*output_stride_doubles+j]=v<0.0?0.0:v>1.0?1.0:v;
    }
    return VMAR_IMAGE_OK;
}

vmar_image_status vmar_image3232_minmax_save(
    const vmar_image3232_minmax *scaler,const char *path) {
    FILE *f;
    int failed=0;
    if (!scaler_valid(scaler) || !path) return VMAR_IMAGE_ERR_ARGUMENT;
    f=fopen(path,"wb");
    if (!f) return VMAR_IMAGE_ERR_IO;
    if (fprintf(f,"VMAR_IMAGE_MINMAX_V1 %zu %s\n",scaler->feature_dim,
                scaler->source_schema)<0) failed=1;
    for(size_t i=0;i<scaler->feature_dim && !failed;++i)
        if (fprintf(f,"%.17g %.17g\n",scaler->minima[i],scaler->maxima[i])<0) failed=1;
    if (fclose(f)!=0) failed=1;
    return failed?VMAR_IMAGE_ERR_IO:VMAR_IMAGE_OK;
}

vmar_image_status vmar_image3232_minmax_load(
    vmar_image3232_minmax *out_scaler,const char *path,
    const char *expected_source_schema,size_t expected_feature_dim) {
    char tag[32],schema[96],tail[2];
    size_t dim;
    FILE *f;
    double *mn=NULL,*mx=NULL;
    vmar_image_status status=VMAR_IMAGE_ERR_FORMAT;
    if (!scaler_empty(out_scaler) || !path || !valid_schema(expected_source_schema) ||
        !expected_feature_dim || expected_feature_dim>1000000u)
        return VMAR_IMAGE_ERR_ARGUMENT;
    f=fopen(path,"rb");
    if (!f) return VMAR_IMAGE_ERR_IO;
    if (fscanf(f,"%31s %zu %95s",tag,&dim,schema)!=3 ||
        strcmp(tag,"VMAR_IMAGE_MINMAX_V1") ||
        strcmp(schema,expected_source_schema) || dim!=expected_feature_dim) goto done;
    mn=malloc(dim*sizeof(*mn));mx=malloc(dim*sizeof(*mx));
    if (!mn || !mx) {status=VMAR_IMAGE_ERR_ALLOC;goto done;}
    for(size_t j=0;j<dim;++j)
        if (fscanf(f,"%lf %lf",&mn[j],&mx[j])!=2 ||
            !isfinite(mn[j]) || !isfinite(mx[j]) || mn[j]>mx[j] ||
            !isfinite(mx[j]-mn[j])) goto done;
    if (fscanf(f,"%1s",tail)!=EOF) goto done;
    out_scaler->minima=mn;out_scaler->maxima=mx;
    out_scaler->feature_dim=dim;
    memcpy(out_scaler->source_schema,schema,strlen(schema)+1u);
    mn=mx=NULL;
    status=VMAR_IMAGE_OK;
done:
    free(mn);free(mx);
    if (fclose(f)!=0 && status==VMAR_IMAGE_OK) {
        vmar_image3232_minmax_destroy(out_scaler);
        status=VMAR_IMAGE_ERR_IO;
    }
    return status;
}
