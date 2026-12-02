#include "vmar_image/multires.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define COLOR16 33u
#define SPATIAL16 12u
#define COLOR128 22u
#define SPATIAL128 10u

static int supported(uint32_t side) {return side==16u || side==32u || side==128u;}
static int layout_ok(vmar_image3232_layout l) {
    return l==VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR ||
           l==VMAR_IMAGE3232_RGB_INTERLEAVED_ROW_MAJOR;
}
static int overlaps(const void *a,size_t an,const void *b,size_t bn) {
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    if(an>UINTPTR_MAX-x || bn>UINTPTR_MAX-y)return 1;
    return x<y+bn && y<x+an;
}
static double at(const vmar_image_multires_view *v,size_t row,size_t col,size_t channel) {
    size_t s=v->side,p=s*s;
    if(v->layout==VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR)
        return v->pixels[channel*p+col*s+row];
    return v->pixels[(row*s+col)*3u+channel];
}
static void pixels(const vmar_image_multires_view *v,double *out) {
    size_t s=v->side,p=s*s;
    if(v->layout==VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR) {
        memcpy(out,v->pixels,3u*p*sizeof(double));return;
    }
    for(size_t c=0;c<3;++c)for(size_t col=0;col<s;++col)
        for(size_t row=0;row<s;++row)out[c*p+col*s+row]=at(v,row,col,c);
}
static int cmp_double(const void *a,const void *b) {
    double x=*(const double*)a,y=*(const double*)b;
    return (x>y)-(x<y);
}
/* R stats::quantile, type=7. The array is sorted and has n>0 finite values. */
static double q7(const double *a,size_t n,double p) {
    double pos=(double)(n-1u)*p;
    size_t lo=(size_t)floor(pos);
    size_t hi=lo+1u<n?lo+1u:lo;
    return a[lo]+(pos-(double)lo)*(a[hi]-a[lo]);
}
static size_t mask16(const vmar_image_multires_view *v,unsigned char mask[256]) {
    size_t n=0;
    for(size_t row=0;row<16;++row)for(size_t col=0;col<16;++col) {
        int yes=0;
        for(size_t c=0;c<3;++c)if(at(v,row,col,c)<.98)yes=1;
        mask[row*16u+col]=(unsigned char)yes;
        n+=(size_t)yes;
    }
    return n;
}
static vmar_image_status color16(const vmar_image_multires_view *v,double out[COLOR16]) {
    unsigned char mask[256];
    size_t foreground=mask16(v,mask),n=foreground?foreground:256u;
    /* R's sample SD becomes NA with one selected pixel. Explicitly reject
     * this degenerate image before exposing features to a learning engine. */
    if(n<2u)return VMAR_IMAGE_ERR_STATE;
    double chan[3][256],means[3]={0},minima[3]={INFINITY,INFINITY,INFINITY};
    double maxima[3]={-INFINITY,-INFINITY,-INFINITY};
    double ratio[3]={0},dominance[3]={0},brightness=0,saturation=0;
    size_t used=0;
    for(size_t row=0;row<16;++row)for(size_t col=0;col<16;++col) {
        if(foreground && !mask[row*16u+col])continue;
        double rgb[3],sum=1e-8;
        for(size_t c=0;c<3;++c) {
            double value=at(v,row,col,c);
            chan[c][used]=value;
            means[c]+=value;
            if(value<minima[c])minima[c]=value;
            if(value>maxima[c])maxima[c]=value;
            rgb[c]=value;
            sum+=value;
        }
        for(size_t c=0;c<3;++c) {
            ratio[c]+=rgb[c]/sum;
            if(rgb[c]>=rgb[(c+1u)%3u] && rgb[c]>=rgb[(c+2u)%3u])dominance[c]++;
        }
        brightness+=sum/3.0;
        double a=fmax(rgb[0],fmax(rgb[1],rgb[2]));
        double b=fmin(rgb[0],fmin(rgb[1],rgb[2]));
        saturation+=a-b;
        used++;
    }
    /* n = true mask size or 256 on empty mask: matches original R fallback. */
    for(size_t c=0;c<3;++c) {
        means[c]/=(double)n;
        double variance=0;
        for(size_t i=0;i<n;++i) {
            double delta=chan[c][i]-means[c];
            variance+=delta*delta;
        }
        out[c]=means[c];
        out[3u+c]=sqrt(variance/(double)(n-1u));
        out[6u+c]=minima[c];
        out[9u+c]=maxima[c];
        out[12u+c]=maxima[c]-minima[c];
        qsort(chan[c],n,sizeof(double),cmp_double);
        out[24u+c]=q7(chan[c],n,.25);
        out[27u+c]=q7(chan[c],n,.75);
        out[18u+c]=ratio[c]/(double)n;
        out[21u+c]=dominance[c]/(double)n;
    }
    out[15]=means[0]-means[1];
    out[16]=means[0]-means[2];
    out[17]=means[1]-means[2];
    out[30]=brightness/(double)n;
    out[31]=saturation/(double)n;
    out[32]=(double)foreground/256.0;
    return VMAR_IMAGE_OK;
}

