#!/usr/bin/env python3
"""Paired, grouped development-only stability experiment. No fitting in Python."""
import argparse,csv,hashlib,json,math,pathlib,statistics,subprocess,time
from collections import Counter,defaultdict
from run_img_f4_2_r2_o import sha,dev_manifest,SIDES
from run_img_f4_2_r2_o2 import config,row_for,write_csv,METRICS
from run_img_f4_2_r2_selection import parse_fields

FIELDS=['side','split','sample_id','origin_id','class_id','png_path','sha256','source_id']
POLICIES={'o2_0073':(.5,.25,.25,.9,.7375),'o2_0058':(.5,.25,.25,.9,.775),'o2_0041':(.5,.25,.25,.95,.85)}
# This is a fixed comparative design, not a new search for the best policy.
CONFIGS=[(f'{p}_{r}',p,r,('legacy',*v)) for p,v in POLICIES.items() for r in ('mixed','spatial','natural','natural_rgb')]+[('r2_spatial_base','r2_base','spatial',('legacy',1.,.25,.25,.9,0.))]
SPLITS=('train','cal','dev','novelty_dev')
SEEDS=(101,211,307,401,503)

def read_active(path):
    with path.open(newline='',encoding='utf-8') as f:
        reader=csv.DictReader(f,delimiter='\t'); assert reader.fieldnames==FIELDS
        rows=list(reader)
    groups=defaultdict(list);sources={};ids=set();hashes=set()
    for r in rows:
        if r['split'] not in SPLITS:raise ValueError('Final or unknown partition in active data')
        if r['sample_id'] in ids or r['sha256'] in hashes:raise ValueError('Duplicate sample/PNG')
        ids.add(r['sample_id']);hashes.add(r['sha256']);groups[r['origin_id']].append(r)
        old=sources.setdefault(r['source_id'],r['origin_id'])
        # Conservative refusal rather than silently splitting linked sources.
        if old!=r['origin_id']:raise ValueError('Multiple origins share source: group connected components before running O3')
    by_class=defaultdict(list); counts=defaultdict(Counter); novelty=set()
    for origin,g in groups.items():
        if len(g)!=3 or {int(r['side']) for r in g}!=set(SIDES) or len({(r['split'],r['class_id'],r['source_id']) for r in g})!=1:
            raise ValueError('Inconsistent paired origin')
        label=g[0]['class_id'];split=g[0]['split']
        if split=='novelty_dev':novelty.add(label)
        else:by_class[label].append(origin);counts[label][split]+=1
    if set(by_class)&novelty or not novelty or len(by_class)<2:raise ValueError('Novelty/known overlap or missing classes')
    if any(any(counts[label][s]<1 for s in SPLITS[:3]) for label in by_class):raise ValueError('Missing class partition')
    return rows,groups,by_class,counts

def split_rows(active,seed):
    rows,groups,by_class,counts=read_active(active)
    allocation={}
    for label,origins in sorted(by_class.items()):
        order=sorted(origins,key=lambda x:(hashlib.sha256(f'O3-v1:{seed}:{label}:{x}'.encode()).digest(),x))
        start=0
        for s in SPLITS[:3]:
            n=counts[label][s]
            for o in order[start:start+n]:allocation[o]=s
            start+=n
        assert start==len(order)
    return [dict(r,split=allocation.get(r['origin_id'],r['split'])) for r in rows]

def write_manifest(path,rows):
    with path.open('x',newline='',encoding='utf-8') as f:
        w=csv.DictWriter(f,fieldnames=FIELDS,delimiter='\t',lineterminator='\n');w.writeheader();w.writerows(rows)
    read_active(path)

def rows_csv(path,rows,fields=None):
    if rows:write_csv(path,rows)
    elif fields:path.write_text(','.join(fields)+'\n')
    else:path.write_text('empty\n')

