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

# Each district deliberately stays within a compact final-resolution palette.
# Geometry, not color alone, distinguishes every row and semantic column.
PALETTES = (
    {
        "ink": (5, 10, 13), "seam": (8, 16, 20),
        "ground": (17, 29, 34), "ground_light": (24, 42, 47),
        "ground_mid": (20, 35, 40), "wall_dark": (22, 31, 34),
        "wall": (49, 63, 65), "wall_light": (91, 105, 100),
        "hazard_dark": (18, 77, 82), "hazard": (50, 190, 183),
        "accent_dark": (13, 48, 60), "accent": (42, 111, 122),
        "warm_dark": (103, 70, 31), "warm": (215, 157, 61),
    },
    {
        "ink": (5, 9, 15), "seam": (10, 20, 31),
        "ground": (22, 34, 48), "ground_light": (34, 54, 73),
        "ground_mid": (27, 44, 61), "wall_dark": (30, 43, 55),
        "wall": (65, 83, 101), "wall_light": (111, 139, 159),
        "hazard_dark": (13, 62, 91), "hazard": (54, 178, 215),
        "accent_dark": (19, 65, 91), "accent": (74, 194, 215),
        "warm_dark": (112, 76, 24), "warm": (230, 180, 70),
    },
    {
        "ink": (5, 12, 12), "seam": (12, 24, 23),
        "ground": (28, 41, 38), "ground_light": (44, 60, 54),
        "ground_mid": (34, 50, 46), "wall_dark": (35, 49, 45),
        "wall": (79, 96, 87), "wall_light": (139, 154, 141),
        "hazard_dark": (19, 67, 70), "hazard": (91, 193, 155),
        "accent_dark": (27, 80, 66), "accent": (111, 208, 168),
        "warm_dark": (109, 42, 42), "warm": (218, 91, 78),
    },
    {
        "ink": (9, 9, 13), "seam": (22, 18, 26),
        "ground": (36, 34, 39), "ground_light": (54, 49, 58),
        "ground_mid": (45, 41, 48), "wall_dark": (49, 40, 39),
        "wall": (91, 75, 65), "wall_light": (137, 111, 92),
        "hazard_dark": (22, 61, 72), "hazard": (80, 153, 172),
        "accent_dark": (71, 42, 84), "accent": (178, 109, 205),
        "warm_dark": (104, 65, 31), "warm": (207, 143, 72),
    },
    {
        "ink": (6, 11, 8), "seam": (14, 25, 17),
        "ground": (27, 43, 31), "ground_light": (43, 61, 46),
        "ground_mid": (34, 52, 38), "wall_dark": (37, 50, 37),
        "wall": (73, 91, 65), "wall_light": (119, 133, 99),
        "hazard_dark": (19, 69, 63), "hazard": (88, 169, 91),
        "accent_dark": (39, 76, 45), "accent": (130, 184, 91),
        "warm_dark": (107, 75, 33), "warm": (211, 163, 78),
    },
    {
        "ink": (12, 8, 7), "seam": (29, 19, 15),
        "ground": (46, 35, 30), "ground_light": (65, 47, 38),
        "ground_mid": (55, 40, 34), "wall_dark": (57, 39, 34),
        "wall": (101, 73, 62), "wall_light": (145, 101, 80),
        "hazard_dark": (75, 43, 26), "hazard": (223, 104, 64),
        "accent_dark": (94, 42, 27), "accent": (223, 111, 66),
        "warm_dark": (117, 75, 24), "warm": (229, 170, 68),
    },
    {
        "ink": (8, 8, 12), "seam": (22, 21, 29),
        "ground": (40, 39, 47), "ground_light": (57, 55, 67),
        "ground_mid": (49, 47, 57), "wall_dark": (48, 46, 55),
        "wall": (91, 87, 101), "wall_light": (143, 137, 153),
        "hazard_dark": (28, 63, 72), "hazard": (126, 153, 177),
        "accent_dark": (67, 55, 80), "accent": (169, 145, 192),
        "warm_dark": (103, 77, 34), "warm": (207, 174, 91),
    },
    {
        "ink": (4, 8, 13), "seam": (9, 19, 29),
        "ground": (20, 31, 44), "ground_light": (31, 48, 65),
        "ground_mid": (25, 39, 54), "wall_dark": (34, 49, 61),
        "wall": (79, 101, 119), "wall_light": (139, 165, 181),
        "hazard_dark": (14, 57, 73), "hazard": (78, 176, 191),
        "accent_dark": (39, 73, 91), "accent": (184, 228, 232),
        "warm_dark": (112, 55, 50), "warm": (221, 119, 105),
    },
)


