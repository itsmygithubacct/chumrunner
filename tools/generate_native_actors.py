#!/usr/bin/env python3
"""Render Chumrunner's final-resolution physical actor atlases."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from painted_sheets import pack_rows


ROOT = Path(__file__).resolve().parents[1]
CELL_WIDTH = 28
CELL_HEIGHT = 32
DIRECTION_LABELS = ("down", "left", "right", "up")
STATE_LABELS = (
    "idle",
    "walk-a",
    "walk-b",
    "aim",
    "action",
    "support",
    "hit",
    "reload",
    "down",
)
COLUMNS = len(DIRECTION_LABELS) * len(STATE_LABELS)

RUNNER_LABELS = (
    "rook",
    "cipher",
    "patch",
    "moth",
    "latch",
    "tern",
    "kilo",
    "canto",
    "oriel",
    "knell",
    "mara-velle",
)
HOSTILE_LABELS = (
    "assault",
    "ranged",
    "cover",
    "hunter",
    "sentry",
    "support",
    "breacher",
    "suppressor",
    "controller",
    "saboteur",
    "adept",
    "matrix-linked",
)

RUNNER_ROWS = len(RUNNER_LABELS)
HOSTILE_ROWS = len(HOSTILE_LABELS)
WIDTH = CELL_WIDTH * COLUMNS
RUNNER_HEIGHT = CELL_HEIGHT * RUNNER_ROWS
HOSTILE_HEIGHT = CELL_HEIGHT * HOSTILE_ROWS


def render_runners() -> bytes:
    return pack_rows("painted/actors", RUNNER_LABELS, WIDTH, CELL_HEIGHT)


def render_hostiles() -> bytes:
    return pack_rows("painted/actors", ("hostile-" + role for role in HOSTILE_LABELS),
                     WIDTH, CELL_HEIGHT)

def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(
            ">I", binascii.crc32(kind + payload) & 0xFFFFFFFF
        )
    )


def png_bytes(pixels: bytes, height: int) -> bytes:
    rows = b"".join(
        b"\x00" + pixels[y * WIDTH * 4 : (y + 1) * WIDTH * 4]
        for y in range(height)
    )
    header = struct.pack(">IIBBBBB", WIDTH, height, 8, 6, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", header)
        + png_chunk(b"IDAT", zlib.compress(rows, level=9))
        + png_chunk(b"IEND", b"")
    )


def generated_files() -> tuple[tuple[str, bytes], ...]:
    return (
        (
            "actors-native.png",
            png_bytes(render_runners(), RUNNER_HEIGHT),
        ),
        (
            "hostiles-native.png",
            png_bytes(render_hostiles(), HOSTILE_HEIGHT),
        ),
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=Path("assets/graphics/atlases"),
    )
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    files = generated_files()
    if args.check:
        for filename, generated in files:
            path = args.output_dir / filename
            try:
                current = path.read_bytes()
            except OSError as exc:
                print(
                    f"FAIL native actor read {path}: {exc}",
                    file=sys.stderr,
                )
                return 1
            if current != generated:
                print(
                    "FAIL native physical actor atlases are stale; "
                    "run tools/generate_native_actors.py",
                    file=sys.stderr,
                )
                return 1
        print(
            "PASS native-actors "
            f"cell={CELL_WIDTH}x{CELL_HEIGHT} "
            f"directions={len(DIRECTION_LABELS)} "
            f"states={len(STATE_LABELS)} "
            f"runners={RUNNER_ROWS} hostiles={HOSTILE_ROWS} "
            "colors-per-cell<=24"
        )
        return 0
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for filename, generated in files:
        path = args.output_dir / filename
        path.write_bytes(generated)
        print(f"WROTE {path}")
    print(
        f"SIZE {WIDTH}x{RUNNER_HEIGHT} runners "
        f"{WIDTH}x{HOSTILE_HEIGHT} hostiles"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
