#!/usr/bin/env python3
"""Bounded, caller-directed policy exploration on immutable DEV revisions.
No fitting, automatic promotion, recursive proposals or optimizer trace.
Predictions from saved evidence are explicitly distinct from native PNG inference.
"""
import argparse,csv,json,math,pathlib,tempfile
from fractions import Fraction
from vmar_image_catalog import Catalog,require,sha,contained,native,parse_fields,write_json
from vmar_image_revisions import RevisionLibrary,metrics,close
from vmar_image_observation import load_state,Y,PROTOCOL as OBS_PROTOCOL
from run_img_f4_2_r2_o3 import read_active

PROTOCOL='O5-F34-bounded-policy-exploration-v1'
DIRECTIONS=dict(zip(Y,(1,1,1,-1,-1,1)))

def diagnose_transition(row,objectives=None,tolerance=1e-12):
    """Pareto direction of caller-selected metrics; no scalar loss invented."""
    objectives=DIRECTIONS if objectives is None else objectives
    require(objectives and set(objectives)<=set(Y) and all(v in (-1,1) for v in objectives.values()),'Invalid diagnostic objectives')
    require(math.isfinite(tolerance) and tolerance>=0,'Invalid tolerance')
    vals={k:float(row['delta_'+k])*v if row.get('delta_'+k) not in (None,'') else None for k,v in objectives.items()}
    require(all(v is None or math.isfinite(v) for v in vals.values()),'Nonfinite transition')
    pos=[k for k,v in vals.items() if v is not None and v>tolerance];neg=[k for k,v in vals.items() if v is not None and v<-tolerance];missing=[k for k,v in vals.items() if v is None]
    return dict(classification='undefined' if missing else 'mixed' if pos and neg else 'favorable' if pos else 'unfavorable' if neg else 'invariant',improved=pos,worsened=neg,undefined=missing)

def correct(x):return x['split']=='dev' and x['true']==x['predicted']

def geometric_feasible_interval(rows,base_lambda):
    """Propose a positive tightening, or enabling a legacy gate; preserve current accepts.
    Zero radius + zero distance cannot be removed by any positive gate.
    Bounds are descriptive on this evaluation set, not guarantees on new data.
    """
    good=[x for x in rows if x['decision']==1 and correct(x)];bad=[x for x in rows if x['decision']==1 and not correct(x)]
    if not bad:return dict(status='no_observed_error',good=len(good),bad=0,lower=None,upper=None,suggested=None)
    if not good:return dict(status='no_correct_acceptance',good=0,bad=len(bad),lower=None,upper=None,suggested=None)
    if any(x['radius']==0 for x in bad):return dict(status='zero_radius_error',good=len(good),bad=len(bad),lower=None,upper=None,suggested=None)
    lower=max((x['distance']/x['radius'] if x['radius'] else 0.) for x in good);upper=min(x['distance']/x['radius'] for x in bad)
    ceiling=min(upper,base_lambda) if base_lambda>0 else upper
    proposed=lower+(ceiling-lower)/2
    feasible=lower<upper and 0<proposed and (base_lambda==0 or proposed<=base_lambda) and lower<proposed<upper
    return dict(status='feasible' if feasible else 'tradeoff',good=len(good),bad=len(bad),lower=lower,upper=upper,suggested=proposed if feasible else None,width=upper-lower)

def replay_policy(rows,floors,allow_cautious,lambda_):
    """Independent evidence-only replay; 0 explicitly disables the gate.
    Exact rational product of binary64 values; native long double rounding at
    a boundary may differ and is checked during the native evaluation.
    """
    require(math.isfinite(lambda_) and lambda_>=0,'Invalid lambda')
    result=[]
    for x in rows:
        d,r=x['distance'],x['radius'];require(all(math.isfinite(x[k]) for k in ('score','margin','distance','radius')) and d>=0 and r>=0,'Invalid decision evidence')
        if x['score']>=floors['score_floor'] and x['margin']>=floors['margin_floor']:
            k,reason=(3,5) if lambda_>0 and Fraction(d)>Fraction(lambda_)*Fraction(r) else (1,1)
        elif allow_cautious and d<=r:k,reason=2,2
        else:k,reason=3,3
        result.append(dict(x,decision=k,reason=reason))
    return result