static vmar_image_status spatial16(const vmar_image_multires_view *v,double out[SPATIAL16]) {
    unsigned char mask[256];
    size_t count=mask16(v,mask);
    /* R returns NA for sd(row)/sd(col) when only one coordinate survives;
     * reject instead of silently encoding a non-finite model feature. */
    if(count<2u)return VMAR_IMAGE_ERR_STATE;
    double sr=0,sc=0,sr2=0,sc2=0,symh=0,symv=0,center=0;
    size_t minrow=16,maxrow=0,mincol=16,maxcol=0;
    for(size_t row=0;row<16;++row)for(size_t col=0;col<16;++col) {
        int yes=mask[row*16u+col]!=0;
        symh+=(mask[row*16u+col]==mask[row*16u+(15u-col)]);
        symv+=(mask[row*16u+col]==mask[(15u-row)*16u+col]);
        if(row>=5 && row<=10 && col>=5 && col<=10)center+=yes;
        if(!yes)continue;
        double r=(double)(row+1u),c=(double)(col+1u);
        sr+=r;sc+=c;sr2+=r*r;sc2+=c*c;
        if(row<minrow)minrow=row;
        if(row>maxrow)maxrow=row;
        if(col<mincol)mincol=col;
        if(col>maxcol)maxcol=col;
    }
    out[0]=(double)count/256.0;
    out[1]=(sr/(double)count)/16.0;
    out[2]=(sc/(double)count)/16.0;
    out[3]=sqrt(fmax(0.0,(sr2-sr*sr/(double)count)/(double)(count-1u)))/16.0;
    out[4]=sqrt(fmax(0.0,(sc2-sc*sc/(double)count)/(double)(count-1u)))/16.0;
    out[5]=symh/256.0;
    out[6]=symv/256.0;
    out[7]=center/36.0;
    out[8]=(double)(minrow+1u)/16.0;
    out[9]=(double)(maxrow+1u)/16.0;
    out[10]=(double)(mincol+1u)/16.0;
    out[11]=(double)(maxcol+1u)/16.0;
    return VMAR_IMAGE_OK;
}

static void color128(const vmar_image_multires_view *v,double out[COLOR128]) {
    double sums[3]={0},minv[3]={INFINITY,INFINITY,INFINITY};
    double maxv[3]={-INFINITY,-INFINITY,-INFINITY};
    double variance[3]={0},relative[3]={0};
    const double n=128.0*128.0;
    for(size_t row=0;row<128;++row)for(size_t col=0;col<128;++col) {
        double rgb[3],total=0;
        for(size_t c=0;c<3;++c) {
            rgb[c]=at(v,row,col,c);
            sums[c]+=rgb[c];total+=rgb[c];
            if(rgb[c]<minv[c])minv[c]=rgb[c];
            if(rgb[c]>maxv[c])maxv[c]=rgb[c];
        }
        double den=fmax(total,1e-8);
        for(size_t c=0;c<3;++c)relative[c]+=rgb[c]/den;
    }
    double means[3];
    for(size_t c=0;c<3;++c)means[c]=sums[c]/n;
    for(size_t row=0;row<128;++row)for(size_t col=0;col<128;++col)
        for(size_t c=0;c<3;++c) {
            double d=at(v,row,col,c)-means[c];variance[c]+=d*d;
        }
    for(size_t c=0;c<3;++c) {
        out[c]=means[c];
        out[3u+c]=sqrt(variance[c]/(n-1.0));
        out[6u+c]=minv[c];
        out[9u+c]=maxv[c];
        out[12u+c]=maxv[c]-minv[c];
        out[19u+c]=relative[c]/n;
    }
    out[15]=means[0]-means[1];
    out[16]=means[0]-means[2];
    out[17]=means[1]-means[2];
    out[18]=(means[0]+means[1]+means[2])/3.0;
}

