#include <vmar_signal/signal.h>
#include <vmar_estobs/estobs.h>
#include <vmar_equdif/equdif.h>
#include <vmar_identsys/identsys.h>
#include <vmar_ctrlmov/ctrlmov.h>
#include <vmar_plantray/plantray.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"failed %d: %s\n",__LINE__,#x);return 1;}} while(0)
static int model(size_t np,const double *p,const vmar_identsys_dataset *d,
                 void *ctx,double *pred,double *jac) {
    (void)ctx;if(np!=1)return 1;
    for(size_t i=0;i<d->sample_count;i++) {
        pred[i]=p[0]*d->state[i];
        if(jac)jac[i]=d->state[i];
    }
    return 0;
}
int main(void) {
    /* S07 causal filtering with the real Signal library. */
    double x[]={1,2,3},b[]={0.5,0.5},y[3];
    size_t nw=vmar_signal_fir_workspace_required(3,2);
    double *w=calloc(nw,sizeof(double));CHECK(w);
    CHECK(vmar_signal_fir(x,3,b,2,y,3,w,nw)==0);
    CHECK(fabs(y[0]-0.5)<1e-12 && fabs(y[2]-2.5)<1e-12);free(w);
    /* Linear state model and Kalman update. */
    double A=1,H=1,Q=0,R=1,P=1,prior=0,obs=2;
    vmar_estobs_discrete_model em={1,0,1,&A,NULL,&H,&Q,&R};
    vmar_estobs_prior ep={&prior,&P,NULL,&obs};
    double state,cov,innov,scov,gain;
    vmar_estobs_result er={&state,&cov,&innov,&scov,&gain};
    size_t nd,ni;CHECK(vmar_estobs_workspace_required(1,0,1,&nd,&ni)==0);
    w=calloc(nd,sizeof(double));size_t *idx=calloc(ni?ni:1,sizeof(size_t));CHECK(w&&idx);
    CHECK(vmar_estobs_kalman_discrete_step(&em,&ep,&er,w,nd,idx,ni)==0);
    CHECK(fabs(state-1)<1e-10 && fabs(cov-0.5)<1e-10);free(w);free(idx);
    /* EQUDIF evaluates declared field without integrating it. */
    vmar_equdif_problem *eq=NULL;double initial=2,C=1,D=1,B=1,input=3,der=0,out=0;
    CHECK(vmar_equdif_problem_state_space(1,1,1,&A,&B,&C,&D,0,&initial,1,&eq)==0);
    CHECK(vmar_equdif_state_space_field(eq,0,&initial,&input,&der,1)==0 && der==5);
    CHECK(vmar_equdif_state_space_output(eq,0,&initial,&input,&out,1)==0 && out==5);
    vmar_equdif_problem_free(eq);
    /* Fit on training data, evaluate separately on holdout. */
    double tx[]={1,2,3},ty[]={2,4,6},vx[]={4,5},vy[]={8,10};
    vmar_identsys_dataset train={3,1,0,1,NULL,tx,NULL,ty};
    vmar_identsys_dataset valid={2,1,0,1,NULL,vx,NULL,vy};
    double center=0,scale=1,initial_p=0,fitted=0;
    vmar_identsys_problem ip={1,&train,&valid,model,NULL,&center,&scale,&scale,NULL,NULL};
    vmar_identsys_options opt={1000,40,1e-9,1e-4,0.5,1e-12,1e-10,1e-10};
    double tr[3],va[3];
    vmar_identsys_result ir={0};
    ir.training.rmse_by_output=&tr[0];ir.training.mae_by_output=&tr[1];ir.training.mean_residual_by_output=&tr[2];
    ir.validation.rmse_by_output=&va[0];ir.validation.mae_by_output=&va[1];ir.validation.mean_residual_by_output=&va[2];
    CHECK(vmar_identsys_workspace_required(1,3,2,1,&nd,&ni)==0);
    w=calloc(nd,sizeof(double));idx=calloc(ni?ni:1,sizeof(size_t));CHECK(w&&idx);
    CHECK(vmar_identsys_fit(&ip,&opt,&initial_p,&fitted,&ir,w,nd,idx,ni)==0);
    CHECK(fabs(fitted-2)<1e-6 && ir.validation.normalized_rmse<1e-6 && ir.sensitivity_rank==1);
    free(w);free(idx);
    /* S08 simulated scalar plant tracking a smooth reference with bounds. */
    double q0=0,q1=1,z=0,k=1,lo=-2,hi=2,uref=0,q,dq,ddq,jerk,u,raw,plant=0;
    vmar_plantray_quintic_boundary boundary={1,&q0,&z,&z,&q1,&z,&z,2};
    for(int i=0;i<200;i++) {
        CHECK(vmar_plantray_quintic_evaluate(&boundary,i*0.01,&q,&dq,&ddq,&jerk)==0);
        CHECK(vmar_ctrlmov_lqr_apply(1,1,&k,&plant,&q,&dq,&lo,&hi,&raw,&u)==0);
        CHECK(u>=lo && u<=hi);plant+=0.01*u;
    }
    CHECK(isfinite(plant) && fabs(plant-1)<0.1);
    (void)uref;
    return 0;
}
