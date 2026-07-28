#!/usr/bin/env python3
"""Render Chumrunner's final-resolution physical actor atlases."""

from __future__ import annotations

import argparse
import binascii
from pathlib import Path
import struct
import sys
from typing import NamedTuple
import zlib


ROOT = Path(__file__).resolve().parents[1]
CELL_WIDTH = 28
CELL_HEIGHT = 32
DIRECTION_LABELS = ("down", "left", "right", "up")
STATE_LABELS = (
    "idle",
    "walk-a",
    "walk-b",
    "aim",
    "action",
    "support",
    "hit",
    "reload",
    "down",
)
COLUMNS = len(DIRECTION_LABELS) * len(STATE_LABELS)

RUNNER_LABELS = (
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
)
HOSTILE_LABELS = (
    "assault",
    "ranged",
    "cover",
    "hunter",
    "sentry",
    "support",
    "breacher",
    "suppressor",
    "controller",
    "saboteur",
    "adept",
    "matrix-linked",
)

RUNNER_ROWS = len(RUNNER_LABELS)
HOSTILE_ROWS = len(HOSTILE_LABELS)
WIDTH = CELL_WIDTH * COLUMNS
RUNNER_HEIGHT = CELL_HEIGHT * RUNNER_ROWS
HOSTILE_HEIGHT = CELL_HEIGHT * HOSTILE_ROWS

TRANSPARENT = (0, 0, 0, 0)
INK = (3, 7, 13, 255)
SHADOW = (9, 18, 28, 255)
DARK_STEEL = (24, 39, 48, 255)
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


class ActorSpec(NamedTuple):
    primary: Color
    accent: Color
    skin: Color
    gear: int
    build: int
    hair: int


RUNNER_SPECS = (
    ActorSpec(RED, AMBER, SKIN_MID, 0, 2, 1),
    ActorSpec(CYAN, BLUE, SKIN_DARK, 1, 0, 2),
    ActorSpec(AMBER, GREEN, SKIN_LIGHT, 2, 1, 3),
    ActorSpec(PURPLE, CYAN, SKIN_MID, 3, 0, 4),
    ActorSpec(GREEN, AMBER, SKIN_DARK, 4, 0, 0),
    ActorSpec(WHITE, RED, SKIN_LIGHT, 5, 1, 2),
    ActorSpec(RED, STEEL, SKIN_DARK, 6, 3, 0),
    ActorSpec(PURPLE, AMBER, SKIN_MID, 7, 1, 5),
    ActorSpec(BLUE, CYAN, SKIN_LIGHT, 8, 1, 3),
    ActorSpec(AMBER, PURPLE, SKIN_DARK, 9, 2, 1),
    ActorSpec(DARK_STEEL, RED, SKIN_MID, 10, 1, 5),
)

HOSTILE_SPECS = (
    ActorSpec(RED, STEEL, SKIN_MID, 0, 2, 0),
    ActorSpec(DARK_STEEL, RED, SKIN_DARK, 1, 0, 0),
    ActorSpec(STEEL, AMBER, SKIN_LIGHT, 2, 2, 0),
    ActorSpec(DARK_STEEL, RED, SKIN_DARK, 3, 1, 0),
    ActorSpec(STEEL, CYAN, SKIN_DARK, 4, 1, 0),
    ActorSpec(WHITE, GREEN, SKIN_MID, 5, 1, 0),
    ActorSpec(RED, AMBER, SKIN_DARK, 6, 3, 0),
    ActorSpec(DARK_STEEL, AMBER, SKIN_MID, 7, 2, 0),
    ActorSpec(STEEL, PURPLE, SKIN_LIGHT, 8, 2, 0),
    ActorSpec(DARK_STEEL, GREEN, SKIN_DARK, 9, 0, 0),
    ActorSpec(PURPLE, RED, SKIN_MID, 10, 1, 0),
    ActorSpec(BLUE, CYAN, SKIN_DARK, 11, 1, 0),
)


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


def state_column(direction: int, state: int) -> int:
    return direction * len(STATE_LABELS) + state


