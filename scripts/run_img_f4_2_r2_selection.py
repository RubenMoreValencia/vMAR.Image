#!/usr/bin/env python3
"""R2 experiment orchestration (not a learning engine).

All fitting, prototype math, calibration and decisions are executed by the
C23 vMAR.Image consumer and its vMAR.Prototypes dependency. This script only
compares pre-registered scalar reports on dev and freezes a decision before
calling any final holdout test. NEVER tune from the final test results.
"""
import argparse
import hashlib
import json
import math
import pathlib
import subprocess
import sys
import time
from datetime import datetime, timezone

REPS = ("color", "spatial", "mixed")
POLICIES = (
    ("base", 0.25, 0.25, 0.90),
    ("radius60", 0.25, 0.25, 0.60),
    ("radius75", 0.25, 0.25, 0.75),
    ("conservative", 0.40, 0.40, 0.70),
    ("lower_score", 0.10, 0.10, 0.75),
    ("strict", 0.50, 0.50, 0.60),
)
SIDES = (16, 32, 128)


def sha(path):
    hasher = hashlib.sha256()
    with path.open("rb") as stream:
        for buffer in iter(lambda: stream.read(65536), b""):
            hasher.update(buffer)
    return hasher.hexdigest()


def parse_fields(line):
    return dict(item.split("=", 1) for item in line.split()
                if "=" in item and not item.endswith("="))


def read_reports(output, phase):
    found = {}
    for line in output.splitlines():
        if not line.startswith("IMG-F4.2-R2 REPORT "):
            continue
        record = parse_fields(line)
        side = int(record["side"])
        if record["phase"] != phase or side in found:
            raise ValueError("duplicate or mislabelled R2 report")
        for name in ("train", "cal", "known", "novelty", "classes", "dim",
                     "known_confident", "correct_confident_known", "known_cautious",
                     "known_rejected", "unknown_confident", "unknown_cautious",
                     "unknown_rejected"):
            record[name] = int(record[name])
        for name in ("confident_coverage", "novelty_rejection", "selective_accuracy"):
            record[name] = float(record[name])
            if not math.isfinite(record[name]):
                raise ValueError("nonfinite R2 report")
        if record["known"] <= 0 or record["novelty"] <= 0:
            raise ValueError("empty development/test reference")
        if record["known_confident"] + record["known_cautious"] + \
           record["known_rejected"] != record["known"]:
            raise ValueError("known accounting mismatch")
        if record["unknown_confident"] + record["unknown_cautious"] + \
           record["unknown_rejected"] != record["novelty"]:
            raise ValueError("unknown accounting mismatch")
        found[side] = record
    if set(found) != set(SIDES):
        raise ValueError(f"R2 reports missing for sides {set(SIDES)-set(found)}")
    return found


def quality(report):
    # Correct confident known per all known; non-confident unknown (cautious
    # or rejected) per all unknown.  Harmonic score avoids trivial reject-all.
    correct_coverage = report["correct_confident_known"] / report["known"]
    novelty_non_confident = 1 - report["unknown_confident"] / report["novelty"]
    harmonic = (2 * correct_coverage * novelty_non_confident /
                (correct_coverage + novelty_non_confident)
                if correct_coverage + novelty_non_confident else 0.0)
    return dict(correct_confident_coverage=correct_coverage,
                novelty_non_confident_rate=novelty_non_confident,
                balanced_dev_score=harmonic)


