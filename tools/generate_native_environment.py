#!/usr/bin/env python3
"""Render Chumrunner's final-resolution Null Market environment atlas."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib


CELL = 32
COLUMNS = 8
WIDTH = CELL * COLUMNS
HEIGHT = CELL

INK = (5, 10, 13)
SEAM = (8, 16, 20)
GROUND = (17, 29, 34)
GROUND_LIGHT = (24, 42, 47)
GROUND_MID = (20, 35, 40)
STEEL_DARK = (22, 31, 34)
STEEL = (49, 63, 65)
STEEL_LIGHT = (91, 105, 100)
RUST = (112, 72, 44)
RUST_LIGHT = (151, 96, 49)
CYAN_DARK = (18, 77, 82)
CYAN = (50, 190, 183)
CYAN_LIGHT = (145, 226, 207)
AMBER_DARK = (103, 70, 31)
AMBER = (215, 157, 61)
TARP_DARK = (13, 48, 60)
TARP = (23, 82, 99)
TARP_LIGHT = (42, 111, 122)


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


def tile_x(column: int) -> int:
    return column * CELL


def floor(canvas: Canvas, column: int, variant: int = 0) -> None:
    left = tile_x(column)
    canvas.rect(left, 0, CELL, CELL, GROUND)
    canvas.rect(left, 0, CELL, 1, SEAM)
    canvas.rect(left, CELL - 1, CELL, 1, INK)
    canvas.rect(left, 0, 1, CELL, SEAM)
    canvas.rect(left + CELL - 1, 0, 1, CELL, INK)
    canvas.line(left + 15, 1, left + 15, 30, SEAM)
    canvas.line(left + 1, 15, left + 30, 15, SEAM)
    canvas.line(left + 2, 2, left + 14, 2, GROUND_LIGHT)
    canvas.line(left + 17, 17, left + 29, 17, GROUND_MID)
    cracks = (
        ((4, 8, 8, 10), (8, 10, 7, 14), (20, 4, 18, 8)),
        ((3, 22, 8, 20), (8, 20, 11, 24), (21, 9, 27, 6)),
    )[variant & 1]
    for x0, y0, x1, y1 in cracks:
        canvas.line(left + x0, y0, left + x1, y1, STEEL_DARK)
    for x, y in ((5, 4), (26, 13), (12, 27), (22, 24)):
        canvas.pixel(left + x, y, STEEL)


def framed_rect(
    canvas: Canvas,
    x: int,
    y: int,
    width: int,
    height: int,
    face: tuple[int, int, int],
    edge: tuple[int, int, int] = STEEL_LIGHT,
) -> None:
    canvas.rect(x, y, width, height, INK)
    if width > 2 and height > 2:
        canvas.rect(x + 1, y + 1, width - 2, height - 2, face)
        canvas.line(x + 1, y + 1, x + width - 2, y + 1, edge)
        canvas.line(x + 1, y + 1, x + 1, y + height - 2, edge)


def draw_floor_tiles(canvas: Canvas) -> None:
    floor(canvas, 0, 0)
    floor(canvas, 1, 1)
    left = tile_x(1)
    framed_rect(canvas, left + 4, 5, 12, 10, STEEL_DARK, STEEL)
    canvas.rect(left + 6, 7, 8, 1, RUST)
    framed_rect(canvas, left + 19, 18, 9, 9, GROUND_MID, STEEL)
    canvas.pixel(left + 23, 22, RUST_LIGHT)


def draw_market_front(canvas: Canvas) -> None:
    column = 2
    left = tile_x(column)
    floor(canvas, column, 0)
    canvas.rect(left + 2, 2, 2, 27, STEEL_DARK)
    canvas.rect(left + 28, 2, 2, 27, STEEL_DARK)
    canvas.rect(left + 4, 3, 24, 12, TARP_DARK)
    canvas.line(left + 5, 4, left + 27, 4, TARP_LIGHT)
    for x in range(6, 27, 5):
        canvas.line(left + x, 5, left + x - 2, 14, TARP)
    canvas.rect(left + 4, 15, 24, 2, INK)
    framed_rect(canvas, left + 5, 18, 22, 10, STEEL_DARK, RUST_LIGHT)
    canvas.rect(left + 8, 21, 6, 4, RUST)
    canvas.rect(left + 17, 20, 7, 5, AMBER_DARK)
    canvas.pixel(left + 22, 21, AMBER)


def draw_terminal(canvas: Canvas) -> None:
    column = 3
    left = tile_x(column)
    floor(canvas, column, 1)
    canvas.rect(left + 6, 5, 22, 25, INK)
    framed_rect(canvas, left + 8, 2, 18, 27, STEEL_DARK, STEEL_LIGHT)
    canvas.rect(left + 11, 6, 12, 8, CYAN_DARK)
    canvas.rect(left + 12, 7, 10, 6, INK)
    for y, width in ((8, 7), (10, 9), (12, 5)):
        canvas.rect(left + 13, y, width, 1, CYAN)
    canvas.rect(left + 11, 17, 8, 2, STEEL)
    canvas.rect(left + 20, 17, 3, 3, AMBER_DARK)
    canvas.pixel(left + 21, 18, AMBER)
    canvas.rect(left + 11, 23, 12, 3, STEEL)
    canvas.rect(left + 13, 24, 8, 1, RUST)


def crate(
    canvas: Canvas,
    x: int,
    y: int,
    width: int,
    height: int,
    face: tuple[int, int, int],
) -> None:
    framed_rect(canvas, x, y, width, height, face, STEEL_LIGHT)
    if width > 6:
        canvas.line(x + 3, y + 2, x + 3, y + height - 2, INK)
    if height > 6:
        canvas.line(x + 2, y + height // 2, x + width - 2, y + height // 2, INK)


def draw_crates(canvas: Canvas) -> None:
    column = 4
    left = tile_x(column)
    floor(canvas, column, 0)
    canvas.rect(left + 3, 27, 27, 3, INK)
    crate(canvas, left + 4, 4, 13, 12, STEEL_DARK)
    crate(canvas, left + 17, 8, 11, 11, (25, 50, 61))
    crate(canvas, left + 7, 16, 12, 12, (37, 66, 62))
    crate(canvas, left + 19, 19, 10, 9, AMBER_DARK)
    canvas.rect(left + 22, 21, 4, 1, AMBER)


def draw_puddle(canvas: Canvas) -> None:
    column = 5
    left = tile_x(column)
    floor(canvas, column, 1)
    spans = (
        (9, 12, 21),
        (10, 8, 25),
        (11, 6, 27),
        (12, 5, 28),
        (13, 4, 29),
        (14, 5, 29),
        (15, 4, 28),
        (16, 6, 27),
        (17, 7, 26),
        (18, 10, 23),
        (19, 12, 21),
    )
    for y, start, end in spans:
        canvas.rect(left + start, y, end - start + 1, 1, CYAN_DARK)
    canvas.rect(left + 9, 12, 9, 1, CYAN)
    canvas.rect(left + 17, 15, 8, 1, CYAN_LIGHT)
    canvas.rect(left + 12, 18, 6, 1, CYAN)
    canvas.pixel(left + 7, 16, CYAN)
    canvas.pixel(left + 26, 12, CYAN_LIGHT)
    framed_rect(canvas, left + 2, 22, 7, 7, INK, STEEL)
    canvas.line(left + 4, 24, left + 7, 24, STEEL)
    canvas.line(left + 4, 26, left + 7, 26, STEEL)


def draw_utility_wall(canvas: Canvas) -> None:
    column = 6
    left = tile_x(column)
    canvas.rect(left, 0, CELL, CELL, STEEL_DARK)
    canvas.rect(left, 0, CELL, 2, STEEL_LIGHT)
    canvas.rect(left, 29, CELL, 3, INK)
    for y in (7, 15, 23):
        canvas.line(left + 1, y, left + 30, y, SEAM)
    for y in (3, 11, 19):
        for x in (2, 10, 18, 26):
            canvas.rect(left + x, y, 6, 4, GROUND_MID)
    canvas.rect(left + 4, 4, 2, 24, STEEL)
    canvas.rect(left + 6, 4, 1, 24, INK)
    canvas.rect(left + 19, 7, 8, 15, INK)
    canvas.rect(left + 20, 8, 6, 13, STEEL)
    canvas.rect(left + 21, 10, 4, 2, AMBER_DARK)
    canvas.pixel(left + 23, 10, AMBER)
    canvas.rect(left + 22, 15, 2, 4, CYAN_DARK)


def draw_corner_wall(canvas: Canvas) -> None:
    column = 7
    left = tile_x(column)
    canvas.rect(left, 0, CELL, CELL, STEEL_DARK)
    canvas.rect(left, 0, CELL, 2, STEEL_LIGHT)
    canvas.rect(left, 29, CELL, 3, INK)
    canvas.rect(left + 2, 4, 28, 24, GROUND_MID)
    canvas.rect(left + 4, 6, 24, 20, STEEL_DARK)
    canvas.rect(left + 7, 8, 18, 18, INK)
    canvas.rect(left + 9, 9, 14, 17, STEEL)
    canvas.rect(left + 10, 10, 12, 3, STEEL_DARK)
    canvas.rect(left + 12, 11, 8, 1, AMBER_DARK)
    canvas.rect(left + 21, 17, 2, 5, INK)
    canvas.pixel(left + 20, 20, CYAN)
    canvas.line(left + 27, 2, left + 27, 29, STEEL_LIGHT)
    canvas.line(left + 29, 2, left + 29, 29, INK)


def render() -> bytes:
    canvas = Canvas()
    draw_floor_tiles(canvas)
    draw_market_front(canvas)
    draw_terminal(canvas)
    draw_crates(canvas)
    draw_puddle(canvas)
    draw_utility_wall(canvas)
    draw_corner_wall(canvas)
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
            f"cells={COLUMNS}x1 palette=20"
        )
        return 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(generated)
    print(
        f"WROTE {args.output} size={WIDTH}x{HEIGHT} "
        f"cells={COLUMNS}x1"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
