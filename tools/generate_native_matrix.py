#!/usr/bin/env python3
"""Render Chumrunner's final-resolution Matrix architecture/actor atlas."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
import zlib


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

TRANSPARENT = (0, 0, 0, 0)
INK = (3, 7, 13, 255)
SHADOW = (7, 16, 28, 255)
DARK = (10, 28, 40, 255)
MID = (21, 55, 68, 255)
STEEL = (41, 83, 91, 255)
CYAN_DARK = (20, 103, 112, 255)
CYAN = (79, 217, 210, 255)
CYAN_LIGHT = (190, 250, 237, 255)
BLUE = (76, 129, 217, 255)
AMBER = (242, 195, 91, 255)
RED_DARK = (91, 22, 50, 255)
RED = (235, 83, 114, 255)
PURPLE = (168, 125, 255, 255)
GREEN = (114, 212, 155, 255)


Color = tuple[int, int, int, int]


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


class Cell:
    def __init__(self, canvas: Canvas, column: int, row: int) -> None:
        self.canvas = canvas
        self.left = column * CELL_WIDTH
        self.top = row * CELL_HEIGHT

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

    def thick_line(
        self,
        x0: int,
        y0: int,
        x1: int,
        y1: int,
        width: int,
        color: Color,
    ) -> None:
        for offset in range(-(width // 2), width - width // 2):
            if abs(x1 - x0) >= abs(y1 - y0):
                self.line(x0, y0 + offset, x1, y1 + offset, color)
            else:
                self.line(x0 + offset, y0, x1 + offset, y1, color)


def frame(
    cell: Cell,
    x: int,
    y: int,
    width: int,
    height: int,
    edge: Color,
    face: Color,
) -> None:
    cell.rect(x, y, width, height, INK)
    cell.rect(x + 2, y + 2, width - 4, height - 4, face)
    cell.rect(x + 2, y + 2, width - 4, 2, edge)
    cell.rect(x + 2, y + 2, 2, height - 4, edge)


def platform(cell: Cell, accent: Color) -> None:
    cell.rect(5, 56, 38, 3, INK)
    cell.rect(9, 53, 30, 3, SHADOW)
    cell.rect(13, 51, 22, 2, accent)
    cell.rect(18, 59, 12, 2, DARK)


def draw_transit(cell: Cell) -> None:
    platform(cell, CYAN_DARK)
    cell.rect(8, 20, 5, 31, DARK)
    cell.rect(35, 20, 5, 31, DARK)
    cell.rect(10, 22, 2, 27, STEEL)
    cell.rect(36, 22, 2, 27, STEEL)
    cell.thick_line(13, 46, 24, 13, 3, CYAN_DARK)
    cell.thick_line(35, 46, 24, 13, 3, CYAN_DARK)
    cell.rect(21, 11, 7, 7, CYAN)
    cell.rect(23, 13, 3, 3, INK)
    for y in (28, 36, 44):
        cell.rect(17, y, 14, 2, MID)


def draw_entry(cell: Cell) -> None:
    platform(cell, AMBER)
    frame(cell, 7, 12, 34, 40, AMBER, DARK)
    frame(cell, 12, 17, 24, 30, CYAN, SHADOW)
    cell.rect(17, 22, 14, 20, MID)
    cell.rect(21, 26, 6, 12, CYAN_DARK)
    cell.rect(23, 29, 2, 6, CYAN_LIGHT)
    cell.rect(4, 25, 3, 17, STEEL)
    cell.rect(41, 25, 3, 17, STEEL)


def draw_control(cell: Cell) -> None:
    platform(cell, CYAN)
    frame(cell, 9, 15, 30, 37, CYAN, DARK)
    cell.rect(13, 20, 22, 9, MID)
    cell.rect(16, 23, 4, 3, CYAN_LIGHT)
    cell.rect(23, 23, 9, 3, CYAN_DARK)
    for y, width in ((33, 18), (39, 14), (45, 20)):
        cell.rect(14, y, width, 3, STEEL)
        cell.rect(15, y, max(2, width - 5), 1, CYAN)
    cell.rect(22, 7, 4, 8, STEEL)
    cell.rect(19, 7, 10, 3, CYAN)


def draw_data(cell: Cell) -> None:
    platform(cell, BLUE)
    for x, y, width in (
        (7, 40, 34),
        (10, 31, 30),
        (13, 22, 26),
        (16, 13, 22),
    ):
        frame(cell, x, y, width, 9, BLUE, DARK)
        cell.rect(x + 4, y + 4, width - 8, 2, CYAN_DARK)
    cell.rect(21, 8, 6, 5, CYAN_LIGHT)


def draw_exit(cell: Cell) -> None:
    platform(cell, AMBER)
    cell.thick_line(9, 48, 9, 18, 4, DARK)
    cell.thick_line(39, 48, 39, 18, 4, DARK)
    cell.thick_line(9, 18, 24, 8, 4, AMBER)
    cell.thick_line(39, 18, 24, 8, 4, AMBER)
    cell.thick_line(15, 32, 31, 32, 5, CYAN)
    cell.thick_line(27, 24, 35, 32, 5, CYAN)
    cell.thick_line(35, 32, 27, 40, 5, CYAN)
    cell.rect(6, 46, 36, 4, STEEL)


def draw_gate(cell: Cell) -> None:
    platform(cell, PURPLE)
    cell.thick_line(24, 7, 42, 29, 5, PURPLE)
    cell.thick_line(42, 29, 24, 53, 5, PURPLE)
    cell.thick_line(24, 53, 6, 29, 5, BLUE)
    cell.thick_line(6, 29, 24, 7, 5, BLUE)
    cell.rect(17, 22, 14, 16, INK)
    frame(cell, 19, 24, 10, 12, RED, RED_DARK)
    cell.rect(22, 27, 4, 5, AMBER)
    cell.rect(23, 32, 2, 3, AMBER)


def draw_utility(cell: Cell) -> None:
    platform(cell, GREEN)
    cell.rect(19, 9, 10, 43, DARK)
    cell.rect(5, 25, 38, 10, DARK)
    cell.rect(22, 11, 4, 39, GREEN)
    cell.rect(7, 28, 34, 4, GREEN)
    frame(cell, 15, 19, 18, 22, CYAN, SHADOW)
    cell.rect(21, 24, 6, 12, CYAN_DARK)
    cell.rect(18, 27, 12, 6, CYAN_DARK)
    cell.rect(22, 28, 4, 4, CYAN_LIGHT)
    for x, y in ((4, 22), (40, 22), (4, 35), (40, 35)):
        cell.rect(x, y, 4, 4, AMBER)


def draw_objective(cell: Cell) -> None:
    platform(cell, AMBER)
    cell.thick_line(24, 7, 40, 28, 3, AMBER)
    cell.thick_line(40, 28, 24, 51, 3, AMBER)
    cell.thick_line(24, 51, 8, 28, 3, CYAN)
    cell.thick_line(8, 28, 24, 7, 3, CYAN)
    cell.thick_line(24, 12, 24, 47, 2, CYAN_DARK)
    cell.thick_line(12, 28, 36, 28, 2, CYAN_DARK)
    cell.rect(18, 22, 12, 13, RED_DARK)
    cell.rect(20, 24, 8, 9, AMBER)
    cell.rect(22, 26, 4, 5, CYAN_LIGHT)


def actor_shadow(cell: Cell, width: int) -> None:
    cell.rect(24 - width // 2, 56, width, 3, INK)
    cell.rect(24 - (width - 8) // 2, 59, width - 8, 2, SHADOW)


def draw_probe(cell: Cell) -> None:
    actor_shadow(cell, 34)
    frame(cell, 10, 18, 28, 24, RED, DARK)
    cell.rect(14, 22, 20, 15, RED_DARK)
    cell.rect(18, 24, 12, 10, RED)
    cell.rect(21, 26, 6, 6, CYAN_LIGHT)
    cell.rect(23, 28, 2, 2, INK)
    cell.rect(4, 27, 8, 4, RED)
    cell.rect(36, 27, 8, 4, RED)
    cell.rect(7, 23, 3, 12, STEEL)
    cell.rect(38, 23, 3, 12, STEEL)
    cell.rect(18, 42, 4, 13, MID)
    cell.rect(27, 42, 4, 13, MID)


def draw_blocker(cell: Cell) -> None:
    actor_shadow(cell, 40)
    frame(cell, 5, 8, 38, 47, RED, RED_DARK)
    cell.rect(9, 13, 30, 10, DARK)
    cell.rect(12, 16, 24, 4, RED)
    cell.rect(9, 28, 30, 4, PURPLE)
    cell.rect(12, 36, 24, 3, RED)
    cell.rect(15, 43, 18, 7, DARK)
    for x, y in ((7, 10), (38, 10), (7, 50), (38, 50)):
        cell.rect(x, y, 3, 3, AMBER)


def draw_attack(cell: Cell) -> None:
    actor_shadow(cell, 34)
    cell.rect(19, 7, 10, 9, RED_DARK)
    cell.rect(21, 9, 6, 5, RED)
    cell.rect(16, 16, 16, 25, DARK)
    cell.rect(19, 19, 10, 17, RED_DARK)
    cell.rect(21, 21, 6, 8, RED)
    cell.thick_line(17, 19, 5, 42, 5, STEEL)
    cell.thick_line(31, 19, 43, 8, 5, STEEL)
    cell.thick_line(42, 8, 46, 4, 2, AMBER)
    cell.thick_line(20, 39, 15, 55, 5, MID)
    cell.thick_line(28, 39, 34, 55, 5, MID)
    cell.rect(3, 40, 7, 4, RED)


def draw_suppressor(cell: Cell) -> None:
    actor_shadow(cell, 42)
    cell.rect(8, 14, 32, 32, PURPLE)
    cell.rect(12, 10, 24, 40, RED_DARK)
    cell.rect(6, 22, 36, 16, DARK)
    cell.rect(14, 18, 20, 24, MID)
    cell.rect(19, 23, 10, 14, INK)
    cell.rect(22, 26, 4, 8, CYAN_LIGHT)
    cell.thick_line(7, 14, 41, 47, 4, RED)
    cell.thick_line(41, 14, 7, 47, 4, PURPLE)
    cell.rect(11, 47, 7, 8, MID)
    cell.rect(30, 47, 7, 8, MID)


def draw_black(cell: Cell) -> None:
    actor_shadow(cell, 44)
    cell.rect(19, 4, 10, 9, RED_DARK)
    cell.rect(21, 7, 2, 2, RED)
    cell.rect(26, 7, 2, 2, RED)
    cell.thick_line(24, 12, 8, 47, 12, INK)
    cell.thick_line(24, 12, 40, 47, 12, INK)
    cell.rect(13, 22, 22, 28, RED_DARK)
    cell.rect(16, 18, 16, 29, SHADOW)
    cell.rect(20, 15, 8, 30, DARK)
    cell.thick_line(14, 39, 4, 55, 5, PURPLE)
    cell.thick_line(34, 39, 44, 55, 5, RED)
    cell.rect(21, 19, 6, 4, RED)


def draw_persona(cell: Cell, action: bool) -> None:
    actor_shadow(cell, 34)
    bob = 0 if not action else -2
    cell.rect(20, 5 + bob, 9, 8, CYAN_LIGHT)
    cell.rect(18, 8 + bob, 13, 4, CYAN)
    cell.rect(17, 14 + bob, 15, 25, MID)
    cell.rect(20, 17 + bob, 9, 16, CYAN)
    cell.rect(22, 20 + bob, 5, 8, BLUE if not action else AMBER)
    cell.thick_line(
        18, 17 + bob, 8 if action else 12, 37 + bob, 5, STEEL
    )
    cell.thick_line(
        31, 17 + bob, 44 if action else 36, 31 + bob, 5, STEEL
    )
    cell.thick_line(20, 38 + bob, 15, 55, 5, STEEL)
    cell.thick_line(29, 38 + bob, 35, 55, 5, STEEL)
    cell.rect(22, 7 + bob, 5, 2, INK)
    if action:
        cell.rect(40, 25, 6, 6, AMBER)
        cell.rect(42, 21, 2, 14, CYAN_LIGHT)
        cell.rect(37, 27, 9, 2, CYAN_LIGHT)
    else:
        cell.rect(5, 34, 5, 5, BLUE)
        cell.rect(7, 31, 2, 11, CYAN)


def draw_defeated(cell: Cell) -> None:
    actor_shadow(cell, 42)
    cell.rect(5, 42, 38, 10, RED_DARK)
    cell.rect(9, 38, 24, 11, DARK)
    cell.rect(30, 36, 10, 9, MID)
    cell.rect(33, 38, 5, 3, RED)
    cell.rect(13, 32, 8, 8, STEEL)
    cell.rect(4, 51, 7, 3, RED)
    cell.rect(37, 48, 7, 3, PURPLE)
    cell.rect(22, 53, 4, 3, CYAN_DARK)


def draw_ice_entrance(cell: Cell, family: int) -> None:
    """Break the family silhouette into scan-built horizontal fragments."""
    accent = (CYAN, PURPLE, RED, PURPLE, RED)[family]
    for y in range(9 + family % 2, 53, 7):
        cell.rect(3, y, 42, 2, TRANSPARENT)
        cell.rect(5 + (y + family * 3) % 35, y, 7, 2, accent)
    cell.rect(2 + family, 8, 2, 46, accent)
    cell.rect(42 - family, 13, 2, 39, CYAN_DARK)
    for offset in range(5):
        x = 5 + (family * 7 + offset * 9) % 37
        y = 7 + (family * 11 + offset * 13) % 45
        cell.rect(x, y, 2, 2, CYAN_LIGHT if offset == 0 else accent)


def draw_ice_attack(cell: Cell, family: int) -> None:
    """Add a family-specific committed attack pose and travel direction."""
    if family == 0:
        cell.thick_line(22, 27, 2, 9, 4, RED)
        cell.thick_line(27, 27, 46, 9, 4, RED)
        cell.rect(0, 7, 8, 4, CYAN_LIGHT)
        cell.rect(40, 7, 8, 4, CYAN_LIGHT)
    elif family == 1:
        cell.rect(1, 23, 10, 20, RED_DARK)
        cell.rect(3, 26, 8, 14, RED)
        cell.thick_line(11, 33, 0, 33, 5, AMBER)
    elif family == 2:
        cell.thick_line(31, 18, 46, 44, 6, RED)
        cell.thick_line(36, 28, 46, 44, 2, CYAN_LIGHT)
        cell.rect(40, 42, 8, 5, AMBER)
    elif family == 3:
        cell.thick_line(24, 28, 2, 14, 5, PURPLE)
        cell.thick_line(24, 28, 46, 14, 5, RED)
        cell.rect(0, 11, 7, 7, CYAN_LIGHT)
        cell.rect(41, 11, 7, 7, CYAN_LIGHT)
    else:
        cell.thick_line(15, 35, 1, 19, 7, PURPLE)
        cell.thick_line(34, 35, 47, 19, 7, RED)
        cell.rect(0, 16, 8, 6, CYAN_LIGHT)
        cell.rect(40, 16, 8, 6, AMBER)


def draw_ice_block(cell: Cell, family: int) -> None:
    """Place a differently keyed barrier in front of each ICE family."""
    accent = (CYAN, PURPLE, RED, AMBER, RED)[family]
    inset = 2 + family
    cell.rect(inset, 13 + family, 3, 38 - family * 2, INK)
    cell.rect(43 - family, 13 + family, 3, 38 - family * 2, INK)
    cell.rect(inset + 2, 15 + family, 2, 34 - family * 2, accent)
    cell.rect(42 - family, 15 + family, 2, 34 - family * 2, accent)
    if family == 0:
        cell.thick_line(5, 18, 43, 47, 2, accent)
    elif family == 1:
        cell.rect(2, 24, 44, 9, RED_DARK)
        cell.rect(4, 26, 40, 3, accent)
    elif family == 2:
        cell.thick_line(5, 47, 43, 18, 3, accent)
    elif family == 3:
        cell.thick_line(5, 18, 43, 47, 2, accent)
        cell.thick_line(43, 18, 5, 47, 2, PURPLE)
    else:
        frame(cell, 3, 11, 42, 43, RED, SHADOW)
        cell.rect(7, 15, 34, 2, PURPLE)


def draw_ice_damage(cell: Cell, family: int) -> None:
    """Carve family-specific integrity holes and retain impact debris."""
    accent = (CYAN, PURPLE, AMBER, RED, CYAN_LIGHT)[family]
    holes = (
        ((12, 19, 7, 8), (29, 35, 8, 6)),
        ((7, 11, 10, 12), (31, 35, 9, 11)),
        ((18, 14, 9, 9), (8, 39, 8, 9)),
        ((10, 22, 11, 8), (29, 12, 8, 13)),
        ((17, 18, 8, 14), (31, 38, 10, 9)),
    )[family]
    for x, y, width, height in holes:
        cell.rect(x, y, width, height, TRANSPARENT)
        cell.rect(x - 2, y + height // 2, 3, 2, accent)
        cell.rect(x + width, y + 1, 3, 2, RED)
    impact_x = (40, 7, 39, 8, 39)[family]
    impact_y = (18, 31, 25, 15, 23)[family]
    cell.rect(impact_x, impact_y, 6, 6, CYAN_LIGHT)
    cell.rect(impact_x - 3, impact_y + 2, 3, 2, RED)
    cell.rect(impact_x + 2, impact_y - 3, 2, 3, accent)


def draw_ice_defeated(cell: Cell, family: int) -> None:
    """Draw five recognizable collapsed bodies rather than one shared pile."""
    actor_shadow(cell, 42)
    if family == 0:
        cell.rect(5, 43, 38, 8, RED_DARK)
        cell.rect(16, 37, 17, 9, DARK)
        cell.rect(21, 39, 7, 5, CYAN_LIGHT)
        cell.rect(4, 35, 11, 3, STEEL)
        cell.rect(35, 50, 9, 3, RED)
    elif family == 1:
        cell.rect(3, 31, 13, 23, RED_DARK)
        cell.rect(7, 35, 7, 15, RED)
        cell.rect(15, 45, 29, 8, DARK)
        cell.rect(24, 42, 17, 3, PURPLE)
        cell.rect(38, 39, 6, 6, AMBER)
    elif family == 2:
        cell.rect(10, 43, 28, 9, DARK)
        cell.rect(15, 38, 18, 8, RED_DARK)
        cell.thick_line(14, 44, 2, 54, 4, STEEL)
        cell.thick_line(34, 44, 46, 35, 4, STEEL)
        cell.rect(40, 32, 7, 4, AMBER)
    elif family == 3:
        cell.rect(7, 42, 34, 10, PURPLE)
        cell.rect(13, 38, 22, 11, DARK)
        cell.thick_line(8, 39, 20, 53, 3, RED)
        cell.thick_line(40, 37, 29, 53, 3, PURPLE)
        cell.rect(22, 40, 5, 4, CYAN_LIGHT)
    else:
        cell.rect(4, 43, 40, 11, INK)
        cell.rect(11, 38, 27, 12, SHADOW)
        cell.rect(19, 34, 12, 11, DARK)
        cell.rect(22, 36, 7, 4, RED)
        cell.thick_line(9, 46, 1, 55, 4, PURPLE)
        cell.thick_line(38, 46, 46, 55, 4, RED)


def draw_ice_state(cell: Cell, family: int, state: int) -> None:
    if state == 5:
        draw_ice_defeated(cell, family)
        return
    ICE_BASE_DRAWERS[family](cell)
    if state == 1:
        draw_ice_entrance(cell, family)
    elif state == 2:
        draw_ice_attack(cell, family)
    elif state == 3:
        draw_ice_block(cell, family)
    elif state == 4:
        draw_ice_damage(cell, family)


def draw_persona_hit(cell: Cell) -> None:
    draw_persona(cell, True)
    cell.rect(7, 16, 8, 8, RED)
    cell.rect(4, 19, 5, 3, AMBER)
    cell.rect(11, 12, 3, 5, CYAN_LIGHT)


def draw_persona_shield(cell: Cell) -> None:
    draw_persona(cell, False)
    cell.rect(4, 8, 3, 45, PURPLE)
    cell.rect(41, 8, 3, 45, PURPLE)
    cell.rect(7, 6, 34, 3, BLUE)
    cell.rect(7, 52, 34, 3, BLUE)


def draw_persona_travel(cell: Cell) -> None:
    draw_persona(cell, True)
    for x, width in ((2, 12), (5, 16), (8, 19)):
        cell.rect(x, 44 + (x % 3), width, 2, CYAN_DARK)
    cell.rect(1, 50, 22, 2, BLUE)


def draw_support_symbol(cell: Cell, row: int, column: int) -> None:
    """Fill the remaining cells with reusable state-specific pixel effects."""
    accent = (
        (RED, PURPLE, CYAN),
        (AMBER, GREEN, RED),
        (PURPLE, AMBER, RED),
        (RED, CYAN, PURPLE),
        (CYAN, GREEN, RED),
    )[row - 2][column]
    actor_shadow(cell, 34 + column * 4)
    if row == 2:
        if column == 0:
            draw_persona_hit(cell)
        elif column == 1:
            draw_persona_shield(cell)
        else:
            for inset in (4, 9, 14):
                frame(
                    cell, inset, 8 + inset // 2,
                    48 - inset * 2, 50 - inset,
                    accent, TRANSPARENT,
                )
            cell.rect(21, 24, 6, 14, CYAN_LIGHT)
    elif row == 3:
        if column == 0:
            cell.thick_line(4, 45, 43, 12, 5, accent)
            cell.rect(39, 8, 9, 9, CYAN_LIGHT)
        elif column == 1:
            frame(cell, 7, 12, 34, 39, accent, SHADOW)
            cell.rect(13, 18, 22, 27, TRANSPARENT)
            cell.rect(22, 25, 5, 13, CYAN_LIGHT)
        else:
            for y in range(9, 54, 7):
                cell.rect(3, y, 42, 2, accent)
            cell.rect(21, 6, 6, 51, RED_DARK)
    elif row == 4:
        if column == 0:
            frame(cell, 5, 8, 38, 48, accent, DARK)
            frame(cell, 11, 14, 26, 36, CYAN, TRANSPARENT)
        elif column == 1:
            for x, y in ((7, 13), (35, 11), (12, 45), (38, 39)):
                cell.rect(x, y, 6, 6, accent)
                cell.rect(x + 2, y - 3, 2, 12, CYAN_LIGHT)
        else:
            cell.thick_line(6, 13, 42, 50, 5, accent)
            cell.thick_line(42, 13, 6, 50, 5, RED)
            cell.rect(19, 25, 10, 14, INK)
    elif row == 5:
        if column == 0:
            for size in (25, 17, 9):
                frame(
                    cell, 24 - size // 2, 31 - size // 2,
                    size, size, accent, TRANSPARENT,
                )
        elif column == 1:
            for index in range(9):
                x = 4 + (index * 13) % 39
                y = 8 + (index * 17) % 44
                cell.rect(x, y, 3 + index % 3, 2, accent)
        else:
            cell.thick_line(7, 50, 40, 11, 6, RED)
            cell.thick_line(40, 50, 7, 11, 3, accent)
            cell.rect(20, 25, 8, 12, CYAN_LIGHT)
    else:
        if column == 0:
            cell.thick_line(5, 9, 43, 54, 5, accent)
            cell.thick_line(43, 9, 5, 54, 3, DARK)
            cell.rect(20, 25, 8, 13, TRANSPARENT)
        elif column == 1:
            cell.thick_line(24, 5, 43, 31, 4, AMBER)
            cell.thick_line(43, 31, 24, 56, 4, AMBER)
            cell.thick_line(24, 56, 5, 31, 4, CYAN)
            cell.thick_line(5, 31, 24, 5, 4, CYAN)
            cell.rect(19, 25, 11, 13, GREEN)
        else:
            for y in range(8, 55, 6):
                width = 42 - ((y // 6) % 4) * 6
                cell.rect((48 - width) // 2, y, width, 3, accent)
            cell.rect(22, 5, 4, 53, INK)


NODE_DRAWERS = (
    draw_transit,
    draw_entry,
    draw_control,
    draw_data,
    draw_exit,
    draw_gate,
    draw_utility,
    draw_objective,
)
ICE_BASE_DRAWERS = (
    draw_probe,
    draw_blocker,
    draw_attack,
    draw_suppressor,
    draw_black,
)


def render() -> bytes:
    canvas = Canvas()
    for column, draw in enumerate(NODE_DRAWERS):
        draw(Cell(canvas, column, 0))
    for state in range(len(ICE_STATE_LABELS)):
        row = state + 1
        for family in range(len(ICE_LABELS)):
            draw_ice_state(Cell(canvas, family, row), family, state)
        if row == 1:
            draw_persona(Cell(canvas, 5, row), False)
            draw_persona(Cell(canvas, 6, row), True)
            draw_persona_travel(Cell(canvas, 7, row))
        else:
            for column in range(3):
                draw_support_symbol(Cell(canvas, column + 5, row), row, column)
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
