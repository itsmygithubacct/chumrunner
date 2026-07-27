#!/usr/bin/env python3
"""Render Chumrunner's final-resolution area landmark atlas."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib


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

TRANSPARENT = (0, 0, 0, 0)
INK = (3, 7, 13, 255)
SHADOW = (9, 18, 28, 255)
DARK = (24, 39, 48, 255)
STEEL = (66, 84, 91, 255)
LIGHT = (174, 188, 181, 255)
WHITE = (232, 230, 214, 255)
CYAN = (79, 217, 210, 255)
BLUE = (76, 129, 217, 255)
GREEN = (114, 212, 155, 255)
AMBER = (242, 195, 91, 255)
ORANGE = (222, 112, 66, 255)
RED = (235, 83, 114, 255)
PURPLE = (168, 125, 255, 255)
BROWN = (117, 78, 55, 255)
PALE = (143, 165, 181, 255)

Color = tuple[int, int, int, int]

DISTRICT_PRIMARY = (
    AMBER,
    CYAN,
    GREEN,
    PURPLE,
    GREEN,
    ORANGE,
    PALE,
    CYAN,
)
DISTRICT_SECONDARY = (
    CYAN,
    AMBER,
    RED,
    AMBER,
    AMBER,
    AMBER,
    PURPLE,
    RED,
)

AREA_DISTRICT = (
    0, 1, 2, 3, 4, 5, 6, 7,
    0, 2, 2, 0, 0, 0, 1, 1,
    2, 2, 3, 3, 4, 4, 5, 5,
    6, 6, 6, 7, 7, 7,
)


class Canvas:
    def __init__(self) -> None:
        self.pixels = bytearray(WIDTH * HEIGHT * 4)

    def pixel(self, x: int, y: int, color: Color) -> None:
        if x < 0 or y < 0 or x >= WIDTH or y >= HEIGHT:
            return
        offset = (y * WIDTH + x) * 4
        self.pixels[offset : offset + 4] = bytes(color)

    def rect(
        self, x: int, y: int, width: int, height: int, color: Color
    ) -> None:
        for py in range(y, y + height):
            for px in range(x, x + width):
                self.pixel(px, py, color)

    def line(
        self, x0: int, y0: int, x1: int, y1: int, color: Color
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

    def ellipse(
        self,
        center_x: int,
        center_y: int,
        radius_x: int,
        radius_y: int,
        color: Color,
    ) -> None:
        if radius_x <= 0 or radius_y <= 0:
            return
        threshold = radius_x * radius_x * radius_y * radius_y
        for py in range(center_y - radius_y, center_y + radius_y + 1):
            for px in range(center_x - radius_x, center_x + radius_x + 1):
                dx = px - center_x
                dy = py - center_y
                if (
                    dx * dx * radius_y * radius_y
                    + dy * dy * radius_x * radius_x
                    <= threshold
                ):
                    self.pixel(px, py, color)


class Cell:
    def __init__(self, canvas: Canvas, index: int) -> None:
        self.canvas = canvas
        self.left = (index % COLUMNS) * CELL
        self.top = (index // COLUMNS) * CELL

    def pixel(self, x: int, y: int, color: Color) -> None:
        self.canvas.pixel(self.left + x, self.top + y, color)

    def rect(
        self, x: int, y: int, width: int, height: int, color: Color
    ) -> None:
        self.canvas.rect(
            self.left + x, self.top + y, width, height, color
        )

    def line(
        self, x0: int, y0: int, x1: int, y1: int, color: Color
    ) -> None:
        self.canvas.line(
            self.left + x0,
            self.top + y0,
            self.left + x1,
            self.top + y1,
            color,
        )

    def ellipse(
        self,
        center_x: int,
        center_y: int,
        radius_x: int,
        radius_y: int,
        color: Color,
    ) -> None:
        self.canvas.ellipse(
            self.left + center_x,
            self.top + center_y,
            radius_x,
            radius_y,
            color,
        )


def outlined_rect(
    cell: Cell,
    x: int,
    y: int,
    width: int,
    height: int,
    fill: Color,
    edge: Color = INK,
) -> None:
    cell.rect(x, y, width, height, edge)
    if width > 4 and height > 4:
        cell.rect(x + 2, y + 2, width - 4, height - 4, fill)


def diamond(
    cell: Cell, center_x: int, center_y: int, radius: int, color: Color
) -> None:
    cell.line(center_x, center_y - radius, center_x + radius, center_y, color)
    cell.line(center_x + radius, center_y, center_x, center_y + radius, color)
    cell.line(center_x, center_y + radius, center_x - radius, center_y, color)
    cell.line(center_x - radius, center_y, center_x, center_y - radius, color)


def chevron(
    cell: Cell, x: int, y: int, width: int, color: Color
) -> None:
    cell.line(x, y, x + width // 2, y + width // 2, color)
    cell.line(
        x + width // 2,
        y + width // 2,
        x + width,
        y,
        color,
    )


def cross(cell: Cell, x: int, y: int, color: Color) -> None:
    cell.rect(x + 3, y, 4, 10, color)
    cell.rect(x, y + 3, 10, 4, color)


def cable(
    cell: Cell,
    x0: int,
    y0: int,
    x1: int,
    y1: int,
    color: Color = STEEL,
) -> None:
    cell.line(x0, y0, x1, y1, INK)
    cell.line(x0, y0 - 1, x1, y1 - 1, color)


def shadow_base(cell: Cell, width: int = 52) -> None:
    cell.ellipse(32, 58, width // 2, 4, SHADOW)
    cell.line(8, 55, 56, 55, DARK)
    cell.line(12, 56, 52, 56, STEEL)


def building_frame(
    cell: Cell,
    primary: Color,
    secondary: Color,
    *,
    left: int = 8,
    top: int = 12,
    width: int = 48,
    height: int = 43,
) -> None:
    shadow_base(cell, width + 4)
    outlined_rect(cell, left, top, width, height, SHADOW)
    cell.rect(left + 4, top + 5, width - 8, height - 10, DARK)
    cell.line(left + 3, top + 3, left + width - 4, top + 3, primary)
    cell.line(
        left + width - 5,
        top + 4,
        left + width - 5,
        top + height - 5,
        secondary,
    )


def draw_exterior_signature(cell: Cell, district: int) -> None:
    primary = DISTRICT_PRIMARY[district]
    secondary = DISTRICT_SECONDARY[district]
    building_frame(cell, primary, secondary)

    if district == 0:
        cell.rect(14, 23, 36, 8, BROWN)
        cell.line(15, 22, 32, 10, AMBER)
        cell.line(32, 10, 49, 22, AMBER)
        diamond(cell, 32, 38, 9, CYAN)
        cell.rect(29, 36, 6, 15, INK)
    elif district == 1:
        cell.line(12, 18, 52, 18, CYAN)
        cell.line(16, 14, 48, 14, STEEL)
        cell.ellipse(32, 31, 13, 13, INK)
        cell.ellipse(32, 31, 9, 9, PALE)
        cell.line(32, 31, 32, 24, DARK)
        cell.line(32, 31, 39, 34, DARK)
        chevron(cell, 17, 47, 12, AMBER)
        chevron(cell, 35, 47, 12, AMBER)
    elif district == 2:
        cell.rect(14, 20, 10, 29, STEEL)
        cell.rect(40, 20, 10, 29, STEEL)
        cell.ellipse(32, 32, 10, 17, GREEN)
        cell.ellipse(32, 33, 6, 12, DARK)
        cell.line(27, 27, 37, 39, RED)
        cell.rect(27, 48, 10, 4, INK)
        for y in (23, 31, 39):
            cell.rect(16, y, 6, 2, LIGHT)
            cell.rect(42, y, 6, 2, LIGHT)
    elif district == 3:
        cell.line(32, 8, 32, 50, STEEL)
        cell.line(32, 12, 16, 28, PURPLE)
        cell.line(32, 16, 48, 28, AMBER)
        for center_x, center_y in ((16, 29), (48, 29), (32, 12)):
            diamond(cell, center_x, center_y, 5, LIGHT)
        cell.rect(18, 42, 28, 9, BROWN)
        for x in range(21, 44, 6):
            cell.line(x, 44, x + 4, 49, PURPLE)
    elif district == 4:
        cell.rect(11, 39, 42, 12, BROWN)
        cell.rect(14, 35, 36, 7, GREEN)
        for x in (17, 27, 37, 47):
            cell.line(x, 35, x - 3, 26, GREEN)
            cell.line(x, 30, x + 4, 25, AMBER)
        cell.ellipse(32, 21, 11, 7, CYAN)
        cell.rect(29, 21, 6, 17, STEEL)
        cell.rect(18, 47, 28, 5, DARK)
    elif district == 5:
        cell.rect(13, 18, 10, 33, BROWN)
        cell.rect(41, 18, 10, 33, BROWN)
        cell.rect(18, 14, 28, 8, STEEL)
        cell.rect(22, 17, 20, 2, ORANGE)
        cell.line(20, 43, 32, 28, AMBER)
        cell.line(32, 28, 44, 43, AMBER)
        cell.ellipse(32, 43, 9, 7, ORANGE)
        cell.rect(29, 45, 6, 7, RED)
    elif district == 6:
        cell.line(12, 49, 52, 49, PALE)
        for step in range(5):
            cell.rect(
                15 + step * 4,
                45 - step * 5,
                34 - step * 8,
                4,
                STEEL if step % 2 == 0 else DARK,
            )
        cell.line(19, 18, 32, 8, PURPLE)
        cell.line(32, 8, 45, 18, PURPLE)
        cell.rect(28, 12, 8, 25, SHADOW)
        cross(cell, 27, 23, AMBER)
    else:
        cell.line(10, 49, 32, 9, PALE)
        cell.line(32, 9, 54, 49, PALE)
        cell.line(18, 49, 32, 22, CYAN)
        cell.line(32, 22, 46, 49, CYAN)
        diamond(cell, 32, 34, 9, RED)
        cell.rect(29, 30, 6, 22, INK)
        cell.rect(17, 46, 30, 5, STEEL)


def desk(cell: Cell, primary: Color, width: int = 42) -> None:
    left = (64 - width) // 2
    cell.rect(left, 40, width, 10, INK)
    cell.rect(left + 2, 40, width - 4, 4, primary)
    cell.rect(left + 5, 49, 5, 8, DARK)
    cell.rect(left + width - 10, 49, 5, 8, DARK)


def screen(cell: Cell, x: int, y: int, color: Color) -> None:
    outlined_rect(cell, x, y, 16, 13, SHADOW)
    cell.rect(x + 4, y + 4, 8, 4, color)
    cell.line(x + 4, y + 10, x + 11, y + 10, STEEL)


def chair(cell: Cell, x: int, y: int, color: Color) -> None:
    cell.rect(x, y, 16, 5, INK)
    cell.rect(x + 2, y + 1, 12, 3, color)
    cell.rect(x + 2, y + 5, 3, 13, DARK)
    cell.rect(x + 11, y + 5, 3, 13, DARK)
    cell.line(x + 4, y + 16, x, y + 20, STEEL)
    cell.line(x + 12, y + 16, x + 16, y + 20, STEEL)


def draw_interior_signature(cell: Cell, area_index: int) -> None:
    district = AREA_DISTRICT[area_index]
    primary = DISTRICT_PRIMARY[district]
    secondary = DISTRICT_SECONDARY[district]
    motif = area_index - 8
    shadow_base(cell)

    if motif == 0:
        outlined_rect(cell, 8, 13, 48, 31, DARK)
        cell.line(12, 18, 48, 18, AMBER)
        for x, y in ((16, 25), (28, 23), (42, 29), (49, 22)):
            cell.line(32, 34, x, y, CYAN)
            cell.rect(x - 2, y - 2, 4, 4, AMBER)
        desk(cell, RED)
    elif motif == 1:
        outlined_rect(cell, 12, 8, 40, 45, DARK)
        cell.rect(16, 13, 32, 29, STEEL)
        cell.rect(19, 16, 26, 23, SHADOW)
        cell.ellipse(32, 28, 8, 13, GREEN)
        cross(cell, 27, 23, RED)
        cell.rect(18, 45, 28, 5, INK)
    elif motif == 2:
        cell.rect(9, 34, 46, 17, STEEL)
        cell.rect(13, 37, 38, 11, PALE)
        cell.rect(17, 40, 30, 5, SHADOW)
        cross(cell, 26, 22, RED)
        cell.line(31, 26, 47, 17, GREEN)
        cell.ellipse(49, 16, 5, 5, CYAN)
        cell.rect(12, 13, 10, 18, DARK)
    elif motif == 3:
        desk(cell, AMBER, 48)
        for x in (13, 27, 41):
            cell.ellipse(x + 4, 28, 6, 6, BROWN)
            cell.ellipse(x + 4, 28, 3, 3, INK)
        diamond(cell, 32, 14, 7, CYAN)
        cell.line(32, 21, 32, 39, STEEL)
    elif motif == 4:
        desk(cell, CYAN, 44)
        cell.ellipse(20, 27, 9, 9, INK)
        cell.ellipse(20, 27, 5, 5, PALE)
        cell.line(20, 27, 20, 22, DARK)
        cell.line(20, 27, 25, 29, DARK)
        screen(cell, 34, 20, CYAN)
        cell.line(13, 15, 51, 15, STEEL)
    elif motif == 5:
        desk(cell, RED, 46)
        screen(cell, 10, 18, AMBER)
        cell.rect(31, 17, 22, 21, DARK)
        for y in (20, 27, 34):
            cell.rect(34, y, 16, 4, STEEL)
            cell.rect(45, y + 1, 3, 2, RED)
        cell.line(24, 21, 31, 30, CYAN)
    elif motif == 6:
        outlined_rect(cell, 7, 12, 50, 25, DARK)
        cell.line(11, 27, 18, 22, CYAN)
        cell.line(18, 22, 25, 28, CYAN)
        cell.line(25, 28, 32, 19, CYAN)
        cell.line(32, 19, 39, 25, CYAN)
        cell.line(39, 25, 50, 17, CYAN)
        for x in (14, 29, 44):
            cell.rect(x, 40, 6, 13, STEEL)
            cell.rect(x + 2, 42, 2, 5, AMBER)
    elif motif == 7:
        cell.rect(8, 15, 20, 34, DARK)
        for y in (19, 27, 35, 43):
            cell.rect(11, y, 14, 5, STEEL)
            cell.rect(20, y + 1, 3, 3, RED)
        cell.rect(35, 18, 21, 31, SHADOW)
        cell.line(39, 21, 52, 42, RED)
        cell.line(52, 21, 39, 42, RED)
        cell.rect(30, 47, 30, 5, INK)
    elif motif == 8:
        chair(cell, 24, 30, PALE)
        cell.line(32, 30, 32, 13, STEEL)
        cell.ellipse(32, 12, 8, 5, GREEN)
        cell.line(24, 16, 16, 26, CYAN)
        cell.line(40, 16, 48, 26, RED)
        cross(cell, 27, 20, WHITE)
    elif motif == 9:
        desk(cell, GREEN)
        screen(cell, 12, 18, GREEN)
        screen(cell, 36, 18, CYAN)
        cell.rect(27, 10, 10, 23, DARK)
        cell.line(32, 12, 32, 31, AMBER)
        cell.line(17, 32, 47, 32, STEEL)
    elif motif == 10:
        desk(cell, PURPLE)
        cell.rect(12, 15, 40, 20, DARK)
        for x in (16, 25, 34, 43):
            cell.rect(x, 19, 6, 12, STEEL)
            cell.rect(x + 2, 21, 2, 6, PURPLE)
        cable(cell, 15, 35, 24, 40, AMBER)
        cable(cell, 49, 35, 40, 40, AMBER)
    elif motif == 11:
        cell.line(11, 14, 53, 14, PURPLE)
        for x in (14, 26, 38, 50):
            cell.line(x, 14, x, 33, STEEL)
            diamond(cell, x, 35, 4, AMBER)
        desk(cell, CYAN)
        cell.rect(27, 42, 10, 4, PURPLE)
    elif motif == 12:
        cell.rect(9, 35, 46, 15, BROWN)
        cell.rect(13, 31, 38, 7, GREEN)
        for x in (16, 25, 34, 43):
            cell.line(x, 31, x - 3, 22, GREEN)
            cell.ellipse(x - 3, 20, 3, 3, AMBER)
        outlined_rect(cell, 20, 11, 24, 11, DARK)
        chevron(cell, 25, 14, 14, CYAN)
    elif motif == 13:
        cell.rect(10, 9, 44, 40, BROWN)
        cell.rect(14, 13, 36, 32, SHADOW)
        for x in (18, 28, 38, 48):
            cell.line(x, 15, x - 8, 37, GREEN)
            cell.line(x - 8, 37, x, 43, PURPLE)
        cell.ellipse(32, 31, 8, 5, CYAN)
        cell.rect(16, 48, 32, 4, DARK)
    elif motif == 14:
        desk(cell, ORANGE, 48)
        outlined_rect(cell, 10, 11, 44, 24, DARK)
        for x, y in ((15, 16), (28, 15), (40, 20), (48, 15)):
            cell.rect(x, y, 6, 6, AMBER if x % 2 else RED)
            cell.line(x + 3, y + 6, 32, 32, STEEL)
        diamond(cell, 32, 27, 5, ORANGE)
    elif motif == 15:
        cell.ellipse(32, 37, 18, 8, ORANGE)
        cell.ellipse(32, 36, 11, 5, RED)
        cell.rect(27, 39, 10, 12, BROWN)
        cell.line(12, 15, 29, 33, STEEL)
        cell.line(52, 15, 35, 33, STEEL)
        cell.rect(9, 12, 12, 6, DARK)
        cell.rect(43, 12, 12, 6, DARK)
        cell.rect(18, 49, 28, 4, INK)
    elif motif == 16:
        outlined_rect(cell, 10, 11, 44, 26, DARK)
        cell.line(14, 32, 22, 26, PURPLE)
        cell.line(22, 26, 29, 29, CYAN)
        cell.line(29, 29, 37, 18, PURPLE)
        cell.line(37, 18, 50, 25, CYAN)
        cell.ellipse(32, 22, 5, 5, PALE)
        desk(cell, PALE)
    elif motif == 17:
        cell.rect(9, 10, 46, 40, BROWN)
        cell.rect(13, 14, 38, 32, SHADOW)
        for shelf in (18, 27, 36):
            cell.rect(14, shelf, 36, 3, STEEL)
            for x in range(16, 48, 5):
                cell.rect(
                    x,
                    shelf - 5,
                    3,
                    5,
                    PURPLE if (x + shelf) % 3 else AMBER,
                )
        cell.rect(28, 46, 8, 6, DARK)
    elif motif == 18:
        cell.rect(10, 34, 44, 16, STEEL)
        cell.rect(14, 37, 36, 10, PALE)
        cell.rect(20, 39, 24, 5, SHADOW)
        cross(cell, 27, 18, RED)
        cell.line(32, 28, 32, 35, STEEL)
        cell.ellipse(32, 15, 12, 5, PURPLE)
        cell.rect(16, 49, 32, 4, DARK)
    elif motif == 19:
        desk(cell, CYAN, 48)
        outlined_rect(cell, 10, 10, 44, 25, DARK)
        diamond(cell, 32, 22, 9, WHITE)
        cell.line(15, 14, 49, 30, CYAN)
        cell.line(49, 14, 15, 30, PALE)
        cell.rect(28, 42, 8, 4, RED)
    elif motif == 20:
        chair(cell, 24, 30, STEEL)
        cell.line(32, 30, 18, 18, CYAN)
        cell.line(32, 30, 46, 18, RED)
        cell.rect(12, 14, 12, 8, DARK)
        cell.rect(40, 14, 12, 8, DARK)
        cell.rect(29, 17, 6, 12, PALE)
        cell.rect(17, 48, 30, 5, INK)
    else:
        cell.rect(8, 15, 48, 35, STEEL)
        cell.rect(13, 19, 38, 27, SHADOW)
        cell.line(17, 40, 32, 14, CYAN)
        cell.line(32, 14, 47, 40, CYAN)
        cell.line(17, 40, 47, 40, CYAN)
        diamond(cell, 32, 31, 7, RED)
        cell.rect(29, 29, 6, 18, DARK)
        cell.rect(12, 49, 40, 4, INK)

    cell.line(8, 55, 56, 55, secondary)
    cell.pixel(5 + motif % 23, 6 + motif // 3, primary)


def draw_exterior_extra(cell: Cell, extra_index: int) -> None:
    district = extra_index // 2 + 1
    variant = extra_index % 2
    primary = DISTRICT_PRIMARY[district]
    secondary = DISTRICT_SECONDARY[district]
    shadow_base(cell)

    if district == 1 and variant == 0:
        cell.line(8, 18, 56, 18, STEEL)
        cell.rect(12, 20, 40, 6, DARK)
        cell.ellipse(32, 39, 13, 13, INK)
        cell.ellipse(32, 39, 9, 9, PALE)
        cell.line(32, 39, 38, 34, BLUE)
        cell.line(32, 39, 32, 47, BLUE)
        chevron(cell, 10, 50, 12, AMBER)
        chevron(cell, 42, 50, 12, AMBER)
    elif district == 1:
        cell.rect(10, 17, 6, 36, STEEL)
        cell.rect(48, 17, 6, 36, STEEL)
        cable(cell, 13, 19, 51, 19, CYAN)
        cell.line(17, 22, 32, 11, PALE)
        cell.line(32, 11, 47, 22, PALE)
        diamond(cell, 32, 31, 10, AMBER)
        cell.rect(29, 37, 6, 15, DARK)
    elif district == 2 and variant == 0:
        cell.rect(11, 13, 12, 39, STEEL)
        cell.rect(41, 13, 12, 39, STEEL)
        cell.ellipse(32, 30, 12, 18, GREEN)
        cell.ellipse(32, 31, 7, 13, SHADOW)
        cell.line(27, 22, 37, 41, RED)
        cell.rect(26, 49, 12, 5, DARK)
    elif district == 2:
        cell.rect(12, 40, 40, 12, DARK)
        cell.rect(15, 43, 34, 6, GREEN)
        cell.line(18, 40, 18, 15, STEEL)
        cell.line(46, 40, 46, 15, STEEL)
        cable(cell, 18, 15, 46, 15, PALE)
        cell.line(32, 16, 52, 27, LIGHT)
        cell.rect(48, 26, 8, 6, RED)
        for x in (22, 30, 38):
            cell.rect(x, 20, 3, 14, CYAN)
    elif district == 3 and variant == 0:
        cell.rect(29, 9, 6, 43, STEEL)
        for y, radius in ((15, 5), (27, 8), (40, 11)):
            diamond(cell, 32, y, radius, PURPLE if y != 27 else AMBER)
        cell.line(8, 51, 56, 51, BROWN)
        for x in range(12, 54, 7):
            cell.line(x, 48, x + 5, 53, PURPLE)
    elif district == 3:
        cell.rect(8, 36, 48, 15, BROWN)
        for x in (13, 25, 37, 49):
            cell.rect(x, 20, 8, 18, STEEL)
            cell.rect(x + 2, 23, 4, 10, PURPLE)
        cable(cell, 13, 18, 53, 18, AMBER)
        cell.ellipse(32, 12, 13, 4, LIGHT)
    elif district == 4 and variant == 0:
        cell.ellipse(32, 35, 20, 11, GREEN)
        cell.ellipse(32, 35, 12, 6, CYAN)
        cell.rect(28, 32, 8, 20, STEEL)
        cell.rect(12, 47, 40, 6, BROWN)
        for x in (17, 25, 39, 47):
            cell.line(x, 46, x - 2, 24, GREEN)
            cell.ellipse(x - 3, 22, 3, 3, AMBER)
    elif district == 4:
        cell.rect(8, 35, 48, 17, BROWN)
        for x in (12, 23, 34, 45):
            cell.rect(x, 20, 8, 17, DARK)
            cell.line(x + 4, 20, x + 1, 12, GREEN)
            cell.line(x + 4, 20, x + 8, 13, GREEN)
            cell.ellipse(x + 1, 12, 3, 2, AMBER)
        cell.line(10, 40, 54, 40, CYAN)
    elif district == 5 and variant == 0:
        cell.rect(12, 13, 9, 39, BROWN)
        cell.rect(43, 13, 9, 39, BROWN)
        cell.rect(17, 10, 30, 8, STEEL)
        cell.rect(21, 13, 22, 2, RED)
        cell.line(32, 18, 32, 43, AMBER)
        cell.ellipse(32, 45, 10, 7, ORANGE)
        cell.rect(29, 48, 6, 5, RED)
    elif district == 5:
        cell.ellipse(32, 42, 17, 10, ORANGE)
        cell.ellipse(32, 40, 10, 7, RED)
        cell.rect(27, 45, 10, 8, BROWN)
        cell.line(13, 16, 29, 34, STEEL)
        cell.line(51, 16, 35, 34, STEEL)
        cell.rect(9, 13, 10, 6, DARK)
        cell.rect(45, 13, 10, 6, DARK)
    elif district == 6 and variant == 0:
        cell.line(10, 49, 54, 49, PALE)
        cell.rect(14, 16, 7, 33, STEEL)
        cell.rect(43, 16, 7, 33, STEEL)
        cell.line(17, 16, 32, 7, PURPLE)
        cell.line(32, 7, 47, 16, PURPLE)
        for x in (22, 32, 42):
            cell.rect(x - 3, 28, 6, 15, SHADOW)
            cross(cell, x - 5, 31, AMBER)
    elif district == 6:
        for step in range(6):
            cell.rect(
                10 + step * 3,
                49 - step * 6,
                44 - step * 6,
                5,
                STEEL if step % 2 == 0 else DARK,
            )
        cell.rect(40, 12, 12, 24, SHADOW)
        cross(cell, 41, 18, RED)
        cell.ellipse(17, 35, 7, 5, PURPLE)
    elif district == 7 and variant == 0:
        cell.line(8, 50, 32, 7, PALE)
        cell.line(32, 7, 56, 50, PALE)
        cell.line(17, 50, 32, 21, CYAN)
        cell.line(32, 21, 47, 50, CYAN)
        for y in (28, 38, 48):
            cell.line(20, y, 44, y, STEEL)
        diamond(cell, 32, 36, 8, RED)
    else:
        cell.line(8, 46, 56, 46, STEEL)
        cell.line(14, 42, 28, 13, CYAN)
        cell.line(28, 13, 43, 42, PALE)
        cell.line(21, 42, 34, 21, CYAN)
        cell.line(34, 21, 49, 42, PALE)
        diamond(cell, 42, 24, 6, RED)
        cell.rect(12, 49, 40, 5, DARK)

    cell.pixel(4 + extra_index, 5 + variant, primary)
    cell.line(8, 55, 56, 55, secondary)


def draw_person(
    cell: Cell,
    foot_x: int,
    foot_y: int,
    coat: Color,
    accent: Color,
    pose: int,
) -> None:
    cell.ellipse(foot_x, foot_y + 1, 7, 2, SHADOW)
    cell.rect(foot_x - 4, foot_y - 19, 8, 13, coat)
    cell.rect(foot_x - 3, foot_y - 6, 3, 7, DARK)
    cell.rect(foot_x + 1, foot_y - 6, 3, 7, DARK)
    cell.ellipse(foot_x, foot_y - 23, 4, 4, BROWN)
    cell.rect(foot_x - 4, foot_y - 28, 8, 3, INK)
    if pose == 0:
        cell.line(
            foot_x + 4,
            foot_y - 16,
            foot_x + 11,
            foot_y - 9,
            accent,
        )
    elif pose == 1:
        cell.line(
            foot_x - 4,
            foot_y - 16,
            foot_x - 10,
            foot_y - 7,
            accent,
        )
        cell.rect(foot_x + 5, foot_y - 13, 7, 7, accent)
    elif pose == 2:
        cell.line(
            foot_x - 4,
            foot_y - 15,
            foot_x - 11,
            foot_y - 17,
            accent,
        )
        cell.line(
            foot_x + 4,
            foot_y - 15,
            foot_x + 11,
            foot_y - 17,
            accent,
        )
    else:
        cell.rect(foot_x - 8, foot_y - 17, 4, 10, accent)
        cell.line(
            foot_x + 4,
            foot_y - 15,
            foot_x + 9,
            foot_y - 21,
            accent,
        )


def draw_resident_scene(cell: Cell, district: int) -> None:
    primary = DISTRICT_PRIMARY[district]
    secondary = DISTRICT_SECONDARY[district]
    shadow_base(cell)

    if district == 0:
        cell.rect(36, 39, 17, 12, BROWN)
        cell.rect(39, 36, 11, 5, AMBER)
        draw_person(cell, 23, 53, DARK, CYAN, 1)
        cable(cell, 27, 36, 43, 29, STEEL)
    elif district == 1:
        cell.rect(35, 36, 18, 14, STEEL)
        cell.rect(38, 39, 12, 8, AMBER)
        draw_person(cell, 23, 53, BLUE, CYAN, 0)
        chevron(cell, 39, 25, 12, CYAN)
    elif district == 2:
        cell.ellipse(44, 35, 9, 15, GREEN)
        cell.ellipse(44, 36, 5, 10, SHADOW)
        draw_person(cell, 22, 53, STEEL, RED, 0)
        cell.line(27, 35, 37, 30, CYAN)
    elif district == 3:
        cell.rect(35, 38, 19, 12, BROWN)
        for x in range(38, 52, 4):
            cell.line(x, 40, x + 3, 46, PURPLE)
        draw_person(cell, 23, 53, PURPLE, AMBER, 0)
        diamond(cell, 46, 28, 6, LIGHT)
    elif district == 4:
        cell.rect(34, 39, 20, 12, BROWN)
        for x in (38, 44, 50):
            cell.line(x, 39, x - 2, 28, GREEN)
            cell.ellipse(x - 2, 27, 3, 2, AMBER)
        draw_person(cell, 21, 53, GREEN, AMBER, 0)
    elif district == 5:
        cell.ellipse(44, 40, 11, 8, ORANGE)
        cell.rect(40, 44, 8, 8, BROWN)
        draw_person(cell, 22, 53, BROWN, AMBER, 2)
        cell.line(29, 34, 39, 38, STEEL)
    elif district == 6:
        cell.rect(34, 39, 21, 12, PALE)
        cell.rect(38, 41, 13, 6, SHADOW)
        cross(cell, 40, 28, RED)
        draw_person(cell, 21, 53, WHITE, PURPLE, 0)
    else:
        cell.rect(35, 36, 20, 15, STEEL)
        cell.rect(39, 40, 12, 7, SHADOW)
        diamond(cell, 45, 27, 7, CYAN)
        draw_person(cell, 22, 53, DARK, RED, 3)

    cell.line(8, 55, 56, 55, secondary)
    cell.pixel(7 + district * 2, 7, primary)


def draw_story_cluster(cell: Cell, story_index: int) -> None:
    shadow_base(cell)
    if story_index == 0:
        for radius in (13, 9, 5):
            cell.ellipse(22, 40, radius, max(2, radius // 2), STEEL)
        cell.rect(35, 34, 20, 17, BROWN)
        cell.rect(39, 31, 12, 5, AMBER)
        cable(cell, 14, 22, 49, 30, CYAN)
    elif story_index == 1:
        cell.rect(9, 18, 46, 8, DARK)
        cable(cell, 12, 18, 52, 18, PALE)
        for x, color in ((17, AMBER), (31, RED), (45, CYAN)):
            cell.line(x, 20, x, 32, STEEL)
            cell.rect(x - 6, 31, 12, 9, color)
            cell.line(x - 4, 35, x + 4, 35, INK)
        cell.rect(15, 46, 34, 6, BROWN)
    elif story_index == 2:
        desk(cell, CYAN, 52)
        screen(cell, 11, 18, GREEN)
        screen(cell, 37, 18, AMBER)
        cell.rect(26, 14, 12, 24, DARK)
        diamond(cell, 32, 25, 5, RED)
        cell.rect(27, 43, 10, 4, PALE)
    else:
        cell.rect(7, 35, 50, 16, INK)
        cell.rect(9, 35, 46, 5, STEEL)
        cell.line(12, 40, 20, 50, DARK)
        cell.line(24, 40, 32, 50, DARK)
        cell.line(36, 40, 44, 50, DARK)
        cell.line(48, 40, 54, 48, DARK)
        cell.line(9, 34, 55, 34, AMBER)
        cell.rect(15, 24, 12, 8, BROWN)
        cell.rect(38, 22, 14, 10, RED)

    cell.pixel(8 + story_index * 9, 8, (CYAN, AMBER, RED, PURPLE)[story_index])


def render() -> bytes:
    canvas = Canvas()
    for index in range(len(AREA_LABELS)):
        cell = Cell(canvas, index)
        if index < 8:
            draw_exterior_signature(cell, index)
        else:
            draw_interior_signature(cell, index)
        cell.pixel(2 + index % 29, 2 + index // 5, WHITE)
    for index in range(len(EXTERIOR_LABELS)):
        draw_exterior_extra(Cell(canvas, 30 + index), index)
    for district in range(len(RESIDENT_LABELS)):
        draw_resident_scene(Cell(canvas, 44 + district), district)
    for index in range(len(STORY_LABELS)):
        draw_story_cluster(Cell(canvas, 52 + index), index)
    return bytes(canvas.pixels)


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