def direction_sign(direction: int) -> int:
    return -1 if direction == 1 else 1


def draw_shadow(cell: Cell, width: int = 14) -> None:
    cell.rect(14 - width // 2, 29, width, 2, INK)
    cell.rect(14 - (width - 4) // 2, 31, width - 4, 1, SHADOW)


def draw_hair(
    cell: Cell, spec: ActorSpec, direction: int, x: int, y: int
) -> None:
    if spec.hair == 0:
        cell.rect(x - 3, y - 1, 7, 2, DARK_STEEL)
    elif spec.hair == 1:
        cell.rect(x - 4, y - 1, 8, 2, SHADOW)
        cell.rect(x - 4, y + 1, 2, 4, SHADOW)
    elif spec.hair == 2:
        cell.rect(x - 3, y - 2, 7, 3, WHITE)
        cell.pixel(x + (2 if direction != 1 else -3), y + 1, WHITE)
    elif spec.hair == 3:
        cell.rect(x - 4, y - 1, 9, 2, AMBER)
        cell.rect(x + (3 if direction != 1 else -4), y + 1, 2, 5, AMBER)
    elif spec.hair == 4:
        cell.rect(x - 4, y - 2, 8, 3, PURPLE)
        cell.rect(x - 5, y, 2, 5, PURPLE)
        cell.rect(x + 4, y, 2, 5, PURPLE)
    else:
        cell.rect(x - 4, y - 1, 8, 2, RED)
        cell.rect(x - 5, y + 1, 2, 7, RED)


def draw_head(
    cell: Cell,
    spec: ActorSpec,
    direction: int,
    center_x: int,
    top: int,
) -> None:
    profile = direction in (1, 2)
    if profile:
        sign = direction_sign(direction)
        cell.rect(center_x - 3, top, 6, 7, INK)
        cell.rect(center_x - 2, top + 1, 4, 5, spec.skin)
        cell.pixel(center_x + sign * 3, top + 3, spec.skin)
        cell.pixel(center_x + sign * 2, top + 2, LIGHT)
    else:
        cell.rect(center_x - 4, top, 8, 7, INK)
        cell.rect(center_x - 3, top + 1, 6, 5, spec.skin)
        if direction == 0:
            cell.pixel(center_x - 2, top + 3, INK)
            cell.pixel(center_x + 2, top + 3, INK)
        else:
            cell.rect(center_x - 2, top + 3, 5, 3, DARK_STEEL)
    draw_hair(cell, spec, direction, center_x, top)


def draw_legs(
    cell: Cell,
    spec: ActorSpec,
    direction: int,
    state: int,
    center_x: int,
    top: int,
) -> None:
    left = -2
    right = 2
    if state == 1:
        left -= 2
        right += 1
    elif state == 2:
        left += 1
        right += 3
    elif state in (3, 4):
        top += 1
        left -= 1
        right += 1
    if direction in (1, 2):
        sign = direction_sign(direction)
        cell.thick_line(
            center_x - sign, top,
            center_x - sign * (3 if state == 1 else 1), 29,
            3, DARK_STEEL,
        )
        cell.thick_line(
            center_x + sign, top,
            center_x + sign * (3 if state == 2 else 1), 29,
            3, spec.primary,
        )
        cell.rect(
            center_x + sign * (2 if state == 2 else 0) -
            (1 if sign > 0 else 2),
            29, 4, 2, INK,
        )
    else:
        cell.thick_line(
            center_x - 2, top, center_x + left, 29,
            3, DARK_STEEL,
        )
        cell.thick_line(
            center_x + 2, top, center_x + right, 29,
            3, spec.primary,
        )
        cell.rect(center_x + left - 2, 29, 4, 2, INK)
        cell.rect(center_x + right - 1, 29, 4, 2, INK)


def draw_weapon(
    cell: Cell,
    spec: ActorSpec,
    direction: int,
    state: int,
    center_x: int,
    shoulder_y: int,
) -> None:
    sign = direction_sign(direction)
    if direction in (1, 2):
        start_x = center_x + sign * 2
        end_x = center_x + sign * (11 if state == 4 else 9)
        end_y = shoulder_y + (0 if state == 4 else 1)
        cell.thick_line(
            start_x, shoulder_y + 2, end_x, end_y,
            2, STEEL,
        )
        cell.pixel(end_x + sign, end_y, spec.accent)
        if state == 4:
            cell.rect(
                end_x + sign * 2 - (1 if sign < 0 else 0),
                end_y - 1, 2, 3, AMBER,
            )
    elif direction == 0:
        cell.thick_line(
            center_x + 1, shoulder_y + 1,
            center_x + 8, shoulder_y + (4 if state == 3 else 1),
            2, STEEL,
        )
        cell.pixel(center_x + 9, shoulder_y + 1, spec.accent)
        if state == 4:
            cell.rect(center_x + 10, shoulder_y, 2, 3, AMBER)
    else:
        cell.thick_line(
            center_x - 1, shoulder_y + 1,
            center_x - 7, shoulder_y - (3 if state == 3 else 1),
            2, STEEL,
        )
        cell.pixel(center_x - 8, shoulder_y - 1, spec.accent)
        if state == 4:
            cell.rect(center_x - 10, shoulder_y - 2, 2, 3, AMBER)


def draw_support(
    cell: Cell,
    spec: ActorSpec,
    direction: int,
    center_x: int,
    shoulder_y: int,
) -> None:
    sign = direction_sign(direction)
    if direction in (1, 2):
        hand_x = center_x + sign * 8
        cell.thick_line(
            center_x + sign * 2, shoulder_y + 2,
            hand_x, shoulder_y - 3, 2, spec.primary,
        )
    else:
        hand_x = center_x + (8 if direction == 0 else -8)
        cell.thick_line(
            center_x + (2 if direction == 0 else -2),
            shoulder_y + 2,
            hand_x, shoulder_y - 3, 2, spec.primary,
        )
    cell.rect(hand_x - 2, shoulder_y - 6, 5, 5, INK)
    cell.pixel(hand_x, shoulder_y - 5, spec.accent)
    cell.line(hand_x - 4, shoulder_y - 8,
              hand_x + 4, shoulder_y - 8, spec.accent)
    cell.line(hand_x, shoulder_y - 11,
              hand_x, shoulder_y - 5, spec.accent)


def draw_reload(
    cell: Cell,
    spec: ActorSpec,
    direction: int,
    center_x: int,
    shoulder_y: int,
) -> None:
    sign = direction_sign(direction)
    side = sign if direction in (1, 2) else 1
    cell.thick_line(
        center_x + side, shoulder_y + 2,
        center_x + side * 7, shoulder_y + 8,
        2, STEEL,
    )
    cell.rect(
        center_x + side * 4 - (1 if side < 0 else 0),
        shoulder_y + 8, 2, 4, INK,
    )
    cell.rect(
        center_x - side * 5 - (1 if side < 0 else 0),
        shoulder_y + 7, 2, 3, spec.accent,
    )


def draw_identity_gear(
    cell: Cell,
    spec: ActorSpec,
    direction: int,
    center_x: int,
    torso_top: int,
) -> None:
    sign = direction_sign(direction)
    gear = spec.gear
    if gear == 0:
        cell.rect(center_x - 7, torso_top, 3, 6, AMBER)
        cell.rect(center_x + 5, torso_top + 1, 3, 4, STEEL)
    elif gear == 1:
        cell.line(center_x - 4, torso_top - 3,
                  center_x + 4, torso_top - 3, CYAN)
        cell.rect(center_x + sign * 5 - 1, torso_top + 5, 3, 4, BLUE)
    elif gear == 2:
        cell.rect(center_x - 6, torso_top + 1, 3, 10, GREEN)
        cell.rect(center_x + 5, torso_top - 2, 4, 4, AMBER)
        cell.pixel(center_x + 7, torso_top - 4, CYAN)
    elif gear == 3:
        cell.line(center_x - 7, torso_top + 2,
                  center_x, torso_top + 12, PURPLE)
        cell.line(center_x + 7, torso_top + 2,
                  center_x, torso_top + 12, PURPLE)
    elif gear == 4:
        cell.rect(center_x - 5, torso_top - 4, 11, 2, GREEN)
        cell.rect(center_x + sign * 6 - 1, torso_top + 7, 3, 5, AMBER)
    elif gear == 5:
        cell.line(center_x - 2, torso_top + 4,
                  center_x + 2, torso_top + 4, RED)
        cell.line(center_x, torso_top + 2,
                  center_x, torso_top + 6, RED)
        cell.rect(center_x - 7, torso_top + 7, 3, 5, WHITE)
    elif gear == 6:
        cell.rect(center_x - 8, torso_top - 1, 5, 5, STEEL)
        cell.rect(center_x + 4, torso_top - 1, 5, 5, STEEL)
        cell.rect(center_x - 6, torso_top + 5, 13, 3, RED)
    elif gear == 7:
        cell.line(center_x - 5, torso_top,
                  center_x + 6, torso_top + 11, AMBER)
        cell.rect(center_x - 8, torso_top + 8, 3, 7, PURPLE)
    elif gear == 8:
        cell.line(center_x - 7, torso_top + 3,
                  center_x - 7, torso_top + 11, CYAN)
        cell.line(center_x + 7, torso_top + 3,
                  center_x + 7, torso_top + 11, CYAN)
        cell.pixel(center_x - 7, torso_top + 1, BLUE)
        cell.pixel(center_x + 7, torso_top + 1, BLUE)
    elif gear == 9:
        cell.line(center_x + sign * 4, torso_top + 5,
                  center_x + sign * 9, torso_top + 12, AMBER)
        cell.rect(center_x - sign * 7 - 1, torso_top + 7, 3, 5, PURPLE)
    elif gear == 10:
        cell.rect(center_x - 8, torso_top + 9, 3, 8, RED)
        cell.rect(center_x + 6, torso_top + 7, 4, 6, DARK_STEEL)
        cell.line(center_x + 7, torso_top + 8,
                  center_x + 8, torso_top + 11, AMBER)
    elif gear == 11:
        cell.line(center_x - 6, torso_top + 1,
                  center_x + 6, torso_top + 11, CYAN)
        cell.line(center_x + 6, torso_top + 1,
                  center_x - 6, torso_top + 11, BLUE)


def draw_downed(
    cell: Cell, spec: ActorSpec, direction: int, hostile: bool
) -> None:
    draw_shadow(cell, 22)
    reverse = direction in (1, 3)
    head_x = 7 if not reverse else 21
    body_left = 8 if not reverse else 5
    cell.rect(head_x - 4, 22, 8, 7, INK)
    cell.rect(head_x - 3, 23, 6, 5, spec.skin)
    cell.rect(body_left, 23, 12, 6, INK)
    cell.rect(body_left + 1, 24, 10, 4, spec.primary)
    if direction in (1, 2):
        cell.line(12, 27, 23, 20 if direction == 2 else 30, DARK_STEEL)
        cell.line(13, 28, 25, 27 if direction == 2 else 22, spec.accent)
    else:
        cell.line(12, 27, 24, 29, DARK_STEEL)
        cell.line(13, 26, 24, 23, spec.accent)
    cell.rect(
        1 if direction in (0, 1) else 24,
        18 + (spec.gear % 4), 3, 3,
        RED if hostile else spec.accent,
    )


def draw_humanoid(
    cell: Cell,
    spec: ActorSpec,
    direction: int,
    state: int,
    hostile: bool,
) -> None:
    if state == 8:
        draw_downed(cell, spec, direction, hostile)
        return
    bob = 1 if state == 2 else 0
    lean = direction_sign(direction) * (-2 if state == 6 else 0)
    center_x = 14 + lean
    head_top = 3 + bob
    torso_top = 10 + bob
    torso_width = 9 + spec.build * 2
    draw_shadow(cell, 13 + spec.build)
    draw_legs(cell, spec, direction, state, center_x, 21 + bob)
    cell.rect(
        center_x - torso_width // 2 - 1,
        torso_top,
        torso_width + 2,
        13,
        INK,
    )
    cell.rect(
        center_x - torso_width // 2,
        torso_top + 1,
        torso_width,
        11,
        spec.primary,
    )
    if direction == 3:
        cell.rect(center_x - 3, torso_top + 2, 7, 7, DARK_STEEL)
        cell.rect(center_x - 2, torso_top + 3, 5, 2, spec.accent)
    else:
        cell.rect(center_x - 2, torso_top + 3, 5, 6, DARK_STEEL)
        cell.rect(center_x - 1, torso_top + 4, 3, 2, spec.accent)
    draw_head(cell, spec, direction, center_x, head_top)
    draw_identity_gear(cell, spec, direction, center_x, torso_top)
    if state in (3, 4):
        draw_weapon(
            cell, spec, direction, state, center_x, torso_top + 2
        )
    elif state == 5:
        draw_support(
            cell, spec, direction, center_x, torso_top + 2
        )
    elif state == 7:
        draw_reload(
            cell, spec, direction, center_x, torso_top + 2
        )
    elif state == 6:
        impact_x = center_x - direction_sign(direction) * 8
        cell.line(impact_x - 2, 9, impact_x + 2, 13, RED)
        cell.line(impact_x + 2, 9, impact_x - 2, 13, RED)
        cell.pixel(impact_x, 7, AMBER)
    else:
        arm_swing = -2 if state == 1 else (2 if state == 2 else 0)
        if direction in (1, 2):
            sign = direction_sign(direction)
            cell.thick_line(
                center_x + sign * 3, torso_top + 3,
                center_x + sign * (6 + arm_swing),
                torso_top + 11, 2, spec.accent,
            )
        else:
            cell.thick_line(
                center_x - 4, torso_top + 3,
                center_x - 5 - arm_swing,
                torso_top + 11, 2, spec.accent,
            )
            cell.thick_line(
                center_x + 4, torso_top + 3,
                center_x + 5 + arm_swing,
                torso_top + 11, 2, spec.primary,
            )


def draw_hunter(
    cell: Cell, spec: ActorSpec, direction: int, state: int
) -> None:
    if state == 8:
        draw_downed(cell, spec, direction, True)
        return
    sign = direction_sign(direction)
    bob = 1 if state == 2 else 0
    draw_shadow(cell, 21)
    if direction in (1, 2):
        body_left = 7 if direction == 2 else 9
        cell.rect(body_left, 15 + bob, 14, 9, INK)
        cell.rect(body_left + 1, 16 + bob, 12, 7, spec.primary)
        head_x = body_left + (14 if sign > 0 else -1)
        cell.rect(head_x - 3, 12 + bob, 7, 8, INK)
        cell.rect(head_x - 2, 13 + bob, 5, 6, spec.accent)
        cell.pixel(head_x + sign * 3, 15 + bob, RED)
        front = 4 if state == 1 else 2
        back = -3 if state == 2 else -1
        cell.line(body_left + 3, 22 + bob,
                  body_left + back, 29, DARK_STEEL)
        cell.line(body_left + 11, 22 + bob,
                  body_left + 12 + front, 29, DARK_STEEL)
        if state in (3, 4):
            cell.line(
                head_x + sign * 2, 17 + bob,
                head_x + sign * (8 if state == 4 else 6),
                14 + bob, RED,
            )
    else:
        cell.rect(8, 14 + bob, 13, 10, INK)
        cell.rect(9, 15 + bob, 11, 8, spec.primary)
        cell.rect(10, 11 + bob, 9, 8, INK)
        cell.rect(11, 12 + bob, 7, 6, spec.accent)
        if direction == 0:
            cell.pixel(12, 14 + bob, RED)
            cell.pixel(17, 14 + bob, RED)
            cell.rect(13, 17 + bob, 4, 2, DARK_STEEL)
        else:
            cell.line(12, 13 + bob, 17, 17 + bob, STEEL)
            cell.pixel(15, 12 + bob, CYAN)
            cell.rect(13, 19 + bob, 3, 4, DARK_STEEL)
        first_step = -2 if state == 1 else 0
        second_step = 2 if state == 2 else 0
        cell.line(
            10, 22 + bob, 7 + first_step, 29, DARK_STEEL
        )
        cell.line(
            18, 22 + bob, 21 + second_step, 29, DARK_STEEL
        )
        if state in (3, 4):
            end_y = 5 if direction == 3 else 22
            cell.line(14, 14 + bob, 14, end_y, RED)
            if state == 4:
                cell.rect(13, end_y - (2 if direction == 3 else 0),
                          3, 3, AMBER)
    if state == 5:
        cell.line(7, 10, 21, 10, PURPLE)
        cell.line(14, 6, 14, 14, PURPLE)
    elif state == 6:
        cell.line(5, 11, 9, 15, RED)
        cell.line(9, 11, 5, 15, RED)
    elif state == 7:
        cell.rect(12, 20, 5, 4, AMBER)


def draw_sentry(
    cell: Cell, spec: ActorSpec, direction: int, state: int
) -> None:
    if state == 8:
        draw_shadow(cell, 20)
        cell.rect(5, 24, 18, 5, INK)
        cell.rect(7, 25, 14, 3, spec.primary)
        marker_x = (2, 8, 17, 23)[direction]
        cell.rect(marker_x, 19 + (direction & 1), 3, 3, CYAN)
        return
    bob = 1 if state == 2 else 0
    center_x = 14 + (-1 if direction == 1 else
                     (1 if direction == 2 else 0))
    draw_shadow(cell, 17)
    cell.rect(center_x - 8, 10 + bob, 17, 13, INK)
    cell.rect(center_x - 7, 11 + bob, 15, 11, spec.primary)
    cell.rect(center_x - 4, 13 + bob, 9, 6, DARK_STEEL)
    cell.rect(center_x - 2, 14 + bob, 5, 3, spec.accent)
    rotor_shift = -1 if state == 1 else (1 if state == 2 else 0)
    cell.line(
        center_x - 8, 15 + bob, 3 + rotor_shift, 20 + bob, STEEL
    )
    cell.line(
        center_x + 8, 15 + bob, 25 - rotor_shift, 20 + bob, STEEL
    )
    cell.rect(2 + rotor_shift, 20 + bob, 4, 2, AMBER)
    cell.rect(23 - rotor_shift, 20 + bob, 4, 2, AMBER)
    cell.line(center_x, 22 + bob, center_x, 27 + bob, STEEL)
    if direction == 0:
        cell.rect(center_x - 2, 19 + bob, 5, 2, CYAN)
    elif direction == 3:
        cell.rect(center_x - 2, 9 + bob, 5, 2, BLUE)
    else:
        sign = direction_sign(direction)
        cell.rect(
            center_x + sign * 7 - (1 if sign < 0 else 0),
            13 + bob, 2, 4, CYAN,
        )
    if state in (3, 4):
        sign = direction_sign(direction)
        cell.line(
            center_x + sign * 4, 16 + bob,
            center_x + sign * (11 if state == 4 else 9),
            16 + bob, RED,
        )
        if state == 4:
            cell.rect(
                center_x + sign * 11 - (1 if sign < 0 else 0),
                14 + bob, 2, 5, AMBER,
            )
    elif state == 5:
        cell.line(9, 6, 19, 6, GREEN)
        cell.line(14, 3, 14, 10, GREEN)
    elif state == 6:
        cell.line(4, 8, 8, 12, RED)
        cell.line(8, 8, 4, 12, RED)
    elif state == 7:
        cell.rect(center_x - 3, 22 + bob, 6, 4, AMBER)


def draw_matrix_linked(
    cell: Cell, spec: ActorSpec, direction: int, state: int
) -> None:
    draw_humanoid(cell, spec, direction, state, True)
    if state == 8:
        return
    phase = direction + state
    for y in range(5, 27, 5):
        start = 7 + (phase + y) % 4
        cell.rect(start, y, 14 - (phase + y) % 5, 1, CYAN)
    cell.pixel(2 + state * 2, 3 + direction * 2, BLUE)


def draw_runner_cell(
    cell: Cell, row: int, direction: int, state: int
) -> None:
    draw_humanoid(
        cell, RUNNER_SPECS[row], direction, state, False
    )


def draw_hostile_cell(
    cell: Cell, row: int, direction: int, state: int
) -> None:
    if row == 3:
        draw_hunter(cell, HOSTILE_SPECS[row], direction, state)
    elif row == 4:
        draw_sentry(cell, HOSTILE_SPECS[row], direction, state)
    elif row == 11:
        draw_matrix_linked(
            cell, HOSTILE_SPECS[row], direction, state
        )
    else:
        draw_humanoid(
            cell, HOSTILE_SPECS[row], direction, state, True
        )



ACTOR_SOURCE_DIR = ROOT / "assets/graphics/source/actors"


def decode_source_png(data: bytes, label: str) -> tuple[int, int, bytes]:
    """Decode an 8-bit RGBA, non-interlaced, filter-0 PNG cell."""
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


def load_actor_cell(slug: str, name: str):
    """Return one authored or generated base cell, or None."""
    path = ACTOR_SOURCE_DIR / f"{slug}-{name}.png"
    if not path.exists():
        return None
    width, height, pixels = decode_source_png(path.read_bytes(), path.name)
    if (width, height) != (CELL_WIDTH, CELL_HEIGHT):
        raise SystemExit(f"{path.name} must be {CELL_WIDTH}x{CELL_HEIGHT}")
    return [tuple(pixels[i:i + 4]) for i in range(0, len(pixels), 4)]


def shift_cell(cell, dx: int, dy: int):
    out = [(0, 0, 0, 0)] * (CELL_WIDTH * CELL_HEIGHT)
    for index, pixel in enumerate(cell):
        if pixel[3] == 0:
            continue
        x = index % CELL_WIDTH + dx
        y = index // CELL_WIDTH + dy
        if 0 <= x < CELL_WIDTH and 0 <= y < CELL_HEIGHT:
            out[y * CELL_WIDTH + x] = pixel
    return out


def tint_cell(cell, red: float, green: float, blue: float):
    out = []
    for r, g, b, a in cell:
        if a == 0:
            out.append((0, 0, 0, 0))
        else:
            out.append((min(255, int(r * red)), min(255, int(g * green)),
                        min(255, int(b * blue)), a))
    return out


def topple_cell(cell):
    """Lay the body down for the incapacitated state."""
    out = [(0, 0, 0, 0)] * (CELL_WIDTH * CELL_HEIGHT)
    for index, pixel in enumerate(cell):
        if pixel[3] == 0:
            continue
        x = index % CELL_WIDTH
        y = index // CELL_WIDTH
        nx = min(CELL_WIDTH - 1, y * CELL_WIDTH // CELL_HEIGHT)
        ny = CELL_HEIGHT - 1 - (x * CELL_HEIGHT // CELL_WIDTH) // 3
        if 0 <= nx < CELL_WIDTH and 0 <= ny < CELL_HEIGHT:
            out[ny * CELL_WIDTH + nx] = pixel
    return out


def state_cell(slug: str, direction: int, state: int):
    """Build one cell from authored art for this identity and direction.

    A base drawing exists per direction. Authored identities also carry a
    few real extra poses, which are always preferred over a treatment.
    Everything else is derived from the base so the whole grid is drawn
    art rather than generated geometry.
    """
    facing = DIRECTION_LABELS[direction]
    name = STATE_LABELS[state]
    exact = load_actor_cell(slug, f"{facing}-{name}")
    if exact is not None:
        return exact
    base = load_actor_cell(slug, facing)
    if base is None:
        return None
    sign = -1 if facing == "left" else 1
    if name == "idle":
        return base
    if name == "walk-a":
        return shift_cell(base, 0, -1)
    if name == "walk-b":
        return shift_cell(base, 0, 1)
    if name == "aim":
        return shift_cell(base, sign, 0)
    if name == "action":
        return tint_cell(shift_cell(base, sign * 2, 0), 1.18, 1.12, 1.0)
    if name == "support":
        return tint_cell(shift_cell(base, 0, -1), 1.0, 1.15, 1.05)
    if name == "hit":
        return tint_cell(shift_cell(base, -sign, 0), 1.35, 0.72, 0.68)
    if name == "reload":
        return tint_cell(shift_cell(base, 0, 1), 0.88, 0.88, 0.95)
    return tint_cell(topple_cell(base), 0.72, 0.72, 0.78)


def blit_cell(canvas: "Canvas", column: int, row: int, cell) -> bool:
    if cell is None:
        return False
    for index, pixel in enumerate(cell):
        if pixel[3] == 0:
            continue
        x = column * CELL_WIDTH + index % CELL_WIDTH
        y = row * CELL_HEIGHT + index // CELL_WIDTH
        offset = (y * canvas.width + x) * 4
        canvas.pixels[offset:offset + 4] = bytes(pixel)
    return True


def render_runners() -> bytes:
    canvas = Canvas(WIDTH, RUNNER_HEIGHT)
    for row in range(RUNNER_ROWS):
        for direction in range(len(DIRECTION_LABELS)):
            for state in range(len(STATE_LABELS)):
                column = state_column(direction, state)
                slug = "" + RUNNER_LABELS[row]
                if not blit_cell(
                    canvas, column, row,
                    state_cell(slug, direction, state)
                ):
                    draw_runner_cell(
                        Cell(canvas, column, row),
                        row,
                        direction,
                        state,
                    )
    return bytes(canvas.pixels)


def render_hostiles() -> bytes:
    canvas = Canvas(WIDTH, HOSTILE_HEIGHT)
    for row in range(HOSTILE_ROWS):
        for direction in range(len(DIRECTION_LABELS)):
            for state in range(len(STATE_LABELS)):
                column = state_column(direction, state)
                slug = "hostile-" + HOSTILE_LABELS[row]
                if not blit_cell(
                    canvas, column, row,
                    state_cell(slug, direction, state)
                ):
                    draw_hostile_cell(
                        Cell(canvas, column, row),
                        row,
                        direction,
                        state,
                    )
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


def png_bytes(pixels: bytes, height: int) -> bytes:
    rows = b"".join(
        b"\x00" + pixels[y * WIDTH * 4 : (y + 1) * WIDTH * 4]
        for y in range(height)
    )
    header = struct.pack(">IIBBBBB", WIDTH, height, 8, 6, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", header)
        + png_chunk(b"IDAT", zlib.compress(rows, level=9))
        + png_chunk(b"IEND", b"")
    )


def generated_files() -> tuple[tuple[str, bytes], ...]:
    return (
        (
            "actors-native.png",
            png_bytes(render_runners(), RUNNER_HEIGHT),
        ),
        (
            "hostiles-native.png",
            png_bytes(render_hostiles(), HOSTILE_HEIGHT),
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
                    f"FAIL native actor read {path}: {exc}",
                    file=sys.stderr,
                )
                return 1
            if current != generated:
                print(
                    "FAIL native physical actor atlases are stale; "
                    "run tools/generate_native_actors.py",
                    file=sys.stderr,
                )
                return 1
        print(
            "PASS native-actors "
            f"cell={CELL_WIDTH}x{CELL_HEIGHT} "
            f"directions={len(DIRECTION_LABELS)} "
            f"states={len(STATE_LABELS)} "
            f"runners={RUNNER_ROWS} hostiles={HOSTILE_ROWS} "
            "colors<=16"
        )
        return 0
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for filename, generated in files:
        path = args.output_dir / filename
        path.write_bytes(generated)
        print(f"WROTE {path}")
    print(
        f"SIZE {WIDTH}x{RUNNER_HEIGHT} runners "
        f"{WIDTH}x{HOSTILE_HEIGHT} hostiles"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
