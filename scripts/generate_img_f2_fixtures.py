#!/usr/bin/env python3
"""Small deterministic PNG+CSV QA corpus; no modeling or external engines."""
from __future__ import annotations

import argparse
import hashlib
import pathlib
import struct
import zlib


def chunk(kind: bytes, payload: bytes) -> bytes:
    checksum = zlib.crc32(kind + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", checksum)


def make_png(gray: int, filter_no: int) -> bytes:
    # RGB8 non-interlaced. Validate all five PNG scanline filters.
    rows = []
    previous = bytes(32 * 3)
    for y in range(32):
        unfiltered = bytes([gray] * 32 * 3)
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
        rows.append(bytes([filter_no]) + bytes(filtered))
        previous = unfiltered
    ihdr = struct.pack(">IIBBBBB", 32, 32, 8, 2, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) +
        chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b"")
    )


def generate(destination: pathlib.Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    records = [
        ("dark_a", "train", 10, 18),
        ("bright_a", "train", 20, 220),
        ("dark_b", "train", 10, 34),
        ("bright_b", "train", 20, 236),
        ("dark_cal", "cal", 10, 25),
        ("bright_cal", "cal", 20, 228),
        ("dark_test", "test", 10, 27),
        ("bright_test", "test", 20, 225),
    ]
    lines = ["sample_id,origin_id,split,class_id,png_path"]
    for i, (name, split, label, gray) in enumerate(records):
        path = destination / f"{name}.png"
        path.write_bytes(make_png(gray, i % 5))
        lines.append(f"{name},{name}_origin,{split},{label},{name}.png")
    manifest = destination / "manifest.csv"
    manifest.write_text("\n".join(lines) + "\n", encoding="utf-8")
    sha = hashlib.sha256(manifest.read_bytes()).hexdigest()
    (destination / "manifest.sha256").write_text(f"{sha}  manifest.csv\n", encoding="ascii")
    print(f"IMG-F2 deterministic fixtures PASS: PNG=8 SHA256(manifest)={sha}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=pathlib.Path, required=True)
    generate(parser.parse_args().output)