static void spatial128(const vmar_image_multires_view *v,double out[SPATIAL128]) {
    unsigned char mask[128u*128u];
    double sr=0,sc=0,sfg=0,sbg=0,sym=0;
    size_t count=0,minr=128,maxr=0,minc=128,maxc=0;
    for(size_t row=0;row<128;++row)for(size_t col=0;col<128;++col) {
        double gray=0;
        for(size_t c=0;c<3;++c)gray+=at(v,row,col,c)/3.0;
        int yes=gray<.98;
        mask[row*128u+col]=(unsigned char)yes;
        if(yes) {
            count++;sr+=(double)(row+1u);sc+=(double)(col+1u);sfg+=gray;
            if(row<minr)minr=row;
            if(row>maxr)maxr=row;
            if(col<minc)minc=col;
            if(col>maxc)maxc=col;
        } else sbg+=gray;
    }
    memset(out,0,SPATIAL128*sizeof(double));
    if(!count)return;
    for(size_t row=0;row<128;++row)for(size_t col=0;col<128;++col)
        sym+=(mask[row*128u+col]==mask[row*128u+(127u-col)]);
    size_t box=(maxr-minr+1u)*(maxc-minc+1u);
    out[0]=(double)count/(128.0*128.0);
    out[1]=(sc/(double)count)/128.0;
    out[2]=(sr/(double)count)/128.0;
    out[3]=(double)(maxc-minc+1u)/128.0;
    out[4]=(double)(maxr-minr+1u)/128.0;
    out[5]=(double)count/(double)box;
    out[6]=sfg/(double)count;
    /* Original R replaces NaN (empty background) with zero. */
    out[7]=count==128u*128u?0.0:sbg/(double)(128u*128u-count);
    out[8]=count==128u*128u?0.0:out[7]-out[6];
    out[9]=sym/(128.0*128.0);
}

static void blocks128(const vmar_image_multires_view *v,size_t blocks,double *out) {
    size_t side=128u/blocks,idx=0;
    for(size_t br=0;br<blocks;++br)for(size_t bc=0;bc<blocks;++bc)
        for(size_t c=0;c<3;++c) {
            double sum=0;
            for(size_t row=br*side;row<(br+1u)*side;++row)
                for(size_t col=bc*side;col<(bc+1u)*side;++col)
                    sum+=at(v,row,col,c);
            out[idx++]=sum/(double)(side*side);
        }
}
static void downsample128(const vmar_image_multires_view *v,double *out) {
    for(size_t c=0;c<3;++c)for(size_t col=0;col<32;++col)
        for(size_t row=0;row<32;++row) {
            size_t srcrow=(127u*row)/31u,srccol=(127u*col)/31u;
            out[c*1024u+col*32u+row]=at(v,srcrow,srccol,c);
        }
}

/* Mask-free 4x4 spatial grid. Per block: mean luminance, population SD,
 * mean absolute horizontal and vertical first differences (inside block).
 * Optional RGB means appended in the same block order. Relative intensity
 * Y=(R+G+B)/3, not a photometric linear-light luminance claim. */
static double intensity(const vmar_image_multires_view *v,size_t r,size_t c) {
    return (at(v,r,c,0)+at(v,r,c,1)+at(v,r,c,2))/3.0;
}
static void natural(const vmar_image_multires_view *v,double *out,int rgb) {
    size_t b=v->side/4u,n=b*b;
    for(size_t br=0;br<4; ++br)for(size_t bc=0;bc<4;++bc) {
        size_t k=br*4+bc,r0=br*b,c0=bc*b;
        double first=intensity(v,r0,c0),delta=0,sd=0,h=0,w=0,colors[3]={0};
        for(size_t r=r0;r<r0+b;++r)for(size_t c=c0;c<c0+b;++c) {
            double y=intensity(v,r,c);delta+=y-first;
            if(c+1<c0+b)h+=fabs(intensity(v,r,c+1)-y);
            if(r+1<r0+b)w+=fabs(intensity(v,r+1,c)-y);
            if(rgb)for(size_t ch=0;ch<3;++ch)colors[ch]+=at(v,r,c,ch)-at(v,r0,c0,ch);
        }
        double mu=first+delta/(double)n;
        for(size_t r=r0;r<r0+b;++r)for(size_t c=c0;c<c0+b;++c) {
            double d=intensity(v,r,c)-mu;sd+=d*d;
        }
        out[4*k]=mu;out[4*k+1]=sqrt(sd/(double)n);
        out[4*k+2]=h/(double)(b*(b-1));out[4*k+3]=w/(double)(b*(b-1));
        if(rgb)for(size_t ch=0;ch<3;++ch)out[64+3*k+ch]=at(v,r0,c0,ch)+colors[ch]/(double)n;
    }
}

