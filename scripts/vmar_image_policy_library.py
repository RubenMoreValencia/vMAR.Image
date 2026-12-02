#!/usr/bin/env python3
"""Explicit immutable policy variants and finite paired trajectory comparisons.
No training, recalibration, automatic proposal generation or promotion.
A policy variant is a static projection, not a new learning checkpoint.
"""
import argparse, csv, json, math, pathlib, shutil, tempfile, os, re
from collections import defaultdict
from vmar_image_catalog import Catalog, build_catalog, require, sha, digest, contained, native, inspect, read_json, write_json, canonical, parse_fields
from vmar_image_revisions import RevisionLibrary, metrics, close
from vmar_image_observation import load_state, read_calibration, Y
from vmar_image_intervention import PROTOCOL as INTERVENTION, compare_cases, replay_policy, validate_request, select_alternatives
from run_img_f4_2_r2_o3 import read_active

PROTOCOL='vmar-image-policy-library-v1'
FILES={'cases.json','diagnostics.json','policy_cases.csv','request.json','results.json','transitions.json'}

def key_of(x):
    require(isinstance(x,(list,tuple)) and len(x)==3 and isinstance(x[0],str) and type(x[1]) is int and type(x[2]) is int,'Invalid target')
    return tuple(x)

def check_variant(reader,parent,variant,lam,provenance):
    a,b=inspect(reader,parent),inspect(reader,variant)
    require(a['calibrated'] and b['calibrated'],'Calibrated models required')
    require(all(a[k]==b[k] for k in ('native_identity','class_counts','class_ids','side','representation','dim','schema','weights','train','classes')),'Learned identity changed')
    require(b['policy']==dict(a['policy'],**{'lambda':lam}) and b['provenance']==provenance,'Policy/provenance mismatch')
    require(read_calibration(a)==read_calibration(b),'Calibration changed')
    require(native(reader,'detail',parent)==native(reader,'detail',variant),'Frozen mathematical coordinates changed')
    # VMARIM01 envelope differs; VMARPT01 nested mathematical payload must be byte-identical.
    # Locate via the fixed wire layout, not a search for magic in arbitrary provenance.
    import struct
    def payload(path):
        raw=path.read_bytes();require(raw[:8]==b'VMARIM01','Unsupported snapshot format')
        d=struct.unpack_from('<Q',raw,24)[0];pos=32
        for _ in range(4):
            n=struct.unpack_from('<Q',raw,pos)[0];pos+=8+n
        pos+=8*8+24*d+8
        require(raw[pos:pos+8]==b'VMARPT01','Invalid nested payload');return raw[pos:]
    require(payload(parent)==payload(variant),'Native serialized state changed')
    return b

def fresh_decisions(reader,model,rows,paths):
    text=native(reader,'decide',model,*paths);lines=[parse_fields(s) for s in text.splitlines() if s.startswith('O5 DECISION ')]
    require(len(lines)==len(rows),'Fresh case count mismatch')
    out=[]
    for i,(a,x) in enumerate(zip(lines,rows)):
        require(int(a['index'])==i,'Fresh case order mismatch')
        out.append(dict(x,**{k:int(a[k]) for k in ('predicted','decision','reason')},**{k:float(a[k]) for k in ('score','margin','distance','radius')}))
    return out

def evaluation_paths(base,plan,side,png_root,rows):
    source=next(x for x in base.index['sources'] if x['source_id']==plan['source_id']);part=contained(base.root/'evidence'/source['source_id'],'partitions/'+plan['fold']+'.tsv')
    require(sha(part)==plan['partition_sha256']==source['folds'][plan['fold']],'Partition identity mismatch')
    refs,*_=read_active(part);expected={o for o,r in plan['roles'].items() if r==-2};require(not expected&set(plan['excluded_final_origins']),'Final origin leakage')
    found={r['origin_id']:r for r in refs if int(r['side'])==side and r['origin_id'] in expected};require(set(found)==expected,'Evaluation manifest mismatch')
    paths=[]
    for x in rows:
        r=found[x['origin']];require(r['split']==x['split'] and int(r['class_id'])==x['true'],'Evaluation metadata changed')
        p=contained(pathlib.Path(png_root).resolve(),r['png_path']);require(sha(p)==r['sha256'],'PNG hash mismatch');paths.append(p)
    return paths

