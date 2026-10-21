#!/usr/bin/env python3
"""Validate native identity/object art and packaged renderer replay."""

from __future__ import annotations

import argparse
import ast
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import struct
import subprocess
import sys
import tarfile
import tempfile
from typing import Any
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_ids",
    "command",
    "document",
    "portrait_atlas",
    "object_atlas",
    "coverage",
    "runtime",
    "captures",
    "acceptance",
}
PORTRAIT_KEYS = {
    "id",
    "path",
    "source",
    "sha256",
    "columns",
    "rows",
    "width",
    "height",
    "cell_width",
    "cell_height",
    "palette_colors_maximum",
    "alpha_values",
    "states",
    "identities",
    "authored_source_dir",
    "authored_cells",
    "derived_state",
}
OBJECT_KEYS = {
    "id",
    "path",
    "source",
    "sha256",
    "columns",
    "rows",
    "width",
    "height",
    "cell_width",
    "cell_height",
    "palette_colors_maximum",
    "alpha_values",
    "families",
    "status_labels",
    "system_labels",
}
COVERAGE_KEYS = {
    "recruitable_runners",
    "recurring_principals",
    "portrait_states",
    "portrait_cells",
    "dialogue_portraits",
    "dialogue_fallbacks",
    "cinematic_named_pages",
    "interlude_named_pages",
    "items",
    "programs",
    "equipment",
    "spells",
    "statuses",
    "system_cues",
    "object_cells",
    "every_cell_nonempty",
    "every_cell_unique",
}
RUNTIME_KEYS = {
    "portrait_placements",
    "object_placements",
    "mandatory_runtime_assets",
    "stable_content_order",
    "story_text_width_preserved",
    "nearest_neighbor_runtime_scaling",
}
CAPTURE_KEYS = {
    "id",
    "state",
    "width",
    "height",
    "device",
    "crc32",
}
ACCEPTANCE_KEYS = {
    "make_target",
    "generator_target",
    "generator_check",
    "native_render_replay",
    "deterministic_process_pairs",
    "archive_replay",
    "support_files",
}