vmar_image_status vmar_image_multi_feature_dim(
    uint32_t side,vmar_image_representation rep,size_t *dimension) {
    size_t d=0;
    if(!dimension)return VMAR_IMAGE_ERR_ARGUMENT;
    if(!supported(side))return VMAR_IMAGE_ERR_DIMENSION;
    if(rep==VMAR_IMAGE_REP_NATURAL64 || rep==VMAR_IMAGE_REP_NATURAL_RGB112) {
        *dimension=rep==VMAR_IMAGE_REP_NATURAL64?64u:112u;return VMAR_IMAGE_OK;
    }
    if(side==32u) {
        if(rep<VMAR_IMAGE_REP_PIXELS || rep>VMAR_IMAGE_REP_MIXED)
            return VMAR_IMAGE_ERR_UNSUPPORTED;
        return vmar_image3232_feature_dim((vmar_image3232_representation)rep,dimension);
    }
    if(side==16u) {
        switch(rep) {
            case VMAR_IMAGE_REP_PIXELS:d=768;break;
            case VMAR_IMAGE_REP_COLOR:d=COLOR16;break;
            case VMAR_IMAGE_REP_SPATIAL:d=SPATIAL16;break;
            case VMAR_IMAGE_REP_PIXELS_COLOR:d=768u+COLOR16;break;
            case VMAR_IMAGE_REP_MIXED:d=768u+COLOR16+SPATIAL16;break;
            default:return VMAR_IMAGE_ERR_UNSUPPORTED;
        }
    } else {
        switch(rep) {
            case VMAR_IMAGE_REP_PIXELS:d=49152u;break;
            case VMAR_IMAGE_REP_COLOR:d=COLOR128;break;
            case VMAR_IMAGE_REP_SPATIAL:d=SPATIAL128;break;
            case VMAR_IMAGE_REP_BLOCKS4:d=48u;break;
            case VMAR_IMAGE_REP_BLOCKS8:d=192u;break;
            case VMAR_IMAGE_REP_DOWNSAMPLE32:d=3072u;break;
            case VMAR_IMAGE_REP_DOWNSAMPLE32_COLOR:d=3072u+COLOR128;break;
            case VMAR_IMAGE_REP_MIXED_MULTISCALE:d=COLOR128+SPATIAL128+48u+192u;break;
            default:return VMAR_IMAGE_ERR_UNSUPPORTED;
        }
    }
    *dimension=d;return VMAR_IMAGE_OK;
}

const char *vmar_image_multi_schema_id(uint32_t side,vmar_image_representation rep) {
    static const char *r16[]={
        "img1616_rgb01_rpixels768_v1","img1616_rgb01_rcolor33_v1",
        "img1616_rgb01_rspatial12_v1","img1616_rgb01_rpixelscolor801_v1",
        "img1616_rgb01_rmixed813_v1"};
    static const char *r128[]={
        "img128128_rgb01_rpixels49152_v1","img128128_rgb01_rcolor22_v1",
        "img128128_rgb01_rspatial10_v1",NULL,NULL,
        "img128128_rgb01_rblocks4_48_v1","img128128_rgb01_rblocks8_192_v1",
        "img128128_rgb01_rdownsample32_3072_v1",
        "img128128_rgb01_rdownsample32color3094_v1",
        "img128128_rgb01_rmixedscale272_v1"};
    if(rep==VMAR_IMAGE_REP_NATURAL64) {
        return side==16?"img16_natural64_v1":side==32?"img32_natural64_v1":side==128?"img128_natural64_v1":NULL;
    }
    if(rep==VMAR_IMAGE_REP_NATURAL_RGB112) {
        return side==16?"img16_naturalrgb112_v1":side==32?"img32_naturalrgb112_v1":side==128?"img128_naturalrgb112_v1":NULL;
    }
    if(side==32u && rep>=VMAR_IMAGE_REP_PIXELS && rep<=VMAR_IMAGE_REP_MIXED)
        return vmar_image3232_schema_id((vmar_image3232_representation)rep);
    if(side==16u && rep>=VMAR_IMAGE_REP_PIXELS && rep<=VMAR_IMAGE_REP_MIXED)
        return r16[rep-1u];
    if(side==128u && rep>=VMAR_IMAGE_REP_PIXELS && rep<=VMAR_IMAGE_REP_MIXED_MULTISCALE)
        return r128[rep-1u];
    return NULL;
}

