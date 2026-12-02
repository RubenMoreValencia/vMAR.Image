#!/usr/bin/env python3
"""IMG-F4.2: audit investigator-supplied labels and PNG provenance, no ML.

This script does not create images, infer labels, resize, or split samples.
All four partitions must be supplied by the investigator before running it.
"""
import argparse
import csv
import hashlib
import json
import pathlib
import re
import struct
import sys

FIELDS = ("sample_id", "origin_id", "source_id", "side", "split",
          "class_id", "png_path", "provenance", "label_reviewed")
SPLITS = ("train", "cal", "test", "novelty")
SPLITS_R2 = ("train", "cal", "dev", "novelty_dev", "test", "novelty")
SUPPORTED = {16, 32, 128}
TOKEN = re.compile(r"^[A-Za-z0-9][A-Za-z0-9_.:-]{0,94}$")
PNG_MAGIC = b"\x89PNG\r\n\x1a\n"


class DatasetError(ValueError):
    pass


def _token(value, field, number):
    if not TOKEN.fullmatch(value or ""):
        raise DatasetError(f"row {number}: unsafe or missing {field}")
    return value


def _dimensions(path):
    with path.open("rb") as handle:
        header = handle.read(33)
    if len(header) < 33 or header[:8] != PNG_MAGIC or header[12:16] != b"IHDR":
        raise DatasetError(f"not a PNG: {path}")
    width, height = struct.unpack(">II", header[16:24])
    if header[24] != 8 or header[28] != 0:
        raise DatasetError(f"PNG must be 8 bit noninterlaced: {path}")
    return width, height


