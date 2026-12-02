"""Public exploration orchestration for vMAR.Image. Python never fits/decides.
The caller chooses candidates, grouped development manifests, objectives and budget.
Requires the installed img_f4_2_r2_o_experiment native executable.
"""
import math,statistics,re,json
from collections import defaultdict
from run_img_f4_2_r2_o3 import run_one, read_active
from run_img_f4_2_r2_o import SIDES,sha

PRESETS={'o2_0073':(.5,.25,.25,.9,.7375),'o2_0058':(.5,.25,.25,.9,.775),'o2_0041':(.5,.25,.25,.95,.85),'r2_base':(1.,.25,.25,.9,0.)}
OBJECTIVES={'correct_mean':'max','correct_min':'max','reject_mean':'max','false_max':'min','wrong_max':'min'}

def profile(name,rep='natural',preset='o2_0058',weights='legacy',**changes):
    t,qs,qm,qr,lam=PRESETS[preset]
    c=dict(id=name,rep=rep,weights=weights,temperature=t,score_quantile=qs,margin_quantile=qm,radius_quantile=qr,lambda_=lam,min_correct=4,allow_cautious=1)
    c.update(changes);return validate(c)

def reference_profile(side,intent='reference',name=None,**changes):
    """O3 evidence-based defaults, with caller overrides and no automatic promotion."""
    if side not in SIDES:raise ValueError('Invalid resolution')
    if intent=='reference':rep,preset=('natural_rgb' if side==128 else 'natural'),'o2_0058'
    elif intent=='selective':rep,preset='mixed','o2_0073'
    elif intent=='coverage':rep,preset='natural','o2_0041'
    else:raise ValueError('Invalid intent')
    return profile(name or f'ref_{intent}_{side}',rep,preset,**changes)

def weight_name(values):
    if len(values)!=5 or any(type(v)!=int or not 0<=v<=400 for v in values) or not any(values):raise ValueError('Invalid natural multipliers in integer hundredths')
    return 'nw_'+'_'.join(f'{v:03d}' for v in values)

def validate(c):
    required={'id','rep','weights','temperature','score_quantile','margin_quantile','radius_quantile','lambda_','min_correct','allow_cautious'}
    if set(c)!=required or not isinstance(c['id'],str) or not re.fullmatch(r'[A-Za-z0-9_-]{1,80}',c['id']):raise ValueError('Invalid config keys or id')
    if c['rep'] not in ('natural','natural_rgb','mixed','spatial','color'):raise ValueError('Unsupported representation')
    if c['weights']!='legacy':
        if c['rep'] in ('natural','natural_rgb'):
            m=re.fullmatch(r'nw_(\d{3})_(\d{3})_(\d{3})_(\d{3})_(\d{3})',c['weights'])
            if not m:raise ValueError('Invalid natural profile')
            v=list(map(int,m.groups()));weight_name(v)
            if c['rep']=='natural' and v[4]:raise ValueError('Natural64 has no RGB block')
        elif c['rep']=='mixed':
            w=c['weights'];m=re.fullmatch(r'custom_(\d{3})_(\d{3})_(\d{3})',w)
            if w not in ('balanced','color_focus','structure_focus') and (not m or any(not 25<=int(x)<=400 for x in m.groups())):raise ValueError('Invalid mixed profile')
        else:raise ValueError('Weights not supported for this representation')
    for k in ('temperature','score_quantile','margin_quantile','radius_quantile','lambda_'):
        if type(c[k]) not in (int,float) or not math.isfinite(c[k]):raise ValueError('Non-finite parameter')
    if c['temperature']<=0 or c['lambda_']<0 or any(not 0<=c[k]<=1 for k in ('score_quantile','margin_quantile','radius_quantile')):raise ValueError('Invalid policy')
    if type(c['min_correct'])!=int or not 1<=c['min_correct']<=50000 or type(c['allow_cautious'])!=int or c['allow_cautious'] not in (0,1):raise ValueError('Invalid calibration controls')
    return dict(c)

def identity(c):return tuple(c[k] for k in ('rep','weights','temperature','score_quantile','margin_quantile','radius_quantile','lambda_','min_correct','allow_cautious'))

def evaluate(binary,root,folds,candidate,logs,snapshot_root=None):
    """Evaluate one profile on explicit DEV manifests; return native reports and audit tables."""
    c=validate(candidate);out=[[],[],[],[],[]]
    for fold,path in folds:
        active,_,_,_=read_active(path)
        for row in active:
            png=(root/row['png_path']).resolve()
            if not png.is_relative_to(root.resolve()) or sha(png)!=row['sha256']:raise ValueError('Active PNG integrity mismatch: '+row['sample_id'])
        params=tuple(c[k] for k in ('weights','temperature','score_quantile','margin_quantile','radius_quantile','lambda_'))
        dest=None if snapshot_root is None else snapshot_root/c['id']/fold
        prov=json.dumps(dict(stage="exploratory_DEV",profile=c["id"],fold=fold,manifest_sha256=sha(path)),sort_keys=True,separators=(",",":"))
        r=run_one(binary,root,path,c['id'],'custom',c['rep'],params,fold,logs/f'{fold}_{c["id"]}.log',c['min_correct'],c['allow_cautious'],dest,prov)
        for i,items in enumerate(r):out[i].extend(items)
        for row in r[0]:row.update(min_correct=c['min_correct'],allow_cautious=c['allow_cautious'])
    if len(out[0])+len(out[1])!=len(folds)*len(SIDES):raise ValueError('Incomplete native accounting')
    return out

