#!/usr/bin/env python3
"""Render Chumrunner's final-resolution mission-site landmark atlas."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib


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

MISSION_PRIMARY = (
    GREEN,
    CYAN,
    GREEN,
    PURPLE,
    GREEN,
    ORANGE,
    PALE,
    CYAN,
    PURPLE,
    PURPLE,
    CYAN,
    WHITE,
)

MISSION_SECONDARY = (
    RED,
    AMBER,
    RED,
    AMBER,
    AMBER,
    RED,
    AMBER,
    RED,
    CYAN,
    AMBER,
    RED,
    CYAN,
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
    cell.line(x + width // 2, y + width // 2, x + width, y, color)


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


def cross(cell: Cell, x: int, y: int, color: Color) -> None:
    cell.rect(x + 3, y, 4, 10, color)
    cell.rect(x, y + 3, 10, 4, color)


def pedestal(cell: Cell, color: Color) -> None:
    cell.rect(19, 48, 26, 7, INK)
    cell.rect(22, 45, 20, 6, STEEL)
    cell.rect(27, 35, 10, 12, DARK)
    cell.line(24, 44, 40, 44, color)


def screen(
    cell: Cell, x: int, y: int, width: int, height: int, color: Color
) -> None:
    outlined_rect(cell, x, y, width, height, SHADOW)
    cell.rect(x + 4, y + 4, width - 8, 3, color)
    cell.line(x + 4, y + height - 5, x + width - 5, y + height - 5, STEEL)


def shadow_base(cell: Cell) -> None:
    cell.ellipse(32, 58, 27, 4, SHADOW)
    cell.line(7, 55, 57, 55, DARK)
    cell.line(11, 56, 53, 56, STEEL)


def draw_glass_ledger(cell: Cell, part: int) -> None:
    if part == 0:
        pedestal(cell, GREEN)
        outlined_rect(cell, 13, 10, 38, 27, DARK)
        for y, color in ((15, GREEN), (21, CYAN), (27, AMBER)):
            cell.rect(18, y, 24, 3, color)
            cell.rect(44, y, 3, 3, RED)
        cell.line(20, 34, 44, 12, WHITE)
        diamond(cell, 32, 23, 7, GREEN)
    elif part == 1:
        cell.rect(9, 11, 8, 42, STEEL)
        cell.rect(47, 11, 8, 42, STEEL)
        cable(cell, 13, 15, 51, 15, RED)
        for y in (23, 34, 45):
            cell.rect(15, y, 34, 5, DARK)
            chevron(cell, 20, y + 1, 9, RED)
            chevron(cell, 35, y + 1, 9, RED)
        cell.ellipse(32, 9, 9, 4, AMBER)
    else:
        pedestal(cell, CYAN)
        cell.ellipse(32, 31, 16, 10, GREEN)
        cell.ellipse(32, 30, 10, 6, SHADOW)
        cell.rect(25, 23, 14, 13, CYAN)
        cell.rect(28, 26, 8, 5, WHITE)
        cable(cell, 18, 34, 8, 22, GREEN)
        cable(cell, 46, 34, 56, 22, GREEN)
        chevron(cell, 23, 51, 18, AMBER)


def draw_ghost_carriage(cell: Cell, part: int) -> None:
    if part == 0:
        cell.rect(8, 27, 48, 24, INK)
        cell.rect(11, 30, 42, 16, PALE)
        for x in (15, 27, 39):
            cell.rect(x, 32, 9, 8, SHADOW)
            cell.line(x + 2, 35, x + 6, 35, CYAN)
        cell.ellipse(18, 50, 6, 6, DARK)
        cell.ellipse(46, 50, 6, 6, DARK)
        cable(cell, 12, 25, 52, 25, CYAN)
    elif part == 1:
        cell.rect(14, 12, 36, 40, STEEL)
        cell.rect(18, 16, 28, 32, SHADOW)
        for y in (20, 28, 36):
            cell.line(20, y, 44, y, BLUE)
        cell.line(23, 17, 23, 47, CYAN)
        cell.line(41, 17, 41, 47, CYAN)
        diamond(cell, 32, 32, 8, RED)
    else:
        cell.rect(28, 10, 7, 43, STEEL)
        cell.line(32, 13, 50, 20, CYAN)
        cell.line(32, 19, 15, 27, AMBER)
        cell.rect(48, 17, 8, 7, BLUE)
        cell.rect(9, 24, 9, 7, RED)
        for y in (36, 43, 50):
            chevron(cell, 19, y, 26, AMBER)
        cell.ellipse(32, 12, 6, 4, WHITE)


def draw_mercy_protocol(cell: Cell, part: int) -> None:
    if part == 0:
        cell.rect(9, 32, 46, 18, STEEL)
        cell.rect(13, 35, 38, 11, PALE)
        cell.ellipse(31, 36, 15, 7, GREEN)
        cell.rect(21, 31, 22, 8, SHADOW)
        cross(cell, 27, 14, RED)
        cable(cell, 15, 28, 48, 19, CYAN)
    elif part == 1:
        cell.rect(11, 39, 42, 13, DARK)
        cell.rect(15, 42, 34, 6, GREEN)
        for x in (17, 27, 37, 47):
            cell.line(x, 39, x, 17, STEEL)
            cell.rect(x - 2, 14, 5, 6, CYAN)
        cell.ellipse(32, 10, 13, 4, PALE)
        cell.line(13, 29, 51, 29, RED)
    else:
        pedestal(cell, GREEN)
        cell.line(32, 35, 32, 13, STEEL)
        cell.ellipse(32, 12, 11, 6, CYAN)
        cross(cell, 27, 18, WHITE)
        for x in (15, 49):
            cell.line(32, 20, x, 29, GREEN)
            diamond(cell, x, 30, 4, AMBER)
        chevron(cell, 22, 48, 20, GREEN)


def draw_dead_letters(cell: Cell, part: int) -> None:
    if part == 0:
        cell.rect(28, 8, 8, 44, STEEL)
        for y, radius, color in (
            (14, 5, PURPLE),
            (26, 8, AMBER),
            (41, 11, CYAN),
        ):
            diamond(cell, 32, y, radius, color)
        cable(cell, 9, 18, 28, 26, PURPLE)
        cable(cell, 55, 18, 36, 26, AMBER)
    elif part == 1:
        cell.rect(10, 14, 44, 38, DARK)
        for x in (16, 27, 38, 49):
            cell.rect(x, 19, 7, 24, STEEL)
            cell.rect(x + 2, 23, 3, 8, PURPLE)
        cell.line(13, 46, 51, 17, RED)
        cell.line(13, 17, 51, 46, RED)
        cell.rect(26, 42, 12, 8, AMBER)
    else:
        cell.rect(13, 41, 38, 11, BROWN)
        cell.ellipse(32, 39, 17, 10, STEEL)
        cell.ellipse(32, 38, 10, 6, SHADOW)
        cell.rect(29, 12, 6, 27, PALE)
        for y in (15, 22, 29):
            cell.line(20, y, 44, y + 4, CYAN)
        chevron(cell, 20, 50, 24, AMBER)


def draw_sump_votes(cell: Cell, part: int) -> None:
    if part == 0:
        cell.rect(8, 43, 48, 10, BROWN)
        for step in range(4):
            cell.rect(14 + step * 4, 39 - step * 5, 36 - step * 8, 5, STEEL)
        cell.rect(28, 14, 8, 18, GREEN)
        cell.ellipse(32, 12, 9, 5, AMBER)
        cell.line(19, 47, 45, 47, CYAN)
    elif part == 1:
        for x, color in ((15, GREEN), (26, AMBER), (38, CYAN), (49, RED)):
            cell.line(x, 48, x, 20, STEEL)
            diamond(cell, x, 17, 5, color)
            cell.rect(x - 3, 43, 6, 8, DARK)
        cable(cell, 12, 28, 52, 28, GREEN)
        cell.line(9, 52, 55, 52, BROWN)
    else:
        cell.rect(7, 39, 50, 13, BROWN)
        for x in (11, 21, 31, 41, 51):
            cell.line(x, 39, x + 8, 26, STEEL)
            cell.line(x + 8, 26, x + 2, 16, GREEN)
        cell.rect(19, 34, 26, 5, AMBER)
        chevron(cell, 20, 47, 24, GREEN)


def draw_knife_receipt(cell: Cell, part: int) -> None:
    if part == 0:
        outlined_rect(cell, 10, 12, 44, 39, BROWN)
        cell.rect(15, 17, 34, 29, SHADOW)
        cell.line(19, 20, 45, 43, ORANGE)
        cell.line(45, 20, 19, 43, ORANGE)
        diamond(cell, 32, 32, 9, WHITE)
        cell.rect(28, 28, 8, 18, RED)
    elif part == 1:
        cell.rect(14, 13, 36, 39, DARK)
        cell.rect(19, 18, 26, 19, STEEL)
        for x in (22, 28, 34, 40):
            cell.line(x, 20, x - 4, 35, RED)
        cell.rect(20, 40, 24, 7, BROWN)
        cell.line(24, 43, 40, 43, AMBER)
        cell.ellipse(32, 10, 8, 4, ORANGE)
    else:
        pedestal(cell, ORANGE)
        cell.rect(17, 15, 30, 21, PALE)
        cell.rect(20, 18, 24, 15, WHITE)
        for y in (21, 26, 31):
            cell.line(23, y, 40, y, BROWN)
        cell.line(17, 15, 47, 36, RED)
        diamond(cell, 32, 23, 5, AMBER)


def draw_last_order(cell: Cell, part: int) -> None:
    if part == 0:
        cell.rect(10, 41, 44, 10, STEEL)
        cell.rect(15, 37, 34, 6, PALE)
        outlined_rect(cell, 20, 12, 24, 25, DARK)
        cell.line(24, 18, 40, 18, AMBER)
        cell.line(24, 24, 39, 24, PALE)
        cell.line(24, 30, 35, 30, RED)
        diamond(cell, 47, 17, 5, PURPLE)
    elif part == 1:
        cell.rect(8, 39, 48, 14, BROWN)
        for x, height in ((11, 17), (21, 25), (32, 20), (43, 28)):
            cell.rect(x, 39 - height, 8, height, DARK)
            cell.line(x, 39 - height, x + 8, 39, PALE)
        cable(cell, 10, 18, 54, 26, RED)
        chevron(cell, 20, 46, 24, AMBER)
    else:
        cell.rect(27, 11, 10, 41, STEEL)
        cell.ellipse(32, 12, 9, 5, PURPLE)
        for y, color in ((23, AMBER), (34, RED), (45, CYAN)):
            diamond(cell, 32, y, 6, color)
            cell.line(13, y, 51, y, DARK)
        chevron(cell, 20, 50, 24, PALE)


def draw_no_passenger(cell: Cell, part: int) -> None:
    if part == 0:
        cell.rect(9, 13, 46, 39, STEEL)
        cell.rect(14, 18, 36, 29, SHADOW)
        for x in (20, 32, 44):
            cell.line(x, 19, x, 46, CYAN)
        cell.rect(17, 38, 30, 7, DARK)
        diamond(cell, 32, 31, 8, RED)
        cell.rect(29, 27, 6, 15, PALE)
    elif part == 1:
        outlined_rect(cell, 10, 11, 44, 41, DARK)
        for y in (16, 25, 34, 43):
            cell.rect(15, y, 34, 6, STEEL)
            for x in (19, 29, 39):
                cell.rect(x, y + 1, 5, 4, (CYAN, RED, AMBER)[(x // 10) % 3])
        cable(cell, 13, 9, 51, 9, PALE)
    else:
        cell.ellipse(32, 39, 18, 12, STEEL)
        cell.ellipse(32, 39, 11, 7, SHADOW)
        cell.rect(29, 10, 7, 29, CYAN)
        cell.line(16, 18, 48, 18, RED)
        cell.line(18, 46, 46, 46, AMBER)
        chevron(cell, 21, 49, 22, AMBER)


def draw_things_repair(cell: Cell, part: int) -> None:
    if part == 0:
        cell.ellipse(32, 32, 18, 22, STEEL)
        cell.ellipse(32, 32, 13, 17, SHADOW)
        for x, y, color in (
            (25, 24, PURPLE),
            (37, 20, CYAN),
            (40, 35, GREEN),
            (25, 40, AMBER),
        ):
            diamond(cell, x, y, 3, color)
            cell.line(32, 32, x, y, color)
        cell.rect(24, 50, 16, 5, DARK)
    elif part == 1:
        cell.rect(10, 39, 44, 13, BROWN)
        for x in (15, 27, 39, 51):
            cell.rect(x, 20, 7, 21, STEEL)
            cell.ellipse(x + 3, 19, 6, 5, CYAN)
            cell.rect(x + 1, 25, 4, 10, PURPLE)
        cable(cell, 12, 46, 52, 46, GREEN)
    else:
        cell.rect(28, 10, 8, 43, STEEL)
        for radius, color in ((15, PURPLE), (10, CYAN), (5, WHITE)):
            diamond(cell, 32, 26, radius, color)
        cable(cell, 9, 46, 28, 35, GREEN)
        cable(cell, 55, 46, 36, 35, GREEN)
        chevron(cell, 21, 50, 22, AMBER)


def draw_choir_locks(cell: Cell, part: int) -> None:
    if part == 0:
        cell.rect(9, 42, 46, 10, STEEL)
        for x, height, color in (
            (14, 18, PURPLE),
            (22, 26, CYAN),
            (30, 32, AMBER),
            (38, 24, RED),
            (46, 16, WHITE),
        ):
            cell.rect(x, 42 - height, 5, height, DARK)
            cell.rect(x + 1, 42 - height + 3, 3, height - 5, color)
        cable(cell, 11, 10, 53, 10, PALE)
    elif part == 1:
        cell.line(8, 49, 32, 7, PURPLE)
        cell.line(32, 7, 56, 49, PURPLE)
        cell.line(17, 49, 32, 21, CYAN)
        cell.line(32, 21, 47, 49, CYAN)
        for y in (28, 38, 48):
            cell.line(20, y, 44, y, STEEL)
        diamond(cell, 32, 36, 8, RED)
    else:
        for x, color in ((16, PURPLE), (32, AMBER), (48, CYAN)):
            cell.rect(x - 7, 44, 14, 9, INK)
            cell.rect(x - 4, 38, 8, 8, STEEL)
            diamond(cell, x, 28, 8, color)
            cell.line(x, 36, x, 40, PALE)
        cable(cell, 8, 18, 56, 18, WHITE)


def draw_all_names(cell: Cell, part: int) -> None:
    if part == 0:
        cell.rect(28, 11, 8, 42, BROWN)
        for x, y, color in (
            (14, 19, CYAN),
            (49, 17, RED),
            (18, 31, AMBER),
            (47, 34, PURPLE),
            (15, 46, WHITE),
            (50, 48, GREEN),
        ):
            cell.line(32, y + 1, x, y, STEEL)
            cell.rect(x - 4, y - 3, 8, 6, color)
        cell.rect(20, 50, 24, 5, INK)
    elif part == 1:
        cell.rect(10, 12, 44, 40, DARK)
        for x in (15, 24, 33, 42, 51):
            cell.rect(x, 15, 5, 34, STEEL)
        cell.line(13, 20, 51, 44, RED)
        cell.line(13, 44, 51, 20, RED)
        diamond(cell, 32, 32, 8, CYAN)
    else:
        cell.rect(27, 13, 10, 39, STEEL)
        cell.ellipse(32, 13, 12, 6, CYAN)
        cell.line(32, 19, 16, 34, GREEN)
        cell.line(32, 19, 48, 34, GREEN)
        for x in (16, 48):
            diamond(cell, x, 35, 6, WHITE)
        cell.rect(12, 47, 40, 6, DARK)
        chevron(cell, 20, 47, 24, AMBER)


def draw_chumrunner(cell: Cell, part: int) -> None:
    if part == 0:
        cell.ellipse(32, 31, 18, 24, STEEL)
        cell.ellipse(32, 31, 12, 19, SHADOW)
        cell.line(32, 10, 32, 52, CYAN)
        for y, color in ((18, WHITE), (29, RED), (41, PURPLE)):
            diamond(cell, 32, y, 8, color)
        cable(cell, 14, 48, 24, 40, AMBER)
        cable(cell, 50, 48, 40, 40, AMBER)
    elif part == 1:
        cell.rect(8, 42, 48, 11, STEEL)
        for x, color in ((13, CYAN), (24, GREEN), (35, PURPLE), (46, RED)):
            cell.line(x, 42, x, 19, PALE)
            diamond(cell, x, 16, 5, color)
            chevron(cell, x - 4, 46, 8, color)
        cable(cell, 10, 27, 54, 27, AMBER)
        diamond(cell, 32, 27, 8, WHITE)
    else:
        cell.rect(12, 46, 40, 8, INK)
        cell.ellipse(32, 43, 18, 9, STEEL)
        cell.ellipse(32, 42, 11, 5, CYAN)
        cell.line(17, 42, 32, 10, WHITE)
        cell.line(47, 42, 32, 10, WHITE)
        diamond(cell, 32, 28, 9, RED)
        chevron(cell, 20, 49, 24, AMBER)


DRAWERS = (
    draw_glass_ledger,
    draw_ghost_carriage,
    draw_mercy_protocol,
    draw_dead_letters,
    draw_sump_votes,
    draw_knife_receipt,
    draw_last_order,
    draw_no_passenger,
    draw_things_repair,
    draw_choir_locks,
    draw_all_names,
    draw_chumrunner,
)


def draw_site_cell(cell: Cell, mission: int, part: int) -> None:
    shadow_base(cell)
    DRAWERS[mission](cell, part)
    primary = MISSION_PRIMARY[mission]
    secondary = MISSION_SECONDARY[mission]
    cell.line(7, 55, 57, 55, secondary)
    index = mission * len(PARTS) + part
    for bit in range(6):
        cell.pixel(
            3 + bit,
            3,
            primary if index & (1 << bit) else DARK,
        )
    cell.pixel(2, 3, WHITE)


def render() -> bytes:
    canvas = Canvas()
    for mission in range(len(MISSION_IDS)):
        for part in range(len(PARTS)):
            draw_site_cell(
                Cell(canvas, mission * len(PARTS) + part),
                mission,
                part,
            )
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
