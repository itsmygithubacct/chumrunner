#!/usr/bin/env python3
"""Render Chumrunner's final-resolution Matrix architecture/actor atlas."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from painted_sheets import pack_rows


CELL_WIDTH = 48
CELL_HEIGHT = 64
COLUMNS = 8
ROWS = 7
WIDTH = CELL_WIDTH * COLUMNS
HEIGHT = CELL_HEIGHT * ROWS

ROW_LABELS = (
    "node-architecture",
    "ice-idle",
    "ice-entrance",
    "ice-attack",
    "ice-block",
    "ice-damage",
    "ice-defeated",
)
NODE_LABELS = (
    "transit",
    "entry",
    "control",
    "data",
    "exit",
    "gate",
    "utility",
    "objective",
)
ICE_LABELS = ("probe", "blocker", "attack", "suppressor", "black")
ICE_STATE_LABELS = (
    "idle", "entrance", "attack", "block", "damage", "defeated"
)
SUPPORT_LABELS = (
    ("persona-idle", "persona-action", "persona-travel"),
    ("persona-hit", "persona-shield", "portal-arrival"),
    ("program-bolt", "program-field", "trace-scan"),
    ("barrier", "block-sparks", "route-lock"),
    ("integrity-burst", "shard-field", "persona-damage"),
    ("disconnect", "objective-clear", "system-collapse"),
)


def render() -> bytes:
    return pack_rows("painted/matrix", ROW_LABELS, WIDTH, CELL_HEIGHT)

def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(">I", binascii.crc32(kind + payload) & 0xFFFFFFFF)
    )


def png_bytes(pixels: bytes) -> bytes:
    rows = b"".join(
        b"\x00" + pixels[y * WIDTH * 4 : (y + 1) * WIDTH * 4]
        for y in range(HEIGHT)
    )
    header = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 6, 0, 0, 0)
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
        default=Path("assets/graphics/atlases/matrix-native.png"),
    )
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    generated = png_bytes(render())
    if args.check:
        try:
            current = args.output.read_bytes()
        except OSError as exc:
            print(f"FAIL native Matrix read: {exc}", file=sys.stderr)
            return 1
        if current != generated:
            print(
                "FAIL native Matrix atlas is stale; "
                "run tools/generate_native_matrix.py",
                file=sys.stderr,
            )
            return 1
        print(
            f"PASS native-matrix size={WIDTH}x{HEIGHT} "
            f"cells={COLUMNS}x{ROWS} colors<=16"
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