vmar_image_status vmar_image_multi_extract(
    const vmar_image_multires_view *view,vmar_image_representation rep,
    double *out,size_t capacity_doubles) {
    size_t dim=0;
    if(!view || view->struct_size!=sizeof(*view) || !view->pixels || !out)
        return VMAR_IMAGE_ERR_ARGUMENT;
    vmar_image_status status=vmar_image_multi_feature_dim(view->side,rep,&dim);
    if(status!=VMAR_IMAGE_OK)return status;
    size_t pixels_n=(size_t)view->side*(size_t)view->side*3u;
    if(view->pixel_count!=pixels_n)return VMAR_IMAGE_ERR_DIMENSION;
    if(!layout_ok(view->layout))return VMAR_IMAGE_ERR_LAYOUT;
    if(capacity_doubles<dim)return VMAR_IMAGE_ERR_CAPACITY;
    if(overlaps(view->pixels,pixels_n*sizeof(double),out,dim*sizeof(double)))
        return VMAR_IMAGE_ERR_ARGUMENT;
    for(size_t i=0;i<pixels_n;++i)
        if(!isfinite(view->pixels[i]) || view->pixels[i]<0 || view->pixels[i]>1)
            return VMAR_IMAGE_ERR_NUMERIC;
    if(rep==VMAR_IMAGE_REP_NATURAL64 || rep==VMAR_IMAGE_REP_NATURAL_RGB112) {
        natural(view,out,rep==VMAR_IMAGE_REP_NATURAL_RGB112);return VMAR_IMAGE_OK;
    }
    if(view->side==32u) {
        vmar_image3232_view legacy={sizeof(legacy),view->pixels,pixels_n,view->layout};
        return vmar_image3232_extract(&legacy,(vmar_image3232_representation)rep,out,capacity_doubles);
    }
    double *buffer=malloc(dim*sizeof(*buffer));
    if(!buffer)return VMAR_IMAGE_ERR_ALLOC;
    if(view->side==16u) {
        if(rep==VMAR_IMAGE_REP_PIXELS || rep==VMAR_IMAGE_REP_PIXELS_COLOR ||
           rep==VMAR_IMAGE_REP_MIXED)pixels(view,buffer);
        if(rep==VMAR_IMAGE_REP_COLOR || rep==VMAR_IMAGE_REP_PIXELS_COLOR ||
           rep==VMAR_IMAGE_REP_MIXED)
            status=color16(view,buffer+(rep==VMAR_IMAGE_REP_COLOR?0:768u));
        if(status==VMAR_IMAGE_OK &&
           (rep==VMAR_IMAGE_REP_SPATIAL || rep==VMAR_IMAGE_REP_MIXED))
            status=spatial16(view,buffer+(rep==VMAR_IMAGE_REP_SPATIAL?0:801u));
    } else {
        switch(rep) {
            case VMAR_IMAGE_REP_PIXELS:pixels(view,buffer);break;
            case VMAR_IMAGE_REP_COLOR:color128(view,buffer);break;
            case VMAR_IMAGE_REP_SPATIAL:spatial128(view,buffer);break;
            case VMAR_IMAGE_REP_BLOCKS4:blocks128(view,4,buffer);break;
            case VMAR_IMAGE_REP_BLOCKS8:blocks128(view,8,buffer);break;
            case VMAR_IMAGE_REP_DOWNSAMPLE32:downsample128(view,buffer);break;
            case VMAR_IMAGE_REP_DOWNSAMPLE32_COLOR:
                downsample128(view,buffer);color128(view,buffer+3072u);break;
            case VMAR_IMAGE_REP_MIXED_MULTISCALE:
                color128(view,buffer);spatial128(view,buffer+22u);
                blocks128(view,4,buffer+32u);blocks128(view,8,buffer+80u);break;
            default:status=VMAR_IMAGE_ERR_UNSUPPORTED;break;
        }
    }
    if(status==VMAR_IMAGE_OK)memcpy(out,buffer,dim*sizeof(double));
    free(buffer);
    return status;
}
