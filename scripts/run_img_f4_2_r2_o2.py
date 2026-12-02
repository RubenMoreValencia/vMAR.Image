#!/usr/bin/env python3
"""Adaptive, development-only experiment. All model operations use native vMAR.
Historical Pareto seeds are replayed; subsequent local proposals depend on the
observed archive. No access to final images, no model fitting in Python.
"""
import argparse,csv,json,math,pathlib,subprocess,time,sys
from collections import Counter
from run_img_f4_2_r2_o import sha,dev_manifest,SIDES
from run_img_f4_2_r2_selection import read_reports,quality,parse_fields

KEYS=('rep','weights','temperature','score_quantile','margin_quantile','radius_quantile','lambda')
METRICS=('correct_coverage','strict_rejection','false_accept','wrong_known','selective_accuracy','coverage','novelty_cautious','balanced_r2')

def config(r):
    return (r['rep'],r['weights'],*(float(r[k]) for k in KEYS[2:]))
def objective(r):
    return (r['correct_coverage'],r['strict_rejection'],-r['false_accept'],-r['wrong_known'])
def dominates(a,b):
    return all(x>=y for x,y in zip(a,b)) and any(x>y for x,y in zip(a,b))
def front(rows):
    return [r for r in rows if not any(dominates(objective(q),objective(r)) for q in rows if q['side']==r['side'])]
def distinct_front(rows):
    chosen={}
    for r in sorted(front(rows),key=lambda r:(r['side'],config(r))):
        chosen.setdefault((r['side'],objective(r)),r)
    return list(chosen.values())
def row_for(c,side,r,name,elapsed):
    return dict(config=name,side=side,**dict(zip(KEYS,c)),correct_coverage=r['correct_confident_known']/r['known'],strict_rejection=r['unknown_rejected']/r['novelty'],false_accept=r['unknown_confident']/r['novelty'],wrong_known=(r['known_confident']-r['correct_confident_known'])/r['known'],selective_accuracy=r['selective_accuracy'],coverage=r['confident_coverage'],novelty_cautious=r['unknown_cautious']/r['novelty'],balanced_r2=quality(r)['balanced_dev_score'],dim=r['dim'],schema=r['schema'],wall_seconds_all_sides=elapsed)

def load_history(previous,lock,active):
    plan=json.loads((previous/'plan.json').read_text())
    if plan['protocol']!='IMG-F4.2-R2-O-exploratory-dev-only-v1' or plan['R2_lock_sha256']!=sha(lock) or plan['active_manifest_sha256']!=sha(active) or plan['R2_manifest_sha256']!=json.loads(lock.read_text())['audited_manifest_sha256']:
        raise ValueError('Historical R2-O plan / active corpus mismatch')
    intended={(r[0][0],r[0][1],float(r[1]),*map(float,r[2][1:]),float(r[3])) for r in plan['configs']}
    if len(intended)!=len(plan['configs']):raise ValueError('Duplicated historical plan')
    rows=[]; seen=set()
    with (previous/'results.csv').open(newline='') as f:
        for r in csv.DictReader(f):
            r['side']=int(r['side']);r['dim']=int(r['dim'])
            for k in KEYS[2:]+METRICS:r[k]=float(r[k])
            k=(config(r),r['side'])
            if k in seen or k[0] not in intended or r['side'] not in SIDES or not all(math.isfinite(r[m]) and 0<=r[m]<=1 for m in METRICS):raise ValueError('Invalid historical row')
            seen.add(k);rows.append(r)
    eligible={c for c,_ in seen}
    if any((c,s) not in seen for c in eligible for s in SIDES):raise ValueError('Incomplete historical configuration')
    if len(eligible)+len(json.loads((previous/'ineligible.json').read_text()))!=len(intended):raise ValueError('Historical accounting mismatch')
    if not rows:raise ValueError('Empty history')
    return rows

