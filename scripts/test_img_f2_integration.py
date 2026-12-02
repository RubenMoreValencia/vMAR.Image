#!/usr/bin/env python3
"""Verify end-to-end Prototypes learner and provenance leakage gates."""
from __future__ import annotations

import argparse
import pathlib
import subprocess
import tempfile

from generate_img_f2_fixtures import generate


def call(binary: pathlib.Path, csv: pathlib.Path, root: pathlib.Path,
         representation: str = "color_resumen") -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(binary), str(csv), str(root), representation],
        capture_output=True, text=True, check=False,
    )


def main(binary: pathlib.Path) -> None:
    with tempfile.TemporaryDirectory(prefix="vmar_img_f2_qa_") as d:
        root = pathlib.Path(d)
        generate(root)
        manifest = root / "manifest.csv"
        original = manifest.read_text(encoding="utf-8")
        for rep in ("pixeles", "color_resumen", "espacial_resumen",
                    "pixeles_color_resumen", "mixta"):
            result = call(binary, manifest, root, rep)
            if result.returncode or "IMG-F2 PASS" not in result.stdout:
                raise AssertionError((rep, result.stdout, result.stderr))
            print(result.stdout, end="")
            if rep == "color_resumen" and "accuracy=1 macro_f1=1" not in result.stdout:
                raise AssertionError("held-out color metrics differ from expected")
        rows = original.splitlines()
        mutations = {
            "duplicate-id": rows[:-1] + [rows[1]],
            "origin-leakage": rows[:-1] + [rows[-1].replace("bright_test_origin", "bright_a_origin")],
            "unseen-class": rows[:-1] + [rows[-1].replace(",20,", ",99,")],
            "missing-png": rows[:-1] + [rows[-1].replace("bright_test.png", "no-such-file.png")],
        }
        for name, lines in mutations.items():
            manifest.write_text("\n".join(lines) + "\n", encoding="utf-8")
            result = call(binary, manifest, root)
            if result.returncode == 0 or "IMG-F2 experiment FAIL" not in result.stderr:
                raise AssertionError((name, result.stdout, result.stderr))
            print(f"IMG-F2 rejection {name} PASS")
    print("IMG-F2 integration PASS: representations=5, negative gates=4")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=pathlib.Path, required=True)
    main(parser.parse_args().binary.resolve())