def diagnose_boundaries(rows,floors,lambda_,tolerance):
    require(math.isfinite(tolerance) and tolerance>=0,'Invalid boundary tolerance')
    return [dict(origin=x['origin'],score_slack=x['score']-floors['score_floor'],margin_slack=x['margin']-floors['margin_floor'],geometric_slack=lambda_*x['radius']-x['distance'] if lambda_>0 else None) for x in rows if min(abs(x['score']-floors['score_floor']),abs(x['margin']-floors['margin_floor']),abs(lambda_*x['radius']-x['distance']) if lambda_>0 else math.inf)<=tolerance]

def validate_request(req):
    require(isinstance(req,dict) and set(req)<={'targets','budget','lambdas','include_interval_midpoint','objectives','constraints','boundary_tolerance'},'Unknown request field')
    require(type(req.get('budget')) is int and 0<=req['budget']<=10000,'Explicit budget 0..10000 required')
    require(isinstance(req.get('lambdas',[]),list) and all(type(x) in (int,float) and math.isfinite(x) and x>=0 for x in req.get('lambdas',[])),'Invalid lambda list')
    require(type(req.get('include_interval_midpoint',False)) is bool,'Invalid midpoint flag')
    targets=req.get('targets');require(targets is None or isinstance(targets,list) and targets and all(isinstance(t,list) and len(t)==3 and isinstance(t[0],str) and type(t[1]) is int and type(t[2]) is int for t in targets),'Invalid target list')
    if targets is not None:require(len({tuple(t) for t in targets})==len(targets),'Duplicate targets')
    obj=req.get('objectives',[]);require(isinstance(obj,list) and all(isinstance(x,list) and len(x)==2 and x[0] in Y and x[1] in ('max','min') for x in obj) and len({x[0] for x in obj})==len(obj),'Invalid objectives')
    constraints=req.get('constraints',{});require(isinstance(constraints,dict) and set(constraints)<=set(Y),'Invalid constraints')
    for c in constraints.values():require(isinstance(c,dict) and c and set(c)<={'min','max'} and all(type(v) in (int,float) and math.isfinite(v) and 0<=v<=1 for v in c.values()) and c.get('min',0)<=c.get('max',1),'Invalid constraint bounds')
    tol=req.get('boundary_tolerance',.01);require(type(tol) in (int,float) and math.isfinite(tol) and tol>=0,'Invalid boundary tolerance')

def select_alternatives(rows,request):
    """Select within a state only, with baseline included and all ties retained."""
    eligible=[x for x in rows if all(x['metrics'][k] is not None and c.get('min',0)<=x['metrics'][k]<=c.get('max',1) for k,c in request.get('constraints',{}).items())]
    objectives=request.get('objectives',[])
    if not objectives:return dict(eligible=[x['lambda'] for x in eligible],best=None)
    eligible=[x for x in eligible if all(x['metrics'][k] is not None for k,_ in objectives)]
    key=lambda x:tuple(round(x['metrics'][k],12)*(1 if d=='max' else -1) for k,d in objectives)
    return dict(eligible=[x['lambda'] for x in eligible],best=[x['lambda'] for x in eligible if key(x)==max(map(key,eligible))] if eligible else [])

def diagnose_policy_sensitivity(before,after):
    require(len(before)==len(after) and all(x['origin']==y['origin'] for x,y in zip(before,after)),'Unpaired sensitivity')
    a,b=metrics(before),metrics(after)
    return dict(delta={k:b[k]-a[k] if a[k] is not None and b[k] is not None else None for k in Y},decision_changes=sum(x['decision']!=y['decision'] for x,y in zip(before,after)),correct_accepts_lost=sum(x['decision']==1 and correct(x) and y['decision']!=1 for x,y in zip(before,after)),correct_accepts_gained=sum(y['decision']==1 and correct(y) and x['decision']!=1 for x,y in zip(before,after)))

def native_decisions(reader,model,lambda_,rows,paths):
    text=native(reader,'decide-lambda',model,repr(lambda_),*paths);parsed=[parse_fields(s) for s in text.splitlines() if s.startswith('O5 DECISION ')]
    require(len(parsed)==len(rows),'Native case count mismatch');out=[]
    for i,(x,r) in enumerate(zip(parsed,rows)):
        require(int(x['index'])==i,'Native case order mismatch');out.append(dict(r,predicted=int(x['predicted']),decision=int(x['decision']),reason=int(x['reason']),**{k:float(x[k]) for k in ('score','margin','distance','radius')}))
    return out

