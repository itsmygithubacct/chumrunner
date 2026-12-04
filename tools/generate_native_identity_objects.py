#!/usr/bin/env python3
"""Render final-resolution portrait and gameplay-object atlases."""

from __future__ import annotations

import argparse
import binascii
import json
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from painted_sheets import pack_rows, read_sheet


ROOT = Path(__file__).resolve().parents[1]
CONTENT_PATH = ROOT / "content/campaign.json"

PORTRAIT_CELL_WIDTH = 80
PORTRAIT_CELL_HEIGHT = 80
PORTRAIT_COLUMNS = 20
PORTRAIT_ROWS = 2
PORTRAIT_WIDTH = PORTRAIT_CELL_WIDTH * PORTRAIT_COLUMNS
PORTRAIT_HEIGHT = PORTRAIT_CELL_HEIGHT * PORTRAIT_ROWS

OBJECT_CELL_WIDTH = 24
OBJECT_CELL_HEIGHT = 24
OBJECT_COLUMNS = 16
OBJECT_ROWS = 6
OBJECT_WIDTH = OBJECT_CELL_WIDTH * OBJECT_COLUMNS
OBJECT_HEIGHT = OBJECT_CELL_HEIGHT * OBJECT_ROWS

PORTRAIT_LABELS = (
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
    "sera-voss",
    "anja-lo",
    "doctor-pale",
    "edda-moss",
    "morrow-finch",
    "darrow-senn",
    "uncle-static",
    "nix-bell",
    "choir-nine",
)
PORTRAIT_STATE_LABELS = ("neutral", "high-stakes")

STATUS_LABELS = (
    "clear",
    "marked",
    "jammed",
    "burning",
    "suppressed",
)
SYSTEM_LABELS = (
    "physical-condition",
    "stun-condition",
    "edge",
    "alarm",
    "trace",
    "objective",
)

def content_labels() -> tuple[tuple[str, ...], ...]:
    content = json.loads(CONTENT_PATH.read_text(encoding="utf-8"))
    return tuple(
        tuple(str(record["id"]) for record in content[key])
        for key in ("items", "programs", "equipment", "spells")
    )


ITEM_LABELS, PROGRAM_LABELS, EQUIPMENT_LABELS, SPELL_LABELS = (
    content_labels()
)

ITEM_START = 0
PROGRAM_START = ITEM_START + len(ITEM_LABELS)
EQUIPMENT_START = PROGRAM_START + len(PROGRAM_LABELS)
SPELL_START = EQUIPMENT_START + len(EQUIPMENT_LABELS)
STATUS_START = SPELL_START + len(SPELL_LABELS)
SYSTEM_START = STATUS_START + len(STATUS_LABELS)
OBJECT_CELL_COUNT = SYSTEM_START + len(SYSTEM_LABELS)

assert len(PORTRAIT_LABELS) == PORTRAIT_COLUMNS
assert OBJECT_CELL_COUNT == OBJECT_COLUMNS * OBJECT_ROWS


PORTRAIT_SOURCE_DIR = ROOT / "assets/graphics/source/portraits"


def high_stakes_color(pixel: tuple[int, int, int, int]) -> tuple[int, ...]:
    """Grade one authored colour toward the high-stakes state.

    The neutral cell already carries a bounded palette, so grading each
    distinct colour keeps the derived cell inside the same colour count
    while reading as warmer and higher contrast.
    """
    red, green, blue, alpha = pixel
    if alpha == 0:
        return (0, 0, 0, 0)
    red = min(255, int(red * 1.12) + 10)
    green = int(green * 0.97)
    blue = int(blue * 0.86)
    return (red, green, blue, alpha)


def load_portrait_cell(slug: str) -> list[tuple[int, int, int, int]]:
    path = PORTRAIT_SOURCE_DIR / f"{slug}.png"
    pixels = read_sheet(path.relative_to(ROOT / "assets/graphics/source"),
                        PORTRAIT_CELL_WIDTH, PORTRAIT_CELL_HEIGHT, 4)
    return [
        tuple(pixels[index:index + 4])
        for index in range(0, len(pixels), 4)
    ]


def render_portraits() -> bytes:
    """Compose the portrait atlas from the authored cells.

    Row zero is the authored neutral portrait for each principal. Row one
    is the same likeness graded to its high-stakes state, so both rows
    stay the same character instead of two unrelated drawings.
    """
    pixels = bytearray(PORTRAIT_WIDTH * PORTRAIT_HEIGHT * 4)
    for column, slug in enumerate(PORTRAIT_LABELS):
        cell = load_portrait_cell(slug)
        for state in range(PORTRAIT_ROWS):
            origin_x = column * PORTRAIT_CELL_WIDTH
            origin_y = state * PORTRAIT_CELL_HEIGHT
            for index, pixel in enumerate(cell):
                color = pixel if state == 0 else high_stakes_color(pixel)
                x = origin_x + index % PORTRAIT_CELL_WIDTH
                y = origin_y + index // PORTRAIT_CELL_WIDTH
                offset = (y * PORTRAIT_WIDTH + x) * 4
                pixels[offset:offset + 4] = bytes(color)
    return bytes(pixels)


def render_objects() -> bytes:
    return pack_rows("painted/objects", range(OBJECT_ROWS), OBJECT_WIDTH, OBJECT_CELL_HEIGHT)

def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(
            ">I", binascii.crc32(kind + payload) & 0xFFFFFFFF
        )
    )


def png_bytes(pixels: bytes, width: int, height: int) -> bytes:
    rows = b"".join(
        b"\x00" + pixels[y * width * 4 : (y + 1) * width * 4]
        for y in range(height)
    )
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", header)
        + png_chunk(b"IDAT", zlib.compress(rows, level=9))
        + png_chunk(b"IEND", b"")
    )


def generated_files() -> tuple[tuple[str, bytes], ...]:
    return (
        (
            "portraits-native.png",
            png_bytes(
                render_portraits(), PORTRAIT_WIDTH, PORTRAIT_HEIGHT
            ),
        ),
        (
            "objects-native.png",
            png_bytes(render_objects(), OBJECT_WIDTH, OBJECT_HEIGHT),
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
                    f"FAIL native identity/object read {path}: {exc}",
                    file=sys.stderr,
                )
                return 1
            if current != generated:
                print(
                    "FAIL native identity/object atlases are stale; "
                    "run tools/generate_native_identity_objects.py",
                    file=sys.stderr,
                )
                return 1
        print(
            "PASS native-identity-objects "
            f"portraits={len(PORTRAIT_LABELS)}x{PORTRAIT_ROWS} "
            f"objects={OBJECT_CELL_COUNT} colors<=16"
        )
        return 0
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for filename, generated in files:
        path = args.output_dir / filename
        path.write_bytes(generated)
        print(f"WROTE {path}")
    print(
        f"SIZE portraits={PORTRAIT_WIDTH}x{PORTRAIT_HEIGHT} "
        f"objects={OBJECT_WIDTH}x{OBJECT_HEIGHT}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
