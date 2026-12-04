#!/usr/bin/env python3
"""Render Chumrunner's final-resolution mission-site landmark atlas."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from painted_sheets import pack_rows


CELL = 64
COLUMNS = 6
ROWS = 6
WIDTH = CELL * COLUMNS
HEIGHT = CELL * ROWS

MISSION_IDS = (
    "glass-ledger",
    "ghost-carriage",
    "mercy-protocol",
    "dead-letters-live-wires",
    "sump-votes-at-midnight",
    "knife-with-a-receipt",
    "the-last-good-order",
    "no-such-passenger",
    "the-things-we-repair",
    "choir-of-locks",
    "all-our-names",
    "chumrunner",
)

SITE_IDS = (
    "kestrel-ledger-annex",
    "azure-ghost-carriage",
    "mercy-protocol-site",
    "relay-six-switchyard",
    "sump-assembly-reservoir",
    "cinder-escrow-house",
    "pale-gatehouse-block",
    "azure-detention-loop",
    "brine-swarm-reservoir",
    "outer-vault-chorus-site",
    "crown-core-archive-site",
    "tideglass-core-site",
)

PARTS = ("objective", "security", "extraction")
CELL_LABELS = tuple(
    f"{mission_id}-{part}"
    for mission_id in MISSION_IDS
    for part in PARTS
)
assert len(CELL_LABELS) == COLUMNS * ROWS


def render() -> bytes:
    return pack_rows("painted/mission-sites", range(ROWS), WIDTH, CELL)

def atlas_cells(pixels: bytes) -> list[bytes]:
    cells: list[bytes] = []
    for row in range(ROWS):
        for column in range(COLUMNS):
            cells.append(
                b"".join(
                    pixels[
                        (y * WIDTH + column * CELL) * 4 :
                        (y * WIDTH + (column + 1) * CELL) * 4
                    ]
                    for y in range(row * CELL, (row + 1) * CELL)
                )
            )
    return cells


def validate_pixels(pixels: bytes) -> None:
    if len(pixels) != WIDTH * HEIGHT * 4:
        raise ValueError("native mission-site pixel count differs")
    colors = set(
        zip(
            pixels[0::4],
            pixels[1::4],
            pixels[2::4],
            pixels[3::4],
        )
    )
    if len(colors) > 16:
        raise ValueError("native mission-site palette exceeds 16 colors")
    if {color[3] for color in colors} != {0, 255}:
        raise ValueError("native mission-site alpha values differ")
    cells = atlas_cells(pixels)
    if len(cells) != len(CELL_LABELS):
        raise ValueError("native mission-site cell count differs")
    if len(cells) != len(set(cells)):
        raise ValueError("native mission-site cells are not byte-unique")
    if not all(
        any(cell[index] != 0 for index in range(3, len(cell), 4))
        for cell in cells
    ):
        raise ValueError("native mission-site atlas has an empty cell")


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(
            ">I", binascii.crc32(kind + payload) & 0xFFFFFFFF
        )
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
        default=Path(
            "assets/graphics/atlases/mission-sites-native.png"
        ),
    )
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    pixels = render()
    try:
        validate_pixels(pixels)
    except ValueError as exc:
        print(f"FAIL native mission-site validation: {exc}", file=sys.stderr)
        return 1
    generated = png_bytes(pixels)
    if args.check:
        try:
            current = args.output.read_bytes()
        except OSError as exc:
            print(f"FAIL native mission-site read: {exc}", file=sys.stderr)
            return 1
        if current != generated:
            print(
                "FAIL native mission-site atlas is stale; "
                "run tools/generate_native_mission_sites.py",
                file=sys.stderr,
            )
            return 1
        print(
            f"PASS native-mission-sites size={WIDTH}x{HEIGHT} "
            f"cells={COLUMNS}x{ROWS} missions={len(MISSION_IDS)} "
            f"parts={len(PARTS)} colors<=16"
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
