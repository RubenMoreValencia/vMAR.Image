#!/usr/bin/env python3
"""O5-F.1/F.2. Read-only observation of confirmed visual revisions.
Native vMAR.ML norm2, native Image checkpoint recovery; no optimizer trace,
loss, gradient, fabricated attempts, intervention, or access to PNGs.
"""
import argparse,csv,ctypes as ct,json,math,pathlib,re,tempfile
from collections import defaultdict,Counter
from vmar_image_catalog import require,sha,write_json,contained,inspect,native,parse_fields
from vmar_image_revisions import RevisionLibrary,native_detail,metrics,validate_explanation,close

PROTOCOL='O5-F12-confirmed-revision-observation-v1'
Y=('candidate_accuracy','correct_coverage','strict_rejection','false_accept','wrong_known','selective_accuracy')
FAMILIES=('intensity','variability','horizontal','vertical','rgb')

class NativeObserver:
    """Reusable adapter for the public vMAR.ML norm2 C ABI."""
    def __init__(self,library):
        self.path=pathlib.Path(library).resolve();self.lib=ct.CDLL(str(self.path))
        self.fn=self.lib.vmar_ml_norm2;self.fn.argtypes=[ct.POINTER(ct.c_double),ct.c_size_t,ct.POINTER(ct.c_double)];self.fn.restype=ct.c_int
        self.records=[];self.max_abs=0.
    def norm(self,values,**identity):
        values=[float(x) for x in values];require(values and all(math.isfinite(x) for x in values),'Empty/nonfinite observation vector')
        a=(ct.c_double*len(values))(*values);z=ct.c_double()
        require(self.fn(a,len(values),ct.byref(z))==0,'Native vMAR.ML norm2 failed')
        ref=math.hypot(*values);require(close(z.value,ref),'Independent Python norm mismatch')
        self.max_abs=max(self.max_abs,abs(z.value-ref));self.records.append(dict(**identity,dimension=len(values),native_norm=z.value,python_norm=ref,values=json.dumps(values,separators=(',',':'),allow_nan=False)))
        return z.value

def read_calibration(info):
    floors=None;radii={}
    for l in info['inspection'].splitlines():
        f=parse_fields(l)
        if l.startswith('score_floor='):floors={k:float(f[k]) for k in ('score_floor','margin_floor')};floors.update(correct_cal=int(f['correct_cal']),cal=int(f['cal']))
        elif re.fullmatch(r'class=\d+ radius=\S+',l):radii[int(f['class'])]=float(f['radius'])
    require(info['calibrated'] and floors is not None and set(radii)==set(info['class_ids']),'Calibrated states required by O5-F12')
    require(all(math.isfinite(v) and v>=0 for v in radii.values()),'Invalid radii')
    return floors,radii

def family_indices(dim):
    require(dim in (64,112),'Natural64/RGB112 only for family-level observer')
    return {g:list(range(i,64,4)) for i,g in enumerate(FAMILIES[:4])}|({'rgb':list(range(64,112))} if dim==112 else {})

def read_explanation(text):
    validate_explanation(text);pairs={};families={};head=None
    for l in text.splitlines():
        f=parse_fields(l)
        if l.startswith('O5 EXPLAIN '):head=f
        elif l.startswith('O5 SEPARATION '):pairs[(int(f['first']),int(f['second']))]=float(f['squared_difference'])
        elif l.startswith('O5 SEPARATION_FAMILY '):families[(int(f['first']),int(f['second']),f['family'])]=float(f['difference'])
    return head,pairs,families