def evaluate(binary, audited, png_root, rep, phase, policy):
    command = [str(binary), str(audited), str(png_root), rep, phase,
               *(str(p) for p in policy[1:])]
    started=time.perf_counter()
    process = subprocess.run(command, capture_output=True, text=True)
    return process.returncode, process.stdout, process.stderr, time.perf_counter()-started


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=pathlib.Path, required=True)
    parser.add_argument("--audited", type=pathlib.Path, required=True)
    parser.add_argument("--png-root", type=pathlib.Path, required=True)
    parser.add_argument("--output", type=pathlib.Path, required=True)
    args = parser.parse_args(argv)
    for path in (args.binary, args.audited):
        if not path.is_file():
            parser.error(f"missing required input: {path}")
    if not args.png_root.is_dir():
        parser.error("png-root does not exist")
    if args.output.exists():
        parser.error("output already exists: R2 reports are immutable per run")
    args.output.mkdir(parents=True, exist_ok=False)
    (args.output / "development").mkdir()
    (args.output / "final").mkdir()
    results = {side: [] for side in SIDES}
    errors = []
    ineligible = []
    print("IMG-F4.2-R2 development search started (final test NOT queried)", flush=True)
    for rep in REPS:
        for policy in POLICIES:
            identity = f"{rep}_{policy[0]}"
            code, out, err, duration = evaluate(args.binary, args.audited, args.png_root,
                                                rep, "dev", policy)
            (args.output / "development" / f"{identity}.log").write_text(
                out + ("\nSTDERR:\n" + err if err else ""), encoding="utf-8")
            if code:
                if "IMG-F4.2 calibration:" in err and \
                   "IMG-F4.2 failed to read" not in err:
                    # A representation that cannot provide four correctly
                    # classified calibration samples is a preregistered
                    # feasibility failure, not a choice informed by DEV.
                    ineligible.append(dict(candidate=identity,
                                           reason="insufficient_correct_calibration_rows",
                                           stderr=err.strip()))
                else:
                    errors.append(f"{identity} failed with returncode={code}: {err}")
                continue
            try:
                reports = read_reports(out, "dev")
            except (KeyError, ValueError) as exc:
                errors.append(f"{identity}: {exc}")
                continue
            for side, report in reports.items():
                score = quality(report)
                results[side].append(dict(rep=rep, policy=list(policy),
                                          report=report, quality=score,
                                          c23_dev_wall_seconds_all_sides=duration))
    # An unexpected failure must not silently change the candidate set.
    # Preregistered calibration infeasibility is explicitly recorded and
    # disqualifies the candidate, independently of DEV/test performance.
    if errors or any(not results[side] for side in SIDES):
        (args.output / "errors.json").write_text(
            json.dumps(errors, indent=2) + "\n", encoding="utf-8")
        print("IMG-F4.2-R2 BLOCKED: incomplete preregistered DEV search",file=sys.stderr)
        return 2
    selected = {}
    for side in SIDES:
        # Deterministic, preregistered ranking; exact ties retain the first
        # candidate in REPS / POLICIES order, never inspect final-test rows.
        selected[side] = max(results[side],key=lambda candidate:(
            candidate["quality"]["balanced_dev_score"],
            candidate["quality"]["novelty_non_confident_rate"],
            candidate["quality"]["correct_confident_coverage"]))
    locking = {
        "protocol": "IMG-F4.2-R2-dev-sealed-selection-v1",
        "locked_utc": datetime.now(timezone.utc).isoformat(),
        "audited_manifest_sha256": sha(args.audited),
        "binary_sha256": sha(args.binary),
        "selection_criterion": "harmonic(correct_confident_known/known,1-unknown_confident/novelty) on DEV only; tie-break novelty_non_confident, correct coverage",
        "pre_registered_representations": list(REPS),
        "pre_registered_policies": [list(item) for item in POLICIES],
        "calibration_ineligible_candidates": ineligible,
        "dev_results": {str(key): val for key,val in results.items()},
        "selected": {str(key): val for key,val in selected.items()},
        "errors": errors,
    }
    (args.output / "selection.lock.json").write_text(
        json.dumps(locking,ensure_ascii=False,indent=2)+"\n", encoding="utf-8")
    print("IMG-F4.2-R2 policy LOCKED from development; accessing final test now", flush=True)
    final = {}
    # Different sides can select different reps/policies. Repeated C23 reads
    # and normalization never alter the frozen training/calibration corpus.
    cache = {}
    for side in SIDES:
        selected_run = selected[side]
        rep = selected_run["rep"]
        policy = selected_run["policy"]
        key = (rep,tuple(policy))
        if key not in cache:
            code, out, err, duration = evaluate(args.binary, args.audited, args.png_root,
                                                rep, "test", policy)
            label = f"{rep}_{policy[0]}"
            (args.output / "final" / f"{label}.log").write_text(
                out + ("\nSTDERR:\n" + err if err else ""), encoding="utf-8")
            if code:
                print(f"IMG-F4.2-R2 final test failed {label}: {err}", file=sys.stderr)
                return 3
            cache[key] = (read_reports(out, "test"),duration)
        report=cache[key][0][side]
        final[str(side)]=dict(rep=rep,policy=policy,report=report,
                              quality=quality(report),
                              c23_final_wall_seconds_all_sides=cache[key][1])
        print(f"IMG-F4.2-R2 FINAL side={side} rep={rep} policy={policy[0]} "
              f"dev_balanced={selected_run['quality']['balanced_dev_score']:.6f} "
              f"test_confident_coverage={report['confident_coverage']:.6f} "
              f"test_novelty_rejection={report['novelty_rejection']:.6f} "
              f"test_selective_accuracy={report['selective_accuracy']:.6f}",flush=True)
    report = {
        "protocol":locking["protocol"],
        "locked_sha256":sha(args.output / "selection.lock.json"),
        "final_test_evaluated_once_per_selected_combination":True,
        "selected_final":final,
        "warning":"A second test run or test-informed modification is exploratory, NOT new holdout validation",
    }
    (args.output / "final_report.json").write_text(
        json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    lines=["# IMG-F4.2-R2 — Selección sellada por desarrollo",
           "", "La selección por resolución ocurrió antes de ejecutar la prueba final.",
           "Solo `vMAR.Prototypes` ajustó, calibró y decidió; Python comparó indicadores de desarrollo.",
           "", "| Resolución | Representación | Política | Dev (armónico) | Cobertura final | Novedad final: rechazo | Exactitud selectiva final |",
           "|---|---|---|---:|---:|---:|---:|"]
    for side in SIDES:
        item=final[str(side)];dev=selected[side]["quality"];final_r=item["report"]
        lines.append(f"| {side}×{side} | {item['rep']} | {item['policy'][0]} | "
                     f"{dev['balanced_dev_score']:.3f} | {final_r['confident_coverage']:.3f} | "
                     f"{final_r['novelty_rejection']:.3f} | {final_r['selective_accuracy']:.3f} |")
    lines.extend(["", "Las tasas corresponden al conjunto Caltech-101 especificado y no constituyen superioridad general.",
                  "El desarrollo y la prueba final usan distintas clases de novedad; R1 queda congelado.",
                  "Los archivos `final/*.log` contienen casos individuales, razones, distancias, radios, márgenes y conteos por clase."])
    (args.output / "final_report.es.md").write_text("\n".join(lines)+"\n",encoding="utf-8")
    print(f"IMG-F4.2-R2 FINAL PASS: selection_lock={args.output / 'selection.lock.json'}",flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
