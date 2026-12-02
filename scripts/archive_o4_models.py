#!/usr/bin/env python3
"""O5-A/B: reconstruct selected historical O4 DEV models, persist and replay without fit.
Previous O4 did not retain fitted states; this explicitly refits the same training/cal
rows and verifies the resulting decisions against the previous evidence. Never reads
final R2 rows. The output is a new immutable run, not a promoted production model.
"""
import argparse,csv,json,pathlib,subprocess,math,tempfile,shutil
from run_img_f4_2_r2_o import sha,SIDES,dev_manifest
from run_img_f4_2_r2_selection import parse_fields
from run_img_f4_2_r2_o3 import run_one,read_active,split_rows
from vmar_image_explore import validate

FIELDS=('predicted','decision','reason','score','margin','distance','radius')

def cases(path):
    out={}
    for line in path.read_text().splitlines():
        if line.startswith('IMG-F4.2-R2-O CASE '):
            r=parse_fields(line);k=(int(r['side']),r['id'])
            if k in out:raise ValueError('Duplicate decision')
            out[k]=r
    return out

def compare(a,b,tolerance=1e-12):
    if any(int(a[k])!=int(b[k]) for k in FIELDS[:3]):raise ValueError('Discrete decision mismatch')
    exact=True;err=0.
    for k in FIELDS[3:]:
        x,y=float(a[k]),float(b[k]);err=max(err,abs(x-y));exact &= x==y
        if not math.isclose(x,y,rel_tol=0,abs_tol=tolerance):raise ValueError(f'Numerical mismatch {k}: {x} != {y}')
    return exact,err