class PolicyLibrary:
    """Read-only local generation: verified standalone snapshots plus evidence sidecar."""
    def __init__(self,root,reader):
        self.root=pathlib.Path(root).resolve();self.reader=pathlib.Path(reader).resolve();self.index=read_json(self.root/'policy_library.json')
        require(self.index['protocol']==PROTOCOL and self.index['content_sha256']==digest({k:v for k,v in self.index.items() if k!='content_sha256'}),'Invalid library identity')
        self.entries={r['id']:r for r in self.index['alternatives']};require(len(self.entries)==len(self.index['alternatives']),'Duplicate policy ID')
        self.catalog=Catalog(self.root/'catalog',self.reader) if self.entries else None
    def query(self,**filters):
        require(set(filters)<={'id','target','lambda','snapshot_sha256','parent_sha256'},'Unknown filter');return [json.loads(json.dumps(r)) for r in self.entries.values() if all(r[k]==v for k,v in filters.items())]
    def retrieve(self,id):
        require(id in self.entries,'Unknown alternative ID');r=self.entries[id];p=self.catalog.retrieve(r['entry_id']);require(sha(p)==r['snapshot_sha256'],'Alternative identity mismatch');return p
    def select(self,target,objectives, constraints=None):
        """Rank saved alternatives within one explicit learned state. No promotion."""
        target=key_of(target);req=dict(budget=0,objectives=objectives,constraints={} if constraints is None else constraints);validate_request(req)
        rows=self.query(target=list(target));result=select_alternatives(rows,req)
        return dict(eligible=[r['id'] for r in rows if r['lambda'] in result['eligible']],best=None if result['best'] is None else [r['id'] for r in rows if r['lambda'] in result['best']])
    def export(self,id,dest):
        self.retrieve(id);return self.catalog.export(self.entries[id]['entry_id'],dest)
    def verify(self,revision_library=None):
        for rel,h in self.index['files_sha256'].items():require(sha(contained(self.root,rel))==h,'Policy evidence SHA mismatch: '+rel)
        source=read_json(self.root/'source/intervention_receipt.json');require(sha(self.root/'source/intervention_receipt.json')==self.index['source_intervention_sha256'],'Source receipt identity mismatch')
        require(source['source_lineage_sha256']==self.index['source_lineage_sha256'] and source['source_observation_sha256']==self.index['source_observation_sha256'],'Source linkage mismatch')
        for name,h in source['files_sha256'].items():require(sha(contained(self.root/'source',name))==h,'Source evidence mismatch')
        obs=read_json(self.root/'source/observation_receipt.json');require(sha(self.root/'source/observation_receipt.json')==self.index['source_observation_sha256'] and sha(self.root/'source/observed_transitions.csv')==obs['files_sha256']['transitions.csv'],'Observed telemetry identity mismatch')
        if self.catalog:self.catalog.verify(True)
        for r in self.entries.values():
            p=self.retrieve(r['id']);parent=contained(self.root,'parents/'+r['parent_sha256']+'.vmar');require(sha(parent)==r['parent_sha256'],'Parent hash mismatch');check_variant(self.reader,parent,p,r['lambda'],r['provenance'])
            evidence=read_json(contained(self.root,r['cases']));require(metrics(evidence)==r['metrics'],'Policy metrics mismatch')
            original=read_json(contained(self.root,r['baseline_cases']));info=inspect(self.reader,parent);floors,_=read_calibration(info);compare_cases(original,replay_policy(original,floors,bool(info['policy']['allow_cautious']),info['policy']['lambda']));compare_cases(evidence,replay_policy(original,floors,bool(info['policy']['allow_cautious']),r['lambda']))
            require(r['provenance']['parent_sha256']==r['parent_sha256'] and r['provenance']['checkpoint_sha256']==r['checkpoint_sha256'] and r['provenance']['intervention_sha256']==self.index['source_intervention_sha256'] and r['provenance']['request_sha256']==digest(read_json(self.root/'request.json')),'Alternative provenance mismatch')
            if r['fresh_png_cases']:
                fresh=read_json(contained(self.root,r['fresh_cases']));require(len(fresh)==r['fresh_png_cases']==len(evidence),'Fresh case count mismatch');compare_cases(evidence,fresh)
            else:require(r['fresh_cases'] is None,'Unexpected fresh cases')
            if revision_library is not None:
                matches=revision_library.query(profile=r['target'][0],side=r['target'][1],revision=r['target'][2]);require(len(matches)==1 and matches[0]['snapshot_sha256']==r['parent_sha256'] and matches[0]['checkpoint_sha256']==r['checkpoint_sha256'],'External lineage mismatch')
        if revision_library is not None:require(sha(revision_library.root/'lineage.json')==self.index['source_lineage_sha256'],'External lineage identity mismatch')
        return dict(alternatives=len(self.entries),native_reloaded=len(self.entries),source_link_verified=revision_library is not None,fresh_png_cases=sum(r['fresh_png_cases'] for r in self.entries.values()))

