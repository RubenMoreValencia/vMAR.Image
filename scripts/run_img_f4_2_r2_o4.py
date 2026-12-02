#!/usr/bin/env python3
"""O4 reusable robust exploratory runner (development only, no external engine)."""
import argparse,csv,json,pathlib,math,re
from run_img_f4_2_r2_o import dev_manifest,sha,SIDES
from run_img_f4_2_r2_o3 import read_active,split_rows,write_manifest,rows_csv,SEEDS
from vmar_image_explore import default_candidates,validate,identity,evaluate,summarize,pareto,proposals,paired_compare,OBJECTIVES

def execute(binary,root,active,out,configs,seeds=SEEDS,budget=12,objectives=None,expected=None,history=None,save_models=False):
    objectives=OBJECTIVES if objectives is None else objectives
    allowed={'correct_mean','correct_min','reject_mean','false_max','wrong_max','candidate_mean','correct_sd','selective_mean'}
    if not objectives or any(k not in allowed or d not in ('min','max') for k,d in objectives.items()):raise ValueError('Invalid robust objectives')
    if not 0<=budget<=1000 or not seeds or len(set(seeds))!=len(seeds):raise ValueError('Invalid budget/seeds')
    configs=[validate(c) for c in configs]
    if not configs or len({c['id'] for c in configs})!=len(configs) or len({identity(c) for c in configs})!=len(configs):raise ValueError('Duplicate/empty configurations')
    out.mkdir(parents=True,exist_ok=True);logs=out/'logs';logs.mkdir();parts=out/'partitions';parts.mkdir()
    rows,_,_,_=read_active(active);folds=[];members={tuple(sorted((x['origin_id'],x['split']) for x in rows if x['side']=='16'))}
    for seed in seeds:
        rr=split_rows(active,seed);sig=tuple(sorted((x['origin_id'],x['split']) for x in rr if x['side']=='16'))
        if sig in members:raise ValueError('Repeated partition')
        members.add(sig);p=parts/f'seed_{seed}.tsv';write_manifest(p,rr);folds.append((f'seed_{seed}',p))
    hashes={f:sha(p) for f,p in folds}
    if expected is not None and any(expected.get(f)!=h for f,h in hashes.items()):raise ValueError('O3 split SHA mismatch')
    plan=dict(protocol='IMG-F4.2-R2-O.4-robust-dev-only-v1',binary_sha256=sha(binary),active_sha256=sha(active),seeds=list(seeds),folds=hashes,objectives=objectives,additional_budget=budget,save_models=bool(save_models),initial_configs=configs,history={k:v for k,v in (history or {}).items() if k!='rows'},novelty='same novelty origins; dependent folds; DEV only')
    (out/'plan.json').write_text(json.dumps(plan,indent=2)+'\n')
    snapshot_root=out/'models' if save_models else None
    if snapshot_root is not None:snapshot_root.mkdir()
    allr=[[],[],[],[],[]];evaluated=[];trace=[];seen=set();ids=set();fold_ids=[f for f,p in folds]
    def run(c,parent=None,axis='initial'):
        r=evaluate(binary,root,folds,c,logs,snapshot_root)
        for i,v in enumerate(r):allr[i].extend(v)
        evaluated.append(c);seen.add(identity(c));ids.add(c['id']);trace.append(dict(config=c,parent=parent,axis=axis,eligible=len(r[0]),ineligible=len(r[1])))
        (out/'trace.json').write_text(json.dumps(trace,indent=2)+'\n')
        print(f'O4 {len(evaluated)} {c["id"]}: {len(r[0])}/{len(folds)*3} eligible',flush=True)
    for c in configs:run(c)
    # Replay all historically available rows for identically parameterized references.
    if history and history.get('rows'):
        old={(r['config'],int(r['side']),r['fold']):r for r in history['rows']};count=0
        for r in allr[0]:
            h=old.get((r['config'],r['side'],r['fold']))
            if h is None:continue
            c=next(x for x in evaluated if x['id']==r['config'])
            if identity(c)!=(h['rep'],h['weights'],*(float(h[k]) for k in ('temperature','score_quantile','margin_quantile','radius_quantile','lambda')),4,1):raise ValueError('Historical ID reused with different configuration')
            for k in ('correct_coverage','strict_rejection','false_accept','wrong_known','known_candidate_accuracy','selective_accuracy'):
                if not math.isclose(r[k],float(h[k]),abs_tol=1e-12):raise ValueError('O3 replay mismatch '+str((r['config'],r['side'],r['fold'],k)))
            if r['schema']!=h['schema']:raise ValueError('O3 schema mismatch')
            count+=1
        wanted={(c['id'],s,f) for c in configs for s in SIDES for f in fold_ids if (c['id'],s,f) in old}
        if count!=len(wanted):raise ValueError('Historical replay lost eligible rows')
        print(f'O4 historical replay PASS: {count} resolution-fold rows',flush=True)
    # One adaptive step at a time, cycle across resolution/objective leaders.
    for step in range(budget):
        summ=summarize(allr[0],evaluated,fold_ids);front=pareto(summ,objectives);side=SIDES[step%3]
        ff=[r for r in front if r['side']==side];keys=list(objectives);key=keys[(step//3)%len(keys)]
        ff.sort(key=lambda r:((-1 if objectives[key]=='max' else 1)*r[key],r['config']))
        # Alternate axes to avoid using all budget on one coordinate.
        proposal=None
        for rr in ff:
            parent=next(c for c in evaluated if c['id']==rr['config']);pp=list(proposals(parent,.05 if step<budget/2 else .025));pp=pp[step%len(pp):]+pp[:step%len(pp)]
            for axis,c in pp:
                if identity(c) not in seen:proposal=(axis,c,parent['id']);break
            if proposal:break
        if not proposal:break
        axis,c,parent=proposal;name=f'o4_adaptive_{step+1:04d}'
        while name in ids:name+='x'
        c['id']=name;run(validate(c),parent,axis)
    summary=summarize(allr[0],evaluated,fold_ids);front=pareto(summary,objectives)
    for name,data in zip(('results','failures_unused','classes','vectors','blocks'),allr):
        if name=='failures_unused':continue
        rows_csv(out/f'{name}.csv',data)
    (out/'ineligible.json').write_text(json.dumps(allr[1],indent=2)+'\n')
    rows_csv(out/'robust_summary.csv',summary);rows_csv(out/'pareto.csv',front)
    # Explicit parent deltas (observational, not gradient or optimizer-loss claims).
    ix={(r['config'],r['side']):r for r in summary};deltas=[]
    for t in trace:
        if t['parent'] is None:continue
        for s in SIDES:
            a=ix[(t['config']['id'],s)];b=ix[(t['parent'],s)]
            if a['complete'] and b['complete'] and all(a[k] is not None and b[k] is not None for k in objectives):deltas.append(dict(config=a['config'],parent=b['config'],side=s,axis=t['axis'],**{f'delta_{k}':a[k]-b[k] for k in objectives}))
    rows_csv(out/'sensitivity.csv',deltas)
    paired=[]
    for t in trace:
        if t['parent'] is not None:paired+=paired_compare(allr[0],t['parent'],t['config']['id'])
    for policy in ('o2_0073','o2_0058','o2_0041'):
        for rep in ('natural','natural_rgb'):paired+=paired_compare(allr[0],policy+'_mixed',policy+'_'+rep)
    rows_csv(out/'paired_deltas.csv',paired)
    (out/'profiles.json').write_text(json.dumps(evaluated,indent=2)+'\n')
    if save_models:
        status={(r['config'],r['fold'],int(r['side'])):True for r in allr[0]}
        status.update({(r['config'],r['fold'],int(r['side'])):False for r in allr[1]})
        records=[]
        for (name,fold,side),calibrated in sorted(status.items()):
            p=snapshot_root/name/fold/f'side_{side}.vmar'
            if not p.is_file():raise ValueError('Missing requested snapshot: '+str(p))
            records.append(dict(profile=name,fold=fold,side=side,calibrated=calibrated,path=str(p.relative_to(out)),sha256=sha(p),manifest_sha256=hashes[fold]))
        (out/'saved_models.json').write_text(json.dumps(records,indent=2)+'\n')
    text=['# IMG-F4.2-R2-O.4 — Robust DEV only','',f'Configuraciones: {len(evaluated)}; adaptativas: {len(evaluated)-len(configs)}/{budget}; evaluaciones elegibles: {len(allr[0])}; no elegibles: {len(allr[1])}.','Solo candidatos completos entran en Pareto. Los mismos orígenes novedosos se reutilizan; no confirmación R3.','', '| Resolución | Pareto | Cobertura media máxima | Cobertura mínima máxima | Falsa aceptación máxima mínima |','|---|---:|---:|---:|---:|']
    for s in SIDES:
        rr=[r for r in front if r['side']==s]
        text.append(f'| {s} | {len(rr)} | '+(' | '.join(f'{v:.3f}' for v in (max(r['correct_mean'] for r in rr),max(r['correct_min'] for r in rr),min(r['false_max'] for r in rr))) if rr else 'NA | NA | NA')+' |')
    text+=['','Extremos pueden pertenecer a perfiles distintos. No hay selección automática para R3. `profiles.json` permite reproducir/modificar las configuraciones.']
    (out/'report.es.md').write_text('\n'.join(text)+'\n');return summary,front,trace

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('binary','audited','lock','previous','png-root','output'):p.add_argument('--'+k,type=pathlib.Path,required=True)
    p.add_argument('--profiles',type=pathlib.Path);p.add_argument('--budget',type=int,default=12);p.add_argument('--objectives',type=pathlib.Path)
    p.add_argument('--save-models',action='store_true',help='Persist every fitted model, including model-only calibration failures')
    a=p.parse_args();lock=json.loads(a.lock.read_text());prev=json.loads((a.previous/'stability_plan.json').read_text())
    if prev['protocol']!='IMG-F4.2-R2-O.3-paired-grouped-dev-only-v1' or lock['protocol']!='IMG-F4.2-R2-dev-sealed-selection-v1' or prev['R2_lock_sha256']!=sha(a.lock):raise ValueError('Protocol mismatch')
    root=a.png_root.resolve();a.output.mkdir(parents=True,exist_ok=False);active=a.output/'development_only.tsv';n,excluded=dev_manifest(a.audited,root,active,lock)
    if sha(active)!=prev['active_sha256'] or excluded!=prev['excluded_final_origins']:raise ValueError('Active corpus mismatch')
    configs=json.loads(a.profiles.read_text()) if a.profiles else default_candidates();objectives=json.loads(a.objectives.read_text()) if a.objectives else OBJECTIVES
    old=list(csv.DictReader((a.previous/'results.csv').open()));history=dict(R2_lock_sha256=sha(a.lock),O3_plan_sha256=sha(a.previous/'stability_plan.json'),O3_results_sha256=sha(a.previous/'results.csv'),active_rows=n,excluded_final_origins=excluded)
    # Store provenance, not a copy of the old results inside the plan.
    history['rows']=old
    execute(a.binary,root,active,a.output,configs,tuple(prev['seeds']),a.budget,objectives,{x['fold']:x['manifest_sha256'] for x in prev['folds']},history,a.save_models)
    print('IMG-F4.2-R2-O.4 DEV ONLY COMPLETE: '+str(a.output))
if __name__=='__main__':main()
