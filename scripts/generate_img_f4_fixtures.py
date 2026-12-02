#!/usr/bin/env python3
"""Deterministic RGB PNG 16/128 corpus; never a claim of real-world validity."""
from __future__ import annotations

import argparse
import hashlib
import pathlib
import struct
import zlib

from generate_img_f2_fixtures import chunk


# Ten independent-origin images per resolution; train and cal never mix.
CASES = [
    ("train_red_a", "train", 10, "red", 0),
    ("train_blue_a", "train", 20, "blue", 0),
    ("train_red_b", "train", 10, "red", 1),
    ("train_blue_b", "train", 20, "blue", 1),
    ("cal_red_a", "cal", 10, "red", 2),
    ("cal_blue_a", "cal", 20, "blue", 2),
    ("cal_red_b", "cal", 10, "red", 3),
    ("cal_blue_b", "cal", 20, "blue", 3),
    ("test_red", "test", 10, "red", 4),
    ("test_blue", "test", 20, "blue", 4),
]


def rgba_rgb(side: int, kind: str, variant: int) -> bytes:
    """Three-channel image, white background and textured elliptical object."""
    if side not in (16, 32, 128):
        raise ValueError("F4/F4.2 controls are 16, 32 and 128")
    palette = {"red": (213, 54, 72), "blue": (48, 69, 218),
               "green": (38, 191, 79), "yellow": (230, 195, 46),
               "purple": (129, 58, 176)}
    base = palette[kind]
    cx = (side - 1) / 2 + ((variant % 3) - 1) * side / 32
    cy = (side - 1) / 2 + (((variant + 1) % 3) - 1) * side / 32
    rx = side * (0.29 + 0.01 * (variant % 2))
    ry = side * (0.26 + 0.01 * (variant % 3))
    output = bytearray()
    for y in range(side):
        for x in range(side):
            inside = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1
            if inside:
                noise = (x * 17 + y * 11 + variant * 7) % 19 - 9
                vals = (base[0] + noise + variant * 2,
                        base[1] + noise // 2 + variant,
                        base[2] - noise + variant)
            else:
                vals = (255, 255, 255)
            output.extend(max(0, min(255, v)) for v in vals)
    return bytes(output)


def create_png(side: int, kind: str, variant: int, filter_no: int) -> bytes:
    pixels = rgba_rgb(side, kind, variant)
    rows = []
    previous = bytes(side * 3)
    for y in range(side):
        current = pixels[y * side * 3:(y + 1) * side * 3]
        filtered = bytearray()
        for i, value in enumerate(current):
            left = current[i - 3] if i >= 3 else 0
            above = previous[i]
            corner = previous[i - 3] if i >= 3 else 0
            p = left + above - corner
            ds = (abs(p - left), abs(p - above), abs(p - corner))
            predictor = (0 if filter_no == 0 else
                         left if filter_no == 1 else
                         above if filter_no == 2 else
                         (left + above) // 2 if filter_no == 3 else
                         (left, above, corner)[ds.index(min(ds))])
            filtered.append((value - predictor) & 255)
        rows.append(bytes([filter_no]) + filtered)
        previous = current
    ihdr = struct.pack(">IIBBBBB", side, side, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) +
            chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) +
            chunk(b"IEND", b""))


def generate(root: pathlib.Path) -> tuple[str, str]:
    root.mkdir(parents=True, exist_ok=True)
    lines = ["sample_id,origin_id,side,split,class_id,png_path"]
    png_files = []
    for side in (16, 128):
        for idx, (sample, split, label, kind, variant) in enumerate(CASES):
            filename = f"img{side}_{sample}.png"
            (root / filename).write_bytes(create_png(side, kind, variant, idx % 5))
            png_files.append(filename)
            lines.append(f"{side}_{sample},{side}_{sample}_origin,{side},{split},{label},{filename}")
    manifest = root / "manifest.csv"
    manifest.write_text("\n".join(lines) + "\n", encoding="ascii")
    manifest_hash = hashlib.sha256(manifest.read_bytes()).hexdigest()
    corpus = hashlib.sha256()
    for filename in sorted(png_files):
        corpus.update(filename.encode("ascii") + b"\0")
        corpus.update((root / filename).read_bytes())
    corpus_hash = corpus.hexdigest()
    (root / "manifest.sha256").write_text(f"{manifest_hash}  manifest.csv\n", encoding="ascii")
    (root / "png_corpus.sha256").write_text(
        f"{corpus_hash}  IMG-F4 sorted PNG name\\0content corpus\n", encoding="ascii")
    print(f"IMG-F4 fixtures PASS: sizes=16,128 PNG=20 train=8 cal=8 test=4 "
          f"manifest_SHA256={manifest_hash} png_corpus_SHA256={corpus_hash}")
    return manifest_hash, corpus_hash


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=pathlib.Path, required=True)
    generate(parser.parse_args().output)