def run_one(binary,root,manifest,name,policy,rep,params,fold,log,min_correct=4,allow_cautious=1,snapshot_dir=None,provenance=None):
    weight,t,qs,qm,qr,lam=params;c=(rep,weight,t,qs,qm,qr,lam)
    import os
    env=os.environ.copy();env.pop("VMAR_IMAGE_SNAPSHOT_DIR",None);env.pop("VMAR_IMAGE_SNAPSHOT_PROVENANCE",None)
    if snapshot_dir is not None:
        snapshot_dir.mkdir(parents=True,exist_ok=False);env["VMAR_IMAGE_SNAPSHOT_DIR"]=str(snapshot_dir.resolve());env["VMAR_IMAGE_SNAPSHOT_PROVENANCE"]=provenance or "unattested"
    start=time.perf_counter();p=subprocess.run([str(binary.resolve()),str(manifest),str(root),rep,'dev',str(qs),str(qm),str(qr),weight,str(t),str(lam),str(min_correct),str(allow_cautious)],capture_output=True,text=True,env=env)
    elapsed=time.perf_counter()-start;log.write_text(p.stdout+'\n'+p.stderr)
    records=defaultdict(list);reports={};classes=[];vectors=[];blocks=[]
    for line in p.stdout.splitlines():
        if line.startswith('IMG-F4.2-R2-O CASE '):records[int(parse_fields(line)['side'])].append(parse_fields(line))
        elif line.startswith('IMG-F4.2-R2-O REPORT '):
            r=parse_fields(line);s=int(r['side']);assert s not in reports;reports[s]=r
        elif line.startswith('IMG-F4.2-R2-O CLASS '):classes.append(dict(fold=fold,config=name,**parse_fields(line)))
        elif line.startswith('IMG-F4.2-R2-O VECTOR '):vectors.append(dict(fold=fold,config=name,**parse_fields(line)))
        elif line.startswith(('IMG-F4.2-R2-O BLOCK ','IMG-F4.2-R2-O FAMILY ')):blocks.append(dict(fold=fold,config=name,**parse_fields(line)))
    missing=set(SIDES)-set(reports); failures=[]; results=[]
    if p.returncode:
        lines=p.stderr.strip().splitlines()
        expected=sum(l.startswith('IMG-F4.2 calibration: invalid model state') for l in lines)
        if not missing or expected!=len(missing) or len(lines)!=2*expected or any(not (l.startswith('IMG-F4.2 calibration: invalid model state') or l.startswith('IMG-F4.2-R2 FAILED side=')) for l in lines):raise RuntimeError(f'{fold}/{name}: {p.stderr}')
        for s in sorted(missing):failures.append(dict(fold=fold,config=name,side=s,reason='insufficient correct calibration or invalid calibration state; no metric imputed'))
    elif missing:raise RuntimeError('Incomplete native reports')
    active=list(csv.DictReader(manifest.open(),delimiter='\t'))
    for s,r in reports.items():
        for k in ('train','cal','known','novelty','classes','dim','known_confident','correct_confident_known','known_cautious','known_rejected','unknown_confident','unknown_cautious','unknown_rejected'):r[k]=int(r[k])
        for k in ('confident_coverage','novelty_rejection','selective_accuracy'):r[k]=float(r[k])
        cases=records[s];known=[x for x in cases if x['split']=='known'];novel=[x for x in cases if x['split']=='novelty'];expect={x['sample_id']:x for x in active if int(x['side'])==s and x['split'] in ('dev','novelty_dev')}
        assert len(cases)==len(expect) and {x['id'] for x in cases}==set(expect)
        for x in cases:assert x['origin']==expect[x['id']]['origin_id'] and x['true']==expect[x['id']]['class_id'] and x['phase']=='dev'
        correct=sum(x['decision']=='1' and x['true']==x['predicted'] for x in known);kc=sum(x['decision']=='1' for x in known);uc=sum(x['decision']=='1' for x in novel)
        assert len(known)==r['known'] and len(novel)==r['novelty'] and correct==r['correct_confident_known'] and kc==r['known_confident'] and uc==r['unknown_confident']
        assert sum(x['decision']=='3' for x in novel)==r['unknown_rejected']
        assert sum(x['decision']=='2' for x in novel)==r['unknown_cautious']
        assert sum(x['decision']=='3' for x in known)==r['known_rejected'] and sum(x['decision']=='2' for x in known)==r['known_cautious']
        assert math.isclose(r['selective_accuracy'],correct/(kc+uc) if kc+uc else 0,abs_tol=1e-12)
        row=row_for(c,s,r,name,elapsed);row.update(fold=fold,policy=policy,known_n=len(known),novelty_n=len(novel),known_candidate_accuracy=sum(x['true']==x['predicted'] for x in known)/len(known),confident_total=kc+uc,selective_defined=int(kc+uc>0));results.append(row)
    return results,failures,classes,vectors,blocks

