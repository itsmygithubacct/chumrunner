#!/usr/bin/env python3
"""Validate authored district landmarks and their packaged renderer replay."""

from __future__ import annotations

import argparse
import ast
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import struct
import subprocess
import sys
import tarfile
import tempfile
from typing import Any
import zlib


ROOT_KEYS = {
    "schema_version",
    "requirement_ids",
    "command",
    "document",
    "atlas",
    "coverage",
    "runtime",
    "captures",
    "acceptance",
}
ATLAS_KEYS = {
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
    "area_labels",
    "exterior_labels",
    "resident_labels",
    "story_labels",
}
COVERAGE_KEYS = {
    "authored_areas",
    "exterior_districts",
    "area_signatures",
    "exterior_landmarks",
    "resident_activities",
    "story_prop_clusters",
    "total_cells",
    "every_cell_nonempty",
    "every_cell_unique",
    "every_runtime_capture_unique",
}
RUNTIME_KEYS = {
    "area_mapping",
    "exterior_mapping",
    "resident_mapping",
    "story_mapping",
    "depth_layer",
    "ground_contact_y_sorted",
    "stable_tie_break",
    "complete_authored_cell_coverage",
    "exploration_and_encounter",
    "same_world_coordinates",
    "runtime_size",
    "runtime_scale",
    "reduced_motion_freezes_optional_resident_bob",
    "procedural_fallbacks_retained",
}
CAPTURE_KEYS = {
    "size",
    "area_crc32",
    "exterior_crc32",
    "resident_crc32",
    "story_crc32",
    "reduced_crc32",
    "aggregate_crc32",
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

AREA_LABELS = [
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
]
EXTERIOR_LABELS = [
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
]
RESIDENT_LABELS = [
    "null-market-courier",
    "azure-platform-porter",
    "kestrel-lab-technician",
    "brine-ward-painter",
    "sump-gardens-tender",
    "cinder-steps-smith",
    "pale-quarter-medic",
    "glassbank-security-clerk",
]
STORY_LABELS = [
    "cable-and-crates",
    "signal-and-parcels",
    "service-counter",
    "foreground-railing",
]
AREA_CRCS = [
    "0b52a8f2", "51959655", "8bd2a76c", "46f46552",
    "5b88a109", "56c4effd", "95c3f948", "d009b433",
    "5fa7959a", "cf03896e", "51ceb223", "0a702d1e",
    "8ddefda4", "d2340459", "3d49191e", "5fdc8d3c",
    "ca24dfff", "2e361ccf", "30b2b198", "b5516fa7",
    "66e6047d", "fd766abb", "d8b37417", "2e48dea7",
    "4f754348", "1f832737", "dc998a5a", "dacfa1f9",
    "75df5317", "1474afb2",
]
EXTERIOR_CRCS = [
    "8542f3d1", "c0d03579", "9d35d805", "a4286005",
    "158445fd", "bc6c2696", "2cf5708e", "bb1aaf1d",
    "9d90fc8e", "1f8a6006", "b0f0b1f1", "8037aff1",
    "e6427250", "c60d1919",
]
RESIDENT_CRCS = [
    "cfc66c9a", "26a676d6", "07bad569", "4c6cb8d1",
    "0108fe65", "185c08e7", "77a9ca74", "a9c4d094",
]
STORY_CRCS = [
    "9ed71acd", "e05b9cfd", "b834b327", "f563b52e",
]
ATLAS_SHA256 = (
    "d59e78697aa90e92af3c87e142594994d5ff8a63cc822cfe228aa85d8047dc6f"
)
SUPPORT_PATHS = (
    "docs/district-landmarks.md",
    "packaging/district-landmark-policy.json",
    "tools/generate_native_landmarks.py",
)
EXPECTED_COVERAGE = {
    "authored_areas": 30,
    "exterior_districts": 8,
    "area_signatures": 30,
    "exterior_landmarks": 14,
    "resident_activities": 8,
    "story_prop_clusters": 4,
    "total_cells": 56,
    "every_cell_nonempty": True,
    "every_cell_unique": True,
    "every_runtime_capture_unique": True,
}
EXPECTED_RUNTIME = {
    "area_mapping": "stable-authored-area-index",
    "exterior_mapping": "two-per-non-null-market-district",
    "resident_mapping": "one-per-exterior-district",
    "story_mapping": "semantic-interior-profile",
    "depth_layer": "draw_scrolling_world_depth_layer",
    "ground_contact_y_sorted": True,
    "stable_tie_break": "kind-then-authored-identity",
    "complete_authored_cell_coverage": True,
    "exploration_and_encounter": True,
    "same_world_coordinates": True,
    "runtime_size": [64, 64],
    "runtime_scale": "one-source-pixel-per-logical-pixel",
    "reduced_motion_freezes_optional_resident_bob": True,
    "procedural_fallbacks_retained": True,
}
EXPECTED_ACCEPTANCE = {
    "make_target": "test-district-landmarks",
    "generator_target": "native-landmarks",
    "generator_check": True,
    "native_render_replay": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "support_files": list(SUPPORT_PATHS),
}
EXPECTED_CAPTURES = {
    "size": [960, 540],
    "area_crc32": AREA_CRCS,
    "exterior_crc32": EXTERIOR_CRCS,
    "resident_crc32": RESIDENT_CRCS,
    "story_crc32": STORY_CRCS,
    "reduced_crc32": "51959655",
    "aggregate_crc32": "d5efc626",
}
EXPECTED_OUTPUT = (
    "PASS district-landmarks areas=30 exterior=14 residents=8 "
    "stories=4 renders=57 "
    f"area-crcs={','.join(AREA_CRCS)} "
    f"exterior-crcs={','.join(EXTERIOR_CRCS)} "
    f"resident-crcs={','.join(RESIDENT_CRCS)} "
    f"story-crcs={','.join(STORY_CRCS)} "
    "reduced=51959655 aggregate=d5efc626\n"
)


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


def decode_native_png(data: bytes) -> tuple[int, int, bytes]:
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        fail("native landmark atlas is not PNG")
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
            fail("native landmark PNG chunk is truncated")
        payload = data[payload_start:payload_end]
        if kind == b"IHDR":
            if len(payload) != 13:
                fail("native landmark PNG header differs")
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
                fail("native landmark PNG encoding differs")
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            break
        offset = payload_end + 4
    try:
        scanlines = zlib.decompress(bytes(compressed))
    except zlib.error as error:
        fail(f"native landmark PNG data is invalid: {error}")
    stride = width * 4
    if len(scanlines) != height * (stride + 1):
        fail("native landmark PNG scanline length differs")
    rows = []
    for row in range(height):
        start = row * (stride + 1)
        if scanlines[start] != 0:
            fail("native landmark PNG filter differs")
        rows.append(scanlines[start + 1:start + stride + 1])
    return width, height, b"".join(rows)


def native_cells(pixels: bytes) -> list[bytes]:
    cells: list[bytes] = []
    for row in range(7):
        for column in range(8):
            cells.append(
                b"".join(
                    pixels[
                        (y * 512 + column * 64) * 4 :
                        (y * 512 + (column + 1) * 64) * 4
                    ]
                    for y in range(row * 64, (row + 1) * 64)
                )
            )
    return cells


def validate(
    policy: object,
    *,
    manifest: object,
    atlas_bytes: bytes,
    campaign: object,
    main_source: str,
    render_source: str,
    generator_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "district landmark policy")
    if root["schema_version"] != 1:
        fail("district landmark policy schema must be 1")
    if root["requirement_ids"] != [
        "CR-WORLD-001",
        "CR-WORLD-003",
        "CR-WORLD-004",
    ]:
        fail("district landmark requirement IDs differ")
    if root["command"] != "--district-landmarks-test":
        fail("district landmark command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("district landmark document differs")

    atlas = exact_object(root["atlas"], ATLAS_KEYS, "landmark atlas")
    expected_atlas = {
        "id": "landmarks-native",
        "path": "assets/graphics/atlases/landmarks-native.png",
        "source": "tools/generate_native_landmarks.py",
        "sha256": ATLAS_SHA256,
        "columns": 8,
        "rows": 7,
        "width": 512,
        "height": 448,
        "cell_width": 64,
        "cell_height": 64,
        "palette_colors_maximum": 16,
        "alpha_values": [0, 255],
        "area_labels": AREA_LABELS,
        "exterior_labels": EXTERIOR_LABELS,
        "resident_labels": RESIDENT_LABELS,
        "story_labels": STORY_LABELS,
    }
    if atlas != expected_atlas:
        fail("district landmark atlas contract differs")
    if exact_object(
        root["coverage"], COVERAGE_KEYS, "landmark coverage"
    ) != EXPECTED_COVERAGE:
        fail("district landmark coverage contract differs")
    if exact_object(
        root["runtime"], RUNTIME_KEYS, "landmark runtime"
    ) != EXPECTED_RUNTIME:
        fail("district landmark runtime contract differs")
    if exact_object(
        root["captures"], CAPTURE_KEYS, "landmark captures"
    ) != EXPECTED_CAPTURES:
        fail("district landmark capture contract differs")
    if exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "landmark acceptance"
    ) != EXPECTED_ACCEPTANCE:
        fail("district landmark acceptance contract differs")

    if hashlib.sha256(atlas_bytes).hexdigest() != ATLAS_SHA256:
        fail("native landmark atlas digest differs")
    width, height, pixels = decode_native_png(atlas_bytes)
    if (width, height) != (512, 448):
        fail("native landmark atlas geometry differs")
    colors = set(
        zip(
            pixels[0::4],
            pixels[1::4],
            pixels[2::4],
            pixels[3::4],
        )
    )
    if len(colors) > 16 or {color[3] for color in colors} != {0, 255}:
        fail("native landmark palette or alpha differs")
    cells = native_cells(pixels)
    if (
        len(cells) != 56
        or len(cells) != len(set(cells))
        or not all(
            any(cell[index] != 0 for index in range(3, len(cell), 4))
            for cell in cells
        )
    ):
        fail("native landmark cell coverage differs")

    if not isinstance(campaign, dict):
        fail("campaign content must be an object")
    areas = campaign.get("areas")
    if (
        not isinstance(areas, list)
        or [area.get("id") for area in areas
            if isinstance(area, dict)] != AREA_LABELS
        or sum(
            area.get("kind") == "exterior"
            for area in areas
            if isinstance(area, dict)
        ) != 8
    ):
        fail("authored campaign area order differs")

    if not isinstance(manifest, dict):
        fail("graphics manifest must be an object")
    manifest_atlases = manifest.get("atlases")
    matches = [
        item
        for item in manifest_atlases
        if isinstance(item, dict) and item.get("id") == "landmarks-native"
    ] if isinstance(manifest_atlases, list) else []
    if len(matches) != 1:
        fail("graphics manifest omits native landmarks")
    manifest_atlas = matches[0]
    if (
        manifest_atlas.get("path") != expected_atlas["path"]
        or manifest_atlas.get("source") != expected_atlas["source"]
        or manifest_atlas.get("sha256") != ATLAS_SHA256
        or manifest_atlas.get("alpha_required") is not True
        or manifest_atlas.get("grid") != {
            "columns": 8,
            "rows": 7,
            "width": 512,
            "height": 448,
            "cell_width": 64,
            "cell_height": 64,
        }
    ):
        fail("native landmark graphics manifest contract differs")

    for name, expected in (
        ("AREA_LABELS", tuple(AREA_LABELS)),
        ("EXTERIOR_LABELS", tuple(EXTERIOR_LABELS)),
        ("RESIDENT_LABELS", tuple(RESIDENT_LABELS)),
        ("STORY_LABELS", tuple(STORY_LABELS)),
    ):
        if generator_constant(generator_source, name) != expected:
            fail(f"native landmark generator {name} differs")
    require_tokens(
        generator_source,
        (
            "CELL = 64",
            "COLUMNS = 8",
            "ROWS = 7",
            "def draw_exterior_signature(",
            "def draw_interior_signature(",
            "def draw_exterior_extra(",
            "def draw_resident_scene(",
            "def draw_story_cluster(",
            "def validate_pixels(",
            '"--check"',
            "colors<=16",
        ),
        "native landmark generator",
    )

    require_tokens(
        render_source,
        (
            "#define LANDMARK_ART_COLUMNS 8",
            "#define LANDMARK_ART_ROWS 7",
            "#define LANDMARK_ART_CELL_WIDTH 64u",
            "#define LANDMARK_ART_CELL_HEIGHT 64u",
            "#define LANDMARK_EXTERIOR_CELL_START 30",
            "#define LANDMARK_RESIDENT_CELL_START 44",
            "#define LANDMARK_STORY_CELL_START 52",
            "#define LANDMARK_ART_CELL_COUNT 56",
            "NATIVE_AREA_LANDMARKS[CHUM_AREA_COUNT]",
            "NATIVE_DISTRICT_LANDMARKS[CHUM_DISTRICT_COUNT]",
        ),
        "native landmark runtime constants",
    )
    cell_body = function_body(
        render_source, "static bool landmark_art_cell("
    )
    require_tokens(
        cell_body,
        (
            "index % LANDMARK_ART_COLUMNS",
            "index / LANDMARK_ART_COLUMNS",
            "kilix_asset_atlas_cell(",
        ),
        "native landmark cell selection",
    )
    graphics_body = function_body(
        render_source, "bool game_graphics_init(void)"
    )
    require_tokens(
        graphics_body,
        (
            '"landmarks-native"',
            "LANDMARK_ART_COLUMNS",
            "LANDMARK_ART_ROWS",
            "LANDMARK_ART_CELL_WIDTH",
            "LANDMARK_ART_CELL_HEIGHT",
            "&game_landmark_atlas",
        ),
        "native landmark graphics loading",
    )
    collector_body = function_body(
        render_source, "static void collect_native_area_depth_items("
    )
    require_tokens(
        collector_body,
        (
            "profile->signature_y",
            "LANDMARK_EXTERIOR_CELL_START",
            "LANDMARK_RESIDENT_CELL_START",
            "native_resident_bob(game)",
            "profile->story_cell",
            "push_world_depth_item(",
            "world_depth_key_for_pixel(",
        ),
        "native landmark depth mapping",
    )
    draw_body = function_body(
        render_source,
        "static void draw_static_world_depth_item(",
    )
    require_tokens(
        draw_body,
        (
            "case WORLD_DEPTH_NATIVE_AREA:",
            "draw_native_landmark_cell(",
        ),
        "native landmark depth drawing",
    )
    order_body = function_body(
        render_source, "static bool world_depth_item_before("
    )
    require_tokens(
        order_body,
        (
            "first->ground_y != second->ground_y",
            "first->kind != second->kind",
            "first->stable_key < second->stable_key",
        ),
        "stable ground-contact depth order",
    )
    reduced_body = function_body(
        render_source, "static int native_resident_bob("
    )
    require_tokens(
        reduced_body,
        (
            "game->cinematic_reduced_motion",
            "district_ambient_phase(game)",
            "? -1 : 0",
        ),
        "native landmark reduced motion",
    )
    environment_body = function_body(
        render_source, "static void draw_scrolling_world_environment("
    )
    require_tokens(
        environment_body,
        (
            "draw_area_identity_layer(",
            "draw_district_ambient_layer(",
        ),
        "scrolling-world landmark layer",
    )
    world_body = function_body(
        render_source, "static void draw_scrolling_world("
    )
    tactical_body = function_body(
        render_source, "static void draw_tactical("
    )
    require_tokens(
        world_body,
        ("draw_scrolling_world_depth_layer(",),
        "exploration landmark depth pass",
    )
    require_tokens(
        tactical_body,
        ("draw_tactical_world_depth_layer(",),
        "encounter landmark depth pass",
    )

    test_body = function_body(
        main_source, "static int district_landmarks_test("
    )
    require_tokens(
        test_body,
        (
            "area_positions[CHUM_AREA_COUNT][2]",
            "exterior_positions[14][2]",
            "resident_positions[CHUM_DISTRICT_COUNT][2]",
            "story_areas[4]",
            "static const uint32_t expected[57]",
            "for (fixture = 0; fixture < CHUM_AREA_COUNT; ++fixture)",
            "for (fixture = 0; fixture < 14; ++fixture)",
            "for (fixture = 0; fixture < CHUM_DISTRICT_COUNT; ++fixture)",
            "for (fixture = 0; fixture < 4; ++fixture)",
            "game.cinematic_reduced_motion = 1;",
            "if (hashes[56] != hashes[1])",
            "for (other = fixture + 1; other < 56; ++other)",
            "print_district_landmark_hashes(",
        ),
        "native district landmark replay",
    )
    for digest in (
        AREA_CRCS + EXTERIOR_CRCS + RESIDENT_CRCS + STORY_CRCS
    ):
        if f"UINT32_C(0x{digest})" not in test_body:
            fail(f"district landmark replay hash differs: {digest}")
    branch = (
        '    if (argc == 3 && '
        'strcmp(argv[1], "--district-landmarks-test") == 0)\n'
        "        return district_landmarks_test(argv[2]);\n"
    )
    if branch not in main_source:
        fail("district landmark replay branch is missing")
    if main_source.find(branch) < main_source.find("game_graphics_init()"):
        fail("district landmark replay must initialize graphics")

    require_tokens(
        makefile,
        (
            "DISTRICT_LANDMARK_POLICY := "
            "packaging/district-landmark-policy.json",
            "DISTRICT_LANDMARK_CHECKER := "
            "tools/check_district_landmark_policy.py",
            "NATIVE_LANDMARK_GENERATOR := "
            "tools/generate_native_landmarks.py",
            "test-district-landmarks: $(BIN) | build",
            "./$(BIN) --district-landmarks-test "
            "build/district-landmarks",
            "district-landmark-policy:",
            "native-landmarks:",
            "$(NATIVE_LANDMARK_GENERATOR) --check",
            "--archive $(DIST_ARCHIVE)",
        ),
        "district landmark build wiring",
    )
    require_tokens(
        readme,
        (
            "`docs/district-landmarks.md`",
            "`packaging/district-landmark-policy.json`",
            "`make test-district-landmarks`",
            "`./chumrunner --district-landmarks-test "
            "build/district-landmarks`",
        ),
        "district landmark public documentation",
    )
    require_tokens(
        document,
        (
            "# District landmarks",
            "56 final-resolution 64×64 cells",
            "One authored signature for each campaign area",
            "one source pixel per logical world pixel",
            "collect_native_area_depth_items",
            "draw_scrolling_world_depth_layer",
            "ground-contact Y",
            "explicit kind and",
            "make test-district-landmarks",
            "57 fixtures at 960×540",
            "release archive",
        ),
        "district landmark guide",
    )
    for support in SUPPORT_PATHS:
        if f'"{support}"' not in package_source:
            fail(f"release package omits district landmark support: {support}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict)
        else None
    )
    if not isinstance(required, list):
        fail("release provenance has no required archive paths")
    for support in (
        *SUPPORT_PATHS,
        "assets/graphics/atlases/landmarks-native.png",
    ):
        if support not in required:
            fail(
                f"release provenance omits district landmark support: "
                f"{support}"
            )
    return {
        "areas": 30,
        "exterior": 14,
        "residents": 8,
        "stories": 4,
        "cells": 56,
        "renders": 57,
        "support": len(SUPPORT_PATHS),
    }


def capture_names() -> set[str]:
    return {
        *(f"landmark-area-{index:02d}" for index in range(30)),
        *(f"landmark-exterior-{index:02d}" for index in range(14)),
        *(f"landmark-resident-{index:02d}" for index in range(8)),
        *(f"landmark-story-{index:02d}" for index in range(4)),
        "landmark-reduced",
    }


def ppm_size(path: Path) -> tuple[int, int]:
    with path.open("rb") as stream:
        magic = stream.readline()
        dimensions = stream.readline()
        maximum = stream.readline()
    if magic != b"P6\n" or maximum != b"255\n":
        fail(f"district landmark capture format differs: {path.name}")
    try:
        width_text, height_text = dimensions.split()
        return int(width_text), int(height_text)
    except (ValueError, TypeError) as error:
        fail(f"district landmark capture dimensions differ: {error}")


def asset_environment(
    binary: Path, asset_root: Path | None = None
) -> dict[str, str]:
    environment = os.environ.copy()
    if asset_root is not None:
        environment["CHUMRUNNER_ASSET_ROOT"] = str(asset_root.resolve())
        return environment
    for candidate in (binary.parent, binary.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate.resolve())
            return environment
    fail("district landmark replay cannot locate packaged graphics")


def run_replay(
    binary: Path, marker: str, asset_root: Path | None = None
) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"district landmark binary does not exist: {binary}")
    environment = asset_environment(executable, asset_root)
    environment.update(
        {
            "USER": f"landmarks-{marker}",
            "LOGNAME": f"landmarks-{marker}",
            "HOSTNAME": f"landmarks-{marker}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-district-landmarks-{marker}-"
    ) as directory:
        prefix = Path(directory) / "capture"
        completed = subprocess.run(
            [
                str(executable),
                "--district-landmarks-test",
                str(prefix),
            ],
            cwd=executable.parent,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=90,
        )
        expected = {
            prefix.with_suffix(f".{name}.ppm")
            for name in capture_names()
        }
        actual = set(Path(directory).glob("capture.*.ppm"))
        if actual != expected:
            fail("district landmark replay capture inventory differs")
        for capture in expected:
            if capture.stat().st_size <= 32:
                fail("district landmark replay wrote an empty capture")
            if ppm_size(capture) != (960, 540):
                fail("district landmark replay capture size differs")
    if completed.returncode != 0:
        fail(
            "district landmark replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("district landmark replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("district landmark replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("district landmark process replays are not byte-identical")


def verify_generator(root: Path) -> None:
    completed = subprocess.run(
        [
            sys.executable,
            str(root / "tools/generate_native_landmarks.py"),
            "--check",
        ],
        cwd=root,
        check=False,
        capture_output=True,
        text=True,
        timeout=45,
    )
    expected = (
        "PASS native-landmarks size=512x448 cells=8x7 areas=30 "
        "exterior=14 residents=8 stories=4 colors<=16\n"
    )
    if (
        completed.returncode != 0
        or completed.stderr
        or completed.stdout != expected
    ):
        fail("native landmark generator check differs")


def verify_archive(archive_path: Path) -> None:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        members = archive.getmembers()
        roots = {
            PurePosixPath(member.name).parts[0]
            for member in members
            if PurePosixPath(member.name).parts
        }
        if len(roots) != 1:
            fail("release archive must have one district landmark root")
        prefix = next(iter(roots))
        names = {member.name for member in members}
        required = {
            f"{prefix}/chumrunner",
            f"{prefix}/assets/graphics/manifest.json",
            f"{prefix}/assets/graphics/atlases/landmarks-native.png",
            *(f"{prefix}/{path}" for path in SUPPORT_PATHS),
        }
        missing = required - names
        if missing:
            fail(
                f"archive omits district landmark support: "
                f"{sorted(missing)}"
            )
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-district-landmarks-archive-"
        ) as directory:
            destination_root = Path(directory)
            for member in members:
                parts = PurePosixPath(member.name).parts
                if (
                    not parts
                    or any(part in {"", ".", ".."} for part in parts)
                    or member.issym()
                    or member.islnk()
                ):
                    fail("archive has an unsafe district landmark member")
                destination = destination_root.joinpath(*parts)
                if member.isdir():
                    destination.mkdir(parents=True, exist_ok=True)
                    continue
                if not member.isfile():
                    fail("archive has an unsupported member type")
                stream = archive.extractfile(member)
                if stream is None:
                    fail("archive district landmark member cannot be read")
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(stream.read())
                destination.chmod(member.mode & 0o777)
            extracted_root = destination_root / prefix
            run_replay(
                extracted_root / "chumrunner",
                "archive",
                extracted_root,
            )


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        fail(f"cannot read {label}: {error}")


def load_inputs(root: Path) -> dict[str, object]:
    return {
        "manifest": load_json(
            root / "assets/graphics/manifest.json", "graphics manifest"
        ),
        "atlas_bytes": (
            root / "assets/graphics/atlases/landmarks-native.png"
        ).read_bytes(),
        "campaign": load_json(
            root / "content/campaign.json", "campaign content"
        ),
        "main_source": (
            root / "src/main.c"
        ).read_text(encoding="utf-8"),
        "render_source": (
            root / "src/render.c"
        ).read_text(encoding="utf-8"),
        "generator_source": (
            root / "tools/generate_native_landmarks.py"
        ).read_text(encoding="utf-8"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "document": (
            root / SUPPORT_PATHS[0]
        ).read_text(encoding="utf-8"),
        "package_source": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
        "provenance": load_json(
            root / "packaging/release-provenance.json",
            "release provenance",
        ),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        counts = validate(
            load_json(args.policy, "district landmark policy"),
            **load_inputs(root),
        )
        verify_generator(root)
        if args.binary is not None:
            verify_binary_replays(args.binary)
        archive_replays = 0
        if args.archive is not None:
            verify_archive(args.archive)
            archive_replays = 1
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL district-landmark-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS district-landmark-policy "
        f"areas={counts['areas']} exterior={counts['exterior']} "
        f"residents={counts['residents']} stories={counts['stories']} "
        f"cells={counts['cells']} renders={counts['renders']} "
        f"support={counts['support']} archive={archive_replays}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