def archive(binary,cli,previous,png_root,output,ids=None,fold_ids=None,sides=None,r2_evidence=None):
    previous=previous.resolve();png_root=png_root.resolve();output=output.resolve()
    plan=json.loads((previous/'plan.json').read_text());profiles=[validate(x) for x in json.loads((previous/'profiles.json').read_text())]
    if plan['protocol']!='IMG-F4.2-R2-O.4-robust-dev-only-v1':raise ValueError('Expected O4 DEV-only evidence')
    active=previous/'development_only.tsv';read_active(active)
    if sha(active)!=plan['active_sha256']:raise ValueError('Active manifest hash mismatch')
    if r2_evidence is not None:
        lock_path=r2_evidence/'selection'/'selection.lock.json';lock=json.loads(lock_path.read_text())
        if lock['protocol']!='IMG-F4.2-R2-dev-sealed-selection-v1' or sha(lock_path)!=plan['history']['R2_lock_sha256']:raise ValueError('R2 lock mismatch')
        with tempfile.TemporaryDirectory() as tmp:
            derived=pathlib.Path(tmp)/'active.tsv';n,excluded=dev_manifest(r2_evidence/'audited.tsv',png_root,derived,lock)
            if sha(derived)!=sha(active) or excluded!=plan['history']['excluded_final_origins']:raise ValueError('R2 active/excluded mismatch')
    selected=[p for p in profiles if ids is None or p['id'] in ids]
    if not selected or (ids is not None and set(ids)!={p['id'] for p in selected}):raise ValueError('Unknown or empty profile selection')
    if len({p['id'] for p in profiles})!=len(profiles):raise ValueError('Duplicate profile ID')
    trace=json.loads((previous/'trace.json').read_text());tc={t['config']['id']:validate(t['config']) for t in trace}
    if tc!={p['id']:p for p in profiles}:raise ValueError('Profile/trace mismatch')
    old_rows=list(csv.DictReader((previous/'results.csv').open()))
    old={(r['config'],int(r['side']),r['fold']):r for r in old_rows}
    if len(old)!=len(old_rows):raise ValueError('Duplicate historical evaluation')
    for (name,side,fold),r in old.items():
        c=tc[name]
        if side not in SIDES or fold not in plan['folds'] or r['rep']!=c['rep'] or r['weights']!=c['weights'] or any(float(r[key])!=float(c[key if key!='lambda' else 'lambda_']) for key in ('temperature','score_quantile','margin_quantile','radius_quantile','lambda','min_correct','allow_cautious')):raise ValueError('Historical profile mismatch')
    failures={(r['config'],int(r['side']),r['fold']) for r in json.loads((previous/'ineligible.json').read_text())}
    if set(old)&failures:raise ValueError('Conflicting eligibility evidence')
    # All three sides are trained by the native executable; export only requested sides if specified.
    wanted_sides=set(SIDES if sides is None else sides)
    if not wanted_sides or not wanted_sides<=set(SIDES):raise ValueError('Invalid side')
    folds=[]
    for f,h in plan['folds'].items():
        if not f.startswith('seed_') or not f[5:].isdigit():raise ValueError('Invalid fold name')
        if fold_ids is not None and f not in fold_ids:continue
        path=previous/'partitions'/f'{f}.tsv';rr,_,_,_=read_active(path)
        if sha(path)!=h or rr!=split_rows(active,int(f[5:])):raise ValueError('Partition hash/membership mismatch')
        for r in rr:
            p=(png_root/r['png_path']).resolve()
            if not p.is_relative_to(png_root) or sha(p)!=r['sha256']:raise ValueError('PNG integrity mismatch: '+r['sample_id'])
        folds.append((f,path,rr,h))
    if not folds or (fold_ids is not None and set(fold_ids)!={x[0] for x in folds}):raise ValueError('Unknown or empty fold selection')
    output.mkdir(parents=True,exist_ok=False);(output/'models').mkdir();(output/'logs').mkdir();(output/'inspect').mkdir()
    receipts=[];decision_count=0;historical_exact=0;historical_max=0.;fresh_exact=0;fresh_max=0.
    manifest=dict(protocol='IMG-F4.2-R2-O.5-static-snapshot-archive-v1',source_plan_sha256=sha(previous/'plan.json'),source_profiles_sha256=sha(previous/'profiles.json'),source_results_sha256=sha(previous/'results.csv'),source_trace_sha256=sha(previous/'trace.json'),source_binary_sha256=plan['binary_sha256'],binary_sha256=sha(binary),reader_sha256=sha(cli),profiles=[c['id'] for c in selected],folds={f:h for f,_,_,h in folds},sides=sorted(wanted_sides),stage='reconstructed_DEV',warning='Historical O4 models were not serialized; re-fit and replay. Not a final/production model.')
    manifest['R2_lock_reverified']=r2_evidence is not None
    (output/'archive_plan.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (output/'reference_profiles.json').write_text(json.dumps(selected,indent=2)+'\n')
    shutil.copyfile(active,output/'development_only.tsv');(output/'partitions').mkdir()
    for fold,path,_,_ in folds:shutil.copyfile(path,output/'partitions'/path.name)
    reference=[r for (name,side,fold),r in old.items() if name in {c['id'] for c in selected} and side in wanted_sides and fold in {x[0] for x in folds}]
    if reference:
        with (output/'reference_results.csv').open('w',newline='') as stream:
            writer=csv.DictWriter(stream,fieldnames=list(reference[0]));writer.writeheader();writer.writerows(reference)
    for c in selected:
        for fold,path,rr,h in folds:
            dest=output/'models'/c['id']/fold;log=output/'logs'/f'{fold}_{c["id"]}.log';oldlog=previous/'logs'/log.name
            oldcases=cases(oldlog);params=tuple(c[k] for k in ('weights','temperature','score_quantile','margin_quantile','radius_quantile','lambda_'))
            provenance=json.dumps(dict(stage='reconstructed_DEV',profile=c['id'],fold=fold,manifest_sha256=h,source_plan_sha256=manifest['source_plan_sha256'],source_log_sha256=sha(oldlog)),sort_keys=True,separators=(',',':'))
            result,fail,*_=run_one(binary,png_root,path,c['id'],'custom',c['rep'],params,fold,log,c['min_correct'],c['allow_cautious'],dest,provenance)
            current=cases(log)
            if set(current)!=set(oldcases):raise ValueError('Historical case identity mismatch')
            eligible={int(r['side']):r for r in result};ineligible={int(r['side']) for r in fail}
            for side in SIDES:
                k=(c['id'],side,fold);snapshot=dest/f'side_{side}.vmar';is_cal=side in eligible
                if is_cal!=(k in old) or (side in ineligible)!=(k in failures):raise ValueError('Historical eligibility mismatch')
                if not snapshot.is_file():raise ValueError('Missing fitted snapshot')
                if is_cal:
                    if eligible[side]['schema']!=old[k]['schema']:raise ValueError('Historical schema mismatch')
                    for key in ('correct_coverage','strict_rejection','false_accept','wrong_known','selective_accuracy','coverage','novelty_cautious','known_candidate_accuracy','confident_total','selective_defined'):
                        if not math.isclose(float(eligible[side][key]),float(old[k][key]),rel_tol=0,abs_tol=1e-12):raise ValueError(f'Historical report mismatch {key}')
                if side not in wanted_sides:snapshot.unlink();continue
                inspected=subprocess.run([str(cli.resolve()),'inspect',str(snapshot)],check=True,capture_output=True,text=True).stdout
                info=parse_fields(inspected.splitlines()[0]);
                if int(info['side'])!=side or int(info['calibrated'])!=int(is_cal) or info['weights']!=c['weights'] or (is_cal and info['schema']!=eligible[side]['schema']):raise ValueError('Restored snapshot metadata mismatch')
                (output/'inspect'/f'{c["id"]}_{fold}_{side}.txt').write_text(inspected)
                matched=0;exact=0;err=0.;old_exact=0;old_err=0.
                if is_cal:
                    keys=[(side,r['sample_id']) for r in rr if int(r['side'])==side and r['split'] in ('dev','novelty_dev')]
                    if set(keys)!={k for k in current if k[0]==side}:raise ValueError('Replay sample mismatch')
                    byid={(int(r['side']),r['sample_id']):r for r in rr};paths=[str(png_root/byid[k]['png_path']) for k in keys]
                    # Reader process loads only the saved model and query PNGs; no training inputs.
                    replay=subprocess.run([str(cli.resolve()),'decide',str(snapshot),*paths],check=True,capture_output=True,text=True).stdout
                    rec=[parse_fields(l) for l in replay.splitlines() if l.startswith('O5 DECISION ')]
                    if len(rec)!=len(keys):raise ValueError('Replay count mismatch')
                    for i,(key,row) in enumerate(zip(keys,rec)):
                        if int(row['index'])!=i:raise ValueError('Replay order mismatch')
                        if any(current[key][x]!=oldcases[key][x] for x in ('origin','true','split')):raise ValueError('Historical metadata mismatch')
                        ex,e=compare(current[key],oldcases[key]);old_exact+=ex;old_err=max(old_err,e)
                        ex,e=compare(row,current[key],0.);exact+=ex;err=max(err,e);matched+=1
                decision_count+=matched;historical_exact+=old_exact;historical_max=max(historical_max,old_err);fresh_exact+=exact;fresh_max=max(fresh_max,err)
                receipts.append(dict(profile=c['id'],fold=fold,side=side,calibrated=is_cal,schema=info['schema'],native_identity=info['native_identity'],path=str(snapshot.relative_to(output)),sha256=sha(snapshot),manifest_sha256=h,source_log_sha256=sha(oldlog),replayed=matched,fresh_exact=exact,historical_exact=old_exact,historical_max_abs=old_err,fresh_max_abs=err))
            print(f'O5 {c["id"]}/{fold}: {len(wanted_sides)} snapshots',flush=True)
    result=dict(snapshots=len(receipts),calibrated=sum(r['calibrated'] for r in receipts),model_only=sum(not r['calibrated'] for r in receipts),decisions=decision_count,fresh_exact=fresh_exact,historical_exact=historical_exact,fresh_max_abs=fresh_max,historical_max_abs=historical_max,records=receipts)
    (output/'snapshot_receipts.json').write_text(json.dumps(result,indent=2)+'\n');print(f'O5 ARCHIVE PASS: snapshots={len(receipts)} calibrated={result["calibrated"]} model_only={result["model_only"]} decisions={decision_count} exact_new_process={fresh_exact} historical_exact={historical_exact} max_abs_history={historical_max:.3g}',flush=True);return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('binary','reader','previous','png-root','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
    g=p.add_mutually_exclusive_group(required=True);g.add_argument('--all',action='store_true');g.add_argument('--profile',action='append')
    p.add_argument('--fold',action='append');p.add_argument('--side',type=int,action='append');p.add_argument('--r2-evidence',type=pathlib.Path);a=p.parse_args();archive(a.binary,a.reader,a.previous,a.png_root,a.output,a.profile,a.fold,a.side,a.r2_evidence)
if __name__=='__main__':main()