def execute(binary,root,active,output,seeds,history=None,history_rows=None):
    rows,groups,by_class,counts=read_active(active)
    output.mkdir(parents=True,exist_ok=True); manifests=output/'partitions';manifests.mkdir();logs=output/'logs';logs.mkdir()
    folds=[('original',active)];memberships=set()
    def sig(rows):return tuple(sorted((r['origin_id'],r['split']) for r in rows if r['side']=='16'))
    memberships.add(sig(rows))
    for seed in seeds:
        changed=split_rows(active,seed);sign=sig(changed)
        if sign in memberships:raise ValueError('Repeated grouped partition; use distinct seeds')
        memberships.add(sign);dest=manifests/f'seed_{seed}.tsv';write_manifest(dest,changed);folds.append((f'seed_{seed}',dest))
    plan=dict(protocol='IMG-F4.2-R2-O.3-paired-grouped-dev-only-v1',active_sha256=sha(active),binary_sha256=sha(binary),configs=CONFIGS,folds=[dict(fold=f,manifest_sha256=sha(p)) for f,p in folds],seeds=list(seeds),source_policy='one source per origin; refuse linked origins',novelty_policy='same novelty_dev origins across folds; no new novelty class',selection='fixed comparison, no winner selection; final R2 excluded',known_counts={k:dict(v) for k,v in counts.items()})
    if history:plan.update(history)
    (output/'stability_plan.json').write_text(json.dumps(plan,indent=2)+'\n')
    allr=[];allf=[];allc=[];allv=[];allb=[]
    for fold,path in folds:
        for name,policy,rep,params in CONFIGS:
            r,f,c,v,b=run_one(binary,root,path,name,policy,rep,params,fold,logs/f'{fold}_{name}.log')
            allr+=r;allf+=f;allc+=c;allv+=v;allb+=b
        print(f'O3 stability fold {fold} COMPLETE: evaluated={len(allr)}, ineligible={len(allf)}',flush=True)
    if len(allr)+len(allf)!=len(folds)*len(CONFIGS)*3:raise ValueError('Accounting mismatch')
    # Replay the previous native results on precisely the original split.
    if history and 'historical_o2_results_sha256' in history:
        original={(r['policy'],r['side']):r for r in allr if r['fold']=='original' and r['rep']=='mixed'}
        old=history_rows or {}
        for k,h in old.items():
            rr=original[k]
            if any(not math.isclose(rr[m],float(h[m]),abs_tol=1e-12) for m in METRICS) or rr['schema']!=h['schema']:
                raise ValueError(f'O2 baseline replay mismatch: {k}')
        print('O3 historical baseline replay PASS: 9 resolution evaluations',flush=True)
    for name,data in [('results',allr),('classes',allc),('vectors',allv),('blocks',allb)]:rows_csv(output/f'{name}.csv',data)
    (output/'ineligible.json').write_text(json.dumps(allf,indent=2)+'\n')
    metrics=('correct_coverage','strict_rejection','false_accept','wrong_known','selective_accuracy','known_candidate_accuracy')
    summary=[];pairs=[];index={(r['fold'],r['config'],r['side']):r for r in allr}
    for name,policy,rep,_ in CONFIGS:
        for side in SIDES:
            rs=[r for r in allr if r['config']==name and r['side']==side and r['fold']!='original']
            z=dict(config=name,policy=policy,rep=rep,side=side,eligible=len(rs),attempted=len(seeds))
            for m in metrics:
                vals=[r[m] for r in rs if m!='selective_accuracy' or r['selective_defined']]
                for stat,fn in [('mean',statistics.mean),('min',min),('max',max),('sd',lambda a:statistics.stdev(a) if len(a)>1 else 0)]:z[f'{m}_{stat}']=fn(vals) if vals else ''
            z['selective_defined_folds']=sum(r['selective_defined'] for r in rs)
            summary.append(z)
            if rep not in ('natural','natural_rgb'):continue
            for fold,_ in folds:
                a=index.get((fold,name,side))
                for ref_rep in ('mixed','spatial'):
                    baseline=policy+'_'+ref_rep;base=index.get((fold,baseline,side))
                    if a and base:
                        pairs.append(dict(fold=fold,config=name,side=side,baseline=baseline,**{f'delta_{m}':a[m]-base[m] if m!='selective_accuracy' or (a['selective_defined'] and base['selective_defined']) else '' for m in metrics}))
    rows_csv(output/'stability_summary.csv',summary);rows_csv(output/'paired_deltas.csv',pairs)
    text=['# IMG-F4.2-R2-O.3 — Estabilidad descriptiva DEV','',f'Particiones: original + {len(seeds)} redivisiones agrupadas. Intentos: {len(folds)*len(CONFIGS)*3}; elegibles: {len(allr)}; no elegibles: {len(allf)}.','Los mismos orígenes novedosos se reutilizan. No son réplicas independientes ni confirmación R3. Las medias excluyen el original y las ejecuciones no elegibles; no se imputan fallos. ES indefinida si no hay aceptaciones.','', '| Configuración | Resolución | Elegibles | CC media | RN medio | FA media | Error confiado medio |','|---|---:|---:|---:|---:|---:|---:|']
    for r in summary:
        fmt=lambda k: f'{r[k+"_mean"]:.3f}' if r[k+"_mean"]!='' else 'NA'
        text.append(f'| {r["config"]} | {r["side"]} | {r["eligible"]}/{r["attempted"]} | {fmt("correct_coverage")} | {fmt("strict_rejection")} | {fmt("false_accept")} | {fmt("wrong_known")} |')
    text+=['','No se elige ganador automáticamente. `paired_deltas.csv` compara representación nueva, mixta y espacial histórica bajo idéntica política y partición. `vectors.csv` diagnostica colisiones exactas; `blocks.csv` registra condicionamiento.']
    (output/'report.es.md').write_text('\n'.join(text)+'\n');return allr,allf

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('binary','audited','lock','previous','png-root','output'):p.add_argument('--'+k,type=pathlib.Path,required=True)
    a=p.parse_args();root=a.png_root.resolve();lock=json.loads(a.lock.read_text());prev=json.loads((a.previous/'plan.json').read_text())
    if lock['protocol']!='IMG-F4.2-R2-dev-sealed-selection-v1' or prev['protocol']!='IMG-F4.2-R2-O.2-adaptive-dev-only-v1' or prev['R2_lock_sha256']!=sha(a.lock):raise ValueError('Historical protocol mismatch')
    a.output.mkdir(parents=True,exist_ok=False);active=a.output/'development_only.tsv';n,excluded=dev_manifest(a.audited,root,active,lock)
    if sha(active)!=prev['active_sha256'] or n!=prev['active_rows'] or excluded!=prev['excluded_final_origins']:raise ValueError('Active data mismatch with O2')
    history_rows={}
    for r in csv.DictReader((a.previous/'results.csv').open()):
        if r['config'] not in POLICIES:continue
        key=(r['config'],int(r['side']));v=POLICIES[r['config']]
        if key in history_rows or config(r)!=('mixed','legacy',*v):raise ValueError('O2 candidate parameters changed')
        history_rows[key]=r
    if set(history_rows)!={(p,s) for p in POLICIES for s in SIDES}:raise ValueError('O2 candidate history incomplete')
    history=dict(R2_lock_sha256=sha(a.lock),historical_o2_plan_sha256=sha(a.previous/'plan.json'),historical_o2_results_sha256=sha(a.previous/'results.csv'),excluded_final_origins=excluded)
    execute(a.binary,root,active,a.output,SEEDS,history,history_rows)
    print('IMG-F4.2-R2-O.3 DEV ONLY COMPLETE: '+str(a.output),flush=True)
if __name__=='__main__':main()
