#!/usr/bin/env python3
"""Fail-closed R1↔R2 source-photograph SHA-256 and annotation correspondence."""
import argparse
import csv
import hashlib
import json
import pathlib
import sys


def file_hash(path):
    hasher=hashlib.sha256()
    with path.open("rb") as file:
        for part in iter(lambda:file.read(65536),b""):
            hasher.update(part)
    return hasher.hexdigest()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--r1-selection",type=pathlib.Path,required=True)
    parser.add_argument("--r2-selection",type=pathlib.Path,required=True)
    parser.add_argument("--annotations",type=pathlib.Path,required=True)
    args=parser.parse_args()
    try:
        r1=json.loads(args.r1_selection.read_text(encoding="utf-8"))
        r2=json.loads(args.r2_selection.read_text(encoding="utf-8"))
        if r2["protocol"]!="IMG-F4.2-R2-Caltech101-sealed-holdout-v1":
            raise ValueError("R2 protocol mismatch")
        if r2["r1_selection_sha256"]!=file_hash(args.r1_selection):
            raise ValueError("R1 selection hash changed after R2 preparation")
        hash1={row["source_sha256"] for row in r1["source_photos"]}
        hash2={row["source_sha256"] for row in r2["source_photos"]}
        if not hash1 or not hash2 or len(hash2)!=len(r2["source_photos"]) or hash1 & hash2:
            raise ValueError("reused R1 photograph or duplicated R2 photograph")
        origins={row["origin_id"]:row for row in r2["source_photos"]}
        if len(origins)!=len(hash2):
            raise ValueError("duplicate source origin in R2 selection")
        seen={origin:set() for origin in origins}
        with args.annotations.open("r",encoding="utf-8-sig",newline="") as file:
            for row in csv.DictReader(file):
                origin=row["origin_id"]
                if origin not in origins:
                    raise ValueError("annotation contains unregistered R2 source")
                ref=origins[origin]
                if row["split"]!=ref["split"] or int(row["class_id"])!=ref["class_id"]:
                    raise ValueError("annotation does not match locked R2 selection")
                if row["side"] in seen[origin]:
                    raise ValueError("duplicate origin-resolution pair")
                seen[origin].add(row["side"])
        if any(sides!={"16","32","128"} for sides in seen.values()):
            raise ValueError("R2 source missing one or more paired resolutions")
        if r2["dev_novelty_class"]["class_id"]==r2["novelty_class"]["class_id"]:
            raise ValueError("novelty dev/final class overlap")
    except (OSError,ValueError,KeyError,TypeError,json.JSONDecodeError) as exc:
        print(f"IMG-F4.2-R2 SOURCE GATE REJECTED: {exc}",file=sys.stderr)
        return 2
    print(f"IMG-F4.2-R2 SOURCE GATE PASS: R1 excluded_originals={len(hash1)} "
          f"R2 distinct_originals={len(hash2)} paired_png={3*len(hash2)} "
          f"R1_selection_SHA256={file_hash(args.r1_selection)}")
    return 0


if __name__=="__main__":
    sys.exit(main())
