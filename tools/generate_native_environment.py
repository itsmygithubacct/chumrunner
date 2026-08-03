#!/usr/bin/env python3
"""Render Chumrunner's final-resolution eight-district environment atlas."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib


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

LADDER = (0x00, 0x24, 0x49, 0x6D, 0x92, 0xB6, 0xDB, 0xFF)


def q(rgb: tuple[int, int, int]) -> tuple[int, int, int]:
    """Snap an RGB triple to the nearest Genesis VDP ladder entries."""
    assert len(rgb) == 3
    assert all(isinstance(channel, int) and 0 <= channel <= 0xFF
               for channel in rgb)

    def nearest(channel: int) -> int:
        return min(LADDER, key=lambda step: (abs(step - channel), step))

    return (nearest(rgb[0]), nearest(rgb[1]), nearest(rgb[2]))


BLACK = q((0x00, 0x00, 0x00))
CABINET = q((0x24, 0x24, 0x24))
AMBER = q((0xDB, 0x92, 0x24))

# Values marked with an asterisk in the brief deliberately pass through q().
PALETTES = (
    {
        "base": q((0x24, 0x24, 0x30)),
        "base_dark": q((0x00, 0x00, 0x00)),
        "slab": q((0x49, 0x49, 0x52)),
        "slab_light": q((0x6D, 0x6D, 0x6D)),
        "wall_face": q((0x49, 0x49, 0x36)),
        "wall_dark": q((0x24, 0x24, 0x24)),
        "mortar": q((0x00, 0x00, 0x00)),
        "accent": q((0x24, 0x92, 0x92)),
        "accent_bright": q((0x49, 0xDB, 0xDB)),
        "amber": AMBER,
    },
    {
        "base": q((0x24, 0x24, 0x2C)),
        "base_dark": q((0x00, 0x00, 0x24)),
        "slab": q((0x49, 0x49, 0x58)),
        "slab_light": q((0x6D, 0x6D, 0x92)),
        "wall_face": q((0x49, 0x49, 0x6D)),
        "wall_dark": q((0x24, 0x24, 0x49)),
        "mortar": q((0x00, 0x00, 0x00)),
        "accent": q((0x24, 0xB6, 0xDB)),
        "accent_bright": q((0x6D, 0xDB, 0xFF)),
        "amber": AMBER,
    },
    {
        "base": q((0x24, 0x24, 0x24)),
        "base_dark": q((0x00, 0x00, 0x00)),
        "slab": q((0x49, 0x49, 0x49)),
        "slab_light": q((0x6D, 0x6D, 0x6D)),
        "wall_face": q((0x49, 0x6D, 0x6D)),
        "wall_dark": q((0x24, 0x49, 0x49)),
        "mortar": q((0x00, 0x24, 0x24)),
        "accent": q((0x49, 0xDB, 0x92)),
        "accent_bright": q((0x92, 0xFF, 0xB6)),
        "amber": AMBER,
    },
    {
        "base": q((0x24, 0x1F, 0x24)),
        "base_dark": q((0x00, 0x00, 0x00)),
        "slab": q((0x49, 0x42, 0x49)),
        "slab_light": q((0x6D, 0x49, 0x6D)),
        "wall_face": q((0x6D, 0x49, 0x49)),
        "wall_dark": q((0x49, 0x24, 0x24)),
        "mortar": q((0x24, 0x00, 0x00)),
        "accent": q((0xB6, 0x49, 0xDB)),
        "accent_bright": q((0xDB, 0x92, 0xFF)),
        "amber": AMBER,
    },
    {
        "base": q((0x24, 0x24, 0x00)),
        "base_dark": q((0x00, 0x00, 0x00)),
        "slab": q((0x49, 0x49, 0x24)),
        "slab_light": q((0x6D, 0x6D, 0x49)),
        "wall_face": q((0x49, 0x6D, 0x24)),
        "wall_dark": q((0x24, 0x49, 0x00)),
        "mortar": q((0x00, 0x24, 0x00)),
        "accent": q((0x92, 0xDB, 0x24)),
        "accent_bright": q((0xB6, 0xFF, 0x49)),
        "amber": AMBER,
    },
    {
        "base": q((0x24, 0x24, 0x24)),
        "base_dark": q((0x00, 0x00, 0x00)),
        "slab": q((0x49, 0x42, 0x42)),
        "slab_light": q((0x6D, 0x49, 0x49)),
        "wall_face": q((0x6D, 0x24, 0x24)),
        "wall_dark": q((0x49, 0x24, 0x00)),
        "mortar": q((0x24, 0x00, 0x00)),
        "accent": q((0xDB, 0x6D, 0x24)),
        "accent_bright": q((0xFF, 0x92, 0x49)),
        "amber": AMBER,
    },
    {
        "base": q((0x24, 0x24, 0x49)),
        "base_dark": q((0x00, 0x00, 0x24)),
        "slab": q((0x49, 0x49, 0x49)),
        "slab_light": q((0x6D, 0x6D, 0x92)),
        "wall_face": q((0x49, 0x49, 0x6D)),
        "wall_dark": q((0x24, 0x24, 0x49)),
        "mortar": q((0x00, 0x00, 0x24)),
        "accent": q((0xB6, 0x92, 0xDB)),
        "accent_bright": q((0xDB, 0xB6, 0xFF)),
        "amber": AMBER,
    },
    {
        "base": q((0x00, 0x24, 0x24)),
        "base_dark": q((0x00, 0x00, 0x00)),
        "slab": q((0x24, 0x49, 0x49)),
        "slab_light": q((0x49, 0x6D, 0x6D)),
        "wall_face": q((0x24, 0x6D, 0x92)),
        "wall_dark": q((0x00, 0x49, 0x6D)),
        "mortar": q((0x00, 0x24, 0x49)),
        "accent": q((0x6D, 0xDB, 0xFF)),
        "accent_bright": q((0xB6, 0xFF, 0xFF)),
        "amber": AMBER,
    },
)

FRONTAGES = (
    "brick", "panel", "panel", "brick",
    "brick", "brick", "panel", "panel",
)

ASPHALT_PATCHES = (
    (1, 1, 15, 12),
    (17, 1, 14, 12),
    (7, 14, 18, 3),
    (1, 21, 15, 10),
    (17, 21, 14, 10),
)

CRACKS = (
    ((3, 7), (7, 9), (9, 14), (14, 16), (13, 21)),
    ((22, 3), (20, 8), (24, 11), (21, 16), (25, 20), (23, 27)),
    ((5, 25), (8, 21), (7, 17), (12, 13), (11, 8)),
    ((27, 7), (22, 9), (20, 13), (16, 12), (13, 17), (8, 18)),
    ((4, 5), (8, 8), (7, 12), (12, 15), (11, 20), (15, 24)),
    ((24, 26), (21, 22), (22, 18), (18, 15), (19, 10), (15, 7)),
    ((6, 10), (11, 11), (13, 8), (17, 10), (20, 6)),
    ((26, 23), (22, 20), (23, 16), (19, 13), (20, 9), (16, 6)),
)

CHIPS = (
    (25, 5), (4, 25), (24, 24), (5, 5),
    (25, 26), (4, 4), (26, 12), (3, 17),
)

POOL_SPANS = (
    (4, 13, 20),
    (5, 9, 24),
    (6, 7, 26),
    (7, 5, 28),
    (8, 4, 29),
    (9, 3, 29),
    (10, 3, 30),
    (11, 2, 29),
    (12, 2, 30),
    (13, 3, 29),
    (14, 2, 29),
    (15, 3, 30),
    (16, 2, 30),
    (17, 3, 29),
    (18, 2, 29),
    (19, 3, 30),
    (20, 3, 29),
    (21, 4, 29),
    (22, 4, 28),
    (23, 5, 28),
    (24, 5, 27),
    (25, 6, 27),
    (26, 8, 25),
    (27, 11, 23),
)


class Canvas:
    def __init__(self) -> None:
        self.pixels = bytearray(WIDTH * HEIGHT * 3)

    def pixel(self, x: int, y: int, color: tuple[int, int, int]) -> None:
        if x < 0 or y < 0 or x >= WIDTH or y >= HEIGHT:
            return
        assert all(channel in LADDER for channel in color)
        offset = (y * WIDTH + x) * 3
        self.pixels[offset:offset + 3] = bytes(color)

    def rect(
        self,
        x: int,
        y: int,
        width: int,
        height: int,
        color: tuple[int, int, int],
    ) -> None:
        for py in range(y, y + height):
            for px in range(x, x + width):
                self.pixel(px, py, color)

    def line(
        self,
        x0: int,
        y0: int,
        x1: int,
        y1: int,
        color: tuple[int, int, int],
    ) -> None:
        dx = abs(x1 - x0)
        sx = 1 if x0 < x1 else -1
        dy = -abs(y1 - y0)
        sy = 1 if y0 < y1 else -1
        error = dx + dy
        while True:
            self.pixel(x0, y0, color)
            if x0 == x1 and y0 == y1:
                return
            doubled = error * 2
            if doubled >= dy:
                error += dy
                x0 += sx
            if doubled <= dx:
                error += dx
                y0 += sy


class Tile:
    def __init__(self, canvas: Canvas, column: int, row: int) -> None:
        self.canvas = canvas
        self.left = column * CELL
        self.top = row * CELL

    def pixel(self, x: int, y: int, color: tuple[int, int, int]) -> None:
        self.canvas.pixel(self.left + x, self.top + y, color)

    def rect(
        self,
        x: int,
        y: int,
        width: int,
        height: int,
        color: tuple[int, int, int],
    ) -> None:
        self.canvas.rect(self.left + x, self.top + y, width, height, color)

    def line(
        self,
        x0: int,
        y0: int,
        x1: int,
        y1: int,
        color: tuple[int, int, int],
    ) -> None:
        self.canvas.line(
            self.left + x0,
            self.top + y0,
            self.left + x1,
            self.top + y1,
            color,
        )


def checker_rect(
    tile: Tile,
    x: int,
    y: int,
    width: int,
    height: int,
    first: tuple[int, int, int],
    second: tuple[int, int, int],
) -> None:
    """Fill a rectangle with a hard-edged 2x2 Genesis checker."""
    for py in range(y, y + height):
        for px in range(x, x + width):
            color = first if ((px // 2 + py // 2) & 1) == 0 else second
            tile.pixel(px, py, color)


def polyline(
    tile: Tile,
    points: tuple[tuple[int, int], ...],
    color: tuple[int, int, int],
) -> None:
    for start, end in zip(points, points[1:]):
        tile.line(start[0], start[1], end[0], end[1], color)


def darkest_accent(
    palette: dict[str, tuple[int, int, int]],
) -> tuple[int, int, int]:
    """Reduce an accent to a grime-range hue without leaving the ladder."""
    dark = tuple(
        LADDER[min(2, max(0, LADDER.index(channel) - 4))]
        for channel in palette["accent"]
    )
    if dark == BLACK:
        return q((0x00, 0x24, 0x24))
    return q((dark[0], dark[1], dark[2]))


def asphalt(tile: Tile, palette: dict[str, tuple[int, int, int]]) -> None:
    """Paint quiet asphalt with roughly 35 percent dark checker pixels."""
    tile.rect(0, 0, CELL, CELL, palette["base"])
    for x, y, width, height in ASPHALT_PATCHES:
        checker_rect(
            tile, x, y, width, height,
            palette["base"], palette["base_dark"],
        )


def floor_primary(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    asphalt(tile, palette)
    polyline(tile, CRACKS[row], BLACK)
    chip_x, chip_y = CHIPS[row]
    tile.rect(chip_x, chip_y, 2, 2, palette["slab_light"])


def floor_feature(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    tile.rect(0, 0, CELL, CELL, palette["slab"])
    tile.line(0, 15, 31, 15, BLACK)
    tile.line(15, 0, 15, 31, BLACK)

    for x, y, width, height in (
        (2, 2, 3, 2),
        (27, 3, 3, 2),
        (3, 27, 2, 3),
        (27, 27, 3, 2),
    ):
        tile.rect(x, y, width, height, palette["slab_light"])

    # A compact ribbed utility grate occupies the lower-right slab quadrant.
    tile.rect(21, 21, 8, 8, BLACK)
    tile.rect(22, 22, 6, 6, darkest_accent(palette))
    for y in (23, 25, 27):
        tile.line(22, y, 27, y, BLACK)
    tile.pixel(22, 22, palette["slab_light"])
    tile.pixel(27, 22, palette["slab_light"])


def wall_material(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    """Paint the district's uninterrupted brick or metal construction."""
    tile.rect(0, 0, CELL, CELL, palette["wall_face"])
    if FRONTAGES[row] == "brick":
        for y in range(3, CELL, 4):
            tile.line(0, y, 31, y, palette["mortar"])
        for course, y in enumerate(range(0, CELL, 4)):
            first_joint = 7 if (course & 1) == 0 else 3
            for x in range(first_joint, CELL, 8):
                tile.rect(x, y, 1, min(3, CELL - y), palette["mortar"])
        return

    for y in range(5, CELL, 6):
        tile.line(0, y, 31, y, palette["wall_dark"])
    for course, y in enumerate(range(0, 30, 6)):
        if (course + row) & 1:
            continue
        x = 3 + ((row * 5 + course * 7) % 24)
        tile.rect(x, y + 2, 2, 1, palette["slab_light"])