class Canvas:
    def __init__(self) -> None:
        self.pixels = bytearray(WIDTH * HEIGHT * 3)

    def pixel(self, x: int, y: int, color: tuple[int, int, int]) -> None:
        if x < 0 or y < 0 or x >= WIDTH or y >= HEIGHT:
            return
        offset = (y * WIDTH + x) * 3
        self.pixels[offset : offset + 3] = bytes(color)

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
        self.canvas.rect(
            self.left + x, self.top + y, width, height, color
        )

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


def framed_rect(
    tile: Tile,
    x: int,
    y: int,
    width: int,
    height: int,
    face: tuple[int, int, int],
    edge: tuple[int, int, int],
    ink: tuple[int, int, int],
) -> None:
    tile.rect(x, y, width, height, ink)
    if width > 2 and height > 2:
        tile.rect(x + 1, y + 1, width - 2, height - 2, face)
        tile.line(x + 1, y + 1, x + width - 2, y + 1, edge)
        tile.line(x + 1, y + 1, x + 1, y + height - 2, edge)


def floor(tile: Tile, p: dict[str, tuple[int, int, int]], row: int,
          variant: int) -> None:
    tile.rect(0, 0, CELL, CELL, p["ground"])
    tile.rect(0, 0, CELL, 1, p["seam"])
    tile.rect(0, 31, CELL, 1, p["ink"])
    tile.rect(0, 0, 1, CELL, p["seam"])
    tile.rect(31, 0, 1, CELL, p["ink"])

    if row == 0:  # cracked market slabs
        tile.line(15, 1, 15, 30, p["seam"])
        tile.line(1, 15, 30, 15, p["seam"])
        cracks = (
            ((4, 8, 9, 10), (9, 10, 7, 15), (21, 4, 18, 9)),
            ((3, 23, 9, 20), (9, 20, 12, 25), (21, 9, 28, 5)),
        )[variant & 1]
        for x0, y0, x1, y1 in cracks:
            tile.line(x0, y0, x1, y1, p["wall_dark"])
    elif row == 1:  # transit platform panels
        tile.line(1, 7, 30, 7, p["ground_light"])
        tile.line(1, 24, 30, 24, p["seam"])
        for x in range(4 + variant * 3, 30, 8):
            tile.rect(x, 14, 5, 2, p["warm"])
    elif row == 2:  # sterile laboratory hex/panel floor
        tile.rect(3, 3, 26, 26, p["ground_mid"])
        tile.rect(5, 5, 22, 22, p["ground"])
        for x, y in ((5, 5), (24, 5), (5, 24), (24, 24)):
            tile.rect(x, y, 3, 3, p["accent_dark"])
    elif row == 3:  # riveted quay grating
        for y in range(4, 29, 6):
            tile.line(2, y, 29, y, p["ground_light"])
        for x in range(5 + variant * 3, 30, 9):
            tile.rect(x, 2, 2, 28, p["seam"])
        for x, y in ((3, 3), (27, 3), (3, 27), (27, 27)):
            tile.pixel(x, y, p["warm"])
    elif row == 4:  # garden stone and root seams
        tile.line(1, 10, 30, 7 + variant * 4, p["ground_light"])
        tile.line(7, 1, 11, 30, p["seam"])
        tile.line(21, 1, 18, 30, p["accent_dark"])
        for x, y in ((5, 24), (14, 5), (25, 19)):
            tile.rect(x, y, 3, 2, p["accent"])
    elif row == 5:  # ash plate with hazard scoring
        for offset in range(-16, 33, 10):
            tile.line(offset, 30, offset + 18, 12, p["warm_dark"])
        tile.rect(2, 2, 28, 4, p["ground_mid"])
        for x, y in ((5, 22), (16, 9), (26, 25)):
            tile.pixel(x, y, p["hazard"])
    elif row == 6:  # pale quarter stone/clinic mosaic
        tile.rect(3, 3, 12, 12, p["ground_mid"])
        tile.rect(17, 3, 12, 12, p["ground_light"])
        tile.rect(3, 17, 12, 12, p["ground_light"])
        tile.rect(17, 17, 12, 12, p["ground_mid"])
        tile.rect(14, 14, 4, 4, p["accent_dark"])
    else:  # glassbank reflective floor
        tile.rect(2, 2, 28, 28, p["ground_mid"])
        tile.line(2, 2, 29, 29, p["ground_light"])
        tile.line(29, 2, 2, 29, p["wall_dark"])
        tile.rect(5 + variant * 12, 6, 2, 20, p["accent_dark"])

    if variant:
        framed_rect(
            tile, 4, 20, 11, 8, p["ground_mid"],
            p["wall"], p["ink"]
        )
        tile.rect(19, 5, 8, 3, p["warm_dark"])
        tile.pixel(24, 6, p["warm"])


