#!/usr/bin/env python3
"""Synthetic R2-O regression and independent gate audit."""
import argparse
import csv
import json
import math
from collections import defaultdict
import pathlib
import subprocess
import sys
import tempfile

from generate_img_f4_fixtures import create_png

FIELDS = ("sample_id", "origin_id", "source_id", "side", "split",
          "class_id", "png_path", "provenance", "label_reviewed")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", required=True)
    parser.add_argument("--optimizer",required=True)
    args = parser.parse_args()
    directory = pathlib.Path(__file__).parent
    auditor = directory / "prepare_img_f4_2_manifest.py"
    selector = directory / "run_img_f4_2_r2_selection.py"
    with tempfile.TemporaryDirectory(prefix="vmar-img-f42r2-qa-") as scratch:
        root = pathlib.Path(scratch)
        png_root = root / "images"
        png_root.mkdir()
        annotated = root / "annotations.csv"
        audited = root / "audited.tsv"
        rows=[]
        known=(("red",10),("blue",20),("green",30))
        sources=[]
        for kind, label in known:
            for split, count in (("train",2),("cal",2),("dev",1),("test",1)):
                for i in range(count):
                    sources.append((f"{kind}_{split}_{i}",split,label,kind))
        sources.extend([("yellow_novelty_dev","novelty_dev",90,"yellow"),
                        ("purple_novelty","novelty",99,"purple")])
        for side in (16,32,128):
            for idx,(sample,split,label,kind) in enumerate(sources):
                name=f"img{side}_{sample}.png"
                (png_root/name).write_bytes(create_png(side,kind,idx%7,idx%5))
                rows.append(dict(sample_id=f"s{side}_{sample}",origin_id=f"group_{sample}",
                                 source_id=f"camera_{sample}",side=side,split=split,
                                 class_id=label,png_path=name,provenance="synthetic-r2-QA-only",
                                 label_reviewed="yes"))
        with annotated.open("w",newline="",encoding="utf-8") as file:
            writer=csv.DictWriter(file,fieldnames=FIELDS)
            writer.writeheader();writer.writerows(rows)
        base=[sys.executable,str(auditor),"--annotations",str(annotated),
              "--png-root",str(png_root),"--output",str(audited),"--protocol","r2"]
        result=subprocess.run(base,capture_output=True,text=True)
        if result.returncode:
            raise AssertionError(result.stdout+result.stderr)
        print(f"IMG-F4.2-R2 manifest PASS: source_images={len(sources)} derived_png={len(rows)}")

        def invoke(tsv,phase):
            return subprocess.run([args.binary,str(tsv),str(png_root),"color",phase,
                                   "0.25","0.25","0.90"],capture_output=True,text=True)

        for phase in ("dev","test"):
            process=invoke(audited,phase)
            if process.returncode or process.stdout.count("IMG-F4.2-R2 REPORT ")!=3:
                raise AssertionError(process.stdout+process.stderr)
            if process.stdout.count("IMG-F4.2-R2 CONFUSION ")!=27 or \
               process.stdout.count("IMG-F4.2-R2 UNKNOWN_ASSIGN ")!=9:
                raise AssertionError("class confusion/unknown-assignment audit missing")
            print(f"IMG-F4.2-R2 C23 {phase} PASS: 3 resolutions")
        # A manipulated unseen FINAL image must NOT be accessed by DEV.
        tampered=root/"tampered.tsv"
        previous=audited.read_text(encoding="utf-8")
        tampered.write_text(previous.replace("img16_purple_novelty.png",
                                             "missing_holdout_final.png"),encoding="utf-8")
        if invoke(tampered,"dev").returncode:
            raise AssertionError("development illegally opened final-test PNG")
        if invoke(tampered,"test").returncode==0:
            raise AssertionError("final test did not require its reserved PNG")
        print("IMG-F4.2-R2 sealed final-file gate PASS")
        # A test-novelty class already in development MUST be rejected.
        bad=[dict(r) for r in rows]
        for r in bad:
            if r["split"]=="novelty":r["class_id"]=90
        with annotated.open("w",newline="",encoding="utf-8") as file:
            writer=csv.DictWriter(file,fieldnames=FIELDS)
            writer.writeheader();writer.writerows(bad)
        fail=subprocess.run(base,capture_output=True,text=True)
        if fail.returncode==0:
            raise AssertionError("same novelty class crossed dev/final gate")
        print("IMG-F4.2-R2 unseen-class separation gate PASS")
        # Use the already audited positive TSV; failed audit may not overwrite it.
        report=root/"sealed_run"
        run=subprocess.run([sys.executable,str(selector),"--binary",args.binary,
                            "--audited",str(audited),"--png-root",str(png_root),
                            "--output",str(report)],capture_output=True,text=True)
        if run.returncode:
            err_report=report/"errors.json"
            raise AssertionError(run.stdout+run.stderr +
                                 (err_report.read_text() if err_report.is_file() else ""))
        if not (report/"selection.lock.json").is_file() or \
           not (report/"final_report.json").is_file():
            raise AssertionError("selection or final report missing")
        print("IMG-F4.2-R2 policy-selection freeze and final-report PASS")
        # R2-O must refuse complete TSV, and must not read final image bytes.
        direct=[args.optimizer,str(audited),str(png_root),"mixed","dev","0.25","0.25","0.9","legacy","1","1"]
        assert subprocess.run(direct,capture_output=True).returncode != 0
        for row in rows:
            if row['split'] in ('test','novelty'):(png_root/row['png_path']).unlink()
        out=root/'optimization'
        process=subprocess.run([sys.executable,str(directory/'run_img_f4_2_r2_o.py'),
                        '--binary',args.optimizer,'--audited',str(audited),
                        '--png-root',str(png_root),'--lock',str(report/'selection.lock.json'),
                        '--output',str(out),'--grid','smoke'],capture_output=True,text=True)
        if process.returncode:raise AssertionError(process.stdout+process.stderr)
        assert (out/'pareto.csv').is_file()
        assert all(row['split'] in ('train','cal','dev','novelty_dev') for row in csv.DictReader((out/'development_only.tsv').open(),delimiter='\t'))
        def records(path,tag):
            return [dict(x.split('=',1) for x in l.split() if '=' in x) for l in path.read_text().splitlines() if l.startswith(tag)]
        count=0
        for path in (out/'logs').glob('*_L0.log'):
            original=records(path,'IMG-F4.2-R2-O CASE ')
            for factor in (1,1.25):
                other=next((out/'logs').glob('*_'+path.name.split('_',1)[1].replace('_L0.log',f'_L{factor:g}.log')))
                gated=records(other,'IMG-F4.2-R2-O CASE ')
                assert len(original)==len(gated)
                for x,y in zip(original,gated):
                    assert all(x[k]==y[k] for k in ('id','predicted','score','margin','distance','radius'))
                    expected=3 if int(x['decision'])==1 and float(x['distance'])>factor*float(x['radius']) else int(x['decision'])
                    assert int(y['decision'])==expected
                    count+=1
        # Independent weighting coefficients are verified against family dimensions.
        blocks=0
        for path in (out/'logs').glob('*_mixed_balanced_*_L0.log'):
            rows_b=records(path,'IMG-F4.2-R2-O BLOCK ')
            for side in ('16','32','128'):
                group=[x for x in rows_b if x['side']==side]
                assert group
                d=sum(int(x['dim']) for x in group)
                for b in group:
                    assert math.isclose(float(b['factor']),math.sqrt(d/(len(group)*int(b['dim']))),rel_tol=1e-14)
                    blocks+=1
        assert count and blocks
        print(f'IMG-F4.2-R2-O synthetic QA PASS: gate_checks={count} balanced_blocks={blocks}; final PNGs removed before optimization')


        # O.2: final PNGs are still physically absent. Replay historical seeds,
        # run adaptive rounds, audit deterministic trace and custom weight norm.
        adaptive=root/'adaptive'
        run=[sys.executable,str(directory/'run_img_f4_2_r2_o2.py'),
             '--binary',args.optimizer,'--audited',str(audited),
             '--png-root',str(png_root),'--lock',str(report/'selection.lock.json'),
             '--previous',str(out),'--output',str(adaptive),'--budget','18','--rounds','3']
        process=subprocess.run(run,capture_output=True,text=True)
        if process.returncode:raise AssertionError(process.stdout+process.stderr)
        trace=json.loads((adaptive/'trace.json').read_text())
        assert len([x for x in trace if x['stage']=='adaptive'])==18
        assert len({json.dumps(x['parameters'],sort_keys=True) for x in trace})==len(trace)
        seen=set()
        for x in trace:
            if x['parent']:assert x['parent'] in seen
            seen.add(x['id'])
        assert (adaptive/'pareto_distinct.csv').is_file()
        assert (adaptive/'sensitivity.csv').is_file()
        assert all((adaptive/f).is_file() for f in ('blocks.csv','vectors.csv','classes.csv'))
        old_configs={tuple((r['rep'],r['weights'],float(r['temperature']),float(r['score_quantile']),float(r['margin_quantile']),float(r['radius_quantile']),float(r['lambda']))) for r in csv.DictReader((out/'results.csv').open())}
        keys=('rep','weights','temperature','score_quantile','margin_quantile','radius_quantile','lambda')
        assert all(tuple(x['parameters'][k] for k in keys) not in old_configs for x in trace if x['stage']=='adaptive')
        repeat=root/'adaptive_repeat';run[run.index(str(adaptive))]=str(repeat)
        process=subprocess.run(run,capture_output=True,text=True)
        if process.returncode:raise AssertionError(process.stdout+process.stderr)
        assert trace==json.loads((repeat/'trace.json').read_text())

        # Independently verify the canonical custom weight transform and invalid inputs.
        cmd=[args.optimizer,str(adaptive/'development_only.tsv'),str(png_root),
             'mixed','dev','0.25','0.25','0.9','custom_100_150_075','1','1']
        process=subprocess.run(cmd,capture_output=True,text=True)
        if process.returncode:raise AssertionError(process.stdout+process.stderr)
        custom_log=root/'custom.log';custom_log.write_text(process.stdout)
        checks=0
        for side in ('16','32','128'):
            group=[x for x in records(custom_log,'IMG-F4.2-R2-O BLOCK ') if x['side']==side]
            d=sum(int(x['dim']) for x in group)
            ms=[1.5 if b['family']=='color' else .75 if b['family']=='spatial' else 1 for b in group]
            norm=sum(m*m for m in ms)
            assert group
            for b,m in zip(group,ms):
                assert math.isclose(float(b['factor']),m*math.sqrt(d/(norm*int(b['dim']))),rel_tol=1e-14)
                checks+=1
            assert math.isclose(sum(int(b['dim'])*float(b['factor'])**2 for b in group),d,rel_tol=1e-14)
        cmd[8]='custom_000_100_100'
        assert subprocess.run(cmd,capture_output=True).returncode!=0
        print(f'IMG-F4.2-R2-O.2 adaptive QA PASS: attempts=18, custom_block_checks={checks}; final PNGs absent')


if __name__=="__main__":
    main()