def build_policy_library(root,observation,intervention,parent_catalog,reader,checkpoint_reader,request,output,png_root=None):
    """Persist only explicit (target, lambda) pairs previously evaluated in F34.
    Optional PNG verification uses ordinary decide on newly restored snapshots.
    Outputs are published once complete, in a single-writer local generation.
    """
    root,observation,intervention,parent_catalog,out=map(lambda x:pathlib.Path(x).resolve(),(root,observation,intervention,parent_catalog,output))
    require(not out.exists() and all(not out.is_relative_to(p) for p in (root,observation,intervention,parent_catalog)),'Output must be new and external to sources')
    require(set(request)=={'budget','alternatives','comparisons'},'Unknown/missing request fields')
    alts=request['alternatives'];require(type(request['budget']) is int and request['budget']>=0 and isinstance(alts,list) and len(alts)<=request['budget'],'Invalid persistence budget')
    require(isinstance(request['comparisons'],list) and all(isinstance(g,dict) and isinstance(g.get('id'),str) and g['id'] for g in request['comparisons']) and len({g['id'] for g in request['comparisons']})==len(request['comparisons']),'Invalid/duplicate comparison IDs')
    require(all(isinstance(a,dict) and set(a)=={'id','target','lambda'} and isinstance(a['id'],str) and re.fullmatch('[A-Za-z0-9_-]{1,80}',a['id']) and type(a['lambda']) in (int,float) and math.isfinite(a['lambda']) and a['lambda']>=0 for a in alts),'Invalid alternative specification')
    require(len({a['id'] for a in alts})==len(alts) and len({(key_of(a['target']),a['lambda']) for a in alts})==len(alts),'Duplicate alternative')
    lib=RevisionLibrary(root,reader,checkpoint_reader);lib.verify(parent_catalog,True);plan=read_json(root/'plan.json');base=Catalog(parent_catalog,reader)
    receipt=read_json(intervention/'intervention_receipt.json');require(receipt['protocol']==INTERVENTION and receipt['mode']=='native_png','F34 native evidence required for this workflow')
    require(receipt['source_lineage_sha256']==sha(root/'lineage.json') and receipt['source_observation_sha256']==sha(observation/'observation_receipt.json') and receipt['parent_catalog_sha256']==lib.index['parent_catalog_sha256'],'F34 source mismatch')
    require(set(receipt['files_sha256'])==FILES,'Missing/unexpected F34 evidence')
    for name,h in receipt['files_sha256'].items():require(sha(contained(intervention,name))==h,'F34 evidence SHA mismatch')
    obs=read_json(observation/'observation_receipt.json');require(obs['source_lineage_sha256']==sha(root/'lineage.json') and obs['source_plan_sha256']==sha(root/'plan.json') and obs['parent_catalog_sha256']==lib.index['parent_catalog_sha256'],'Observation linkage mismatch')
    for name,h in obs['files_sha256'].items():require(sha(contained(observation,name))==h,'Observation evidence SHA mismatch')
    records=read_json(intervention/'results.json');groups={key_of(r['target']):r for r in records};require(len(groups)==len(records)==receipt['targets'],'Duplicate/missing F34 target')
    source_cases=read_json(intervention/'cases.json');require(len(source_cases)==receipt['proposal_cases'],'F34 case count mismatch')
    cases=defaultdict(list)
    for x in source_cases:cases[(key_of(x['target']),x['lambda_'])].append(x)
    revisions={ (r['profile'],r['side'],r['revision']):r for r in lib.index['revisions']};cache={}
    def state(k):
        require(k in revisions,'Unknown learned state')
        if k not in cache:cache[k]=load_state(lib,revisions[k],plan)
        return cache[k]
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.policy-',dir=out.parent) as t:
        stage=pathlib.Path(t)/'generation';stage.mkdir();(stage/'source').mkdir();(stage/'parents').mkdir();(stage/'cases').mkdir();(stage/'models').mkdir()
        for name in FILES|{'intervention_receipt.json'}:shutil.copyfile(contained(intervention,name),stage/'source'/name)
        shutil.copyfile(observation/'observation_receipt.json',stage/'source/observation_receipt.json')
        shutil.copyfile(observation/'transitions.csv',stage/'source/observed_transitions.csv')
        entries=[];paths=[]
        for spec in alts:
            k=key_of(spec['target']);lam=float(spec['lambda']);s=state(k);r=s['record'];g=groups.get(k);require(g and g['snapshot_sha256']==r['snapshot_sha256'] and g['checkpoint_sha256']==r['checkpoint_sha256'],'Alternative parent mismatch')
            matches=[a for a in g['candidates'] if a['lambda']==lam and a['mode']=='native_png'];require(len(matches)==1 and lam!=s['info']['policy']['lambda'],'Alternative not explicitly evaluated natively')
            old=list(s['rows'].values());rows=cases[(k,lam)];require(len(rows)==len(old),'Alternative case count mismatch');require(all(x['baseline_decision']==y['decision'] and x['baseline_reason']==y['reason'] and x['score_floor']==s['floors']['score_floor'] and x['margin_floor']==s['floors']['margin_floor'] and x['allow_cautious']==int(s['info']['policy']['allow_cautious']) for x,y in zip(rows,old)),'Alternative baseline mismatch')
            replay=replay_policy(old,s['floors'],bool(s['info']['policy']['allow_cautious']),lam);compare_cases(replay,rows);require(metrics(rows)==matches[0]['metrics'],'Alternative metric mismatch')
            parent=lib.catalog.retrieve(r['entry_id']);h=sha(parent);require(h==r['snapshot_sha256'],'Parent changed');cp=stage/'parents'/(h+'.vmar');shutil.copyfile(parent,cp)
            prov=dict(stage='policy_alternative_DEV',parent_sha256=h,checkpoint_sha256=r['checkpoint_sha256'],target=list(k),lambda_=lam,intervention_sha256=sha(intervention/'intervention_receipt.json'),request_sha256=digest(request),id=spec['id'])
            dest=stage/'models'/(spec['id']+'.vmar');native(reader,'save-lambda',parent,repr(lam),dest,canonical(prov).decode());info=check_variant(reader,cp,dest,lam,prov)
            fresh_count=0;fresh_file=None
            if png_root is not None:
                pp=evaluation_paths(base,plan,k[1],png_root,old);fresh=fresh_decisions(reader,dest,old,pp);compare_cases(rows,fresh);fresh_count=len(fresh);fresh_file='cases/'+spec['id']+'_fresh.json';write_json(stage/fresh_file,fresh)
            casefile='cases/'+spec['id']+'.json';baseline='cases/'+spec['id']+'_baseline.json';write_json(stage/casefile,rows);write_json(stage/baseline,old)
            require(sha(parent)==h and sha(cp)==h,'Parent changed during save');entries.append(dict(id=spec['id'],target=list(k),**{'lambda':lam},parent_sha256=h,checkpoint_sha256=r['checkpoint_sha256'],snapshot_sha256=sha(dest),native_identity=info['native_identity'],provenance=prov,cases=casefile,baseline_cases=baseline,metrics=metrics(rows),fresh_png_cases=fresh_count,fresh_cases=fresh_file));paths.append(dest)
        if paths:
            cat=build_catalog(reader,stage/'catalog',standalone=paths)
            # Catalog source labels are informational; eliminate staging paths.
            ci=cat.index
            for source in ci['sources']:source['source_label']='policy-library:'+source['source_id']
            ci['content_sha256']=digest({k:v for k,v in ci.items() if k!='content_sha256'});write_json(stage/'catalog/catalog.json',ci)
            cat=Catalog(stage/'catalog',reader)
            for r in entries:r['entry_id']=cat.query(sha256=r['snapshot_sha256'])[0]['entry_id']
        shutil.rmtree(stage/'models');write_json(stage/'request.json',request)
        index=dict(protocol=PROTOCOL,source_lineage_sha256=sha(root/'lineage.json'),source_observation_sha256=sha(observation/'observation_receipt.json'),source_intervention_sha256=sha(intervention/'intervention_receipt.json'),parent_catalog_sha256=lib.index['parent_catalog_sha256'],alternatives=entries,mode='fresh_native_png' if png_root is not None else 'historical_native_evidence',warning='DEV only; policy variants are static projections, not new learning revisions; no promotion or R3.',files_sha256={str(p.relative_to(stage)):sha(p) for p in sorted(stage.rglob('*')) if p.is_file()})
        index['content_sha256']=digest(index);write_json(stage/'policy_library.json',index)
        pl=PolicyLibrary(stage,reader);verified=pl.verify(lib);comp=[]
        for group in request['comparisons']:comp.append(_compare_trajectories(lib,pl,group,cache=cache))
        write_json(stage/'comparisons.json',comp)
        # Flat, independently recomputable trajectory metrics for base-R oracle.
        with (stage/'trajectory_cases.csv').open('x',newline='') as fc,(stage/'trajectory_states.csv').open('x',newline='') as fs,(stage/'trajectory_summary.csv').open('x',newline='') as fm:
            wc=csv.writer(fc);ws=csv.writer(fs);wm=csv.writer(fm);wc.writerow(['group','trajectory','revision','origin','split','true','predicted','decision','reason']);ws.writerow(['group','trajectory','revision',*Y]);wm.writerow(['group','trajectory','aggregate','metric','value'])
            for gi,g in enumerate(comp):
                for tr in g['trajectories']:
                    for st in tr['steps']:
                        k=key_of(st['target']);rows=list(state(k)['rows'].values()) if st['policy'] is None else read_json(contained(stage,pl.entries[st['policy']]['cases']))
                        ws.writerow([gi,tr['id'],k[2],*[st['metrics'][n] for n in Y]])
                        for x in rows:wc.writerow([gi,tr['id'],k[2],*[x[n] for n in ('origin','split','true','predicted','decision','reason')]])
                    for n,v in tr['summary'].items():wm.writerow([gi,tr['id'],*n.split('.',1),v])
        for name in ('comparisons.json','trajectory_cases.csv','trajectory_states.csv','trajectory_summary.csv'):index['files_sha256'][name]=sha(stage/name)
        index['content_sha256']=digest({k:v for k,v in index.items() if k!='content_sha256'});write_json(stage/'policy_library.json',index)
        verified=PolicyLibrary(stage,reader).verify(lib);verified.update(comparisons=len(comp),trajectories=sum(len(g['trajectories']) for g in comp),comparison_sha256=sha(stage/'comparisons.json'),library_sha256=sha(stage/'policy_library.json'))
        write_json(stage/'verify.json',verified);require(not out.exists(),'Output already exists');os.rename(stage,out)
    return verified