def frontage(tile: Tile, p: dict[str, tuple[int, int, int]],
             row: int) -> None:
    floor(tile, p, row, 0)
    tile.rect(2, 2, 28, 27, p["wall_dark"])
    tile.rect(4, 4, 24, 11, p["accent_dark"])
    tile.line(5, 5, 26, 5, p["accent"])
    if row in (0, 4, 5):
        for x in range(6, 27, 5):
            tile.line(x, 6, x - 2, 14, p["ground_light"])
    elif row in (1, 7):
        tile.rect(6, 7, 20, 5, p["ink"])
        for x in range(8, 25, 5):
            tile.rect(x, 8, 3, 3, p["accent"])
    else:
        tile.rect(7, 7, 18, 6, p["ground_mid"])
        tile.rect(9, 8, 14, 1, p["wall_light"])
    tile.rect(4, 15, 24, 2, p["ink"])
    framed_rect(
        tile, 5, 18, 22, 10, p["wall_dark"],
        p["warm"], p["ink"]
    )
    tile.rect(8, 21, 6, 4, p["ground_mid"])
    tile.rect(17, 20, 7, 5, p["warm_dark"])
    tile.pixel(22, 21, p["warm"])


def terminal(tile: Tile, p: dict[str, tuple[int, int, int]],
             row: int) -> None:
    floor(tile, p, row, 1)
    tile.rect(6, 5, 22, 25, p["ink"])
    framed_rect(
        tile, 8, 2, 18, 27, p["wall_dark"],
        p["wall_light"], p["ink"]
    )
    tile.rect(11, 6, 12, 8, p["accent_dark"])
    tile.rect(12, 7, 10, 6, p["ink"])
    if row in (1, 3):
        tile.line(13, 8, 20, 12, p["accent"])
        tile.line(20, 8, 13, 12, p["accent"])
    elif row in (2, 6):
        tile.rect(14, 8, 7, 1, p["accent"])
        tile.rect(13, 10, 9, 1, p["accent"])
        tile.rect(15, 12, 5, 1, p["accent"])
    else:
        for y, width in ((8, 7), (10, 9), (12, 5)):
            tile.rect(13, y, width, 1, p["accent"])
    tile.rect(11, 17, 8, 2, p["wall"])
    tile.rect(20, 17, 3, 3, p["warm_dark"])
    tile.pixel(21, 18, p["warm"])
    tile.rect(11, 23, 12, 3, p["wall"])


def cover(tile: Tile, p: dict[str, tuple[int, int, int]],
          row: int) -> None:
    floor(tile, p, row, 0)
    tile.rect(3, 27, 27, 3, p["ink"])
    framed_rect(
        tile, 4, 4, 13, 12, p["wall_dark"],
        p["wall_light"], p["ink"]
    )
    framed_rect(
        tile, 17, 8, 11, 11, p["accent_dark"],
        p["wall_light"], p["ink"]
    )
    framed_rect(
        tile, 7, 16, 12, 12, p["ground_mid"],
        p["wall_light"], p["ink"]
    )
    framed_rect(
        tile, 19, 19, 10, 9, p["warm_dark"],
        p["warm"], p["ink"]
    )
    if row == 4:
        tile.rect(7, 2, 4, 5, p["accent"])
        tile.rect(21, 12, 4, 5, p["accent"])
    elif row == 5:
        tile.line(5, 14, 16, 3, p["hazard"])
        tile.line(17, 19, 27, 9, p["hazard"])
    elif row == 7:
        tile.rect(9, 6, 2, 20, p["accent"])
        tile.rect(22, 10, 2, 16, p["warm"])
    else:
        tile.rect(22, 21, 4, 1, p["warm"])