REQUIREMENT_IDS = [
    "CR-DIALOG-005",
    "CR-PRESENT-009",
    "CR-PRESENT-010",
    "CR-PRESENT-012",
    "CR-PRESENT-013",
    "CR-PRESENT-014",
]
IDENTITIES = [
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
]
PORTRAIT_STATES = ["neutral", "high-stakes"]
STATUS_LABELS = [
    "clear",
    "marked",
    "jammed",
    "burning",
    "suppressed",
]
SYSTEM_LABELS = [
    "physical-condition",
    "stun-condition",
    "edge",
    "alarm",
    "trace",
    "objective",
]
FAMILIES = [
    {"id": "items", "start": 0, "count": 4},
    {"id": "programs", "start": 4, "count": 12},
    {"id": "equipment", "start": 16, "count": 51},
    {"id": "spells", "start": 67, "count": 18},
    {"id": "statuses", "start": 85, "count": 5},
    {"id": "system-cues", "start": 90, "count": 6},
]
PORTRAIT_SHA256 = (
    "7f54d68a9740e07d2d4ea9ee3381e15d487c01331b2441a594fadfdde2c94315"
)
OBJECT_SHA256 = (
    "408e0f17d3ad3f9eeb3ffc38aa92b80faf99e1c8a3b007bff0cf1fd8426d4cca"
)
PORTRAIT_ATLAS = {
    "id": "portraits-native",
    "path": "assets/graphics/atlases/portraits-native.png",
    "source": "tools/generate_native_identity_objects.py",
    "sha256": PORTRAIT_SHA256,
    "columns": 20,
    "rows": 2,
    "width": 1600,
    "height": 160,
    "cell_width": 80,
    "cell_height": 80,
    "palette_colors_maximum": 32,
    "authored_source_dir": "assets/graphics/source/portraits",
    "authored_cells": 20,
    "derived_state": "high-stakes",
    "alpha_values": [0, 255],
    "states": PORTRAIT_STATES,
    "identities": IDENTITIES,
}
OBJECT_ATLAS = {
    "id": "objects-native",
    "path": "assets/graphics/atlases/objects-native.png",
    "source": "tools/generate_native_identity_objects.py",
    "sha256": OBJECT_SHA256,
    "columns": 16,
    "rows": 6,
    "width": 384,
    "height": 144,
    "cell_width": 24,
    "cell_height": 24,
    "palette_colors_maximum": 16,
    "alpha_values": [0, 255],
    "families": FAMILIES,
    "status_labels": STATUS_LABELS,
    "system_labels": SYSTEM_LABELS,
}
EXPECTED_COVERAGE = {
    "recruitable_runners": 10,
    "recurring_principals": 10,
    "portrait_states": 2,
    "portrait_cells": 40,
    "dialogue_portraits": 12,
    "dialogue_fallbacks": 0,
    "cinematic_named_pages": 46,
    "interlude_named_pages": 13,
    "items": 4,
    "programs": 12,
    "equipment": 51,
    "spells": 18,
    "statuses": 5,
    "system_cues": 6,
    "object_cells": 96,
    "every_cell_nonempty": True,
    "every_cell_unique": True,
}
EXPECTED_RUNTIME = {
    "portrait_placements": [
        "world-party-rail",
        "encounter-party-rail",
        "matrix-operator-rail",
        "runner-contract-services",
        "full-screen-conversation",
        "cinematic-speaker-chip",
        "interlude-speaker-chip",
    ],
    "object_placements": [
        "party-weapon-loadout",
        "inventory-badge-and-rows",
        "vendor-badge-and-rows",
        "cyberware-service",
        "spell-service",
        "program-service",
        "matrix-program-rail",
        "encounter-spell-and-status",
    ],
    "mandatory_runtime_assets": True,
    "stable_content_order": True,
    "story_text_width_preserved": True,
    "nearest_neighbor_runtime_scaling": True,
}
CAPTURES = [
    {
        "id": "identity-items-keyboard",
        "state": "inventory-items",
        "width": 640,
        "height": 400,
        "device": "keyboard",
        "crc32": "b3b104e2",
    },
    {
        "id": "identity-equipment-controller",
        "state": "inventory-equipment",
        "width": 640,
        "height": 400,
        "device": "controller",
        "crc32": "6209e273",
    },
    {
        "id": "identity-spell-service",
        "state": "spell-training",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "9646ff56",
    },
    {
        "id": "identity-program-service",
        "state": "program-loadout",
        "width": 960,
        "height": 540,
        "device": "controller",
        "crc32": "0309fb0c",
    },
    {
        "id": "identity-runner-service",
        "state": "runner-contract",
        "width": 640,
        "height": 400,
        "device": "keyboard",
        "crc32": "634ff174",
    },
    {
        "id": "identity-matrix-programs",
        "state": "matrix-program-rail",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "18560b7a",
    },
    {
        "id": "identity-encounter-effects",
        "state": "spell-status-and-weapons",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "7f4a6a6d",
    },
    {
        "id": "identity-cinematic-speaker",
        "state": "gameplay-story-identity-bridge",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "384920b1",
    },
]
SUPPORT_PATHS = (
    "docs/identity-object-art.md",
    "packaging/identity-object-art-policy.json",
    "tools/generate_native_identity_objects.py",
)
EXPECTED_ACCEPTANCE = {
    "make_target": "test-identity-object-art",
    "generator_target": "native-identity-objects",
    "generator_check": True,
    "native_render_replay": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "support_files": list(SUPPORT_PATHS),
}
# Each lock is recorded once, in CAPTURES; the header macros and
# the native output must both agree with that record.
HASH_MACROS = dict(
    zip(
        (
            "GAME_EXPECTED_IDENTITY_ITEMS_CRC",
            "GAME_EXPECTED_IDENTITY_EQUIPMENT_CRC",
            "GAME_EXPECTED_IDENTITY_SPELL_SERVICE_CRC",
            "GAME_EXPECTED_IDENTITY_PROGRAM_SERVICE_CRC",
            "GAME_EXPECTED_IDENTITY_RUNNER_SERVICE_CRC",
            "GAME_EXPECTED_IDENTITY_MATRIX_CRC",
            "GAME_EXPECTED_IDENTITY_ENCOUNTER_CRC",
            "GAME_EXPECTED_IDENTITY_CINEMATIC_CRC",
        ),
        (capture["crc32"] for capture in CAPTURES),
        strict=True,
    )
)
EXPECTED_OUTPUT = (
    "PASS identity-object-art portraits=20 states=2 "
    "portrait-cells=40 items=4 programs=12 equipment=51 "
    "spells=18 statuses=5 system=6 object-cells=96 "
    "placements=8 viewports=2 renders=8 "
    "hashes="
    + "/".join(capture["crc32"] for capture in CAPTURES)
    + "\n"
)
SPEAKER_TOKENS = (
    "ROOK",
    "CIPHER",
    "PATCH",
    "MOTH",
    "LATCH",
    "TERN",
    "KILO",
    "CANTO",
    "ORIEL",
    "KNELL",
    "MARA",
    "MARA VELLE",
    "VOSS",
    "SERA VOSS",
    "ANJA",
    "ANJA LO",
    "DR. ANJA LO",
    "DOCTOR PALE",
    "EDDA MOSS",
    "FINCH",
    "MORROW FINCH",
    "DARROW SENN",
    "UNCLE STATIC",
    "NIX BELL",
    "CHOIR NINE",
)
GENERIC_STORY_SPEAKERS = {
    "NARRATOR",
    "SYSTEM",
    "VOICE RECORD",
    "PASSENGER",
}


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    actual = set(value)
    if actual != keys:
        fail(
            f"{label} keys differ: "
            f"missing={sorted(keys - actual)} extra={sorted(actual - keys)}"
        )
    return value


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing}")