def summarize(rows,configs,fold_ids,sides=SIDES):
    """Only fully eligible candidates enter Pareto; missing values never imputed."""
    if not fold_ids or len(set(fold_ids))!=len(fold_ids):raise ValueError('Invalid fold IDs')
    idx={}
    for r in rows:
        k=(r['config'],int(r['side']),r['fold'])
        if k in idx:raise ValueError('Duplicate result')
        idx[k]=r
    out=[]
    for c in configs:
        for s in sides:
            rr=[idx[(c['id'],s,f)] for f in fold_ids if (c['id'],s,f) in idx]
            row=dict(config=c['id'],side=s,rep=c['rep'],weights=c['weights'],eligible=len(rr),attempted=len(fold_ids),complete=int(len(rr)==len(fold_ids)))
            for k,metric,fn in [('correct_mean','correct_coverage',statistics.mean),('correct_min','correct_coverage',min),('reject_mean','strict_rejection',statistics.mean),('false_max','false_accept',max),('wrong_max','wrong_known',max),('candidate_mean','known_candidate_accuracy',statistics.mean),('correct_sd','correct_coverage',lambda x:statistics.stdev(x) if len(x)>1 else 0.)]:
                vals=[float(r[metric]) for r in rr];row[k]=fn(vals) if vals else None
            es=[float(r['selective_accuracy']) for r in rr if int(r['selective_defined'])];row['selective_mean']=statistics.mean(es) if es else None;row['selective_defined_folds']=len(es)
            out.append(row)
    return out

def pareto(summary,objectives=None):
    """Direction dictionary is caller-defined. Compare only same resolution."""
    objectives=OBJECTIVES if objectives is None else objectives
    if not objectives or any(v not in ('min','max') for v in objectives.values()):raise ValueError('Invalid objectives')
    def values(r):return tuple(round(float(r[k]),12)*(1 if d=='max' else -1) for k,d in objectives.items())
    valid=[r for r in summary if r['complete'] and all(r.get(k) is not None for k in objectives)]
    def dominates(a,b):return all(x>=y for x,y in zip(a,b)) and any(x>y for x,y in zip(a,b))
    return [r for r in valid if not any(q['side']==r['side'] and dominates(values(q),values(r)) for q in valid)]

def proposals(c,step=.05):
    """Deterministic local proposals. One coordinate at a time, except legacy→weighted."""
    for k,lo,hi,delta in [('lambda_',.5,1.5,step),('score_quantile',0,1,step),('margin_quantile',0,1,step),('radius_quantile',0,1,step),('temperature',.125,8,c['temperature']*.25)]:
        for sign in (-1,1):
            v=round(max(lo,min(hi,c[k]+sign*delta)),6)
            if v!=c[k]:yield k,dict(c,**{k:v})
    if c['rep'] in ('natural','natural_rgb'):
        rgb=c['rep']=='natural_rgb';base=[100]*4+[100 if rgb else 0]
        if c['weights']!='legacy':base=list(map(int,c['weights'].split('_')[1:]))
        for i in range(5 if rgb else 4):
            for sign in (-1,1):
                v=base.copy();v[i]=max(0,min(400,v[i]+sign*25))
                if any(v) and v!=base:yield ('weight_'+str(i) if c['weights']!='legacy' else 'profile_transition'),dict(c,weights=weight_name(v))

def default_candidates():
    # Historically evaluated profiles are editable reference defaults, not universal winners.
    a=[profile(f'{p}_{r}',r,p) for p in ('o2_0073','o2_0058','o2_0041') for r in ('mixed','natural','natural_rgb')]
    for r in ('natural','natural_rgb'):
        for lam in (.65,.85,.95):a.append(profile(f'{r}_L{int(lam*100)}',r,lambda_=lam))
        for i in range(5 if r=='natural_rgb' else 4):
            v=[100]*4+[100 if r=='natural_rgb' else 0];v[i]=0
            a.append(profile(f'{r}_ablate_{i}',r,weights=weight_name(v)))
    return a


def paired_compare(rows,reference,candidate,metrics=('correct_coverage','strict_rejection','false_accept','wrong_known','known_candidate_accuracy')):
    """Return explicit paired differences; no missing fold imputation."""
    index={}
    for r in rows:
        k=(r['config'],int(r['side']),r['fold'])
        if k in index:raise ValueError('Duplicate result')
        index[k]=r
    out=[]
    for (name,side,fold),r in index.items():
        if name!=candidate:continue
        b=index.get((reference,side,fold))
        if b is None:continue
        out.append(dict(reference=reference,candidate=candidate,side=side,fold=fold,**{'delta_'+m:float(r[m])-float(b[m]) for m in metrics}))
    return out
