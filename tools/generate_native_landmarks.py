#!/usr/bin/env python3
"""Render Chumrunner's final-resolution area landmark atlas."""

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
COLUMNS = 8
ROWS = 7
WIDTH = CELL * COLUMNS
HEIGHT = CELL * ROWS

AREA_LABELS = (
    "null-market",
    "azure-transit",
    "kestrel-lab",
    "brine-ward",
    "sump-gardens",
    "cinder-steps",
    "pale-quarter",
    "glassbank",
    "mara-back-room",
    "kestrel-quarantine",
    "mercy-protocol-ward",
    "purl-exchange",
    "ro-ferry-office",
    "rook-ready-room",
    "static-signal-booth",
    "razor-counterroom",
    "pale-clinic",
    "nine-deck-workshop",
    "nix-dispatch",
    "sorrel-ferry-office",
    "edda-coop-hall",
    "aven-listening-room",
    "finch-contract-office",
    "tess-armory",
    "anja-research-suite",
    "ibis-archive",
    "jori-clinic",
    "voss-liaison-office",
    "noma-augmentation-clinic",
    "sol-quay-terminal",
)

EXTERIOR_LABELS = (
    "azure-platform-clock",
    "azure-suspended-gate",
    "kestrel-bio-vat",
    "kestrel-scrubber-crane",
    "brine-ward-mast",
    "brine-condenser-bridge",
    "sump-pump-shrine",
    "sump-hydroponic-rack",
    "cinder-curfew-tower",
    "cinder-ash-brazier",
    "pale-memorial-arch",
    "pale-triage-stair",
    "glassbank-vault-crown",
    "glassbank-prism-bridge",
)

RESIDENT_LABELS = (
    "null-market-courier",
    "azure-platform-porter",
    "kestrel-lab-technician",
    "brine-ward-painter",
    "sump-gardens-tender",
    "cinder-steps-smith",
    "pale-quarter-medic",
    "glassbank-security-clerk",
)

STORY_LABELS = (
    "cable-and-crates",
    "signal-and-parcels",
    "service-counter",
    "foreground-railing",
)

CELL_LABELS = (
    AREA_LABELS + EXTERIOR_LABELS + RESIDENT_LABELS + STORY_LABELS
)
assert len(CELL_LABELS) == COLUMNS * ROWS


def render() -> bytes:
    return pack_rows("painted/landmarks", range(ROWS), WIDTH, CELL)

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
        raise ValueError("native landmark pixel count differs")
    colors = set(
        zip(
            pixels[0::4],
            pixels[1::4],
            pixels[2::4],
            pixels[3::4],
        )
    )
    if len(colors) > 16:
        raise ValueError("native landmark palette exceeds 16 colors")
    if {color[3] for color in colors} != {0, 255}:
        raise ValueError("native landmark alpha values differ")
    cells = atlas_cells(pixels)
    if len(cells) != len(CELL_LABELS):
        raise ValueError("native landmark cell count differs")
    if len(cells) != len(set(cells)):
        raise ValueError("native landmark cells are not byte-unique")
    if not all(
        any(cell[index] != 0 for index in range(3, len(cell), 4))
        for cell in cells
    ):
        raise ValueError("native landmark atlas has an empty cell")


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
        default=Path("assets/graphics/atlases/landmarks-native.png"),
    )
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    pixels = render()
    try:
        validate_pixels(pixels)
    except ValueError as exc:
        print(f"FAIL native landmark validation: {exc}", file=sys.stderr)
        return 1
    generated = png_bytes(pixels)
    if args.check:
        try:
            current = args.output.read_bytes()
        except OSError as exc:
            print(f"FAIL native landmark read: {exc}", file=sys.stderr)
            return 1
        if current != generated:
            print(
                "FAIL native landmark atlas is stale; "
                "run tools/generate_native_landmarks.py",
                file=sys.stderr,
            )
            return 1
        print(
            f"PASS native-landmarks size={WIDTH}x{HEIGHT} "
            f"cells={COLUMNS}x{ROWS} areas={len(AREA_LABELS)} "
            f"exterior={len(EXTERIOR_LABELS)} "
            f"residents={len(RESIDENT_LABELS)} "
            f"stories={len(STORY_LABELS)} colors<=16"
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
