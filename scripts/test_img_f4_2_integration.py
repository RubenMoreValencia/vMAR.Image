#!/usr/bin/env python3
"""IMG-F4.2 synthetic QA, never real-world performance evidence."""
import argparse
import csv
import pathlib
import subprocess
import sys
import tempfile

from generate_img_f4_fixtures import create_png

ANNOTATION_FIELDS = ("sample_id", "origin_id", "source_id", "side", "split",
                     "class_id", "png_path", "provenance", "label_reviewed")
CASES = (
    ("red_train_a", "train", 10, "red", 0),
    ("red_train_b", "train", 10, "red", 1),
    ("blue_train_a", "train", 20, "blue", 0),
    ("blue_train_b", "train", 20, "blue", 1),
    ("red_cal_a", "cal", 10, "red", 2),
    ("red_cal_b", "cal", 10, "red", 3),
    ("blue_cal_a", "cal", 20, "blue", 2),
    ("blue_cal_b", "cal", 20, "blue", 3),
    ("red_test_a", "test", 10, "red", 4),
    ("blue_test_a", "test", 20, "blue", 4),
    ("green_novelty", "novelty", 99, "green", 5),
)


def write_csv(destination, records):
    with destination.open("w", encoding="utf-8", newline="") as out:
        writer = csv.DictWriter(out, fieldnames=ANNOTATION_FIELDS)
        writer.writeheader()
        writer.writerows(records)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--binary", required=True)
    args = p.parse_args(argv)
    audit_script = pathlib.Path(__file__).with_name("prepare_img_f4_2_manifest.py")
    with tempfile.TemporaryDirectory(prefix="vmar-img-f42-qa-") as scratch:
        root = pathlib.Path(scratch)
        data = root / "png"
        data.mkdir()
        records = []
        for side in (16, 32, 128):
            for i, (sample, split, label, kind, variant) in enumerate(CASES):
                name = f"{side}_{sample}.png"
                (data / name).write_bytes(create_png(side, kind, variant, i % 5))
                records.append(dict(sample_id=f"s{side}_{sample}",
                                    origin_id=f"group_{sample}",
                                    source_id=f"source_{sample}",
                                    side=str(side), split=split, class_id=str(label),
                                    png_path=name, provenance="generated-qa-only",
                                    label_reviewed="yes"))
        csv_path = root / "annotations.csv"
        audited = root / "audited.tsv"

        def prepare(items, expected):
            write_csv(csv_path, items)
            process = subprocess.run([sys.executable, str(audit_script),
                                      "--annotations", str(csv_path),
                                      "--png-root", str(data),
                                      "--output", str(audited)],
                                     text=True, capture_output=True)
            if (process.returncode == 0) != expected:
                raise AssertionError(process.stdout + process.stderr)
            return process

        result = prepare(records, True)
        print(result.stdout.strip())
        experiment = subprocess.run([args.binary, str(audited), str(data)],
                                    text=True, capture_output=True)
        if experiment.returncode:
            raise AssertionError(experiment.stdout + experiment.stderr)
        reports = [line for line in experiment.stdout.splitlines()
                   if line.startswith("IMG-F4.2 REPORT")]
        if len(reports) != 3 or any(f"side={side} " not in reports[i]
                                    for i, side in enumerate((16, 32, 128))):
            raise AssertionError(experiment.stdout)
        for line in reports:
            print(line)
        print("IMG-F4.2 three-resolution synthetic engine integration PASS")

        bad_cases = {
            "cross-split-origin": (5, "origin_id", "group_red_train_a"),
            "cross-split-source": (5, "source_id", "source_red_train_a"),
            "duplicated-sample": (1, "sample_id", "s16_red_train_a"),
            "duplicated-png": (1, "png_path", "16_red_train_a.png"),
            "missing-png": (1, "png_path", "does-not-exist.png"),
            "unreviewed": (1, "label_reviewed", "no"),
            "unattributed": (1, "provenance", ""),
            "mislabelled-novelty": (10, "class_id", "10"),
            "unseen-test-class": (8, "class_id", "37"),
            "underrepresented-train-origin": (1, "origin_id", "group_red_train_a"),
            "contradictory-origin-label": (3, "origin_id", "group_red_train_b"),
            "wrong-dimension": (0, "side", "128"),
        }
        for name, (index, key, change) in bad_cases.items():
            altered = [dict(record) for record in records]
            altered[index][key] = change
            prepare(altered, False)
            print(f"IMG-F4.2 rejection PASS: {name}")
        print(f"IMG-F4.2 synthetic QA PASS: PNG={len(records)} sides=3 "
              f"negative_gates={len(bad_cases)} (NOT real-world evaluation)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
