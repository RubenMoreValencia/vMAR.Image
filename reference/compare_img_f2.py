#!/usr/bin/env python3
"""Independent original-R vs vMAR C23 real-PNG/representation/MinMax oracle."""
from __future__ import annotations

import argparse
import csv
import ctypes as C
import math
import pathlib
import tempfile


REPS = {
    "pixeles": (1, 3072),
    "color_resumen": (2, 22),
    "espacial_resumen": (3, 10),
    "pixeles_color_resumen": (4, 3094),
    "mixta": (5, 3104),
}


class View(C.Structure):
    _fields_ = [("struct_size", C.c_size_t), ("pixels", C.POINTER(C.c_double)),
                ("pixel_count", C.c_size_t), ("layout", C.c_int)]


class Minmax(C.Structure):
    _fields_ = [("struct_size", C.c_size_t), ("feature_dim", C.c_size_t),
                ("source_schema", C.c_char * 96),
                ("minima", C.POINTER(C.c_double)), ("maxima", C.POINTER(C.c_double))]


def read_table(path: pathlib.Path) -> list[list[float]]:
    with path.open(encoding="utf-8", newline="") as file:
        return [[float(value) for value in row] for row in csv.reader(file)]


def assert_equal(c: float, r: float, desc: str, tol: float = 2e-11) -> float:
    if not math.isfinite(c) or not math.isfinite(r) or abs(c - r) > tol:
        raise AssertionError(f"{desc}: C={c:.17g}, R={r:.17g}, abs={abs(c-r):.3g}")
    return abs(c - r)


def compare(libpath: pathlib.Path, oracle: pathlib.Path) -> None:
    lib = C.CDLL(str(libpath.resolve()))
    lib.vmar_image3232_png_read.argtypes = [C.c_char_p, C.POINTER(C.c_double), C.c_size_t]
    lib.vmar_image3232_png_read.restype = C.c_int
    lib.vmar_image3232_extract.argtypes = [C.POINTER(View), C.c_int, C.POINTER(C.c_double), C.c_size_t]
    lib.vmar_image3232_extract.restype = C.c_int
    lib.vmar_image3232_schema_id.argtypes = [C.c_int]
    lib.vmar_image3232_schema_id.restype = C.c_char_p
    lib.vmar_image3232_minmax_fit.argtypes = [C.POINTER(Minmax), C.POINTER(C.c_double),
                                              C.c_size_t, C.c_size_t, C.c_size_t, C.c_char_p]
    lib.vmar_image3232_minmax_fit.restype = C.c_int
    lib.vmar_image3232_minmax_apply.argtypes = [C.POINTER(Minmax), C.POINTER(C.c_double),
                                                C.c_size_t, C.c_size_t, C.POINTER(C.c_double),
                                                C.c_size_t, C.c_size_t]
    lib.vmar_image3232_minmax_apply.restype = C.c_int
    lib.vmar_image3232_minmax_save.argtypes = [C.POINTER(Minmax), C.c_char_p]
    lib.vmar_image3232_minmax_save.restype = C.c_int
    lib.vmar_image3232_minmax_load.argtypes = [C.POINTER(Minmax), C.c_char_p, C.c_char_p, C.c_size_t]
    lib.vmar_image3232_minmax_load.restype = C.c_int
    lib.vmar_image3232_minmax_destroy.argtypes = [C.POINTER(Minmax)]
    paths = (oracle / "png_paths.txt").read_text(encoding="utf-8").splitlines()
    if len(paths) != 6:
        raise AssertionError("Expected six real R PNG paths")
    pixels = []
    for path in paths:
        arr = (C.c_double * 3072)()
        if lib.vmar_image3232_png_read(path.encode("utf-8"), arr, 3072):
            raise AssertionError(f"C PNG decoding failed: {path}")
        pixels.append(arr)
    comparisons, worst = 0, 0.0
    for name, (code, dim) in REPS.items():
        ref_features = read_table(oracle / f"{name}_features.csv")
        ref_min = read_table(oracle / f"{name}_min.csv")
        ref_max = read_table(oracle / f"{name}_max.csv")
        ref_external = read_table(oracle / f"{name}_external_minmax.csv")
        assert len(ref_features) == 6 and all(len(row) == dim for row in ref_features)
        # R emits a 1xD vector, but accept Dx1 too for independent writers.
        flatten = lambda matrix: [value for row in matrix for value in row]
        mn_ref, mx_ref = flatten(ref_min), flatten(ref_max)
        assert len(mn_ref) == dim and len(mx_ref) == dim
        assert len(ref_external) == 3 and all(len(row) == dim for row in ref_external)
        features = []
        for i, p in enumerate(pixels):
            extracted = (C.c_double * dim)()
            view = View(C.sizeof(View), p, 3072, 1)
            if lib.vmar_image3232_extract(C.byref(view), code, extracted, dim):
                raise AssertionError(f"C extraction failed: {name}:{i}")
            features.extend(extracted)
            for j, value in enumerate(extracted):
                worst = max(worst, assert_equal(value, ref_features[i][j], f"{name} raw {i}:{j}"))
                comparisons += 1
        train = (C.c_double * (3 * dim))(*features[:3 * dim])
        scaler = Minmax(C.sizeof(Minmax), 0, b"", None, None)
        schema = lib.vmar_image3232_schema_id(code)
        if lib.vmar_image3232_minmax_fit(C.byref(scaler), train, 3, dim, dim, schema):
            raise AssertionError(f"C MinMax fit failed: {name}")
        try:
            for j in range(dim):
                worst = max(worst, assert_equal(scaler.minima[j], mn_ref[j], f"{name} min:{j}"))
                worst = max(worst, assert_equal(scaler.maxima[j], mx_ref[j], f"{name} max:{j}"))
                comparisons += 2
            with tempfile.TemporaryDirectory(prefix="vmar_img_f2_scaler_") as tmp:
                filename = str(pathlib.Path(tmp) / "minmax.txt").encode("utf-8")
                if lib.vmar_image3232_minmax_save(C.byref(scaler), filename):
                    raise AssertionError("C scaler serialization failed")
                imported = Minmax(C.sizeof(Minmax), 0, b"", None, None)
                try:
                    if lib.vmar_image3232_minmax_load(C.byref(imported), filename, schema, dim):
                        raise AssertionError("C scaler reload failed")
                    external = (C.c_double * (3 * dim))(*features[3 * dim:])
                    normalized = (C.c_double * (3 * dim))()
                    if lib.vmar_image3232_minmax_apply(C.byref(imported), external, 3, dim,
                                                        normalized, dim, 3 * dim):
                        raise AssertionError("C test transform failed")
                    for i in range(3):
                        for j in range(dim):
                            worst = max(worst, assert_equal(normalized[i * dim + j],
                                                           ref_external[i][j],
                                                           f"{name} external {i}:{j}"))
                            comparisons += 1
                finally:
                    lib.vmar_image3232_minmax_destroy(C.byref(imported))
        finally:
            lib.vmar_image3232_minmax_destroy(C.byref(scaler))
        print(f"IMG-F2 original R↔C23 {name}: PASS rows=6 features={dim}")
    print(f"IMG-F2 original R↔C23 PASS comparisons={comparisons} max_abs={worst:.3g}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--library", type=pathlib.Path, required=True)
    parser.add_argument("--oracle-dir", type=pathlib.Path, required=True)
    args = parser.parse_args()
    compare(args.library, args.oracle_dir)
