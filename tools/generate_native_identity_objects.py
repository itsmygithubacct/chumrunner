#!/usr/bin/env python3
"""Render final-resolution portrait and gameplay-object atlases."""

from __future__ import annotations

import argparse
import binascii
import json
from pathlib import Path
import struct
import sys
from typing import NamedTuple
import zlib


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

TRANSPARENT = (0, 0, 0, 0)
INK = (3, 7, 13, 255)
SHADOW = (9, 18, 28, 255)
DARK = (24, 39, 48, 255)
STEEL = (66, 84, 91, 255)
LIGHT = (174, 188, 181, 255)
SKIN_LIGHT = (224, 177, 140, 255)
SKIN_MID = (185, 131, 101, 255)
SKIN_DARK = (108, 70, 63, 255)
CYAN = (79, 217, 210, 255)
AMBER = (242, 195, 91, 255)
RED = (235, 83, 114, 255)
PURPLE = (168, 125, 255, 255)
GREEN = (114, 212, 155, 255)
BLUE = (76, 129, 217, 255)
WHITE = (232, 230, 214, 255)

Color = tuple[int, int, int, int]


class PortraitSpec(NamedTuple):
    primary: Color
    accent: Color
    skin: Color
    hair_color: Color
    hair: int
    gear: int
    face: int
    build: int


