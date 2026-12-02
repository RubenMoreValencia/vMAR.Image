#!/usr/bin/env python3
"""Compare original R 16/128 feature CSVs to C23 Image on identical PNGs.

Only standard-library Python is needed; C23 decodes its own PNGs. R uses
historical Img1616/Img128128 functions, not formulas copied from C23.
"""
from __future__ import annotations

import argparse
import csv
import ctypes
import hashlib
import math
from pathlib import Path

SPECS = {
    16: [
        (1, "pixeles", 768), (2, "color_resumen", 33),
        (3, "espacial_resumen", 12), (4, "pixeles_color_resumen", 801),
        (5, "mixta", 813),
    ],
    128: [
        (1, "pixeles", 49152), (2, "color_resumen", 22),
        (3, "espacial_resumen", 10), (6, "bloques_4x4", 48),
        (7, "bloques_8x8", 192), (8, "downsample_32", 3072),
        (9, "downsample32_color", 3094), (10, "mixta_multiescala", 272),
    ],
}


class ImageView(ctypes.Structure):
    _fields_ = [
        ("struct_size", ctypes.c_size_t),
        ("pixels", ctypes.POINTER(ctypes.c_double)),
        ("pixel_count", ctypes.c_size_t),
        ("side", ctypes.c_uint32),
        ("layout", ctypes.c_int),
    ]


def check(library: Path, fixtures: Path, oracle: Path) -> None:
    # Frozen scientific gate; changing this threshold is a new protocol.
    tolerance = 2e-10
    c = ctypes.CDLL(str(library.resolve()))
    c.vmar_image_multi_png_read.argtypes = [ctypes.c_char_p, ctypes.c_uint32,
                                            ctypes.POINTER(ctypes.c_double), ctypes.c_size_t]
    c.vmar_image_multi_png_read.restype = ctypes.c_int
    c.vmar_image_multi_extract.argtypes = [ctypes.POINTER(ImageView), ctypes.c_int,
                                           ctypes.POINTER(ctypes.c_double), ctypes.c_size_t]
    c.vmar_image_multi_extract.restype = ctypes.c_int
    c.vmar_image_multi_feature_dim.argtypes = [ctypes.c_uint32, ctypes.c_int,
                                               ctypes.POINTER(ctypes.c_size_t)]
    c.vmar_image_multi_feature_dim.restype = ctypes.c_int
    c.vmar_image_multi_schema_id.argtypes = [ctypes.c_uint32, ctypes.c_int]
    c.vmar_image_multi_schema_id.restype = ctypes.c_char_p

    with (fixtures / "manifest.csv").open(newline="", encoding="ascii") as file:
        manifest = list(csv.DictReader(file))
    if len(manifest) != 20 or len({r["sample_id"] for r in manifest}) != 20:
        raise AssertionError("IMG-F4 manifest must contain 20 distinct records")
    png_files = sorted({r["png_path"] for r in manifest})
    png_hash = hashlib.sha256()
    for name in png_files:
        png_hash.update(name.encode("ascii") + b"\0")
        png_hash.update((fixtures / name).read_bytes())
    recorded = (fixtures / "png_corpus.sha256").read_text(encoding="ascii").split()[0]
    if png_hash.hexdigest() != recorded:
        raise AssertionError("IMG-F4 pixels differ from the recorded corpus hash")

    total, max_abs = 0, 0.0
    for side, specs in SPECS.items():
        records = [r for r in manifest if int(r["side"]) == side]
        if len(records) != 10:
            raise AssertionError(f"Invalid IMG-F4 sample count for side={side}")
        pixels = (ctypes.c_double * (side * side * 3))()
        view = ImageView(ctypes.sizeof(ImageView), pixels, len(pixels), side, 1)
        for rep, label, expected_dim in specs:
            dimension = ctypes.c_size_t()
            if c.vmar_image_multi_feature_dim(side, rep, ctypes.byref(dimension)) or \
                    dimension.value != expected_dim or not c.vmar_image_multi_schema_id(side, rep):
                raise AssertionError(f"C23 schema/dimension error: {side}/{label}")
            filename = oracle / f"img{side}_{label}.csv"
            with filename.open(newline="", encoding="utf-8") as stream:
                rows = list(csv.reader(stream))
            if len(rows) != len(records):
                raise AssertionError(f"R oracle row mismatch: {side}/{label}")
            features = (ctypes.c_double * expected_dim)()
            local_max = 0.0
            for row, record in zip(rows, records):
                if len(row) != expected_dim:
                    raise AssertionError(f"R oracle dim mismatch: {side}/{label}")
                image_path = (fixtures / record["png_path"]).resolve()
                if c.vmar_image_multi_png_read(str(image_path).encode(), side,
                                               pixels, len(pixels)):
                    raise AssertionError(f"C23 PNG failure: {image_path}")
                if c.vmar_image_multi_extract(ctypes.byref(view), rep,
                                              features, expected_dim):
                    raise AssertionError(f"C23 extract failure: {side}/{label}")
                for j, value in enumerate(row):
                    target = float(value)
                    current = features[j]
                    difference = abs(current - target)
                    if not math.isfinite(current) or not math.isfinite(target) or \
                            difference > tolerance:
                        raise AssertionError(
                            f"{side}/{label}/{record['sample_id']}[{j}]: "
                            f"C={current:.17g} R={target:.17g} abs={difference:.3g}")
                    if difference > local_max:
                        local_max = difference
            checked = len(records) * expected_dim
            total += checked
            max_abs = max(max_abs, local_max)
            print(f"IMG-F4 original R↔C23 {side}/{label}: PASS rows={len(records)} "
                  f"features={expected_dim} comparisons={checked} max_abs={local_max:.3g}")
    if total != 582890:
        raise AssertionError(f"Unexpected IMG-F4 comparison count: {total}")
    print(f"IMG-F4 original R↔C23 oracle PASS: comparisons={total} "
          f"max_abs={max_abs:.3g} png_corpus_SHA256={recorded}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--library", required=True, type=Path)
    parser.add_argument("--fixtures", required=True, type=Path)
    parser.add_argument("--oracle-dir", required=True, type=Path)
    args = parser.parse_args()
    check(args.library, args.fixtures, args.oracle_dir)