def load_state(lib,r,plan):
    p=lib.catalog.retrieve(r['entry_id']);folder=lib.root/pathlib.Path(r['checkpoint']).parent
    info=inspect(lib.reader,p);floors,radii=read_calibration(info);features,centroids=native_detail(lib.reader,p)
    require(info['representation'] in (11,12),'Unsupported representation');require(set(features)==set(range(info['dim'])) and set(centroids)==set(info['class_ids']),'Native detail mismatch')
    require(all(set(x)==set(features) for x in centroids.values()),'Centroid dimensions mismatch')
    require(native(lib.reader,'detail',p)==contained(lib.root,str((folder/'detail.txt').relative_to(lib.root))).read_text(),'Historical native detail mismatch')
    rows=json.loads((folder/'decisions.json').read_text());by={x['origin']:x for x in rows};expected={o for o,k in plan['roles'].items() if k==-2}
    require(len(by)==len(rows) and set(by)==expected and not(set(by)&set(plan['excluded_final_origins'])),'Evaluation membership mismatch')
    # Cross-check labels and evaluation role against the verified side plan.
    id_to_origin={int(v):k for k,v in plan['origin_ids'].items()};ref={}
    for l in (lib.root/f'plan_{r["side"]}.tsv').read_text().splitlines():
        role,oid,label,path=l.split('\t');o=id_to_origin[int(oid)]
        if o in expected:require(int(role)==-2 and path!='-','Invalid evaluation plan row');ref[o]=int(label)
    require(set(ref)==expected,'Missing plan labels')
    for o,x in by.items():
        require(x['true']==ref[o] and x['split']==('dev' if ref[o] in info['class_ids'] else 'novelty_dev'),'Evaluation metadata mismatch')
        require(x['predicted'] in radii and x['decision'] in (1,2,3) and x['radius']==radii[x['predicted']],'Decision/radius mismatch')
        require(all(math.isfinite(x[k]) for k in ('score','margin','distance','radius')) and x['distance']>=0,'Nonfinite decision')
        lam=info['policy']['lambda']
        if x['decision']==1:require(x['score']>=floors['score_floor']-1e-12 and x['margin']>=floors['margin_floor']-1e-12 and (lam==0 or x['distance']<=lam*x['radius']+1e-12),'Confident decision incompatible with policy')
    measured=metrics(rows);require(measured==r['metrics'],'Reconstructed metrics mismatch')
    # E runner explains the first known evaluation record, not all observations.
    explanation,pairs,pf=read_explanation((folder/'explanation.txt').read_text());probe=next(x for x in rows if x['split']=='dev')
    require(int(explanation['predicted'])==probe['predicted'],'Explanation probe mismatch')
    return dict(record=r,info=info,features=features,centroids=centroids,floors=floors,radii=radii,rows=by,metrics=measured,pairs=pairs,pair_families=pf,probe=probe['origin'])

def geometry(x,s):
    lam=s['info']['policy']['lambda'];d=x['distance'];r=x['radius'];q=s['floors']
    return dict(score=x['score'],margin=x['margin'],distance=d,radius=r,score_slack=x['score']-q['score_floor'],margin_slack=x['margin']-q['margin_floor'],geometric_slack=lam*r-d if lam>0 else None,distance_ratio=d/r if r>0 else None)

def csv_write(path,rows):
    require(rows,'No rows: '+str(path));keys=list(dict.fromkeys(k for x in rows for k in x))
    with path.open('x',newline='') as f:w=csv.DictWriter(f,keys);w.writeheader();w.writerows(rows)

