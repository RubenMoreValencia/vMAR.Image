#!/usr/bin/env python3
"""Development-only orchestration. All fitting and decisions run in native vMAR.
No access to final PNGs. R2 evidence remains unchanged."""
import argparse, csv, hashlib, itertools, json, math, pathlib, subprocess, time
from run_img_f4_2_r2_selection import read_reports, quality, POLICIES

SIDES=(16,32,128)
REPS=(("color","legacy"),("spatial","legacy"),*(('mixed',m) for m in ('legacy','balanced','color_focus','structure_focus')))

def sha(p):
    with p.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest() if hasattr(hashlib,'file_digest') else hashlib.sha256(f.read()).hexdigest()

def dev_manifest(src, root, dest, lock):
    if lock['audited_manifest_sha256'] != sha(src): raise ValueError('R2 manifest SHA256 mismatch')
    active={'train','cal','dev','novelty_dev'}; rows=[]; origins=set(); excluded=set()
    with src.open(newline='',encoding='utf-8') as f:
        reader=csv.DictReader(f,delimiter='\t'); fields=reader.fieldnames
        if fields != ['side','split','sample_id','origin_id','class_id','png_path','sha256','source_id']: raise ValueError('Unexpected audited TSV columns')
        for row in reader:
            if row['split'] in ('test','novelty'):
                excluded.add(row['origin_id']); continue
            if row['split'] not in active: raise ValueError('Unknown partition')
            origins.add(row['origin_id']); path=(root/row['png_path']).resolve()
            if not path.is_relative_to(root) or sha(path)!=row['sha256']: raise ValueError('Active PNG integrity mismatch: '+row['sample_id'])
            rows.append(row)
    if not rows or not excluded or origins & excluded: raise ValueError('Invalid original R2 partition separation')
    with dest.open('x',newline='',encoding='utf-8') as f:
        w=csv.DictWriter(f,fieldnames=fields,delimiter='\t',lineterminator='\n'); w.writeheader(); w.writerows(rows)
    return len(rows),len(excluded)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('binary','audited','png-root','lock','output'): p.add_argument('--'+key,type=pathlib.Path,required=True)
    p.add_argument('--grid',choices=('core','extended','smoke'),default='core'); a=p.parse_args()
    root=a.png_root.resolve(); lock=json.loads(a.lock.read_text())
    if lock['protocol']!='IMG-F4.2-R2-dev-sealed-selection-v1': raise ValueError('R2 lock protocol mismatch')
    a.output.mkdir(parents=True,exist_ok=False); logs=a.output/'logs'; logs.mkdir(); active=a.output/'development_only.tsv'
    n,excluded=dev_manifest(a.audited,root,active,lock)
    print(f'R2-O DEV manifest PASS: active_rows={n}, excluded_final_origins={excluded}',flush=True)
    pols=tuple(x for x in POLICIES if x[0] in ('base','conservative')) if a.grid!='extended' else POLICIES
    temps=(.5,1.,2.) if a.grid=='core' else (.25,.5,1.,2.,4.) if a.grid=='extended' else (1.,)
    lambdas=(0.,1.,1.25) if a.grid!='extended' else (0.,.75,1.,1.25,1.5)
    configs=list(itertools.product(REPS,temps,pols,lambdas)); results=[]; failures=[]; reference={(int(side),r['rep'],r['policy'][0]):r['report'] for side,rs in lock['dev_results'].items() for r in rs}
    plan={'protocol':'IMG-F4.2-R2-O-exploratory-dev-only-v1','R2_lock_sha256':sha(a.lock),'R2_manifest_sha256':sha(a.audited),'active_manifest_sha256':sha(active),'binary_sha256':sha(a.binary),'grid':a.grid,'configs':configs,'active_rows':n,'excluded_final_origins':excluded}
    (a.output/'plan.json').write_text(json.dumps(plan,indent=2)+'\n')
    for index,((rep,weight),temp,pol,lam) in enumerate(configs,1):
        name=f'{index:04d}_{rep}_{weight}_T{temp:g}_{pol[0]}_L{lam:g}'
        start=time.perf_counter(); run=subprocess.run([str(a.binary.resolve()),str(active),str(root),rep,'dev',*map(str,pol[1:]),weight,str(temp),str(lam)],capture_output=True,text=True)
        elapsed=time.perf_counter()-start; (logs/(name+'.log')).write_text(run.stdout+'\n'+run.stderr)
        if run.returncode:
            # Calibration infeasibility is recorded, not silently treated as a score.
            if 'IMG-F4.2 calibration: invalid model state' not in run.stderr or any(x in run.stderr for x in ('failed to read','malformed','rejected global')): raise RuntimeError(name+': '+run.stderr)
            if weight=='legacy' and temp==1. and lam==0. and all((side,rep,pol[0]) in reference for side in SIDES):
                raise RuntimeError('Previously eligible R2 baseline failed: '+name+' '+run.stderr)
            failures.append({'config':name,'reason':run.stderr}); continue
        reports=read_reports(run.stdout.replace('IMG-F4.2-R2-O REPORT ','IMG-F4.2-R2 REPORT '),'dev')
        for side,r in reports.items():
            if weight=='legacy' and temp==1. and lam==0.:
                ref=reference[(side,rep,pol[0])]
                for k in ('known_confident','correct_confident_known','known_cautious','known_rejected','unknown_confident','unknown_cautious','unknown_rejected','schema'):
                    if r[k]!=ref[k]: raise RuntimeError(f'R2 baseline mismatch: {name} {side} {k}: {r[k]} vs {ref[k]}')
            results.append({'config':name,'side':side,'rep':rep,'weights':weight,'temperature':temp,'policy':pol[0],'score_quantile':pol[1],'margin_quantile':pol[2],'radius_quantile':pol[3],'lambda':lam,'correct_coverage':r['correct_confident_known']/r['known'],'strict_rejection':r['unknown_rejected']/r['novelty'],'false_accept':r['unknown_confident']/r['novelty'],'wrong_known':(r['known_confident']-r['correct_confident_known'])/r['known'],'selective_accuracy':r['selective_accuracy'],'coverage':r['confident_coverage'],'novelty_cautious':r['unknown_cautious']/r['novelty'],'balanced_r2':quality(r)['balanced_dev_score'],'dim':r['dim'],'schema':r['schema'],'wall_seconds_all_sides':elapsed})
        if index%12==0 or index==len(configs): print(f'R2-O search {index}/{len(configs)}',flush=True)
    if not results: raise RuntimeError('No eligible configuration')
    def values(r): return (r['correct_coverage'],r['strict_rejection'],-r['false_accept'],-r['wrong_known'])
    def dominates(a,b): return all(x>=y for x,y in zip(a,b)) and any(x>y for x,y in zip(a,b))
    pareto=[r for r in results if not any(dominates(values(q),values(r)) for q in results if q['side']==r['side'])]
    for name,data in [('results',results),('pareto',pareto)]:
        with (a.output/(name+'.csv')).open('x',newline='') as f: w=csv.DictWriter(f,fieldnames=list(results[0])); w.writeheader(); w.writerows(data)
    (a.output/'ineligible.json').write_text(json.dumps(failures,indent=2)+'\n')
    report=['# IMG-F4.2-R2-O — Exploración exclusivamente de desarrollo','',f'Configuraciones intentadas: {len(configs)}; no elegibles (ejecución completa): {len(failures)}; resultados por resolución: {len(results)}.','Las imágenes finales R2 no se leen ni se evalúan. No es confirmación R3.','', '| Resolución | Configuraciones Pareto | Máx. cobertura correcta | Máx. rechazo estricto | Mín. falsa aceptación |','|---|---:|---:|---:|---:|']
    for side in SIDES:
        data=[r for r in pareto if r['side']==side]
        if not data: raise RuntimeError(f'No eligible candidates side={side}')
        report.append(f'| {side} | {len(data)} | {max(r["correct_coverage"] for r in data):.3f} | {max(r["strict_rejection"] for r in data):.3f} | {min(r["false_accept"] for r in data):.3f} |')
    report+=['','Los extremos pueden corresponder a configuraciones diferentes; revisar `pareto.csv` y `logs/`. No elegir automáticamente con la prueba final. La regresión de configuraciones legacy ejecutadas se contrasta con la selección R2 sellada.']
    (a.output/'report.es.md').write_text('\n'.join(report)+'\n'); print('IMG-F4.2-R2-O DEV ONLY COMPLETE: '+str(a.output),flush=True)
if __name__=='__main__': main()
