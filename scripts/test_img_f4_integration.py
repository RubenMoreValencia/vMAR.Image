#!/usr/bin/env python3
"""Deterministic end-to-end PNG + C23 feature + vMAR.Prototypes QA gate."""
from __future__ import annotations

import argparse
import ctypes
import pathlib
import subprocess
import tempfile

from generate_img_f4_fixtures import CASES, generate, rgba_rgb


def check(library: pathlib.Path, binary: pathlib.Path, evidence: pathlib.Path | None) -> None:
    with tempfile.TemporaryDirectory(prefix="vmar_imgf4_") as temp:
        directory = pathlib.Path(temp)
        generate(directory)
        c = ctypes.CDLL(str(library.resolve()))
        c.vmar_image_multi_png_read.argtypes = [ctypes.c_char_p, ctypes.c_uint32,
                                                ctypes.POINTER(ctypes.c_double), ctypes.c_size_t]
        c.vmar_image_multi_png_read.restype = ctypes.c_int
        c.vmar_image_multi_png_decode.argtypes = [ctypes.POINTER(ctypes.c_ubyte),
                                                  ctypes.c_size_t, ctypes.c_uint32,
                                                  ctypes.POINTER(ctypes.c_double), ctypes.c_size_t]
        c.vmar_image_multi_png_decode.restype = ctypes.c_int
        checks = 0
        for side in (16, 128):
            count = side * side * 3
            pixels = (ctypes.c_double * count)()
            for name, _, _, kind, variant in CASES:
                png_path = directory / f"img{side}_{name}.png"
                if c.vmar_image_multi_png_read(str(png_path).encode(), side,
                                               pixels, count):
                    raise AssertionError(f"C23 PNG rejected: {png_path}")
                expected = rgba_rgb(side, kind, variant)
                for y in range(side):
                    for x in range(side):
                        for channel in range(3):
                            i = channel * side * side + x * side + y
                            j = (y * side + x) * 3 + channel
                            if pixels[i] != expected[j] / 255.0:
                                raise AssertionError((side, name, y, x, channel))
                            checks += 1
            # Invalid resolution must not modify the user's output buffer.
            pixels[0] = -3.0
            filename = directory / f"img{side}_test_red.png"
            if not c.vmar_image_multi_png_read(str(filename).encode(), 32 if side == 16 else 16,
                                               pixels, count) or pixels[0] != -3.0:
                raise AssertionError("Invalid PNG side was not rejected atomically")
            # Alter one CRC-protected data byte and verify integrity rejection.
            corrupt = bytearray(filename.read_bytes())
            corrupt[-20] ^= 0x04
            source = (ctypes.c_ubyte * len(corrupt)).from_buffer_copy(corrupt)
            if not c.vmar_image_multi_png_decode(source, len(corrupt), side,
                                                 pixels, count) or pixels[0] != -3.0:
                raise AssertionError("Corrupted PNG was not rejected atomically")

        result = subprocess.run([str(binary.resolve()), str(directory)],
                                capture_output=True, text=True, check=False)
        if result.returncode or result.stdout.count("Image -> Prototypes PASS") != 2:
            raise AssertionError((result.stdout, result.stderr))
        print(result.stdout, end="")
        if evidence:
            evidence.mkdir(parents=True, exist_ok=True)
            (evidence / "img_f4_c_experiment.log").write_text(result.stdout, encoding="utf-8")
            for name in ("manifest.sha256", "png_corpus.sha256"):
                (evidence / f"img_f4_{name}").write_bytes((directory / name).read_bytes())
        print(f"IMG-F4 transport/integration PASS: PNG=20 pixel_comparisons={checks} "
              "invalid-resolution=2 corrupted-CRC=2 prototypes=2")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--library", type=pathlib.Path, required=True)
    ap.add_argument("--binary", type=pathlib.Path, required=True)
    ap.add_argument("--evidence-dir", type=pathlib.Path)
    args = ap.parse_args()
    check(args.library, args.binary, args.evidence_dir)