def compare_trajectories(lib,policies,request):
    """Verified public comparison over explicitly supplied paths."""
    lib.verify(native_check=True);policies.verify(lib)
    return _compare_trajectories(lib,policies,request)

def _compare_trajectories(lib,policies,request,cache=None):
    """Compare explicit paths of actual contiguous learned revisions; each step
    can use original policy or a previously saved alternative. No path search.
    Rank only paired evaluation at same resolution and equal revision schedule.
    """
    require(isinstance(request,dict) and set(request)=={'id','trajectories','objectives','constraints'},'Invalid comparison request')
    specs=request['trajectories'];require(isinstance(specs,list) and specs,'No trajectories requested');require(all(isinstance(x,dict) and set(x)=={'id','steps'} and isinstance(x['id'],str) and x['id'] and isinstance(x['steps'],list) and x['steps'] for x in specs),'Invalid trajectory');require(len({x['id'] for x in specs})==len(specs),'Duplicate trajectory ID')
    names={f'{agg}.{k}' for agg in ('final','mean','min','max') for k in Y};obj=request['objectives'];cons=request['constraints'];require(isinstance(obj,list) and obj and all(isinstance(o,(list,tuple)) and len(o)==2 and o[0] in names and o[1] in ('min','max') for o in obj) and len({o[0] for o in obj})==len(obj),'Invalid trajectory objectives');require(isinstance(cons,dict) and all(k in names and isinstance(v,dict) and v and set(v)<={'min','max'} and all(type(n) in (int,float) and math.isfinite(n) and 0<=n<=1 for n in v.values()) and v.get('min',0)<=v.get('max',1) for k,v in cons.items()),'Invalid trajectory constraints')
    require(sha(lib.root/'lineage.json')==policies.index['source_lineage_sha256'],'Trajectory source mismatch')
    plan=read_json(lib.root/'plan.json');cache={} if cache is None else cache;trajectories=[];cohort=None;schedule=None;side=None
    tp=contained(policies.root,'source/observed_transitions.csv');require(sha(tp)==policies.index['files_sha256']['source/observed_transitions.csv'],'Observed transitions changed')
    with tp.open() as f:telemetry={(r['profile'],int(r['side']),int(r['revision'])):r for r in csv.DictReader(f)}
    for spec in specs:
        steps=[];previous=None
        for step in spec['steps']:
            require(isinstance(step,dict) and set(step)=={'target','policy'},'Invalid trajectory step');k=key_of(step['target']);p=step['policy'];matches=lib.query(profile=k[0],side=k[1],revision=k[2]);require(len(matches)==1,'Unknown trajectory state');r=matches[0]
            if previous is not None:require(k[:2]==previous[:2] and k[2]==previous[2]+1 and r['parent_sha256']==prev_record['checkpoint_sha256'],'Noncontiguous learning lineage')
            previous=k;prev_record=r
            if k not in cache:cache[k]=load_state(lib,r,plan)
            s=cache[k];rows=list(s['rows'].values());lam=s['info']['policy']['lambda'];snapshot=r['snapshot_sha256']
            if p is not None:
                require(p in policies.entries,'Unknown trajectory policy');a=policies.entries[p];require(key_of(a['target'])==k and a['parent_sha256']==snapshot,'Policy not attached to this learned state');policies.retrieve(p);rows=read_json(contained(policies.root,a['cases']));lam=a['lambda'];snapshot=a['snapshot_sha256']
            c=sorted((x['origin'],x['split'],x['true']) for x in rows);require(cohort is None or c==cohort,'Unpaired evaluation cohort');cohort=c
            require(side is None or k[1]==side,'Compare at same resolution');side=k[1]
            drift=None
            if steps:
                require(k in telemetry and int(telemetry[k]['parent_revision'])==k[2]-1,'Missing observed learning transition')
                drift={n:float(telemetry[k][n]) for n in ('centroid_displacement','radius_displacement','threshold_displacement')};require(all(math.isfinite(v) and v>=0 for v in drift.values()),'Invalid observed drift')
            steps.append(dict(learning_telemetry=drift,target=list(k),policy=p,**{'lambda':lam},snapshot_sha256=snapshot,checkpoint_sha256=r['checkpoint_sha256'],base_sha256=r['base_sha256'],metrics=metrics(rows),rows=rows))
        revs=[s['target'][2] for s in steps];require(schedule is None or revs==schedule,'Unequal revision schedules');schedule=revs
        agg={}
        for k in Y:
            vals=[s['metrics'][k] for s in steps];agg['final.'+k]=vals[-1]
            for a,fun in [('mean',lambda v:math.fsum(v)/len(v)),('min',min),('max',max)]:agg[a+'.'+k]=fun(vals) if all(v is not None for v in vals) else None
        trajectories.append(dict(id=spec['id'],steps=steps,summary=agg))
    ref=trajectories[0];paired=[]
    for tr in trajectories[1:]:
        for a,b in zip(ref['steps'],tr['steps']):
            aa={x['origin']:x for x in a['rows']};bb={x['origin']:x for x in b['rows']};paired.append(dict(reference=ref['id'],candidate=tr['id'],revision=a['target'][2],same_learned_state=a['checkpoint_sha256']==b['checkpoint_sha256'],decision_changes=sum(aa[o]['decision']!=bb[o]['decision'] for o in aa),candidate_changes=sum(aa[o]['predicted']!=bb[o]['predicted'] for o in aa),delta={k:b['metrics'][k]-a['metrics'][k] if b['metrics'][k] is not None and a['metrics'][k] is not None else None for k in Y}))
    for tr in trajectories:
        for s in tr['steps']:del s['rows']
    needed=set(cons)|{o[0] for o in obj};eligible=[t for t in trajectories if all(t['summary'][k] is not None for k in needed) and all(v.get('min',0)<=t['summary'][k]<=v.get('max',1) for k,v in cons.items())];rank=lambda t:tuple(round(t['summary'][k],12)*(1 if d=='max' else -1) for k,d in obj);eligible.sort(key=rank,reverse=True);best=[t['id'] for t in eligible if rank(t)==rank(eligible[0])] if eligible else []
    return dict(id=request['id'],side=side,revision_schedule=schedule,cohort_sha256=digest(cohort),cohort_size=len(cohort),same_base=len({t['steps'][0]['base_sha256'] for t in trajectories})==1,criteria=dict(objectives=obj,constraints=cons),trajectories=trajectories,paired=paired,eligible=[t['id'] for t in eligible],best=best,warning='Paired DEV comparison of supplied paths; policy switches do not change future learning states. No automatic promotion.')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('evidence','observation','intervention','parent-catalog','reader','checkpoint-reader','request','output'):p.add_argument('--'+k,required=True,type=pathlib.Path)
    p.add_argument('--png-root',type=pathlib.Path);a=p.parse_args();print('O5F56 POLICY LIBRARY PASS: '+json.dumps(build_policy_library(a.evidence,a.observation,a.intervention,a.parent_catalog,a.reader,a.checkpoint_reader,read_json(a.request),a.output,a.png_root),sort_keys=True))
if __name__=='__main__':main()
