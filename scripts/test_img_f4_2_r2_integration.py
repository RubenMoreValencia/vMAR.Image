#!/usr/bin/env python3
"""Synthetic R2 gates for separate DEV/FINAL novelty and sealed policy search."""
import argparse
import csv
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
        print("IMG-F4.2-R2 synthetic QA PASS: 3 reps × 6 policies × 3 sides, "
              "sealed holdout and no reused novelty class (NOT real-world inference)")


if __name__=="__main__":
    main()
