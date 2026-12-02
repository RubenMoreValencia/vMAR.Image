"""Compare independent Img3232 RStudio CSVs with C23 vMAR.Image features.

This script is a test client, not an image-learning engine. No NumPy needed.
"""
import argparse
import csv
import ctypes as ct
import math
from pathlib import Path


REPRESENTATIONS = [
    ("pixeles", 1, 3072),
    ("color_resumen", 2, 22),
    ("espacial_resumen", 3, 10),
    ("pixeles_color_resumen", 4, 3094),
    ("mixta", 5, 3104),
]
CASES = ["black", "white", "red", "corner", "gradient", "checker"]


class ImageView(ct.Structure):
    _fields_ = [
        ("struct_size", ct.c_size_t),
        ("pixels", ct.POINTER(ct.c_double)),
        ("pixel_count", ct.c_size_t),
        ("layout", ct.c_int),
    ]


def make_case(name):
    data = [0.0] * 3072
    for x in range(32):
        for y in range(32):
            for c in range(3):
                value = 0.0
                if name in ("white", "corner"):
                    value = 1.0
                elif name == "red":
                    value = 1.0 if c == 0 else 0.0
                elif name == "gradient":
                    value = (y / 31.0, x / 31.0, (x + y) / 62.0)[c]
                elif name == "checker":
                    value = float((x + y) % 2 == 0)
                if name == "corner" and x == 0 and y == 0:
                    value = 0.0
                data[c * 1024 + x * 32 + y] = value
    return (ct.c_double * 3072)(*data)


def compare(library, oracle_dir, atol, rtol):
    actual_cases = (oracle_dir / "cases.txt").read_text(encoding="utf-8").splitlines()
    if actual_cases != CASES:
        raise RuntimeError(f"Oracle case order mismatch: {actual_cases!r}")

    library.vmar_image3232_extract.argtypes = [
        ct.POINTER(ImageView), ct.c_int, ct.POINTER(ct.c_double), ct.c_size_t
    ]
    library.vmar_image3232_extract.restype = ct.c_int
    total = 0
    max_abs = 0.0
    for name, rep, dim in REPRESENTATIONS:
        csv_path = oracle_dir / f"{name}.csv"
        with csv_path.open(newline="", encoding="utf-8") as handle:
            rows = [[float(val) for val in row] for row in csv.reader(handle)]
        if len(rows) != len(CASES) or any(len(r) != dim for r in rows):
            raise RuntimeError(f"Oracle matrix shape mismatch: {csv_path}")
        for idx, case in enumerate(CASES):
            values = make_case(case)
            view = ImageView(ct.sizeof(ImageView), values, 3072, 1)
            result = (ct.c_double * dim)()
            status = library.vmar_image3232_extract(ct.byref(view), rep, result, dim)
            if status:
                raise RuntimeError(f"C23 extraction failed: {name}/{case}, status={status}")
            for j in range(dim):
                observed, expected = result[j], rows[idx][j]
                if not (math.isfinite(observed) and math.isfinite(expected)):
                    raise RuntimeError(f"Nonfinite result: {name}/{case}/{j}")
                delta = abs(observed - expected)
                max_abs = max(max_abs, delta)
                if delta > atol + rtol * abs(expected):
                    raise RuntimeError(
                        f"R-C23 mismatch: {name}/{case} feature={j} "
                        f"C={observed:.17g} R={expected:.17g} delta={delta:.6g}"
                    )
                total += 1
        print(f"IMG-F1 R-C23 {name}: PASS cases={len(CASES)} dim={dim}")
    print(f"IMG-F1 independent R-C23 oracle PASS comparisons={total} max_abs={max_abs:.3g}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--library", required=True, type=Path)
    parser.add_argument("--oracle-dir", required=True, type=Path)
    parser.add_argument("--atol", type=float, default=1e-12)
    parser.add_argument("--rtol", type=float, default=1e-12)
    options = parser.parse_args()
    compare(ct.CDLL(str(options.library.resolve())), options.oracle_dir,
            options.atol, options.rtol)