def function_body(source: str, marker: str) -> str:
    offset = source.find(marker)
    if offset < 0:
        fail(f"function is missing: {marker}")
    start = source.find("{", offset)
    if start < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def generator_constant(source: str, name: str) -> object:
    tree = ast.parse(source)
    for node in tree.body:
        if not isinstance(node, ast.Assign):
            continue
        if any(
            isinstance(target, ast.Name) and target.id == name
            for target in node.targets
        ):
            try:
                return ast.literal_eval(node.value)
            except (ValueError, TypeError) as error:
                fail(f"generator constant is not literal: {name}: {error}")
    fail(f"generator constant is missing: {name}")


def decode_native_png(
    data: bytes, label: str
) -> tuple[int, int, bytes]:
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        fail(f"{label} is not PNG")
    offset = 8
    width = 0
    height = 0
    compressed = bytearray()
    while offset + 12 <= len(data):
        length = struct.unpack(">I", data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        payload_start = offset + 8
        payload_end = payload_start + length
        if payload_end + 4 > len(data):
            fail(f"{label} PNG chunk is truncated")
        payload = data[payload_start:payload_end]
        if kind == b"IHDR":
            if len(payload) != 13:
                fail(f"{label} PNG header differs")
            (
                width,
                height,
                depth,
                color_type,
                compression,
                filtering,
                interlace,
            ) = struct.unpack(">IIBBBBB", payload)
            if (
                depth != 8
                or color_type != 6
                or compression != 0
                or filtering != 0
                or interlace != 0
            ):
                fail(f"{label} PNG encoding differs")
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            break
        offset = payload_end + 4
    try:
        scanlines = zlib.decompress(bytes(compressed))
    except zlib.error as error:
        fail(f"{label} PNG data is invalid: {error}")
    stride = width * 4
    if len(scanlines) != height * (stride + 1):
        fail(f"{label} PNG scanline length differs")
    rows = []
    for row in range(height):
        start = row * (stride + 1)
        if scanlines[start] != 0:
            fail(f"{label} PNG filter differs")
        rows.append(scanlines[start + 1:start + stride + 1])
    return width, height, b"".join(rows)


def atlas_cells(
    pixels: bytes,
    width: int,
    columns: int,
    rows: int,
    cell_width: int,
    cell_height: int,
) -> list[bytes]:
    cells: list[bytes] = []
    for row in range(rows):
        for column in range(columns):
            cells.append(
                b"".join(
                    pixels[
                        (y * width + column * cell_width) * 4 :
                        (y * width + (column + 1) * cell_width) * 4
                    ]
                    for y in range(
                        row * cell_height, (row + 1) * cell_height
                    )
                )
            )
    return cells


def validate_atlas_bytes(
    data: bytes,
    contract: dict[str, Any],
    label: str,
) -> int:
    if hashlib.sha256(data).hexdigest() != contract["sha256"]:
        fail(f"{label} digest differs")
    width, height, pixels = decode_native_png(data, label)
    if (width, height) != (contract["width"], contract["height"]):
        fail(f"{label} geometry differs")
    colors = set(
        zip(
            pixels[0::4],
            pixels[1::4],
            pixels[2::4],
            pixels[3::4],
        )
    )
    if sorted({color[3] for color in colors}) != contract["alpha_values"]:
        fail(f"{label} alpha differs")
    if "authored_cells" in contract:
        # Authored likenesses cannot share one sheet-wide palette: twenty
        # different people need twenty palettes. The meaningful discipline
        # is per cell, which is what a pixel artist actually controls.
        columns = int(contract["columns"])
        rows = int(contract["rows"])
        cell_w = int(contract["cell_width"])
        cell_h = int(contract["cell_height"])
        stride = int(contract["width"]) * 4
        for column in range(columns):
            for row in range(rows):
                cell = set()
                for y in range(cell_h):
                    start = (row * cell_h + y) * stride + column * cell_w * 4
                    line = pixels[start:start + cell_w * 4]
                    cell.update(
                        zip(line[0::4], line[1::4], line[2::4], line[3::4])
                    )
                if len(cell) > contract["palette_colors_maximum"]:
                    fail(
                        f"{label} cell {column},{row} uses {len(cell)} "
                        f"colours"
                    )
    elif len(colors) > contract["palette_colors_maximum"]:
        fail(f"{label} palette differs")
    cells = atlas_cells(
        pixels,
        width,
        contract["columns"],
        contract["rows"],
        contract["cell_width"],
        contract["cell_height"],
    )
    if (
        len(cells) != contract["columns"] * contract["rows"]
        or len(cells) != len(set(cells))
        or not all(
            any(cell[index] != 0 for index in range(3, len(cell), 4))
            for cell in cells
        )
    ):
        fail(f"{label} cell coverage differs")
    return len(cells)


def manifest_atlas(
    manifest: object, atlas_id: str
) -> dict[str, Any]:
    if not isinstance(manifest, dict):
        fail("graphics manifest must be an object")
    atlases = manifest.get("atlases")
    matches = [
        atlas
        for atlas in atlases
        if isinstance(atlas, dict) and atlas.get("id") == atlas_id
    ] if isinstance(atlases, list) else []
    if len(matches) != 1:
        fail(f"graphics manifest atlas count differs: {atlas_id}")
    return matches[0]


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    def data(path: str) -> Any:
        return json.loads(text(path))

    return {
        "manifest": data("assets/graphics/manifest.json"),
        "portrait_bytes": (
            root / PORTRAIT_ATLAS["path"]
        ).read_bytes(),
        "object_bytes": (
            root / OBJECT_ATLAS["path"]
        ).read_bytes(),
        "campaign": data("content/campaign.json"),
        "cinematics": data("assets/graphics/cinematics/index.json"),
        "game_header": text("src/game.h"),
        "game_source": text("src/game.c"),
        "main_source": text("src/main.c"),
        "render_source": text("src/render.c"),
        "generator_source": text(
            "tools/generate_native_identity_objects.py"
        ),
        "makefile": text("Makefile"),
        "readme": text("README.md"),
        "document": text("docs/identity-object-art.md"),
        "package_source": text("tools/package_release.py"),
        "provenance": data("packaging/release-provenance.json"),
    }


def validate(
    policy: object,
    *,
    manifest: object,
    portrait_bytes: bytes,
    object_bytes: bytes,
    campaign: object,
    cinematics: object,
    game_header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    generator_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, int]:
    root = exact_object(
        policy, ROOT_KEYS, "identity/object art policy"
    )
    if root["schema_version"] != 1:
        fail("identity/object art schema must be 1")
    if root["requirement_ids"] != REQUIREMENT_IDS:
        fail("identity/object requirement IDs differ")
    if root["command"] != "--identity-object-art-test":
        fail("identity/object command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("identity/object document differs")
    if exact_object(
        root["portrait_atlas"], PORTRAIT_KEYS, "portrait atlas"
    ) != PORTRAIT_ATLAS:
        fail("portrait atlas contract differs")
    if exact_object(
        root["object_atlas"], OBJECT_KEYS, "object atlas"
    ) != OBJECT_ATLAS:
        fail("object atlas contract differs")
    if exact_object(
        root["coverage"], COVERAGE_KEYS, "identity/object coverage"
    ) != EXPECTED_COVERAGE:
        fail("identity/object coverage contract differs")
    if exact_object(
        root["runtime"], RUNTIME_KEYS, "identity/object runtime"
    ) != EXPECTED_RUNTIME:
        fail("identity/object runtime contract differs")
    captures = root["captures"]
    if (
        not isinstance(captures, list)
        or len(captures) != len(CAPTURES)
        or any(
            exact_object(
                capture,
                CAPTURE_KEYS,
                f"identity/object capture {index}",
            ) != CAPTURES[index]
            for index, capture in enumerate(captures)
        )
    ):
        fail("identity/object capture contract differs")
    if exact_object(
        root["acceptance"], ACCEPTANCE_KEYS,
        "identity/object acceptance",
    ) != EXPECTED_ACCEPTANCE:
        fail("identity/object acceptance contract differs")

    portrait_cells = validate_atlas_bytes(
        portrait_bytes, PORTRAIT_ATLAS, "native portrait atlas"
    )
    object_cells = validate_atlas_bytes(
        object_bytes, OBJECT_ATLAS, "native object atlas"
    )

    for contract in (PORTRAIT_ATLAS, OBJECT_ATLAS):
        atlas = manifest_atlas(manifest, contract["id"])
        if (
            atlas.get("path") != contract["path"]
            or atlas.get("source") != contract["source"]
            or atlas.get("sha256") != contract["sha256"]
            or atlas.get("alpha_required") is not True
            or atlas.get("grid") != {
                "columns": contract["columns"],
                "rows": contract["rows"],
                "width": contract["width"],
                "height": contract["height"],
                "cell_width": contract["cell_width"],
                "cell_height": contract["cell_height"],
            }
        ):
            fail(f"graphics manifest contract differs: {contract['id']}")
    portrait_manifest = manifest_atlas(manifest, "portraits-native")
    if (
        portrait_manifest.get("column_labels") != IDENTITIES
        or portrait_manifest.get("row_labels") != PORTRAIT_STATES
    ):
        fail("portrait manifest labels differ")

    if not isinstance(campaign, dict):
        fail("campaign content must be an object")
    for key, expected in (
        ("items", 4),
        ("programs", 12),
        ("equipment", 51),
        ("spells", 18),
        ("recruitable_runners", 10),
        ("dialogues", 12),
    ):
        records = campaign.get(key)
        if (
            not isinstance(records, list)
            or len(records) != expected
            or len({
                record.get("id")
                for record in records
                if isinstance(record, dict)
            }) != expected
        ):
            fail(f"campaign identity/object catalog differs: {key}")

    dialogues = campaign["dialogues"]
    if any(
        not isinstance(dialogue, dict)
        or dialogue.get("speaker") not in SPEAKER_TOKENS
        for dialogue in dialogues
    ):
        fail("dialogue portrait coverage differs")
    interludes = campaign.get("interludes")
    interlude_speakers = [
        page.get("speaker")
        for interlude in interludes
        if isinstance(interlude, dict)
        for page in interlude.get("pages", [])
        if isinstance(page, dict)
    ] if isinstance(interludes, list) else []
    if (
        len(interlude_speakers) != 13
        or any(speaker not in SPEAKER_TOKENS for speaker in interlude_speakers)
    ):
        fail("interlude portrait coverage differs")
    scenes = (
        cinematics.get("scenes")
        if isinstance(cinematics, dict) else None
    )
    cinematic_speakers = [
        caption.get("speaker")
        for scene in scenes
        if isinstance(scene, dict)
        for caption in scene.get("display", {}).get("captions", [])
        if isinstance(caption, dict)
    ] if isinstance(scenes, list) else []
    named_cinematic_speakers = [
        speaker
        for speaker in cinematic_speakers
        if speaker not in GENERIC_STORY_SPEAKERS
    ]
    if (
        len(cinematic_speakers) != 59
        or len(named_cinematic_speakers) != 46
        or any(
            speaker not in SPEAKER_TOKENS
            for speaker in named_cinematic_speakers
        )
    ):
        fail("cinematic portrait coverage differs")

    for name, expected in (
        ("PORTRAIT_LABELS", tuple(IDENTITIES)),
        ("PORTRAIT_STATE_LABELS", tuple(PORTRAIT_STATES)),
        ("STATUS_LABELS", tuple(STATUS_LABELS)),
        ("SYSTEM_LABELS", tuple(SYSTEM_LABELS)),
    ):
        if generator_constant(generator_source, name) != expected:
            fail(f"native identity/object generator {name} differs")
    require_tokens(
        generator_source,
        (
            "PORTRAIT_CELL_WIDTH = 80",
            "PORTRAIT_CELL_HEIGHT = 80",
            "OBJECT_CELL_WIDTH = 24",
            "OBJECT_CELL_HEIGHT = 24",
            'for key in ("items", "programs", "equipment", "spells")',
            "def render_portraits()",
            "def render_objects()",
            '"portraits-native.png"',
            '"objects-native.png"',
            '"--check"',
            "colors<=16",
        ),
        "native identity/object generator",
    )

    for macro, expected in HASH_MACROS.items():
        match = re.search(
            rf"#define {re.escape(macro)} "
            rf"UINT32_C\(0x([0-9a-f]{{8}})\)",
            game_header,
        )
        if not match or match.group(1) != expected:
            fail(f"identity/object render hash macro differs: {macro}")
    require_tokens(
        game_header,
        (
            "bool game_speaker_portrait_cell(",
            "bool game_dialogue_portrait_cell(",
        ),
        "identity public contract",
    )
    speaker_body = function_body(
        game_source, "bool game_speaker_portrait_cell(")
    require_tokens(
        speaker_body,
        tuple(f'"{speaker}"' for speaker in SPEAKER_TOKENS) + (
            "*row = high_stakes ? 1 : 0;",
        ),
        "speaker identity mapping",
    )
    dialogue_body = function_body(
        game_source, "bool game_dialogue_portrait_cell(")
    require_tokens(
        dialogue_body,
        (
            "game_content_dialogue(dialogue_id)",
            "game_speaker_portrait_cell(",
            "dialogue->speaker, dialogue_id != 0, column, row",
        ),
        "dialogue identity mapping",
    )

    graphics_body = function_body(
        render_source, "bool game_graphics_init(")
    require_tokens(
        graphics_body,
        (
            '"portraits-native"',
            "PORTRAIT_COLUMNS",
            "PORTRAIT_ROWS",
            "PORTRAIT_CELL_WIDTH",
            "PORTRAIT_CELL_HEIGHT",
            '"objects-native"',
            "OBJECT_ART_COLUMNS",
            "OBJECT_ART_ROWS",
            "OBJECT_ART_CELL_WIDTH",
            "OBJECT_ART_CELL_HEIGHT",
            "game_graphics_shutdown();",
            "return false;",
        ),
        "mandatory identity/object runtime loading",
    )
    require_tokens(
        render_source,
        (
            "#define OBJECT_ITEM_START 0",
            "#define OBJECT_PROGRAM_START",
            "#define OBJECT_EQUIPMENT_START",
            "#define OBJECT_SPELL_START",
            "#define OBJECT_STATUS_START",
            "#define OBJECT_SYSTEM_START",
            "_Static_assert(",
            "OBJECT_ART_CELL_COUNT ==",
            "bool object_art_cell(",
            "int item_art_index(",
            "int program_art_index(",
            "int equipment_art_index(",
            "int spell_art_index(",
            "int status_art_index(",
            "void draw_object_art(",
        ),
        "stable identity/object runtime mapping",
    )
    renderer_contracts = (
        (
            "void draw_world_party_rail(",
            (
                "portrait_cell(runner_id, 0, &portrait)",
                "equipment_art_index(member->weapon_id)",
            ),
        ),
        (
            "void draw_matrix_rail(",
            (
                "portrait_cell(",
                "program_art_index(program_id)",
            ),
        ),
        (
            "bool game_render(",
            (
                "draw_matrix_rail(",
            ),
        ),
        (
            "void draw_inventory(",
            (
                "draw_workstation_object_badge(",
                "economy_art_index(",
                "draw_object_art(",
            ),
        ),
        (
            "void draw_vendor(",
            (
                "draw_workstation_object_badge(",
                "economy_art_index(",
                "draw_object_art(",
            ),
        ),
        (
            "void draw_services(",
            (
                "draw_workstation_runner_badge(",
                "equipment_art_index(game->service_option)",
                "spell_art_index(game->service_option)",
                "program_art_index(game->service_option)",
            ),
        ),
        (
            "void draw_tactical(",
            ("draw_tactical_world_depth_layer(",),
        ),
        (
            "static void draw_tactical_crew_actor(",
            ("spell_art_index(member->sustained_spell)",),
        ),
        (
            "static void draw_tactical_enemy_actor(",
            (
                "status_art_index(enemy->status)",
            ),
        ),
        (
            "void draw_dialogue(",
            (
                "game_dialogue_portrait_cell(",
                "selected_portrait, localized_speaker",
            ),
        ),
        (
            "void draw_cinematic(",
            (
                "game_speaker_portrait_cell(",
                "draw_story_speaker_chip(",
                "NULL,\n        game_l10n_source(caption->speaker)",
            ),
        ),
        (
            "void draw_interlude(",
            (
                "game_speaker_portrait_cell(",
                "draw_story_speaker_chip(",
                "NULL,\n        game_l10n_source(page->speaker)",
            ),
        ),
    )
    for marker, tokens in renderer_contracts:
        require_tokens(
            function_body(render_source, marker),
            tokens,
            marker.removeprefix("static void ").rstrip("("),
        )

    test_body = function_body(
        main_source, "int identity_object_art_test(")
    require_tokens(
        test_body,
        tuple(f'"{capture["id"]}"' for capture in CAPTURES) + (
            "CHUM_INVENTORY_ITEMS",
            "CHUM_INVENTORY_EQUIPMENT",
            "CHUM_SERVICE_SPELL_TRAINING",
            "CHUM_SERVICE_PROGRAM_LOADOUT",
            "CHUM_SERVICE_RUNNER_CONTRACT",
            "CHUM_STATUS_SUPPRESSED",
            "game_cinematic_start(&cinematic, 3)",
            '"PASS identity-object-art portraits=20 states=2 "',
        ),
        "identity/object native replay",
    )
    require_tokens(
        main_source,
        (
            "--identity-object-art-test FILE",
            'strcmp(argv[1], "--identity-object-art-test") == 0',
        ),
        "identity/object command",
    )

    require_tokens(
        makefile,
        (
            "IDENTITY_OBJECT_ART_POLICY := "
            "packaging/identity-object-art-policy.json",
            "IDENTITY_OBJECT_ART_CHECKER := "
            "tools/check_identity_object_art_policy.py",
            "NATIVE_IDENTITY_OBJECT_GENERATOR := "
            "tools/generate_native_identity_objects.py",
            "test-identity-object-art: $(BIN) | build",
            "./$(BIN) --identity-object-art-test "
            "build/identity-object-art",
            "native-identity-objects:",
            "identity-object-art-policy:",
        ),
        "identity/object Makefile wiring",
    )
    if makefile.count("$(IDENTITY_OBJECT_ART_CHECKER)") < 3:
        fail("identity/object checker is not used by source and archive gates")
    require_tokens(
        readme,
        (
            "### Native identity and object art",
            "make test-identity-object-art",
            "docs/identity-object-art.md",
            "40 portrait cells",
            "96 object cells",
        ),
        "README identity/object contract",
    )
    require_tokens(
        document,
        (
            "# Native identity and object art",
            "CR-PRESENT-009",
            "20×2",
            "80×80",
            "16×6",
            "24×24",
            "40 portrait cells",
            "96 object cells",
            "6209e273",
            "384920b1",
        ),
        "identity/object documentation",
    )
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in package_source:
            fail(f"release package omits identity/object support: {path}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict) else None
    )
    if not isinstance(required, list) or any(
        path not in required for path in SUPPORT_PATHS
    ):
        fail("release provenance omits identity/object support")

    return {
        "identities": 20,
        "portrait_cells": portrait_cells,
        "object_cells": object_cells,
        "dialogues": 12,
        "cinematic_pages": 46,
        "interlude_pages": 13,
        "placements": 8,
        "renders": 8,
        "support": 3,
    }


def ppm_size(data: bytes) -> tuple[int, int]:
    parts = data.split(b"\n", 3)
    if len(parts) != 4 or parts[0] != b"P6" or parts[2] != b"255":
        fail("identity/object replay capture header differs")
    dimensions = parts[1].split()
    if len(dimensions) != 2:
        fail("identity/object replay capture geometry is missing")
    try:
        width, height = (int(value) for value in dimensions)
    except ValueError:
        fail("identity/object replay capture geometry is invalid")
    if len(parts[3]) != width * height * 3:
        fail("identity/object replay capture payload differs")
    return width, height


def run_replay(binary: Path, marker: str) -> dict[str, bytes]:
    binary = binary.resolve()
    environment = os.environ.copy()
    for candidate in (binary.parent, binary.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate)
            break
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-identity-object-{marker}-"
    ) as directory:
        prefix = Path(directory) / "capture"
        completed = subprocess.run(
            [
                str(binary),
                "--identity-object-art-test",
                str(prefix),
            ],
            cwd=binary.parent,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=30,
        )
        if completed.returncode != 0:
            fail(
                "identity/object replay failed: "
                f"exit={completed.returncode} "
                f"stderr={completed.stderr.strip()}"
            )
        if completed.stderr or completed.stdout != EXPECTED_OUTPUT:
            fail("identity/object replay output differs")
        paths = sorted(prefix.parent.glob(f"{prefix.name}.*.ppm"))
        expected_names = {
            f"{prefix.name}.{capture['id']}.ppm"
            for capture in CAPTURES
        }
        if {path.name for path in paths} != expected_names:
            fail("identity/object replay capture inventory differs")
        output: dict[str, bytes] = {}
        by_id = {capture["id"]: capture for capture in CAPTURES}
        for path in paths:
            capture_id = path.name[
                len(prefix.name) + 1 : -len(".ppm")
            ]
            data = path.read_bytes()
            size = ppm_size(data)
            capture = by_id[capture_id]
            if size != (capture["width"], capture["height"]):
                fail(f"identity/object replay size differs: {capture_id}")
            output[capture_id] = data
        return output


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "first")
    second = run_replay(binary, "second")
    if first != second:
        fail("identity/object process replays differ")


