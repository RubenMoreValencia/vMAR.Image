#!/usr/bin/env python3
"""PNG→Image→Prototypes calibration/rejection/incremental QA in C23."""
from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import tempfile

from generate_img_f3_fixtures import generate


def run(binary: pathlib.Path, manifest: pathlib.Path, root: pathlib.Path):
    return subprocess.run([str(binary), str(manifest), str(root)],
                          text=True, capture_output=True, check=False)


def main(binary: pathlib.Path, evidence: pathlib.Path | None = None) -> None:
    with tempfile.TemporaryDirectory(prefix="vmar_imgf3_") as folder:
        root = pathlib.Path(folder)
        generate(root)
        manifest = root / "manifest.csv"
        original = manifest.read_text(encoding="utf-8")
        result = run(binary, manifest, root)
        if result.returncode or "IMG-F3 FINAL PASS" not in result.stdout:
            raise AssertionError((result.stdout, result.stderr))
        print(result.stdout, end="")
        if evidence:
            evidence.mkdir(parents=True, exist_ok=True)
            (evidence / "img_f3_c_decisions.log").write_text(result.stdout, encoding="utf-8")
            (evidence / "img_f3_manifest.sha256").write_text(
                (root / "manifest.sha256").read_text(encoding="ascii"), encoding="ascii")
            (evidence / "img_f3_png_corpus.sha256").write_text(
                (root / "png_corpus.sha256").read_text(encoding="ascii"), encoding="ascii")
        decision_lines = [x for x in result.stdout.splitlines()
                          if x.startswith("IMG-F3 decision phase=base ")]
        kinds = {re.search(r"sample=(\S+)", x).group(1):
                 int(re.search(r"kind=(\d+)", x).group(1)) for x in decision_lines}
        if kinds != {"test_dark": 2, "test_bright": 1,
                     "novel_mid_a": 3, "novel_mid_b": 3}:
            raise AssertionError(f"Unexpected decision kinds: {kinds}")
        if "novelty_rejection=1" not in result.stdout or \
                "selective_accuracy=1" not in result.stdout:
            raise AssertionError("Incorrect held-out summary")
        rows = original.splitlines()
        variations = {
            "origin-leak": original.replace("test_bright_source", "train_dark_a_source"),
            "unknown-cal-label": original.replace("cal_dark_a_source,cal,10", "cal_dark_a_source,cal,99"),
            "duplicate-sample": "\n".join(rows[:-1] + [rows[1]]) + "\n",
            "missing-file": original.replace("test_dark.png", "not_present.png"),
        }
        for name, content in variations.items():
            manifest.write_text(content, encoding="utf-8")
            bad = run(binary, manifest, root)
            if bad.returncode == 0 or "IMG-F3 scenario FAIL" not in bad.stderr:
                raise AssertionError((name, bad.stdout, bad.stderr))
            print(f"IMG-F3 reject {name} PASS")
        manifest.write_text(original, encoding="utf-8")
        # Holdout and calibration cannot contaminate train-fitted MinMax.
        base_schema = re.search(r"schema=(\S+)", result.stdout).group(1)
        test_path = root / "test_dark.png"
        saved = test_path.read_bytes()
        from generate_img_f3_fixtures import make_pattern_png
        test_path.write_bytes(make_pattern_png(27, 2))
        probe = run(binary, manifest, root)
        new_schema = re.search(r"schema=(\S+)", probe.stdout)
        if not new_schema or new_schema.group(1) != base_schema:
            raise AssertionError("Test-set image contaminated train scaler identity")
        test_path.write_bytes(saved)
        print("IMG-F3 train-only scaler unaffected by test-image modification PASS")
        cal_path = root / "cal_dark_a.png"
        saved = cal_path.read_bytes()
        cal_path.write_bytes(make_pattern_png(26, 2))
        probe = run(binary, manifest, root)
        new_schema = re.search(r"schema=(\S+)", probe.stdout)
        if not new_schema or new_schema.group(1) != base_schema:
            raise AssertionError("Calibration-set image contaminated train scaler identity")
        cal_path.write_bytes(saved)
        print("IMG-F3 train-only scaler unaffected by calibration-image modification PASS")
    print("IMG-F3 integration PASS: decision and revision checks, 4 negative gates, 2 leakage checks")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--binary", type=pathlib.Path, required=True)
    ap.add_argument("--evidence-dir", type=pathlib.Path)
    args = ap.parse_args()
    main(args.binary.resolve(), args.evidence_dir)
