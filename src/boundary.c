#include "vmar_image/boundary.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
static int policy_ok(const vmar_image_boundary_policy *p) {
    return p && isfinite(p->accept_radius) && isfinite(p->reject_radius) &&
      isfinite(p->min_separation) && isfinite(p->max_ratio) &&
      p->accept_radius>=0 && p->reject_radius>=p->accept_radius &&
      p->min_separation>=0 && p->max_ratio>=0 && p->max_ratio<=1 && p->allow_cautious<=1;
}
vmar_image_boundary_status vmar_image_boundary_policy_preset(const char *name,
 vmar_image_boundary_policy *out) {
    if(!name||!out)return VMAR_IMAGE_BOUNDARY_INVALID;
    vmar_image_boundary_policy p;
    if(!strcmp(name,"b09_0"))p=(vmar_image_boundary_policy){.8,1.5,.01,.9,0};
    else if(!strcmp(name,"b09_1"))p=(vmar_image_boundary_policy){1,2,.01,.9,0};
    else if(!strcmp(name,"b09_2"))p=(vmar_image_boundary_policy){1.5,3,.01,.95,1};
    else return VMAR_IMAGE_BOUNDARY_INVALID;
    *out=p;return VMAR_IMAGE_BOUNDARY_OK;
}
vmar_image_boundary_status vmar_image_boundary_decide(const vmar_image_boundary_evidence *e,double radius,const vmar_image_boundary_policy *p,vmar_image_boundary_result *out) {
    if(!e || !out || e->struct_size!=sizeof(*e) || !policy_ok(p) || !e->candidate_id ||
       !e->nearest_id || !e->class_count || e->calibrated>1) return VMAR_IMAGE_BOUNDARY_INVALID;
    if(!isfinite(radius) || radius<0 || !isfinite(e->nearest_distance) || e->nearest_distance<0)
        return VMAR_IMAGE_BOUNDARY_NUMERIC;
    if(e->has_second && (!isfinite(e->separation) || e->separation<0 ||
       (e->has_ratio && (!isfinite(e->ratio) || e->ratio<0 || e->ratio>1)))) return VMAR_IMAGE_BOUNDARY_NUMERIC;
    vmar_image_boundary_result r={.action=VMAR_IMAGE_BOUNDARY_DEFER,.state=VMAR_IMAGE_BOUNDARY_INSUFFICIENT,.candidate=e->candidate_id};
    if(!e->calibrated) { *out=r; return VMAR_IMAGE_BOUNDARY_OK; }
    if(e->candidate_id!=e->nearest_id) {r.state=VMAR_IMAGE_BOUNDARY_CONFLICT; *out=r; return VMAR_IMAGE_BOUNDARY_OK;}
    if(radius==0 && e->nearest_distance>0) {
        r.action=VMAR_IMAGE_BOUNDARY_REJECT; r.state=VMAR_IMAGE_BOUNDARY_DISTANT; *out=r; return VMAR_IMAGE_BOUNDARY_OK;
    }
    double q=radius==0?0:e->nearest_distance/radius;
    if(!isfinite(q)) return VMAR_IMAGE_BOUNDARY_NUMERIC;
    r.normalized_distance=q; r.has_normalized_distance=1;
    if(q>p->reject_radius) {r.action=VMAR_IMAGE_BOUNDARY_REJECT; r.state=VMAR_IMAGE_BOUNDARY_DISTANT;}
    else if(!e->has_second || !e->has_ratio || e->nearest_tied ||
            e->separation<p->min_separation || e->ratio>p->max_ratio) r.state=VMAR_IMAGE_BOUNDARY_AMBIGUOUS;
    else if(q<=p->accept_radius) {r.action=VMAR_IMAGE_BOUNDARY_ACCEPT;r.state=VMAR_IMAGE_BOUNDARY_SUPPORTED;r.accepted=e->candidate_id;}
    else if(p->allow_cautious) {
        r.action=VMAR_IMAGE_BOUNDARY_ACCEPT;r.state=VMAR_IMAGE_BOUNDARY_SUPPORTED;r.accepted=e->candidate_id;r.cautious=1;
    } else r.state=VMAR_IMAGE_BOUNDARY_INSUFFICIENT;
    *out=r;return VMAR_IMAGE_BOUNDARY_OK;
}
static int cmp_double(const void *a,const void *b) {
    double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);
}
vmar_image_boundary_status vmar_image_boundary_quantile(const double *x,size_t n,double q,double *s,size_t cap,double *out) {
    if(!x||!s||!out||!n||n>SIZE_MAX/sizeof(*s)||cap<n||!isfinite(q)||q<0||q>1) return VMAR_IMAGE_BOUNDARY_INVALID;
    for(size_t i=0;i<n;i++) if(!isfinite(x[i])||x[i]<0) return VMAR_IMAGE_BOUNDARY_NUMERIC;
    memmove(s,x,n*sizeof(*s));qsort(s,n,sizeof(*s),cmp_double);
    double h=(double)(n-1)*q;size_t lo=(size_t)h;
    double f=h-(double)lo;
    *out=lo+1<n?s[lo]+f*(s[lo+1]-s[lo]):s[lo];return VMAR_IMAGE_BOUNDARY_OK;
}
vmar_image_boundary_status vmar_image_boundary_count(vmar_image_boundary_counts *c,const vmar_image_boundary_result *r,uint32_t truth) {
    if(!c||!r||r->action<VMAR_IMAGE_BOUNDARY_ACCEPT||r->action>VMAR_IMAGE_BOUNDARY_REJECT||
       (r->action==VMAR_IMAGE_BOUNDARY_ACCEPT && !r->accepted) ||
       (r->action!=VMAR_IMAGE_BOUNDARY_ACCEPT && r->accepted)) return VMAR_IMAGE_BOUNDARY_INVALID;
    if(truth) c->known++; else c->unknown++;
    if(r->action==VMAR_IMAGE_BOUNDARY_ACCEPT) {c->accepted++;if(!truth)c->unknown_accepted++;
        else if(truth==r->accepted)c->correct_accepted++;}
    else if(r->action==VMAR_IMAGE_BOUNDARY_DEFER)c->deferred++;else c->rejected++;
    return VMAR_IMAGE_BOUNDARY_OK;
}
vmar_image_boundary_status vmar_image_boundary_select(const vmar_image_boundary_dev_row *rows,size_t n,const vmar_image_boundary_policy *ps,size_t k,
                    double maxfar,double mincov,size_t *selected,vmar_image_boundary_counts *counts) {
    if(!rows||!n||!ps||!k||!selected||!counts||!isfinite(maxfar)||!isfinite(mincov)||
       maxfar<0||maxfar>1||mincov<0||mincov>1) return VMAR_IMAGE_BOUNDARY_INVALID;
    size_t best=k;vmar_image_boundary_counts bc={0};
    for(size_t j=0;j<k;j++) {
        if(!policy_ok(&ps[j]))return VMAR_IMAGE_BOUNDARY_INVALID;
        vmar_image_boundary_counts c={0};
        for(size_t i=0;i<n;i++) {
            vmar_image_boundary_result r;vmar_image_boundary_status st=vmar_image_boundary_decide(&rows[i].evidence,rows[i].radius,&ps[j],&r);
            if(st)return st;
            st=vmar_image_boundary_count(&c,&r,rows[i].truth);if(st)return st;
        }
        if(!c.known||!c.unknown)return VMAR_IMAGE_BOUNDARY_INVALID;
        if((double)c.unknown_accepted/c.unknown>maxfar ||
           (double)c.correct_accepted/c.known<mincov)continue;
        if(best==k || c.correct_accepted>bc.correct_accepted ||
           (c.correct_accepted==bc.correct_accepted && c.unknown_accepted<bc.unknown_accepted))
            {best=j;bc=c;}
    }
    if(best==k)return VMAR_IMAGE_BOUNDARY_NO_CANDIDATE;
    *selected=best;*counts=bc;return VMAR_IMAGE_BOUNDARY_OK;
}
vmar_image_boundary_status vmar_image_boundary_temporal_init(vmar_image_boundary_temporal *s,double gap) {
    if(!s||!isfinite(gap)||gap<=0)return VMAR_IMAGE_BOUNDARY_INVALID;
    *s=(vmar_image_boundary_temporal){.max_gap=gap};return VMAR_IMAGE_BOUNDARY_OK;
}
vmar_image_boundary_status vmar_image_boundary_temporal_step(vmar_image_boundary_temporal *s,double time,const vmar_image_boundary_result *raw,size_t required,
                          vmar_image_boundary_temporal_result *out) {
    if(!s||!raw||!out||!required||!isfinite(time)||!isfinite(s->max_gap)||s->max_gap<=0||
       raw->action<VMAR_IMAGE_BOUNDARY_ACCEPT||raw->action>VMAR_IMAGE_BOUNDARY_REJECT||!raw->candidate||
       (raw->action==VMAR_IMAGE_BOUNDARY_ACCEPT ? raw->accepted!=raw->candidate : raw->accepted!=0))return VMAR_IMAGE_BOUNDARY_INVALID;
    if(s->initialized && time<=s->last_time)return VMAR_IMAGE_BOUNDARY_INVALID;
    vmar_image_boundary_temporal next=*s;
    int restart=!s->initialized || time-s->last_time>s->max_gap;
    if(restart){next.streak=0;next.candidate=0;}
    int changed=!restart && next.candidate && next.candidate!=raw->candidate;
    vmar_image_boundary_temporal_result r={.decision=*raw,.restarted=restart,.revised=changed};
    if(raw->action!=VMAR_IMAGE_BOUNDARY_ACCEPT) {next.streak=0;next.candidate=raw->candidate;}
    else {
        if(next.candidate!=raw->candidate)next.streak=0;
        next.candidate=raw->candidate;
        if(next.streak<required)next.streak++;
        if(next.streak<required) {r.decision.action=VMAR_IMAGE_BOUNDARY_DEFER;r.decision.accepted=0;r.decision.cautious=0;
            r.decision.state=VMAR_IMAGE_BOUNDARY_INSUFFICIENT;}
    }
    if(!restart && s->last_action && (s->last_action!=r.decision.action || s->last_state!=r.decision.state)) r.revised=1;
    next.last_action=r.decision.action; next.last_state=r.decision.state;
    next.last_time=time;next.initialized=1;*s=next;*out=r;return VMAR_IMAGE_BOUNDARY_OK;
}
vmar_image_boundary_status vmar_image_boundary_risk_action(const double p[3],const double loss[3][3],vmar_image_boundary_action *action,double *risk) {
    if(!p||!loss||!action||!risk)return VMAR_IMAGE_BOUNDARY_INVALID;
    double sum=0, best=0;size_t which=0;
    for(size_t j=0;j<3;j++){if(!isfinite(p[j])||p[j]<0)return VMAR_IMAGE_BOUNDARY_NUMERIC;sum+=p[j];}
    if(!isfinite(sum)||fabs(sum-1)>1e-9)return VMAR_IMAGE_BOUNDARY_INVALID;
    for(size_t i=0;i<3;i++){
        double v=0;
        for(size_t j=0;j<3;j++){if(!isfinite(loss[i][j])||loss[i][j]<0)return VMAR_IMAGE_BOUNDARY_NUMERIC;
            v+=p[j]*loss[i][j];}
        if(!isfinite(v))return VMAR_IMAGE_BOUNDARY_NUMERIC;
        /* ties prefer defer, then reject, then accept */
        if(i==0||v<best||(v==best && (i==1 || (i==2 && which==0)))) {best=v;which=i;}
    }
    *action=(vmar_image_boundary_action)(which+1);*risk=best;return VMAR_IMAGE_BOUNDARY_OK;
}