def neighbors(c,round_no):
    """Coordinate proposals at successively finer resolutions; no outcome peeking."""
    rep,w,t,q,m,r,lam=c
    step=max(.025,.10/(2**(round_no-1)))
    lstep=max(.025,.15/(2**(round_no-1)))
    proposals=[]
    def add(i,val,label):
        n=list(c);n[i]=val;n=tuple(n)
        if n!=c:proposals.append((n,label))
    for sign in (-1,1):
        add(2,round(max(.125,min(8,t*2**(sign/(2**(round_no-1))))),5),'temperature')
        for i,label in ((3,'score_quantile'),(4,'margin_quantile'),(5,'radius_quantile')):
            add(i,round(max(.025,min(.975,c[i]+sign*step)),5),label)
    for value in ([.75,.9,.95,1.,1.05,1.10] if lam==0 else [max(.5,lam-lstep),min(1.5,lam+lstep),0.]):add(6,round(value,5),'geometry')
    if rep=='mixed':
        initial={'legacy':(100,100,100),'balanced':(100,100,100),'color_focus':(100,200,100),'structure_focus':(100,100,200)}
        a=initial[w] if w in initial else tuple(map(int,w.split('_')[1:]))
        add(1,'custom_%03d_%03d_%03d'%a,'normalized_weights')
        for i in range(3):
            for sign in (-1,1):
                b=list(a);b[i]=max(25,min(400,b[i]+sign*max(10,50//(2**(round_no-1)))))
                add(1,'custom_%03d_%03d_%03d'%tuple(b),'weight_'+('content','color','spatial')[i])
    return proposals

def write_csv(path,rows):
    if not rows:return
    with path.open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in rows for k in r)));w.writeheader();w.writerows(rows)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('binary','audited','png-root','lock','previous','output'):p.add_argument('--'+k,type=pathlib.Path,required=True)
    p.add_argument('--budget',type=int,default=72,help='additional attempts, excluding seed replays')
    p.add_argument('--rounds',type=int,default=3);p.add_argument('--seed-limit',type=int,default=0,help='0 = all unique historical Pareto points')
    a=p.parse_args()
    if not 1<=a.budget<=1000 or not 1<=a.rounds<=20 or a.seed_limit<0: p.error('invalid search budget')
    root=a.png_root.resolve(); lock=json.loads(a.lock.read_text())
    if lock['protocol']!='IMG-F4.2-R2-dev-sealed-selection-v1':raise ValueError('R2 lock mismatch')
    a.output.mkdir(parents=True,exist_ok=False);logs=a.output/'logs';logs.mkdir();active=a.output/'development_only.tsv'
    n,excluded=dev_manifest(a.audited,root,active,lock)
    historical=load_history(a.previous,a.lock,active)
    history={(config(r),r['side']):r for r in historical}
    historical_configs={c for c,_ in history}
    seeds=list(dict.fromkeys(config(r) for r in distinct_front(historical)))
    if a.seed_limit:seeds=seeds[:a.seed_limit]
    plan={'protocol':'IMG-F4.2-R2-O.2-adaptive-dev-only-v1','active_sha256':sha(active),'R2_lock_sha256':sha(a.lock),'historical_plan_sha256':sha(a.previous/'plan.json'),'historical_results_sha256':sha(a.previous/'results.csv'),'binary_sha256':sha(a.binary),'active_rows':n,'excluded_final_origins':excluded,'seed_configs':seeds,'additional_budget':a.budget,'rounds':a.rounds,'selection':'distinct Pareto objectives; deterministic local coordinate proposals; fixed budget; no final access; no historical config repeated after seed replay'}
    (a.output/'plan.json').write_text(json.dumps(plan,indent=2)+'\n')
    rows=[];trace=[];attempted=set();failed=[];sens=[];round_summary=[];blocks=[];vectors=[];classes=[]
    # Historical configurations can be used as seeds, but only reproduced rows enter the new frontier.
    def evaluate(c,stage,round_no,parent=None,axis='seed',side=None):
        if c in attempted:raise ValueError('Duplicate attempt')
        attempted.add(c);name=f'o2_{len(attempted):04d}';rep,w,t,q,m,r,lam=c
        cmd=[str(a.binary.resolve()),str(active),str(root),rep,'dev',str(q),str(m),str(r),w,str(t),str(lam)]
        start=time.perf_counter();proc=subprocess.run(cmd,capture_output=True,text=True);elapsed=time.perf_counter()-start
        (logs/(name+'.log')).write_text(proc.stdout+'\n'+proc.stderr)
        record={'id':name,'stage':stage,'round':round_no,'target_side':side,'parent':parent['config'] if parent else None,'axis':axis,'parameters':dict(zip(KEYS,c)),'status':'PASS'}
        if proc.returncode:
            if 'IMG-F4.2 calibration: invalid model state' not in proc.stderr or any(x in proc.stderr for x in ('failed to read','malformed','rejected global')):raise RuntimeError(name+': '+proc.stderr)
            if stage=='seed' or c in historical_configs:raise RuntimeError('Historical eligible configuration failed '+name)
            record['status']='INELIGIBLE';failed.append(record);trace.append(record);return
        reports=read_reports(proc.stdout.replace('IMG-F4.2-R2-O REPORT ','IMG-F4.2-R2 REPORT '),'dev')
        for line in proc.stdout.splitlines():
            for tag,dest in (('BLOCK',blocks),('VECTOR',vectors),('CLASS',classes)):
                if line.startswith('IMG-F4.2-R2-O '+tag+' '):
                    fields=parse_fields(line)
                    if tag=='VECTOR' and 'SKIPPED' in line:fields.update(distinct='',cross_class_pairs='')
                    dest.append(dict(config=name,**fields))

        for s,rep_report in reports.items():
            rr=row_for(c,s,rep_report,name,elapsed)
            if (c,s) in history:
                h=history[c,s]
                if rr['schema']!=h['schema'] or rr['dim']!=h['dim'] or any(not math.isclose(rr[k],h[k],abs_tol=1e-12,rel_tol=0) for k in METRICS):raise RuntimeError(f'Historical replay mismatch {name} side={s}')
            rows.append(rr)
            if parent is not None:
                old=next(x for x in rows if x['config']==parent['config'] and x['side']==s)
                sens.append(dict(config=name,parent=old['config'],side=s,axis=axis,**{'delta_'+k:rr[k]-old[k] for k in METRICS}))
        trace.append(record)
    for c in seeds:evaluate(c,'seed',0)
    print(f'R2-O.2 historical seed replay PASS: {len(seeds)} configurations',flush=True)
    new=0
    for rnd in range(1,a.rounds+1):
        leaders=distinct_front(rows)
        # Rotate side and Pareto objective leaders; each round uses a frozen archive snapshot.
        buckets={s:[r for r in leaders if r['side']==s] for s in SIDES}
        order=[]
        for j in range(max(map(len,buckets.values()))):
            for s in SIDES:
                if j<len(buckets[s]):order.append(buckets[s][(j+rnd-1)%len(buckets[s])])
        queues=[]
        for r in order:
            ns=neighbors(config(r),rnd)
            # Rotate proposal axes to avoid spending the entire budget on temperature.
            shift=(rnd-1)*3+len(queues)*2;shift%=len(ns) if ns else 1
            queues.append([r,ns[shift:]+ns[:shift]])
        quota=math.ceil((a.budget-new)/(a.rounds-rnd+1));used=0
        while used<quota and new<a.budget:
            progress=False
            for parent,ns in queues:
                while ns and (ns[0][0] in attempted or ns[0][0] in historical_configs):ns.pop(0)
                if not ns:continue
                c,axis=ns.pop(0);evaluate(c,'adaptive',rnd,parent,axis,parent['side']);new+=1;used+=1;progress=True
                if used>=quota or new>=a.budget:break
            if not progress:break
        snapshot=distinct_front(rows)
        round_summary.append(dict(round=rnd,attempted=used,total_new=new,unique_front={str(s):sum(r['side']==s for r in snapshot) for s in SIDES},axes=dict(Counter(x['axis'] for x in trace if x['round']==rnd))))
        print(f'R2-O.2 round {rnd}: new={used}, total={new}/{a.budget}, unique Pareto={len(snapshot)}',flush=True)
        if new>=a.budget:break
    pf=front(rows);uf=distinct_front(rows);write_csv(a.output/'results.csv',rows);write_csv(a.output/'pareto.csv',pf);write_csv(a.output/'pareto_distinct.csv',uf);write_csv(a.output/'sensitivity.csv',sens);write_csv(a.output/'blocks.csv',blocks);write_csv(a.output/'vectors.csv',vectors);write_csv(a.output/'classes.csv',classes)
    (a.output/'trace.json').write_text(json.dumps(trace,indent=2)+'\n');(a.output/'rounds.json').write_text(json.dumps(round_summary,indent=2)+'\n');(a.output/'ineligible.json').write_text(json.dumps(failed,indent=2)+'\n')
    lines=['# IMG-F4.2-R2-O.2 — Optimización adaptativa DEV','',f'Semillas reproducidas: {len(seeds)}. Nuevos intentos: {new}/{a.budget}. No elegibles: {len(failed)}. Resultados: {len(rows)}.',f'Particiones finales excluidas: {excluded} orígenes. No es confirmación R3.','', '| Resolución | Pareto distinto histórico | Pareto distinto actual | Nuevos puntos no dominados en unión histórica |','|---|---:|---:|---:|']
    for s in SIDES:
        h=[r for r in historical if r['side']==s];curr=[r for r in rows if r['side']==s];old={objective(r) for r in distinct_front(h)}
        joint={objective(r) for r in distinct_front(h+curr)}
        lines.append(f'| {s} | {len(old)} | {len(distinct_front(curr))} | {len(joint-old)} |')
    lines+=['','La unión histórica es comparación descriptiva; únicamente `pareto.csv` contiene ejecuciones de este binario. Las nuevas propuestas se eligen por resultados observados en rondas anteriores. Los valores no son generalización independiente.','`sensitivity.csv` registra cambios emparejados respecto al padre; cambios de perfil pueden alterar más de una ponderación. No se han implementado descriptores nuevos ni meta-control.']
    (a.output/'report.es.md').write_text('\n'.join(lines)+'\n');print('IMG-F4.2-R2-O.2 DEV ONLY COMPLETE: '+str(a.output),flush=True)
if __name__=='__main__':main()
