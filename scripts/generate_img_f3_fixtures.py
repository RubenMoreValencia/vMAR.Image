#!/usr/bin/env python3
"""Deterministic IMG-F3 scientific control; synthetic labels are explicit."""
from __future__ import annotations

import argparse
import hashlib
import pathlib
import struct
import zlib
from generate_img_f2_fixtures import chunk


ROWS = [
    ("train_dark_a", "train", 10, 18),
    ("train_bright_a", "train", 20, 220),
    ("train_dark_b", "train", 10, 34),
    ("train_bright_b", "train", 20, 236),
    ("cal_dark_a", "cal", 10, 25),
    ("cal_dark_b", "cal", 10, 27),
    ("cal_bright_a", "cal", 20, 227),
    ("cal_bright_b", "cal", 20, 229),
    ("test_dark", "test", 10, 26),
    ("test_bright", "test", 20, 228),
]
EXTRA = [
    ("novel_mid_a", 122), ("novel_mid_b", 130),
    ("review_dark", 31), ("review_bright", 223),
    ("review_dark2", 32),
]


def make_pattern_png(gray: int, filter_no: int) -> bytes:
    """RGB32 with meaningful per-channel/texture variation for stable MinMax.

    The previous constant-gray QA images had floating-point SD near 1e-14;
    fitting MinMax on those numerical artifacts was ill-conditioned in both
    languages. This test data intentionally varies chroma, SD and contrast.
    """
    rows: list[bytes] = []
    previous = bytes(32 * 3)

    for y in range(32):
        unfiltered = bytearray()
        for x in range(32):
            pr = (x * 7 + y * 3) % 19 - 9
            pg = (x * 5 + y * 11) % 23 - 11
            pb = (x * 13 + y * 7) % 17 - 8
            red = gray + (3 + gray // 18) * pr // 10 + gray // 64
            green = gray + (2 + gray // 21) * pg // 11 - gray // 82
            blue = gray + (4 + gray // 19) * pb // 9 + gray // 110
            unfiltered.extend(max(0, min(255, v)) for v in (red, green, blue))
        filtered = bytearray()
        for i, v in enumerate(unfiltered):
            left = unfiltered[i - 3] if i >= 3 else 0
            above = previous[i]
            corner = previous[i - 3] if i >= 3 else 0
            p = left + above - corner
            distances = (abs(p - left), abs(p - above), abs(p - corner))
            predictor = (
                0 if filter_no == 0 else
                left if filter_no == 1 else
                above if filter_no == 2 else
                (left + above) // 2 if filter_no == 3 else
                (left, above, corner)[distances.index(min(distances))]
            )
            filtered.append((v - predictor) & 255)
        rows.append(bytes([filter_no]) + filtered)
        previous = bytes(unfiltered)

    header = struct.pack(">IIBBBBB", 32, 32, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) +
            chunk(b"IEND", b""))


def generate(root: pathlib.Path) -> None:
    root.mkdir(parents=True, exist_ok=True)
    lines = ["sample_id,origin_id,split,class_id,png_path"]
    png_names: list[str] = []
    for i, (name, split, label, gray) in enumerate(ROWS):
        (root / f"{name}.png").write_bytes(make_pattern_png(gray, i % 5))
        png_names.append(f"{name}.png")
        lines.append(f"{name},{name}_source,{split},{label},{name}.png")
    for i, (name, gray) in enumerate(EXTRA):
        (root / f"{name}.png").write_bytes(make_pattern_png(gray, (i + 2) % 5))
        png_names.append(f"{name}.png")
    csv = root / "manifest.csv"
    csv.write_text("\n".join(lines) + "\n", encoding="utf-8")
    checksum = hashlib.sha256(csv.read_bytes()).hexdigest()
    (root / "manifest.sha256").write_text(f"{checksum}  manifest.csv\n", encoding="ascii")
    # The manifest alone does not certify pixel content: hash every named PNG
    # with its filename, in a fixed order, to detect visual fixture changes.
    content_hash = hashlib.sha256()
    for name in sorted(png_names):
        content_hash.update(name.encode("ascii") + b"\0")
        content_hash.update((root / name).read_bytes())
    png_checksum = content_hash.hexdigest()
    (root / "png_corpus.sha256").write_text(
        f"{png_checksum}  IMG-F3 sorted PNG name\\0content corpus\n", encoding="ascii")
    print(f"IMG-F3 fixtures PASS: base=10 known-test=2 novelty=2 reviewed=3 "
          f"manifest_SHA256={checksum} png_corpus_SHA256={png_checksum}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--output", required=True, type=pathlib.Path)
    generate(ap.parse_args().output)
