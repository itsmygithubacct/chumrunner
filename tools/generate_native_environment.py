#!/usr/bin/env python3
"""Render Chumrunner's final-resolution eight-district environment atlas."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from painted_sheets import pack_rows


CELL = 32
COLUMNS = 8
ROWS = 8
WIDTH = CELL * COLUMNS
HEIGHT = CELL * ROWS
MAX_COLORS_PER_CELL = 20

DISTRICTS = (
    "null-market",
    "azure-transit",
    "kestrel-lab",
    "brine-ward",
    "sump-gardens",
    "cinder-steps",
    "pale-quarter",
    "glassbank",
)

COLUMN_LABELS = (
    "floor-primary",
    "floor-feature",
    "frontage",
    "terminal",
    "cover",
    "hazard",
    "wall",
    "door",
)


def render() -> bytes:
    return pack_rows("painted/district", DISTRICTS, WIDTH, CELL, 3)

def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(">I", binascii.crc32(kind + payload) & 0xFFFFFFFF)
    )


def png_bytes(pixels: bytes) -> bytes:
    rows = b"".join(
        b"\x00" + pixels[y * WIDTH * 3 : (y + 1) * WIDTH * 3]
        for y in range(HEIGHT)
    )
    header = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 2, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", header)
        + png_chunk(b"IDAT", zlib.compress(rows, level=9))
        + png_chunk(b"IEND", b"")
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("assets/graphics/atlases/null-market-native.png"),
    )
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    generated = png_bytes(render())
    if args.check:
        try:
            current = args.output.read_bytes()
        except OSError as exc:
            print(f"FAIL native environment read: {exc}", file=sys.stderr)
            return 1
        if current != generated:
            print(
                "FAIL native environment atlas is stale; "
                "run tools/generate_native_environment.py",
                file=sys.stderr,
            )
            return 1
        print(
            f"PASS native-environment size={WIDTH}x{HEIGHT} "
            f"cells={COLUMNS}x{ROWS} districts={len(DISTRICTS)} "
            f"colors-per-cell<={MAX_COLORS_PER_CELL}"
        )
        return 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(generated)
    print(
        f"WROTE {args.output} size={WIDTH}x{HEIGHT} "
        f"cells={COLUMNS}x{ROWS}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