def validate(csv_path, png_root, protocol="f42"):
    if protocol not in ("f42", "r2"):
        raise DatasetError("unsupported protocol")
    splits = SPLITS if protocol == "f42" else SPLITS_R2
    root = png_root.resolve(strict=True)
    if not root.is_dir():
        raise DatasetError("png-root must be a directory")
    rows, sample_ids = [], set()
    origins, sources, pixels, origin_classes = {}, {}, {}, {}
    with csv_path.open("r", newline="", encoding="utf-8-sig") as stream:
        reader = csv.DictReader(stream, strict=True)
        if not reader.fieldnames or any(key not in reader.fieldnames for key in FIELDS):
            raise DatasetError("CSV requires: " + ",".join(FIELDS))
        for number, raw in enumerate(reader, 2):
            if len(rows) >= 50000:
                raise DatasetError("exceeds conservative 50000-row experiment cap")
            item = {key: (raw.get(key) or "").strip() for key in FIELDS}
            for key in ("sample_id", "origin_id", "source_id"):
                _token(item[key], key, number)
            if item["sample_id"] in sample_ids:
                raise DatasetError(f"row {number}: repeated sample_id")
            sample_ids.add(item["sample_id"])
            if item["split"] not in splits:
                raise DatasetError(f"row {number}: bad split")
            try:
                side, class_id = int(item["side"]), int(item["class_id"])
            except ValueError as exc:
                raise DatasetError(f"row {number}: side/class_id must be integers") from exc
            if side not in SUPPORTED or not (0 < class_id <= 4294967295):
                raise DatasetError(f"row {number}: unsupported side or class_id")
            if item["label_reviewed"].lower() != "yes":
                raise DatasetError(f"row {number}: human-reviewed label required (yes)")
            if not item["provenance"] or any(c in item["provenance"] for c in "\r\n\t"):
                raise DatasetError(f"row {number}: provenance is mandatory")
            relative = pathlib.PurePosixPath(item["png_path"])
            if (relative.is_absolute() or ".." in relative.parts or not relative.parts or
                    any(c in item["png_path"] for c in "\r\n\t\\")):
                raise DatasetError(f"row {number}: unsafe PNG relative path")
            path = (root / pathlib.Path(*relative.parts)).resolve(strict=False)
            if not path.is_relative_to(root) or not path.is_file():
                raise DatasetError(f"row {number}: PNG missing/outside root: {relative}")
            if _dimensions(path) != (side, side):
                raise DatasetError(f"row {number}: PNG dimensions differ from side={side}")
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            # A same-file repeat can inflate the holdout, even within a split.
            # Multi-resolution siblings naturally have distinct pixel hashes.
            if digest in pixels:
                raise DatasetError(f"row {number}: duplicate PNG bytes with {pixels[digest]}")
            pixels[digest] = item["sample_id"]
            for mapping, name in ((origins, "origin_id"), (sources, "source_id")):
                key = item[name]
                previous = mapping.setdefault(key, item["split"])
                if previous != item["split"]:
                    raise DatasetError(f"row {number}: {name} leaks across {previous}/{item['split']}")
            previous_class = origin_classes.setdefault(item["origin_id"], class_id)
            if previous_class != class_id:
                raise DatasetError(f"row {number}: conflicting labels for one origin_id")
            item["side"] = str(side)
            item["class_id"] = str(class_id)
            item["sha256"] = digest
            rows.append(item)
    if not rows:
        raise DatasetError("empty corpus")
    summaries = {}
    for side in sorted({int(row["side"]) for row in rows}):
        subset = [r for r in rows if int(r["side"]) == side]
        partitions = {split: [r for r in subset if r["split"] == split] for split in splits}
        train_classes = {r["class_id"] for r in partitions["train"]}
        if len(train_classes) < 2:
            raise DatasetError(f"side {side}: at least two train classes required")
        if not partitions["novelty"]:
            raise DatasetError(f"side {side}: separate reviewed novelty holdout required")
        known_splits = ("cal", "test") if protocol == "f42" else ("cal", "dev", "test")
        for split in known_splits:
            if {r["class_id"] for r in partitions[split]} != train_classes:
                raise DatasetError(f"side {side}: {split} must cover exactly every train class")
        if any(r["class_id"] in train_classes for r in partitions["novelty"]):
            raise DatasetError(f"side {side}: novelty labels must be out of catalog")
        if protocol == "r2":
            development_novelty = {r["class_id"] for r in partitions["novelty_dev"]}
            final_novelty = {r["class_id"] for r in partitions["novelty"]}
            if not development_novelty or development_novelty & train_classes:
                raise DatasetError(f"side {side}: independent novelty_dev classes required")
            if development_novelty & final_novelty:
                raise DatasetError(f"side {side}: novelty_dev and final novelty MUST use different classes")
        for class_id in train_classes:
            minima = (("train", 2), ("cal", 2), ("test", 1)) if protocol == "f42" else (
                ("train", 2), ("cal", 2), ("dev", 1), ("test", 1))
            for split, minimum in minima:
                groups = {r["origin_id"] for r in partitions[split]
                          if r["class_id"] == class_id}
                if len(groups) < minimum:
                    raise DatasetError(
                        f"side {side}: class {class_id}, {split} requires {minimum} independent origin(s)")
        summaries[str(side)] = {
            "class_ids": sorted(map(int, train_classes)),
            "counts": {split: len(partitions[split]) for split in splits},
            "independent_origins": len({r["origin_id"] for r in subset}),
            "independent_sources": len({r["source_id"] for r in subset}),
        }
    return rows, summaries


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--annotations", type=pathlib.Path, required=True)
    parser.add_argument("--png-root", type=pathlib.Path, required=True)
    parser.add_argument("--output", type=pathlib.Path, required=True)
    parser.add_argument("--protocol", choices=("f42", "r2"), default="f42")
    args = parser.parse_args(argv)
    try:
        rows, summaries = validate(args.annotations, args.png_root, args.protocol)
    except (OSError, DatasetError, csv.Error) as exc:
        print(f"IMG-F4.2 MANIFEST REJECTED: {exc}", file=sys.stderr)
        return 2
    # Atomic, verified gate: no TSV is emitted on failure.
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temp = args.output.with_name(args.output.name + ".tmp")
    with temp.open("w", encoding="utf-8", newline="") as out:
        out.write("side\tsplit\tsample_id\torigin_id\tclass_id\tpng_path\tsha256\tsource_id\n")
        for row in rows:
            out.write("\t".join(row[k] for k in (
                "side", "split", "sample_id", "origin_id", "class_id",
                "png_path", "sha256", "source_id")) + "\n")
    temp.replace(args.output)
    manifest_hash = hashlib.sha256(args.output.read_bytes()).hexdigest()
    label = "IMG-F4.2-R2" if args.protocol == "r2" else "IMG-F4.2"
    print(label + " manifest AUDITED: " + json.dumps({
        "rows": len(rows), "manifest_sha256": manifest_hash,
        "resolution_partitions": summaries}, sort_keys=True))
    print("IMG-F4.2 evidence note: human review/provenance are attestations, not independent proofs")
    return 0


if __name__ == "__main__":
    sys.exit(main())