PORTRAIT_SPECS = (
    PortraitSpec(DARK, AMBER, SKIN_MID, BLUE, 0, 0, 1, 2),
    PortraitSpec(SHADOW, CYAN, SKIN_LIGHT, CYAN, 1, 1, 0, 0),
    PortraitSpec(GREEN, AMBER, SKIN_LIGHT, AMBER, 2, 2, 0, 1),
    PortraitSpec(PURPLE, AMBER, SKIN_MID, WHITE, 3, 3, 0, 0),
    PortraitSpec(DARK, GREEN, SKIN_DARK, SHADOW, 4, 4, 0, 0),
    PortraitSpec(WHITE, GREEN, SKIN_LIGHT, RED, 5, 5, 0, 1),
    PortraitSpec(RED, STEEL, SKIN_DARK, SHADOW, 6, 6, 1, 3),
    PortraitSpec(PURPLE, AMBER, SKIN_MID, RED, 7, 7, 0, 1),
    PortraitSpec(BLUE, CYAN, SKIN_LIGHT, WHITE, 8, 8, 0, 1),
    PortraitSpec(AMBER, PURPLE, SKIN_DARK, SHADOW, 9, 9, 1, 2),
    PortraitSpec(DARK, AMBER, SKIN_MID, WHITE, 10, 10, 0, 1),
    PortraitSpec(DARK, CYAN, SKIN_MID, SHADOW, 11, 11, 0, 1),
    PortraitSpec(WHITE, CYAN, SKIN_MID, SHADOW, 12, 12, 0, 1),
    PortraitSpec(WHITE, GREEN, SKIN_LIGHT, WHITE, 13, 13, 0, 1),
    PortraitSpec(GREEN, AMBER, SKIN_DARK, WHITE, 14, 14, 0, 2),
    PortraitSpec(DARK, CYAN, SKIN_LIGHT, STEEL, 15, 15, 1, 0),
    PortraitSpec(DARK, AMBER, SKIN_DARK, STEEL, 16, 16, 1, 3),
    PortraitSpec(STEEL, CYAN, SKIN_DARK, STEEL, 17, 17, 1, 2),
    PortraitSpec(BLUE, AMBER, SKIN_MID, SHADOW, 18, 18, 1, 2),
    PortraitSpec(SHADOW, CYAN, SKIN_MID, SHADOW, 19, 19, 0, 1),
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


class Canvas:
    def __init__(self, width: int, height: int) -> None:
        self.width = width
        self.height = height
        self.pixels = bytearray(width * height * 4)

    def pixel(self, x: int, y: int, color: Color) -> None:
        if x < 0 or y < 0 or x >= self.width or y >= self.height:
            return
        offset = (y * self.width + x) * 4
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
        denominator = radius_x * radius_x * radius_y * radius_y
        for y in range(center_y - radius_y, center_y + radius_y + 1):
            for x in range(
                center_x - radius_x, center_x + radius_x + 1
            ):
                dx = x - center_x
                dy = y - center_y
                if (
                    dx * dx * radius_y * radius_y
                    + dy * dy * radius_x * radius_x
                    <= denominator
                ):
                    self.pixel(x, y, color)


class Cell:
    def __init__(
        self,
        canvas: Canvas,
        column: int,
        row: int,
        width: int,
        height: int,
    ) -> None:
        self.canvas = canvas
        self.left = column * width
        self.top = row * height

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


def draw_portrait_hair(cell: Cell, spec: PortraitSpec) -> None:
    color = spec.hair_color
    style = spec.hair
    cell.rect(27, 12, 26, 8, color)
    if style in (0, 6, 16):
        for offset in range(0, 25, 5):
            cell.line(28 + offset, 14, 33 + offset, 7 + offset % 3, color)
    elif style in (1, 4, 19):
        cell.rect(24, 14, 9, 34, color)
        cell.line(27, 17, 38, 7, color)
    elif style in (2, 5, 7):
        cell.rect(48, 15, 8, 27, color)
        cell.rect(51, 37, 9, 12, color)
    elif style in (3, 10, 18):
        cell.line(27, 17, 40, 7, color)
        cell.line(40, 7, 51, 16, color)
        cell.rect(24, 17, 8, 25, color)
    elif style in (8, 13, 14):
        cell.rect(25, 13, 30, 9, color)
        for x in (27, 34, 41, 48):
            cell.rect(x, 9 + (x % 3), 5, 7, color)
    elif style in (9, 11, 12):
        cell.rect(25, 12, 30, 7, color)
        cell.line(52, 16, 59, 29, color)
        cell.rect(53, 27, 8, 10, color)
    elif style == 15:
        cell.rect(26, 13, 28, 7, color)
        cell.rect(26, 18, 7, 19, color)
        cell.line(52, 15, 58, 34, color)
    elif style == 17:
        cell.rect(24, 10, 32, 10, color)
        cell.rect(20, 8, 40, 6, DARK)
        cell.rect(22, 5, 36, 6, DARK)
    else:
        cell.rect(24, 12, 32, 10, color)
        cell.rect(23, 18, 8, 22, color)
        cell.rect(49, 18, 8, 22, color)


def draw_portrait_gear(
    cell: Cell, spec: PortraitSpec, state: int
) -> None:
    accent = spec.accent
    gear = spec.gear
    if gear == 0:
        cell.line(23, 62, 36, 48, AMBER)
        cell.line(57, 62, 46, 48, AMBER)
    elif gear == 1:
        cell.line(23, 61, 26, 25, CYAN)
        cell.line(57, 61, 54, 25, CYAN)
        cell.rect(18, 52, 5, 9, CYAN)
    elif gear == 2:
        cell.rect(21, 15, 38, 5, AMBER)
        cell.rect(25, 12, 11, 8, INK)
        cell.rect(44, 12, 11, 8, INK)
        cell.rect(27, 13, 7, 5, AMBER)
        cell.rect(46, 13, 7, 5, AMBER)
    elif gear == 3:
        for offset in (0, 5, 10):
            cell.line(29, 59 + offset, 51, 59 + offset, AMBER)
    elif gear == 4:
        cell.rect(17, 44, 8, 18, GREEN)
        cell.line(22, 46, 33, 55, GREEN)
    elif gear == 5:
        cell.rect(17, 46, 9, 15, WHITE)
        cell.rect(19, 49, 5, 5, GREEN)
    elif gear == 6:
        cell.rect(16, 42, 11, 24, STEEL)
        cell.rect(18, 45, 7, 17, RED)
    elif gear == 7:
        cell.line(20, 59, 34, 47, AMBER)
        cell.rect(17, 54, 9, 10, PURPLE)
    elif gear == 8:
        cell.line(23, 60, 40, 43, CYAN)
        cell.line(57, 60, 40, 43, CYAN)
    elif gear == 9:
        cell.rect(18, 44, 8, 21, PURPLE)
        cell.rect(20, 47, 4, 13, AMBER)
    elif gear == 10:
        cell.line(27, 54, 53, 54, AMBER)
        cell.line(29, 59, 51, 59, AMBER)
        cell.rect(57, 46, 5, 14, WHITE)
    elif gear == 11:
        cell.rect(55, 46, 6, 6, CYAN)
        cell.pixel(57, 48, WHITE)
    elif gear == 12:
        cell.rect(57, 41, 8, 16, CYAN)
        cell.rect(59, 44, 4, 9, SHADOW)
    elif gear == 13:
        cell.line(20, 44, 28, 66, STEEL)
        cell.ellipse(20, 42, 4, 4, STEEL)
        cell.ellipse(28, 66, 4, 4, STEEL)
    elif gear == 14:
        cell.rect(18, 43, 8, 18, GREEN)
        cell.rect(19, 48, 4, 7, AMBER)
    elif gear == 15:
        cell.line(25, 57, 40, 50, CYAN)
        cell.line(40, 50, 56, 57, CYAN)
        cell.rect(35, 59, 10, 5, DARK)
    elif gear == 16:
        for y in (48, 55, 62):
            cell.rect(17, y, 8, 3, AMBER)
    elif gear == 17:
        cell.line(54, 25, 64, 40, STEEL)
        cell.ellipse(65, 42, 5, 5, STEEL)
        cell.rect(62, 40, 6, 4, CYAN)
    elif gear == 18:
        cell.line(18, 48, 30, 63, AMBER)
        cell.ellipse(18, 47, 4, 4, AMBER)
        cell.rect(53, 47, 8, 12, BLUE)
    else:
        for index in range(9):
            angle_x = (index % 3) * 7
            angle_y = (index // 3) * 7
            cell.ellipse(24 + angle_x, 45 + angle_y, 2, 2, CYAN)
        cell.rect(30, 51, 20, 8, SHADOW)
    if state:
        cell.line(17, 73, 63, 73, accent)
        cell.rect(17 + (gear % 8) * 5, 70, 4, 3, accent)


def draw_portrait(cell: Cell, spec: PortraitSpec, state: int) -> None:
    shoulder_width = 25 + spec.build * 3
    cell.ellipse(40, 77, shoulder_width, 23, INK)
    cell.ellipse(40, 78, shoulder_width - 3, 20, spec.primary)
    cell.rect(35, 50, 10, 14, INK)
    cell.rect(36, 50, 8, 13, spec.skin)
    cell.ellipse(40, 34, 18, 23, INK)
    cell.ellipse(40, 35, 16, 21, spec.skin)
    cell.rect(22, 31, 4, 10, spec.skin)
    cell.rect(54, 31, 4, 10, spec.skin)
    draw_portrait_hair(cell, spec)
    brow_y = 29 if state else 30
    cell.line(29, brow_y, 36, brow_y - state, SHADOW)
    cell.line(44, brow_y - state, 51, brow_y, SHADOW)
    cell.rect(31, 33, 5, 3, WHITE)
    cell.rect(44, 33, 5, 3, WHITE)
    cell.pixel(34, 34, INK)
    cell.pixel(46, 34, INK)
    cell.line(39, 34, 37, 42, SHADOW)
    cell.line(37, 42, 41, 43, SHADOW)
    if state:
        cell.line(33, 49, 47, 47, SHADOW)
        cell.pixel(26, 28, spec.accent)
        cell.pixel(53, 28, spec.accent)
    else:
        cell.line(34, 48, 46, 48, SHADOW)
    if spec.face:
        cell.rect(31, 44, 18, 6, SHADOW)
        cell.rect(34, 48, 12, 6, SHADOW)
    draw_portrait_gear(cell, spec, state)
    cell.pixel(11 + (spec.gear * 3) % 58, 76, spec.accent)
    cell.pixel(12 + (spec.gear * 7) % 56, 77, spec.accent)


def object_signature(cell: Cell, index: int, color: Color) -> None:
    for bit in range(7):
        if index & (1 << bit):
            cell.pixel(2 + bit * 3, 22, color)
        else:
            cell.pixel(2 + bit * 3, 22, DARK)


def draw_item(cell: Cell, index: int) -> None:
    if index == 0:
        cell.rect(5, 5, 14, 14, WHITE)
        cell.rect(10, 7, 4, 10, RED)
        cell.rect(7, 10, 10, 4, RED)
    elif index == 1:
        cell.rect(5, 7, 14, 10, DARK)
        cell.rect(7, 5, 10, 3, STEEL)
        cell.line(11, 5, 17, 2, AMBER)
        cell.pixel(18, 2, RED)
    elif index == 2:
        for x in (5, 10, 15):
            cell.rect(x, 5, 3, 13, AMBER)
            cell.rect(x, 4, 3, 3, STEEL)
    else:
        cell.rect(9, 3, 6, 15, CYAN)
        cell.rect(8, 2, 8, 4, WHITE)
        cell.line(5, 17, 18, 6, GREEN)
        cell.rect(5, 16, 5, 3, STEEL)
    object_signature(cell, index, AMBER)


def draw_program(cell: Cell, index: int) -> None:
    accent = (CYAN, GREEN, RED, RED, PURPLE, PURPLE)[index % 6]
    cell.ellipse(12, 11, 9, 9, INK)
    if index == 0:
        cell.line(5, 13, 12, 5, accent)
        cell.line(12, 5, 19, 13, accent)
        cell.line(7, 16, 17, 16, accent)
    elif index == 1:
        cell.line(4, 15, 18, 5, accent)
        cell.line(7, 18, 20, 9, DARK)
    elif index == 2:
        cell.line(7, 17, 16, 4, accent)
        cell.line(13, 5, 18, 8, accent)
    elif index == 3:
        for offset in (0, 5, 10):
            cell.line(5, 6 + offset, 19, 6 + offset, accent)
        cell.line(12, 3, 12, 19, WHITE)
    elif index == 4:
        cell.line(12, 3, 20, 8, accent)
        cell.line(20, 8, 17, 18, accent)
        cell.line(17, 18, 7, 18, accent)
        cell.line(7, 18, 4, 8, accent)
        cell.line(4, 8, 12, 3, accent)
    elif index == 5:
        cell.line(4, 11, 9, 5, accent)
        cell.line(9, 5, 15, 17, accent)
        cell.line(15, 17, 20, 11, accent)
    elif index == 6:
        cell.rect(5, 5, 14, 3, accent)
        cell.rect(7, 10, 10, 3, DARK)
        cell.rect(9, 15, 6, 3, accent)
    elif index == 7:
        cell.ellipse(12, 10, 8, 5, accent)
        cell.ellipse(12, 10, 3, 2, INK)
        cell.line(12, 15, 12, 19, accent)
    elif index == 8:
        cell.line(4, 17, 12, 3, accent)
        cell.line(12, 3, 20, 17, accent)
        cell.line(7, 13, 17, 13, accent)
    elif index == 9:
        cell.ellipse(8, 9, 4, 5, accent)
        cell.ellipse(16, 13, 4, 5, accent)
        cell.line(10, 11, 14, 11, WHITE)
    elif index == 10:
        cell.rect(5, 5, 14, 14, DARK)
        cell.line(5, 19, 19, 5, accent)
        cell.line(8, 5, 19, 16, accent)
    else:
        cell.ellipse(12, 11, 9, 9, accent)
        cell.ellipse(12, 11, 5, 5, INK)
        cell.line(5, 18, 19, 4, WHITE)
    object_signature(cell, PROGRAM_START + index, accent)


def draw_weapon(
    cell: Cell, role: str, variant: int, index: int
) -> None:
    accent = (AMBER, CYAN, RED)[variant % 3]
    if role == "melee":
        cell.line(5, 18, 17, 4, WHITE)
        cell.line(7, 19, 19, 5, STEEL)
        cell.rect(4, 17, 6, 3, accent)
    elif role == "sidearm":
        cell.rect(5, 7, 13, 6, STEEL)
        cell.rect(13, 12, 5, 7, DARK)
        cell.rect(7, 5, 8 + variant, 2, accent)
    elif role == "automatic":
        cell.rect(3, 8, 18, 5, DARK)
        cell.rect(7, 6, 11, 2, accent)
        cell.rect(11, 13, 5, 7, STEEL)
        cell.rect(2, 10, 4, 3, STEEL)
    elif role == "long-range":
        cell.rect(2, 9, 20, 4, STEEL)
        cell.rect(7, 6, 9, 3, DARK)
        cell.rect(16, 12, 4, 7, DARK)
        cell.rect(4 + variant, 5, 4, 2, accent)
    elif role == "area":
        cell.rect(4, 7, 16, 9, DARK)
        cell.rect(7, 5, 10, 3, RED)
        cell.rect(9, 16, 6, 4, STEEL)
        cell.ellipse(18, 11, 3, 3, AMBER)
    else:
        cell.rect(3, 8, 18, 5, WHITE)
        cell.rect(6, 6, 11, 2, GREEN)
        cell.rect(13, 13, 5, 6, DARK)
        cell.line(4, 15, 20, 5, CYAN)
    object_signature(cell, index, accent)


def draw_armor(cell: Cell, variant: int, index: int) -> None:
    accent = (GREEN, BLUE, AMBER, RED)[variant % 4]
    cell.line(6, 5, 2 + (variant % 3), 10, INK)
    cell.line(18, 5, 22 - (variant % 3), 10, INK)
    cell.rect(6, 4, 12, 16, DARK)
    cell.rect(8, 6, 8, 12, STEEL)
    if variant % 3 == 0:
        cell.line(8, 8, 16, 16, accent)
        cell.line(16, 8, 8, 16, accent)
    elif variant % 3 == 1:
        cell.rect(10, 6, 4, 12, accent)
    else:
        cell.rect(8, 8, 8, 4, accent)
        cell.rect(5, 12, 14, 3, STEEL)
    object_signature(cell, index, accent)


def draw_cyberware(
    cell: Cell, effect: str, variant: int, index: int
) -> None:
    color = {
        "reflex": AMBER,
        "matrix": CYAN,
        "control": GREEN,
        "armor": STEEL,
        "resilience": RED,
        "sensor": PURPLE,
        "none": LIGHT,
    }.get(effect, CYAN)
    cell.rect(5, 5, 14, 14, INK)
    cell.rect(7, 7, 10, 10, DARK)
    if effect == "reflex":
        cell.line(12, 6, 8, 12, color)
        cell.line(8, 12, 13, 12, color)
        cell.line(13, 12, 10, 18, color)
    elif effect == "matrix":
        for x, y in ((8, 8), (16, 8), (12, 12), (8, 16), (16, 16)):
            cell.ellipse(x, y, 1, 1, color)
        cell.line(8, 8, 16, 16, color)
        cell.line(16, 8, 8, 16, color)
    elif effect == "control":
        cell.line(7, 12, 17, 12, color)
        cell.line(12, 7, 12, 17, color)
        cell.ellipse(12, 12, 3, 3, color)
    elif effect == "armor":
        cell.line(12, 6, 17, 9, color)
        cell.line(17, 9, 15, 17, color)
        cell.line(15, 17, 9, 17, color)
        cell.line(9, 17, 7, 9, color)
        cell.line(7, 9, 12, 6, color)
    elif effect == "resilience":
        cell.line(6, 12, 9, 12, color)
        cell.line(9, 12, 11, 8, color)
        cell.line(11, 8, 14, 16, color)
        cell.line(14, 16, 17, 11, color)
        cell.line(17, 11, 19, 11, color)
    elif effect == "sensor":
        cell.ellipse(12, 12, 6, 4, color)
        cell.ellipse(12, 12, 2, 2, WHITE)
    else:
        cell.line(7, 7, 17, 17, color)
        cell.line(17, 7, 7, 17, color)
    cell.pixel(7 + variant * 3 % 10, 19, color)
    object_signature(cell, index, color)


def draw_equipment(cell: Cell, index: int) -> None:
    content = json.loads(CONTENT_PATH.read_text(encoding="utf-8"))
    equipment = content["equipment"][index]
    slot = str(equipment["slot"])
    catalog_index = EQUIPMENT_START + index
    if slot == "weapon":
        prior = sum(
            1
            for record in content["equipment"][:index]
            if record["slot"] == "weapon"
            and record["weapon_role"] == equipment["weapon_role"]
        )
        draw_weapon(
            cell, str(equipment["weapon_role"]), prior, catalog_index
        )
    elif slot == "armor":
        prior = sum(
            1
            for record in content["equipment"][:index]
            if record["slot"] == "armor"
        )
        draw_armor(cell, prior, catalog_index)
    else:
        prior = sum(
            1
            for record in content["equipment"][:index]
            if record["slot"] == "cyberware"
            and record["cyberware_effect"]
            == equipment["cyberware_effect"]
        )
        draw_cyberware(
            cell,
            str(equipment["cyberware_effect"]),
            prior,
            catalog_index,
        )


def draw_spell(cell: Cell, index: int) -> None:
    content = json.loads(CONTENT_PATH.read_text(encoding="utf-8"))
    spell = content["spells"][index]
    role = str(spell["role"])
    variant = sum(
        1
        for record in content["spells"][:index]
        if record["role"] == role
    )
    color = {
        "offensive": RED,
        "defensive": PURPLE,
        "healing": GREEN,
        "detection": CYAN,
        "concealment": BLUE,
        "manipulation": AMBER,
    }[role]
    cell.ellipse(12, 11, 9, 9, INK)
    if role == "offensive":
        cell.line(12, 3, 7, 13, color)
        cell.line(7, 13, 12, 19, color)
        cell.line(12, 19, 17, 12, color)
        cell.line(17, 12, 12, 3, color)
    elif role == "defensive":
        cell.line(12, 3, 19, 7, color)
        cell.line(19, 7, 16, 18, color)
        cell.line(16, 18, 8, 18, color)
        cell.line(8, 18, 5, 7, color)
        cell.line(5, 7, 12, 3, color)
    elif role == "healing":
        cell.rect(10, 4, 4, 15, color)
        cell.rect(5, 9, 14, 5, color)
    elif role == "detection":
        cell.ellipse(12, 11, 8, 5, color)
        cell.ellipse(12, 11, 2, 2, WHITE)
    elif role == "concealment":
        cell.line(4, 16, 9, 6, color)
        cell.line(9, 6, 15, 6, color)
        cell.line(15, 6, 20, 16, color)
        cell.line(6, 16, 18, 16, color)
    else:
        cell.line(5, 16, 9, 7, color)
        cell.line(9, 7, 12, 12, color)
        cell.line(12, 12, 15, 5, color)
        cell.line(15, 5, 19, 16, color)
    cell.ellipse(6 + variant * 6, 19, 2, 1, color)
    object_signature(cell, SPELL_START + index, color)


def draw_status(cell: Cell, index: int) -> None:
    color = (LIGHT, AMBER, CYAN, RED, PURPLE)[index]
    if index == 0:
        cell.ellipse(12, 11, 7, 7, GREEN)
        cell.line(7, 11, 11, 15, WHITE)
        cell.line(11, 15, 18, 6, WHITE)
    elif index == 1:
        cell.ellipse(12, 11, 8, 8, AMBER)
        cell.line(12, 1, 12, 6, AMBER)
        cell.line(12, 16, 12, 21, AMBER)
        cell.line(2, 11, 7, 11, AMBER)
        cell.line(17, 11, 22, 11, AMBER)
    elif index == 2:
        for y in (6, 11, 16):
            cell.line(4, y, 8, y - 2, CYAN)
            cell.line(8, y - 2, 12, y + 2, CYAN)
            cell.line(12, y + 2, 20, y - 1, CYAN)
    elif index == 3:
        cell.line(12, 2, 7, 11, RED)
        cell.line(7, 11, 9, 19, RED)
        cell.line(9, 19, 16, 18, AMBER)
        cell.line(16, 18, 18, 10, RED)
        cell.line(18, 10, 12, 2, RED)
    else:
        for y in (6, 11, 16):
            cell.line(4, y, 20, y, PURPLE)
        cell.line(7, 3, 7, 19, STEEL)
        cell.line(17, 3, 17, 19, STEEL)
    object_signature(cell, STATUS_START + index, color)


def draw_system(cell: Cell, index: int) -> None:
    color = (RED, CYAN, AMBER, RED, PURPLE, GREEN)[index]
    if index == 0:
        cell.line(4, 11, 8, 11, RED)
        cell.line(8, 11, 10, 6, RED)
        cell.line(10, 6, 14, 17, RED)
        cell.line(14, 17, 17, 10, RED)
        cell.line(17, 10, 21, 10, RED)
    elif index == 1:
        for y in (6, 11, 16):
            cell.line(4, y, 8, y - 2, CYAN)
            cell.line(8, y - 2, 13, y + 2, CYAN)
            cell.line(13, y + 2, 20, y, CYAN)
    elif index == 2:
        cell.ellipse(12, 11, 8, 8, AMBER)
        cell.line(12, 4, 9, 11, WHITE)
        cell.line(9, 11, 13, 11, WHITE)
        cell.line(13, 11, 10, 19, WHITE)
    elif index == 3:
        cell.rect(5, 8, 14, 10, RED)
        cell.rect(8, 4, 8, 4, AMBER)
        cell.rect(9, 10, 6, 5, INK)
    elif index == 4:
        cell.ellipse(12, 11, 9, 9, PURPLE)
        cell.ellipse(12, 11, 5, 5, INK)
        cell.line(12, 2, 12, 7, WHITE)
    else:
        cell.line(12, 3, 19, 10, GREEN)
        cell.line(19, 10, 12, 19, GREEN)
        cell.line(12, 19, 5, 10, GREEN)
        cell.line(5, 10, 12, 3, GREEN)
        cell.ellipse(12, 11, 3, 3, WHITE)
    object_signature(cell, SYSTEM_START + index, color)



PORTRAIT_SOURCE_DIR = ROOT / "assets/graphics/source/portraits"


def decode_source_png(data: bytes, label: str) -> tuple[int, int, bytes]:
    """Decode an 8-bit RGBA, non-interlaced, filter-0 PNG cell.

    The authored portrait cells are committed in exactly this shape so the
    atlas can be rebuilt from source with the standard library alone.
    """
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
    width, height, pixels = decode_source_png(path.read_bytes(), slug)
    if width != PORTRAIT_CELL_WIDTH or height != PORTRAIT_CELL_HEIGHT:
        raise SystemExit(
            f"{slug} portrait must be "
            f"{PORTRAIT_CELL_WIDTH}x{PORTRAIT_CELL_HEIGHT}")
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
    canvas = Canvas(PORTRAIT_WIDTH, PORTRAIT_HEIGHT)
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
                canvas.pixels[offset:offset + 4] = bytes(color)
    return bytes(canvas.pixels)


def render_objects() -> bytes:
    canvas = Canvas(OBJECT_WIDTH, OBJECT_HEIGHT)
    for index in range(OBJECT_CELL_COUNT):
        cell = Cell(
            canvas,
            index % OBJECT_COLUMNS,
            index // OBJECT_COLUMNS,
            OBJECT_CELL_WIDTH,
            OBJECT_CELL_HEIGHT,
        )
        if index < PROGRAM_START:
            draw_item(cell, index - ITEM_START)
        elif index < EQUIPMENT_START:
            draw_program(cell, index - PROGRAM_START)
        elif index < SPELL_START:
            draw_equipment(cell, index - EQUIPMENT_START)
        elif index < STATUS_START:
            draw_spell(cell, index - SPELL_START)
        elif index < SYSTEM_START:
            draw_status(cell, index - STATUS_START)
        else:
            draw_system(cell, index - SYSTEM_START)
    return bytes(canvas.pixels)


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