def run_archive_replay(archive_path: Path) -> None:
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-identity-object-archive-"
    ) as directory:
        destination = Path(directory)
        with tarfile.open(archive_path, mode="r:gz") as archive:
            members = archive.getmembers()
            roots: set[str] = set()
            names: set[str] = set()
            for member in members:
                path = PurePosixPath(member.name)
                if (
                    path.is_absolute()
                    or ".." in path.parts
                    or len(path.parts) < 2
                    or not member.isfile()
                ):
                    fail(f"unsafe archive member: {member.name}")
                roots.add(path.parts[0])
                names.add(member.name)
            if len(roots) != 1:
                fail("archive must have one release root")
            root_name = next(iter(roots))
            required = {
                f"{root_name}/chumrunner",
                f"{root_name}/{PORTRAIT_ATLAS['path']}",
                f"{root_name}/{OBJECT_ATLAS['path']}",
                f"{root_name}/assets/graphics/manifest.json",
                *(f"{root_name}/{path}" for path in SUPPORT_PATHS),
            }
            if not required.issubset(names):
                fail("archive omits identity/object runtime or support files")
            for member in members:
                output = destination / member.name
                output.parent.mkdir(parents=True, exist_ok=True)
                stream = archive.extractfile(member)
                if stream is None:
                    fail(f"archive member cannot be read: {member.name}")
                output.write_bytes(stream.read())
                output.chmod(member.mode & 0o777)
        verify_binary_replays(destination / root_name / "chumrunner")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        policy = json.loads(args.policy.read_text(encoding="utf-8"))
        counts = validate(policy, **load_inputs(root))
        if args.binary:
            verify_binary_replays(args.binary)
        if args.archive:
            run_archive_replay(args.archive)
    except (
        json.JSONDecodeError,
        OSError,
        subprocess.SubprocessError,
        tarfile.TarError,
        ValueError,
    ) as error:
        print(f"FAIL identity-object-art-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS identity-object-art-policy "
        + " ".join(
            f"{key.replace('_', '-')}={value}"
            for key, value in counts.items()
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