def hazard(tile: Tile, p: dict[str, tuple[int, int, int]],
           row: int) -> None:
    floor(tile, p, row, 1)
    spans = (
        (9, 12, 21), (10, 8, 25), (11, 6, 27),
        (12, 5, 28), (13, 4, 29), (14, 5, 29),
        (15, 4, 28), (16, 6, 27), (17, 7, 26),
        (18, 10, 23), (19, 12, 21),
    )
    for y, start, end in spans:
        tile.rect(start, y, end - start + 1, 1, p["hazard_dark"])
    tile.rect(9, 12, 9, 1, p["hazard"])
    tile.rect(17, 15, 8, 1, p["wall_light"])
    tile.rect(12, 18, 6, 1, p["hazard"])
    if row == 5:
        tile.rect(13, 11, 6, 6, p["warm"])
        tile.rect(14, 10, 4, 8, p["hazard"])
    elif row == 4:
        tile.rect(6, 13, 3, 7, p["accent"])
        tile.rect(24, 10, 3, 6, p["accent"])
    framed_rect(
        tile, 2, 22, 7, 7, p["ink"], p["wall"], p["ink"]
    )
    tile.line(4, 24, 7, 24, p["wall"])
    tile.line(4, 26, 7, 26, p["wall"])


def wall(tile: Tile, p: dict[str, tuple[int, int, int]],
         row: int) -> None:
    tile.rect(0, 0, CELL, CELL, p["wall_dark"])
    tile.rect(0, 0, CELL, 2, p["wall_light"])
    tile.rect(0, 29, CELL, 3, p["ink"])
    for y in (7, 15, 23):
        tile.line(1, y, 30, y, p["seam"])
    if row in (1, 3, 5):
        for x in (4, 13, 22):
            tile.rect(x, 4, 5, 22, p["ground_mid"])
            tile.rect(x + 1, 5, 1, 20, p["wall_light"])
    elif row in (2, 7):
        for x in (3, 11, 19, 27):
            tile.rect(x, 3, 2, 24, p["accent_dark"])
        tile.rect(7, 8, 18, 10, p["ground_mid"])
        tile.rect(9, 10, 14, 2, p["accent"])
    elif row == 4:
        tile.line(4, 3, 12, 28, p["accent_dark"])
        tile.line(20, 3, 14, 28, p["accent"])
        tile.rect(21, 7, 7, 15, p["ground_mid"])
    else:
        for y in (3, 11, 19):
            for x in (2, 10, 18, 26):
                tile.rect(x, y, 6, 4, p["ground_mid"])
        tile.rect(4, 4, 2, 24, p["wall"])
        tile.rect(19, 7, 8, 15, p["ink"])
        tile.rect(20, 8, 6, 13, p["wall"])
        tile.rect(21, 10, 4, 2, p["warm_dark"])
        tile.pixel(23, 10, p["warm"])


def door(tile: Tile, p: dict[str, tuple[int, int, int]],
         row: int) -> None:
    tile.rect(0, 0, CELL, CELL, p["wall_dark"])
    tile.rect(0, 0, CELL, 2, p["wall_light"])
    tile.rect(0, 29, CELL, 3, p["ink"])
    tile.rect(2, 4, 28, 24, p["ground_mid"])
    tile.rect(4, 6, 24, 20, p["wall_dark"])
    if row in (1, 2, 7):
        tile.rect(7, 8, 18, 18, p["ink"])
        tile.rect(9, 9, 6, 17, p["wall"])
        tile.rect(17, 9, 6, 17, p["wall"])
        tile.rect(15, 9, 2, 17, p["accent_dark"])
    elif row == 3:
        tile.rect(6, 8, 20, 18, p["ink"])
        tile.rect(8, 10, 16, 14, p["wall"])
        tile.rect(10, 12, 12, 3, p["warm_dark"])
        for x, y in ((9, 9), (23, 9), (9, 23), (23, 23)):
            tile.pixel(x, y, p["warm"])
    else:
        tile.rect(7, 8, 18, 18, p["ink"])
        tile.rect(9, 9, 14, 17, p["wall"])
        tile.rect(10, 10, 12, 3, p["wall_dark"])
        tile.rect(12, 11, 8, 1, p["warm_dark"])
    tile.rect(21, 17, 2, 5, p["ink"])
    tile.pixel(20, 20, p["accent"])
    tile.line(27, 2, 27, 29, p["wall_light"])
    tile.line(29, 2, 29, 29, p["ink"])



