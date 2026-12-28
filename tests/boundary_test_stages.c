#include "vmar_image/boundary.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static int want(int argc,char **argv,const char *name){return argc<2 || !strcmp(argv[1],name);}
static vmar_image_boundary_evidence evidence(double a,double b) {
    vmar_image_boundary_class_row rows[]={{1,a,.6},{2,b,.4}};
    vmar_image_boundary_evidence e={.struct_size=sizeof(e)};
    assert(vmar_image_boundary_evidence_build(rows,2,1,1,&e)==VMAR_IMAGE_BOUNDARY_OK);return e;
}
int main(int argc,char **argv) {
 vmar_image_boundary_policy preset;
 assert(vmar_image_boundary_policy_preset("b09_2",&preset)==VMAR_IMAGE_BOUNDARY_OK);
 assert(preset.accept_radius==1.5 && preset.reject_radius==3 && preset.allow_cautious);
 assert(vmar_image_boundary_policy_preset("unknown",&preset)==VMAR_IMAGE_BOUNDARY_INVALID);
 if(want(argc,argv,"B02")) {
    vmar_image_boundary_policy p={1,2,.1,.8,1};
    vmar_image_boundary_evidence e=evidence(.5,2);vmar_image_boundary_result r;
    assert(vmar_image_boundary_decide(&e,1,&p,&r)==VMAR_IMAGE_BOUNDARY_OK && r.action==VMAR_IMAGE_BOUNDARY_ACCEPT && r.accepted==1);
    e=evidence(1.1,2);assert(vmar_image_boundary_decide(&e,1,&p,&r)==VMAR_IMAGE_BOUNDARY_OK && r.cautious);
    e=evidence(1,1.01);assert(vmar_image_boundary_decide(&e,1,&p,&r)==VMAR_IMAGE_BOUNDARY_OK && r.action==VMAR_IMAGE_BOUNDARY_DEFER);
    e=evidence(3,9);assert(vmar_image_boundary_decide(&e,1,&p,&r)==VMAR_IMAGE_BOUNDARY_OK && r.action==VMAR_IMAGE_BOUNDARY_REJECT);
    e.calibrated=0;assert(vmar_image_boundary_decide(&e,1,&p,&r)==VMAR_IMAGE_BOUNDARY_OK && r.state==VMAR_IMAGE_BOUNDARY_INSUFFICIENT);
    puts("B02 PASS");
 }
 if(want(argc,argv,"B03")) {
    double x[]={4,1,3,2},s[4],q;
    assert(vmar_image_boundary_quantile(x,4,.25,s,4,&q)==VMAR_IMAGE_BOUNDARY_OK && fabs(q-1.75)<1e-12);
    vmar_image_boundary_dev_row rows[]={{evidence(.5,2),1,1},{evidence(3,9),1,0}};
    vmar_image_boundary_policy policies[]={{1,2,.1,.8,1},{4,5,.1,.8,1}};
    size_t chosen;vmar_image_boundary_counts counts;
    assert(vmar_image_boundary_select(rows,2,policies,2,0,1,&chosen,&counts)==VMAR_IMAGE_BOUNDARY_OK && chosen==0);
    assert(vmar_image_boundary_select(rows,2,policies,2,0,1,&chosen,&counts)==VMAR_IMAGE_BOUNDARY_OK && counts.unknown==1);
    puts("B03 PASS");
 }
 if(want(argc,argv,"B05")) {
    vmar_image_boundary_policy p={1,2,.1,.8,1};vmar_image_boundary_evidence e;vmar_image_boundary_result r;
    vmar_image_boundary_temporal t;vmar_image_boundary_temporal_result tr;
    e=evidence(.5,2);assert(vmar_image_boundary_decide(&e,1,&p,&r)==VMAR_IMAGE_BOUNDARY_OK);
    assert(vmar_image_boundary_temporal_init(&t,2)==VMAR_IMAGE_BOUNDARY_OK);
    assert(vmar_image_boundary_temporal_step(&t,0,&r,2,&tr)==VMAR_IMAGE_BOUNDARY_OK && tr.decision.action==VMAR_IMAGE_BOUNDARY_DEFER);
    assert(vmar_image_boundary_temporal_step(&t,1,&r,2,&tr)==VMAR_IMAGE_BOUNDARY_OK && tr.decision.action==VMAR_IMAGE_BOUNDARY_ACCEPT && tr.revised);
    assert(vmar_image_boundary_temporal_step(&t,1,&r,2,&tr)==VMAR_IMAGE_BOUNDARY_INVALID);
    assert(vmar_image_boundary_temporal_step(&t,5,&r,2,&tr)==VMAR_IMAGE_BOUNDARY_OK && tr.restarted && tr.decision.action==VMAR_IMAGE_BOUNDARY_DEFER);
    puts("B05 PASS");
 }
 if(want(argc,argv,"B08")) {
    double prob[]={.98,.01,.01},loss[3][3]={{0,10,10},{1,1,1},{3,2,0}},risk;
    vmar_image_boundary_action act;
    assert(vmar_image_boundary_risk_action(prob,(const double (*)[3])loss,&act,&risk)==VMAR_IMAGE_BOUNDARY_OK && act==VMAR_IMAGE_BOUNDARY_ACCEPT);
    prob[0]=.1;prob[1]=.1;prob[2]=.8;
    assert(vmar_image_boundary_risk_action(prob,(const double (*)[3])loss,&act,&risk)==VMAR_IMAGE_BOUNDARY_OK && act==VMAR_IMAGE_BOUNDARY_REJECT);
    prob[0]=.8;assert(vmar_image_boundary_risk_action(prob,(const double (*)[3])loss,&act,&risk)==VMAR_IMAGE_BOUNDARY_INVALID);
    puts("B08 PASS");
 }
}