def frontage(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    wall_material(tile, palette, row)
    tile.rect(10, 12, 12, 8, BLACK)
    tile.rect(11, 13, 10, 2, palette["accent"])
    tile.rect(11, 15, 10, 2, BLACK)
    tile.rect(11, 17, 10, 2, palette["accent"])


def terminal(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    asphalt(tile, palette)

    # The outer 20x26 cabinet is itself the required one-pixel black outline.
    tile.rect(6, 3, 20, 26, BLACK)
    tile.rect(7, 4, 18, 24, CABINET)

    tile.rect(10, 6, 12, 8, BLACK)
    tile.rect(11, 7, 10, 6, palette["accent_bright"])
    tile.line(11, 9, 20, 9, palette["accent"])
    tile.line(11, 11, 20, 11, palette["accent"])

    tile.pixel(11, 17, palette["amber"])
    tile.pixel(14, 17, palette["accent"])
    tile.rect(10, 21, 12, 3, BLACK)
    tile.line(11, 22, 20, 22, palette["wall_dark"])
    tile.rect(7, 29, 18, 2, BLACK)


def drum(
    tile: Tile,
    x: int,
    y: int,
    palette: dict[str, tuple[int, int, int]],
) -> None:
    outer_spans = (
        (3, 4), (1, 8), (0, 10), (0, 10), (0, 10),
        (0, 10), (0, 10), (0, 10), (1, 8), (3, 4),
    )
    inner_spans = (
        (3, 4), (2, 6), (1, 8), (1, 8),
        (1, 8), (1, 8), (2, 6), (3, 4),
    )
    for dy, (start, width) in enumerate(outer_spans):
        tile.rect(x + start, y + dy, width, 1, BLACK)
    for dy, (start, width) in enumerate(inner_spans, start=1):
        tile.rect(x + start, y + dy, width, 1, palette["slab"])

    tile.rect(x + 2, y + 4, 6, 2, palette["accent"])
    for px, py in ((x + 3, y + 2), (x + 2, y + 3), (x + 2, y + 4)):
        tile.pixel(px, py, palette["slab_light"])


def cover(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    asphalt(tile, palette)
    drum(tile, 6, 11, palette)
    drum(tile, 17, 11, palette)


def hazard(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    tile.rect(0, 0, CELL, CELL, palette["base"])
    pool_color = darkest_accent(palette)
    for index, (y, start, end) in enumerate(POOL_SPANS):
        tile.rect(start, y, end - start + 1, 1, BLACK)
        if index in (0, len(POOL_SPANS) - 1):
            continue
        for x in range(start + 1, end):
            if ((x // 2 + y // 2) & 1) == 0:
                tile.pixel(x, y, pool_color)

    polyline(tile, ((13, 4), (10, 5), (7, 6), (5, 8), (3, 11)),
             palette["accent"])
    for x, y in ((13, 10), (22, 12), (10, 18), (20, 23)):
        tile.pixel(x, y, palette["accent_bright"])


def wall(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    wall_material(tile, palette, row)
    tile.line(0, 31, 31, 31, BLACK)


def door(
    tile: Tile,
    palette: dict[str, tuple[int, int, int]],
    row: int,
) -> None:
    wall_material(tile, palette, row)

    # One-pixel outer outline, two-pixel metal frame, then a 16x24 opening.
    tile.rect(5, 2, 22, 30, BLACK)
    tile.rect(6, 3, 20, 28, palette["wall_face"])
    tile.rect(8, 5, 16, 24, BLACK)
    checker_rect(
        tile, 9, 17, 14, 11,
        palette["base"], palette["base_dark"],
    )

    tile.pixel(24, 12, palette["amber"])
    tile.pixel(24, 13, palette["amber"])
    tile.line(7, 29, 24, 29, BLACK)


def cell_colors(canvas: Canvas, column: int, row: int) -> set[bytes]:
    colors = set()
    for y in range(row * CELL, (row + 1) * CELL):
        for x in range(column * CELL, (column + 1) * CELL):
            offset = (y * WIDTH + x) * 3
            colors.add(bytes(canvas.pixels[offset:offset + 3]))
    return colors


def render() -> bytes:
    """Compose all 64 district cells from deterministic pixel painters."""
    canvas = Canvas()
    painters = (
        floor_primary,
        floor_feature,
        frontage,
        terminal,
        cover,
        hazard,
        wall,
        door,
    )
    for row, palette in enumerate(PALETTES):
        for column, painter in enumerate(painters):
            painter(Tile(canvas, column, row), palette, row)
            colors = cell_colors(canvas, column, row)
            label = f"{DISTRICTS[row]}-{COLUMN_LABELS[column]}"
            if len(colors) < 2:
                raise SystemExit(f"{label} must contain at least two colors")
            if len(colors) > MAX_COLORS_PER_CELL:
                raise SystemExit(
                    f"{label} exceeds the "
                    f"{MAX_COLORS_PER_CELL}-color limit"
                )
    return bytes(canvas.pixels)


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