ROOT = Path(__file__).resolve().parents[1]
DISTRICT_SOURCE_DIR = ROOT / "assets/graphics/source/district"


def decode_source_png(data: bytes, label: str) -> tuple[int, int, bytes]:
    """Decode an 8-bit RGBA, non-interlaced, filter-0 PNG tile."""
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise SystemExit(f"{label} is not PNG")
    offset = 8
    width = height = 0
    compressed = bytearray()
    while offset + 12 <= len(data):
        length = struct.unpack(">I", data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        payload = data[offset + 8:offset + 8 + length]
        if kind == b"IHDR":
            width, height, depth, color_type = struct.unpack(
                ">IIBB", payload[:10])
            if depth != 8 or color_type != 6:
                raise SystemExit(f"{label} must be 8-bit RGBA")
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            break
        offset += 12 + length
    scanlines = zlib.decompress(bytes(compressed))
    stride = width * 4
    rows = []
    for row in range(height):
        start = row * (stride + 1)
        if scanlines[start] != 0:
            raise SystemExit(f"{label} must use PNG filter 0")
        rows.append(scanlines[start + 1:start + stride + 1])
    return width, height, b"".join(rows)


def load_district_tile(district: str, column: str):
    """Return one authored 32x32 district tile, or None."""
    path = DISTRICT_SOURCE_DIR / f"{district}-{column}.png"
    if not path.exists():
        return None
    width, height, pixels = decode_source_png(path.read_bytes(), path.name)
    if (width, height) != (CELL, CELL):
        raise SystemExit(f"{path.name} must be {CELL}x{CELL}")
    colors = {
        tuple(pixels[index:index + 3])
        for index in range(0, len(pixels), 4)
        if pixels[index + 3] != 0
    }
    if len(colors) < 2:
        raise SystemExit(f"{path.name} must contain at least two visible colors")
    if len(colors) > MAX_COLORS_PER_CELL:
        raise SystemExit(
            f"{path.name} exceeds the {MAX_COLORS_PER_CELL}-color limit")
    return pixels


def blit_tile(canvas: "Canvas", column: int, row: int, pixels) -> bool:
    """Copy one authored RGBA tile into the opaque RGB district canvas."""
    if pixels is None:
        return False
    for index in range(0, len(pixels), 4):
        red, green, blue, alpha = pixels[index:index + 4]
        if alpha == 0:
            continue
        cell_index = index // 4
        x = column * CELL + cell_index % CELL
        y = row * CELL + cell_index // CELL
        offset = (y * WIDTH + x) * 3
        canvas.pixels[offset:offset + 3] = bytes((red, green, blue))
    return True


def render() -> bytes:
    """Compose the district atlas from authored tiles.

    Districts provide authored 32x32 tiles under
    assets/graphics/source/district. The procedural draw routines remain as
    the fallback for any semantic tile without an authored source, so the
    atlas is always complete.
    """
    canvas = Canvas()
    fallbacks = (floor, floor, frontage, terminal, cover, hazard, wall, door)
    for row, palette in enumerate(PALETTES):
        district = DISTRICTS[row]
        for column, label in enumerate(COLUMN_LABELS):
            if blit_tile(canvas, column, row,
                         load_district_tile(district, label)):
                continue
            draw = fallbacks[column]
            if column < 2:
                draw(Tile(canvas, column, row), palette, row, column)
            else:
                draw(Tile(canvas, column, row), palette, row)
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