def compare_cases(a,b):
    require(len(a)==len(b),'Case count mismatch')
    for x,y in zip(a,b):
        require(all(x[k]==y[k] for k in ('origin','split','true','predicted','decision','reason')) and all(close(x[k],y[k]) for k in ('score','margin','distance','radius')),'Native/evidence mismatch (possible numeric boundary): '+x['origin'])

def explore(root,observation,parent_catalog,reader,checkpoint_reader,request,output,png_root=None):
    validate_request(request);root=pathlib.Path(root).resolve();observation=pathlib.Path(observation).resolve();parent_catalog=pathlib.Path(parent_catalog).resolve();out=pathlib.Path(output).resolve();require(not out.exists() and all(not out.is_relative_to(p) for p in (root,observation,parent_catalog)),'Output must be new and outside sources')
    lib=RevisionLibrary(root,reader,checkpoint_reader);verification=lib.verify(parent_catalog,native_check=True);plan=json.loads((root/'plan.json').read_text());receipt=json.loads((observation/'observation_receipt.json').read_text());require(receipt['protocol']==OBS_PROTOCOL and receipt['source_lineage_sha256']==sha(root/'lineage.json') and receipt['source_plan_sha256']==sha(root/'plan.json') and receipt['parent_catalog_sha256']==lib.index['parent_catalog_sha256'],'Observation/source mismatch')
    for name,h in receipt['files_sha256'].items():require(sha(contained(observation,name))==h,'Observation hash mismatch')
    recorded=json.loads((observation/'states.json').read_text());available={(r['profile'],r['side'],r['revision']):r for r in lib.index['revisions']};observed={(r['profile'],r['side'],r['revision']):r for r in recorded};require(len(observed)==len(recorded),'Duplicate observed states')
    targets=[tuple(x) for x in request['targets']] if request.get('targets') is not None else sorted(observed);require(targets and set(targets)<=set(available)&set(observed),'Target not observed')
    jobs=[];diagnostics=[];prepared=[]
    for key in targets:
        s=load_state(lib,available[key],plan);o=observed[key];require(o['snapshot_sha256']==s['record']['snapshot_sha256'] and o['metrics']==s['metrics'] and o['policy']==s['info']['policy'],'Observed state mismatch')
        rows=list(s['rows'].values());lam=s['info']['policy']['lambda'];allow=bool(s['info']['policy']['allow_cautious']);compare_cases(rows,replay_policy(rows,s['floors'],allow,lam));interval=geometric_feasible_interval(rows,lam);candidates=list(dict.fromkeys(float(x) for x in request.get('lambdas',[])))
        if request.get('include_interval_midpoint') and interval['suggested'] is not None:candidates=list(dict.fromkeys(candidates+[interval['suggested']]))
        candidates=[x for x in candidates if x!=lam];jobs.extend((key,x) for x in candidates);prepared.append((key,s,rows,lam,allow,candidates));diagnostics.append(dict(target=key,interval=interval,near_boundary=diagnose_boundaries(rows,s['floors'],lam,request.get('boundary_tolerance',.01))))
    require(len(jobs)<=request['budget'],f'Budget exceeded: {len(jobs)} proposals > {request["budget"]}; narrow request explicitly')
    transitions=[]
    with (observation/'transitions.csv').open() as f:
        for r in csv.DictReader(f):
            key=(r['profile'],int(r['side']),int(r['revision']))
            if key in targets:transitions.append(dict(target=key,**diagnose_transition(r,{k:1 if d=='max' else -1 for k,d in request['objectives']} if request.get('objectives') else None)))
    paths_by_side={}
    if png_root is not None:
        base=Catalog(parent_catalog,reader);source=next(x for x in base.index['sources'] if x['source_id']==plan['source_id']);part=contained(base.root/'evidence'/source['source_id'],'partitions/'+plan['fold']+'.tsv');require(sha(part)==plan['partition_sha256']==source['folds'][plan['fold']],'Partition SHA mismatch');refs,*_=read_active(part);png_root=pathlib.Path(png_root).resolve();expected={o for o,role in plan['roles'].items() if role==-2};require(not expected&set(plan['excluded_final_origins']),'Final origin leak')
        for side in {k[1] for k,_ in jobs}:
            selected={r['origin_id']:r for r in refs if int(r['side'])==side and r['origin_id'] in expected};require(set(selected)==expected,'Evaluation manifest mismatch');paths_by_side[side]={}
            for oid,r in selected.items():
                require(r['split'] in ('dev','novelty_dev'),'Invalid evaluation split');p=contained(png_root,r['png_path']);require(sha(p)==r['sha256'],'PNG SHA mismatch');paths_by_side[side][oid]=p
    results=[];cases=[];native_count=0
    for key,s,rows,lam,allow,candidates in prepared:
        model=lib.catalog.retrieve(s['record']['entry_id']);before=sha(model);group=[dict(lambda_=lam,metrics=metrics(rows))];group[0]['lambda']=group[0].pop('lambda_');group[0]['mode']='historical_baseline'
        if png_root is not None and candidates:
            paths=[paths_by_side[key[1]][x['origin']] for x in rows];actual=native_decisions(reader,model,lam,rows,paths);compare_cases(rows,actual);native_count+=len(rows);group[0]['mode']='native_baseline'
        for l in candidates:
            replay=replay_policy(rows,s['floors'],allow,l);mode='evidence_only';after=replay
            if png_root is not None:
                after=native_decisions(reader,model,l,rows,paths);compare_cases(replay,after);native_count+=len(rows);mode='native_png'
            group.append(dict(lambda_=l,metrics=metrics(after),mode=mode,sensitivity=diagnose_policy_sensitivity(rows,after)));group[-1]['lambda']=group[-1].pop('lambda_')
            cases.extend(dict(target=key,lambda_=l,baseline_decision=x['decision'],baseline_reason=x['reason'],score_floor=s['floors']['score_floor'],margin_floor=s['floors']['margin_floor'],allow_cautious=int(allow),**y) for x,y in zip(rows,after))
        require(sha(model)==before==s['record']['snapshot_sha256'],'Source changed');results.append(dict(target=key,snapshot_sha256=before,checkpoint_sha256=s['record']['checkpoint_sha256'],candidates=group,selection=select_alternatives(group,request)))
    out.parent.mkdir(parents=True,exist_ok=True);out.mkdir(exist_ok=False)
    for name,value in [('request.json',request),('diagnostics.json',diagnostics),('transitions.json',transitions),('results.json',results),('cases.json',cases)]:write_json(out/name,value)
    # Flat independent-oracle input; no JSON dependency for R.
    with (out/'policy_cases.csv').open('x',newline='') as f:
        fields=['profile','side','revision','lambda_','origin','split','true','predicted','decision','reason','score','margin','distance','radius','score_floor','margin_floor','allow_cautious','baseline_decision','baseline_reason'];w=csv.DictWriter(f,fields);w.writeheader()
        for x in cases:w.writerow(dict(profile=x['target'][0],side=x['target'][1],revision=x['target'][2],**{k:x[k] for k in fields[3:]}))
    result=dict(protocol=PROTOCOL,mode='native_png' if png_root is not None else 'evidence_only',targets=len(targets),proposals=len(jobs),budget=request['budget'],proposal_cases=len(cases),native_decisions=native_count,verification=verification,source_lineage_sha256=sha(root/'lineage.json'),source_observation_sha256=sha(observation/'observation_receipt.json'),parent_catalog_sha256=lib.index['parent_catalog_sha256'],reader_sha256=sha(pathlib.Path(reader)),files_sha256={p.name:sha(p) for p in sorted(out.iterdir())},warning='DEV exploration; no new independent validation, no promotion, no saved alternative model')
    write_json(out/'intervention_receipt.json',result);return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('evidence','observation','parent-catalog','reader','checkpoint-reader','request','output'):p.add_argument('--'+k,required=True,type=pathlib.Path)
    p.add_argument('--png-root',type=pathlib.Path);a=p.parse_args();result=explore(a.evidence,a.observation,a.parent_catalog,a.reader,a.checkpoint_reader,json.loads(a.request.read_text()),a.output,a.png_root);print('O5F34 EXPLORATION PASS: '+json.dumps(result,sort_keys=True))
if __name__=='__main__':main()
