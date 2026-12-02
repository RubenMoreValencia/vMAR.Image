#!/usr/bin/env python3
"""Scientific independent R vs C23 visual calibrated-decision comparator."""
from __future__ import annotations

import argparse
import csv
import math
import pathlib


def kv(line: str) -> dict[str, str]:
    return dict(token.split("=", 1) for token in line.split()
                if "=" in token)


def compare(c_path: pathlib.Path, r_dir: pathlib.Path, tolerance: float) -> None:
    ctext = c_path.read_text(encoding="utf-8")
    clines = ctext.splitlines()
    c_decisions = {
        (row["phase"], row["sample"]): row for line in clines
        if line.startswith("IMG-F3 decision ") for row in [kv(line)]
    }
    c_calibration = {
        "base": next((kv(line) for line in clines
                      if line.startswith("IMG-F3 calibration PASS")), None),
        "revision1": next((kv(line) for line in clines
                           if line.startswith("IMG-F3 recalibration PASS")), None),
    }
    with (r_dir / "decisions_r.csv").open(encoding="utf-8", newline="") as f:
        r_decisions = list(csv.DictReader(f))
    with (r_dir / "calibration_r.csv").open(encoding="utf-8", newline="") as f:
        r_calibration = list(csv.DictReader(f))
    if len(r_decisions) != 5 or len(c_decisions) != 5 or len(r_calibration) != 2:
        raise AssertionError("Unexpected R/C decision or calibration row count")
    checks = 0
    largest = 0.0

    def number(a: str, b: str, context: str, integer: bool = False) -> None:
        nonlocal checks, largest
        x, y = float(a), float(b)
        if not math.isfinite(x) or not math.isfinite(y):
            raise AssertionError(f"Nonfinite {context}")
        difference = abs(x - y)
        if difference > (0 if integer else tolerance):
            raise AssertionError(f"{context}: C={x:.17g} R={y:.17g} diff={difference:.3g}")
        largest = max(largest, difference)
        checks += 1

    for row in r_decisions:
        name = (row["phase"], row["sample"])
        if name not in c_decisions:
            raise AssertionError(f"Missing C decision {name}")
        c_row = c_decisions[name]
        for field in ("kind", "reason", "predicted"):
            number(c_row[field], row[field], f"{name}/{field}", integer=True)
        for field in ("score", "margin", "distance", "radius"):
            number(c_row[field], row[field], f"{name}/{field}")
        print(f"IMG-F3 independent R↔C23 {name[0]} {name[1]}: PASS")
    for row in r_calibration:
        phase = row["phase"]
        if phase not in c_calibration or c_calibration[phase] is None:
            raise AssertionError(f"Missing C calibration {phase}")
        c_row = c_calibration[phase]
        for field in ("score_floor", "margin_floor"):
            number(c_row[field], row[field], f"{phase}/{field}")
        correct_key = "correct" if phase == "revision1" else "correct"
        number(c_row[correct_key], row["correct_cal"], f"{phase}/correct", integer=True)
    print(f"IMG-F3 independent R↔C23 oracle PASS: comparisons={checks} max_abs={largest:.3g}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--c-log", type=pathlib.Path, required=True)
    ap.add_argument("--oracle-dir", type=pathlib.Path, required=True)
    ap.add_argument("--tolerance", type=float, default=2e-10)
    args = ap.parse_args()
    compare(args.c_log, args.oracle_dir, args.tolerance)