def observe_revisions(root,reader,checkpoint_reader,library,output,parent_catalog,profiles=None,sides=None):
    """Read verified revisions; preserve source unchanged; write new evidence.
    A selected trajectory must be complete and have a fixed feature space,
    fixed policy and the same evaluation origins. No promotion or inference.
    """
    root=pathlib.Path(root).resolve();out=pathlib.Path(output).resolve();require(not out.exists() and not out.is_relative_to(root) and not out.is_relative_to(pathlib.Path(parent_catalog).resolve()),'Output must be new and outside source evidence/catalog')
    lib=RevisionLibrary(root,reader,checkpoint_reader);verified=lib.verify(parent_catalog,native_check=True);plan=json.loads((root/'plan.json').read_text());require(plan['protocol']=='O5-E-DEV-continuity-v1','Unsupported plan')
    obs=NativeObserver(library);states=[];trans=[];classes=[];families=[];cases=[];seps=[];statecases=[];groups=defaultdict(list)
    for r in lib.index['revisions']:
        if (profiles is None or r['profile'] in profiles) and (sides is None or r['side'] in sides):groups[(r['profile'],r['side'])].append(r)
    require(groups,'No selected trajectories')
    if profiles is not None:require(set(profiles)=={p for p,_ in groups},'Requested profile absent')
    if sides is not None:require(set(sides)=={s for _,s in groups},'Requested resolution absent')
    for (profile,side),records in sorted(groups.items()):
        records.sort(key=lambda x:x['revision']);require([x['revision'] for x in records]==list(range(len(records))) and len(records)>=2,'Incomplete trajectory')
        prev=None
        for r in records:
            s=load_state(lib,r,plan);i=s['info'];f=s['floors'];rev=r['revision'];ids=i['class_ids'];ident=dict(profile=profile,side=side,revision=rev)
            states.append(dict(**ident,checkpoint_sha256=r['checkpoint_sha256'],snapshot_sha256=r['snapshot_sha256'],native_identity=i['native_identity'],schema=i['schema'],dimension=i['dim'],train=i['train'],policy=i['policy'],class_counts=i['class_counts'],calibration=f,radii=s['radii'],metrics=s['metrics'],probe=s['probe'],centroid_norm=obs.norm([s['centroids'][k][j] for k in ids for j in range(i['dim'])],**ident,channel='state_centroids',subject='all')))
            for o,x in sorted(s['rows'].items()):statecases.append(dict(**ident,origin=o,split=x['split'],true=x['true'],predicted=x['predicted'],decision=x['decision'],reason=x['reason'],lambda_=i['policy']['lambda'],score_floor=f['score_floor'],margin_floor=f['margin_floor'],**geometry(x,s)))
            if prev:
                pi=prev['info'];require(i['schema']==pi['schema'] and i['policy']==pi['policy'] and ids==pi['class_ids'] and s['features']==prev['features'],'Feature space or policy changed')
                require(set(s['rows'])==set(prev['rows']) and s['probe']==prev['probe'],'Evaluation/probe changed')
                require(i['train']>pi['train'] and all(i['class_counts'][str(k)]>=pi['class_counts'][str(k)] for k in ids),'Nonmonotonic counts')
                delta={k:[s['centroids'][k][j]-prev['centroids'][k][j] for j in range(i['dim'])] for k in ids}
                global_norm=obs.norm([x for k in ids for x in delta[k]],**ident,channel='centroid_displacement',subject='all')
                radius_delta=[s['radii'][k]-prev['radii'][k] for k in ids];rd=obs.norm(radius_delta,**ident,channel='radius_displacement',subject='all')
                fd=obs.norm([f[k]-prev['floors'][k] for k in ('score_floor','margin_floor')],**ident,channel='threshold_displacement',subject='score_margin')
                dy={k:s['metrics'][k]-prev['metrics'][k] if s['metrics'][k] is not None and prev['metrics'][k] is not None else None for k in Y};available=[k for k in Y if dy[k] is not None];yn=obs.norm([dy[k] for k in available],**ident,channel='outcome_displacement',subject='|'.join(available))
                for k in ids:
                    d=obs.norm(delta[k],**ident,channel='class_displacement',subject=str(k));require(close(d,r['centroid_drift'][str(k)]),'Recorded class drift mismatch')
                    classes.append(dict(**ident,class_id=k,old_count=pi['class_counts'][str(k)],new_count=i['class_counts'][str(k)],centroid_displacement=d,old_radius=prev['radii'][k],new_radius=s['radii'][k],delta_radius=s['radii'][k]-prev['radii'][k]))
                    parts=[]
                    for g,ix in family_indices(i['dim']).items():
                        v=obs.norm([delta[k][j] for j in ix],**ident,channel='family_displacement',subject=f'{k}:{g}');parts.append(v);families.append(dict(**ident,class_id=k,family=g,dimension=len(ix),displacement=v,squared_fraction=v*v/(d*d) if d else None))
                    require(close(math.hypot(*parts),d),'Family displacement identity failed')
                changes=Counter();pairs=[]
                for o,x in sorted(s['rows'].items()):
                    a=prev['rows'][o];require((x['true'],x['split'])==(a['true'],a['split']),'Unpaired labels')
                    ga,gb=geometry(a,prev),geometry(x,s);ds={k:gb[k]-ga[k] if gb[k] is not None and ga[k] is not None else None for k in ga};changes['decision']+=x['decision']!=a['decision'];changes['candidate']+=x['predicted']!=a['predicted'];changes['geometric_crossings']+=ga['geometric_slack'] is not None and gb['geometric_slack'] is not None and (ga['geometric_slack']>=0)!=(gb['geometric_slack']>=0)
                    cases.append(dict(**ident,origin=o,split=x['split'],true=x['true'],old_predicted=a['predicted'],new_predicted=x['predicted'],same_candidate=a['predicted']==x['predicted'],old_decision=a['decision'],new_decision=x['decision'],old_reason=a['reason'],new_reason=x['reason'],lambda_=i['policy']['lambda'],boundary_change=i['policy']['lambda']*ds['radius'] if i['policy']['lambda']>0 else None,distance_change_contribution=-ds['distance'] if i['policy']['lambda']>0 else None,**{'old_'+k:v for k,v in ga.items()},**{'new_'+k:v for k,v in gb.items()},**{'delta_'+k:v for k,v in ds.items()}))
                require(set(s['pairs'])==set(prev['pairs']) and set(s['pair_families'])==set(prev['pair_families']),'Separation families changed')
                for (a,b),value in sorted(s['pairs'].items()):
                    old=prev['pairs'][a,b];parts={g:s['pair_families'][a,b,g]-prev['pair_families'][a,b,g] for g in family_indices(i['dim'])};require(close(math.fsum(parts.values()),value-old),'Separation delta does not close')
                    seps.append(dict(**ident,origin=s['probe'],first=a,second=b,old_separation=old,new_separation=value,delta_separation=value-old,**{'delta_'+g:v for g,v in parts.items()}))
                trans.append(dict(**ident,parent_revision=rev-1,old_train=pi['train'],new_train=i['train'],centroid_displacement=global_norm,radius_displacement=rd,threshold_displacement=fd,outcome_displacement=yn,outcome_dimensions=len(available),**{'delta_'+k:v for k,v in dy.items()},decision_changes=changes['decision'],candidate_changes=changes['candidate'],geometric_crossings=changes['geometric_crossings']))
            prev=s
    result=dict(protocol=PROTOCOL,source_lineage_sha256=sha(root/'lineage.json'),source_plan_sha256=sha(root/'plan.json'),parent_catalog_sha256=lib.index['parent_catalog_sha256'],native_library_sha256=sha(obs.path),native_symbol='vmar_ml_norm2',image_reader_sha256=sha(pathlib.Path(reader).resolve()),checkpoint_reader_sha256=sha(pathlib.Path(checkpoint_reader).resolve()),verification=verified,trajectories=len(groups),states=len(states),transitions=len(trans),class_transitions=len(classes),family_transitions=len(families),state_cases=len(statecases),paired_cases=len(cases),separation_transitions=len(seps),native_norm_calls=len(obs.records),max_abs_python_norm=obs.max_abs,excluded_final_origins=len(plan['excluded_final_origins']),limitations=['DEV fixed partition; repeated observations, no R3','No fresh PNG inference; decisions verified against O5-E receipts and calibrated native states','No optimizer trace, gradient, loss, learning time, regime labels or intervention','Outcome norm is descriptive; missing selective accuracy excluded explicitly','Radius/slack differences on changed candidate compare different class boundaries','Separation only for the single probe recorded per trajectory'])
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent,prefix='.o5f-') as tmp:
        stage=pathlib.Path(tmp)/'observation';stage.mkdir();write_json(stage/'states.json',states)
        for name,rows in [('transitions',trans),('class_telemetry',classes),('family_telemetry',families),('state_cases',statecases),('paired_cases',cases),('separation',seps),('norm_inputs',obs.records)]:csv_write(stage/(name+'.csv'),rows)
        result['files_sha256']={p.name:sha(p) for p in sorted(stage.iterdir())};write_json(stage/'observation_receipt.json',result)
        require(not out.exists(),'Output already exists');stage.rename(out)
    return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for x in ('evidence','reader','checkpoint-reader','library','output','parent-catalog'):p.add_argument('--'+x,required=True,type=pathlib.Path)
    p.add_argument('--profile',action='append');p.add_argument('--side',action='append',type=int,choices=(16,32,128));a=p.parse_args()
    r=observe_revisions(a.evidence,a.reader,a.checkpoint_reader,a.library,a.output,a.parent_catalog,a.profile,a.side);print('O5F12 OBSERVATION PASS: '+json.dumps({k:r[k] for k in ('trajectories','states','transitions','state_cases','paired_cases','native_norm_calls','max_abs_python_norm')},sort_keys=True))
if __name__=='__main__':main()
