#!/usr/bin/env python3
"""Validate authored mission-site landmarks and packaged renderer replay."""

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
    "placements",
    "mission_instance",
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
    "parts",
    "mission_labels",
    "site_labels",
}
COVERAGE_KEYS = {
    "authored_missions",
    "site_kits",
    "parts_per_site",
    "objective_landmarks",
    "security_landmarks",
    "extraction_landmarks",
    "total_cells",
    "mission_instance_placements",
    "route_types_per_site",
    "security_tiers",
    "every_cell_nonempty",
    "every_cell_unique",
    "every_runtime_capture_unique",
}
MISSION_INSTANCE_KEYS = {
    "mission",
    "site",
    "area",
    "kind",
    "objective",
    "security",
    "extraction",
}
PLACEMENT_KEYS = {
    "mission",
    "site",
    "target_area",
    "security_tier",
    "objective",
    "security",
    "extraction",
}
RUNTIME_KEYS = {
    "mapping",
    "activation",
    "depth_layer",
    "exploration_and_encounter",
    "same_world_coordinates",
    "ground_contact_y_sorted",
    "stable_tie_break",
    "complete_part_coverage",
    "extraction_ready_marker",
    "runtime_size",
    "runtime_scale",
    "procedural_environment_retained",
}
CAPTURE_KEYS = {
    "size",
    "world_crc32",
    "encounter_crc32",
    "instance_crc32",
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

MISSION_IDS = [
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
]
SITE_IDS = [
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
]
TARGET_AREAS = [2, 1, 2, 3, 4, 5, 6, 1, 3, 7, 7, 7]
SECURITY_TIERS = [5, 3, 4, 3, 2, 5, 4, 4, 3, 5, 5, 5]
PARTS = ["objective", "security", "extraction"]
COORDINATES = [
    [[432, 240], [272, 64], [560, 0]],
    [[432, 240], [432, 176], [560, 272]],
    [[528, 240], [304, 128], [560, 0]],
    [[496, 208], [176, 128], [560, 240]],
    [[496, 208], [176, 128], [560, 240]],
    [[496, 208], [176, 128], [560, 240]],
    [[464, 208], [176, 128], [560, 144]],
    [[496, 240], [432, 176], [560, 272]],
    [[464, 208], [528, 64], [560, 240]],
    [[464, 208], [176, 128], [560, 144]],
    [[528, 208], [464, 64], [560, 144]],
    [[464, 208], [176, 128], [560, 144]],
]
WORLD_CRCS = ["ebad6a19", "07fb1ca4", "06f6dc0d", "163e403b", "1a1bc0be", "25c39854", "12d5f150", "9a5eea2a", "9919597b", "a5b4a188", "d750c4f1", "2cf7642b", "d9fdbdc0", "a648eb88", "e32990b9", "2ac3179d", "4879b9f0", "95ee10c4", "9d63a880", "8e76e8e3", "992b64dc", "627fd7bb", "40aef083", "c4ce687f", "972493cc", "70b373b3", "1c2e5aaa", "f90ea7ae", "99e27fb6", "c35e9dd2", "88006634", "eb45e35c", "718d4680", "d3450280", "e302ae3f", "b9d2c715"]
ENCOUNTER_CRCS = ["0f28c9a1", "eee3f6a3", "ab7e4e21", "a8fd82a2", "af41f562", "fde31e17", "d571344f", "3e92ba90", "9ac1625b", "9378d649", "ec0bcc0f", "ca6487f4"]
INSTANCE_CRCS = ["552f0978", "dc122783", "6b5a3e16", "e70e8082"]
ATLAS_SHA256 = (
    "caaefc85e4cb63b5c5fbb61827874526331653e9cd6783e9598eab155ccd7f51"
)
SUPPORT_PATHS = (
    "docs/mission-site-landmarks.md",
    "packaging/mission-site-landmark-policy.json",
    "tools/generate_native_mission_sites.py",
)
EXPECTED_COVERAGE = {
    "authored_missions": 12,
    "site_kits": 12,
    "parts_per_site": 3,
    "objective_landmarks": 12,
    "security_landmarks": 12,
    "extraction_landmarks": 12,
    "total_cells": 36,
    "mission_instance_placements": 1,
    "route_types_per_site": 5,
    "security_tiers": [2, 3, 4, 5],
    "every_cell_nonempty": True,
    "every_cell_unique": True,
    "every_runtime_capture_unique": True,
}
EXPECTED_RUNTIME = {
    "mapping": "stable-authored-mission-index-times-three-plus-part",
    "activation": "active-story-contract-on-target-area-or-authored-instance",
    "depth_layer": "draw_scrolling_world_depth_layer",
    "exploration_and_encounter": True,
    "same_world_coordinates": True,
    "ground_contact_y_sorted": True,
    "stable_tie_break": "kind-then-authored-identity",
    "complete_part_coverage": True,
    "extraction_ready_marker": True,
    "runtime_size": [64, 64],
    "runtime_scale": "one-source-pixel-per-logical-pixel",
    "procedural_environment_retained": True,
}
EXPECTED_CAPTURES = {
    "size": [960, 540],
    "world_crc32": WORLD_CRCS,
    "encounter_crc32": ENCOUNTER_CRCS,
    "instance_crc32": INSTANCE_CRCS,
    "aggregate_crc32": "5a7f9014",
}
EXPECTED_ACCEPTANCE = {
    "make_target": "test-mission-sites",
    "generator_target": "native-mission-sites",
    "generator_check": True,
    "native_render_replay": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "support_files": list(SUPPORT_PATHS),
}
EXPECTED_OUTPUT = (
    "PASS mission-sites missions=12 parts=3 world-renders=36 "
    "encounter-renders=12 instance-renders=4 renders=52 "
    f"world-crcs={','.join(WORLD_CRCS)} "
    f"encounter-crcs={','.join(ENCOUNTER_CRCS)} "
    f"instance-crcs={','.join(INSTANCE_CRCS)} "
    "aggregate=5a7f9014\n"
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
        fail("native mission-site atlas is not PNG")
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
            fail("native mission-site PNG chunk is truncated")
        payload = data[payload_start:payload_end]
        if kind == b"IHDR":
            if len(payload) != 13:
                fail("native mission-site PNG header differs")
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
                fail("native mission-site PNG encoding differs")
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            break
        offset = payload_end + 4
    try:
        scanlines = zlib.decompress(bytes(compressed))
    except zlib.error as error:
        fail(f"native mission-site PNG data is invalid: {error}")
    stride = width * 4
    if len(scanlines) != height * (stride + 1):
        fail("native mission-site PNG scanline length differs")
    rows = []
    for row in range(height):
        start = row * (stride + 1)
        if scanlines[start] != 0:
            fail("native mission-site PNG filter differs")
        rows.append(scanlines[start + 1:start + stride + 1])
    return width, height, b"".join(rows)


def native_cells(pixels: bytes) -> list[bytes]:
    cells: list[bytes] = []
    for row in range(6):
        for column in range(6):
            cells.append(
                b"".join(
                    pixels[
                        (y * 384 + column * 64) * 4 :
                        (y * 384 + (column + 1) * 64) * 4
                    ]
                    for y in range(row * 64, (row + 1) * 64)
                )
            )
    return cells


def expected_placements() -> list[dict[str, object]]:
    return [
        {
            "mission": MISSION_IDS[index],
            "site": SITE_IDS[index],
            "target_area": TARGET_AREAS[index],
            "security_tier": SECURITY_TIERS[index],
            "objective": COORDINATES[index][0],
            "security": COORDINATES[index][1],
            "extraction": COORDINATES[index][2],
        }
        for index in range(12)
    ]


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
    root = exact_object(
        policy, ROOT_KEYS, "mission-site landmark policy"
    )
    if root["schema_version"] != 1:
        fail("mission-site landmark policy schema must be 1")
    if root["requirement_ids"] != [
        "CR-WORLD-001",
        "CR-WORLD-003",
        "CR-WORLD-004",
    ]:
        fail("mission-site landmark requirement IDs differ")
    if root["command"] != "--mission-sites-test":
        fail("mission-site landmark command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("mission-site landmark document differs")

    atlas = exact_object(
        root["atlas"], ATLAS_KEYS, "mission-site atlas"
    )
    expected_atlas = {
        "id": "mission-sites-native",
        "path": "assets/graphics/atlases/mission-sites-native.png",
        "source": "tools/generate_native_mission_sites.py",
        "sha256": ATLAS_SHA256,
        "columns": 6,
        "rows": 6,
        "width": 384,
        "height": 384,
        "cell_width": 64,
        "cell_height": 64,
        "palette_colors_maximum": 16,
        "alpha_values": [0, 255],
        "parts": PARTS,
        "mission_labels": MISSION_IDS,
        "site_labels": SITE_IDS,
    }
    if atlas != expected_atlas:
        fail("mission-site atlas contract differs")
    if exact_object(
        root["coverage"], COVERAGE_KEYS, "mission-site coverage"
    ) != EXPECTED_COVERAGE:
        fail("mission-site coverage contract differs")
    placements = root["placements"]
    if not isinstance(placements, list) or len(placements) != 12:
        fail("mission-site placement count differs")
    for index, placement in enumerate(placements):
        if exact_object(
            placement, PLACEMENT_KEYS,
            f"mission-site placement {index}",
        ) != expected_placements()[index]:
            fail(f"mission-site placement differs: {index}")
    mission_instance = exact_object(
        root["mission_instance"],
        MISSION_INSTANCE_KEYS,
        "mission-site instance placement",
    )
    if mission_instance != {
        "mission": "mercy-protocol",
        "site": "mercy-protocol-site",
        "area": 10,
        "kind": "mission-instance",
        "objective": [336, 160],
        "security": [272, 64],
        "extraction": [496, 208],
    }:
        fail("mission-site instance placement differs")
    if exact_object(
        root["runtime"], RUNTIME_KEYS, "mission-site runtime"
    ) != EXPECTED_RUNTIME:
        fail("mission-site runtime contract differs")
    if exact_object(
        root["captures"], CAPTURE_KEYS, "mission-site captures"
    ) != EXPECTED_CAPTURES:
        fail("mission-site capture contract differs")
    if exact_object(
        root["acceptance"], ACCEPTANCE_KEYS,
        "mission-site acceptance",
    ) != EXPECTED_ACCEPTANCE:
        fail("mission-site acceptance contract differs")

    if hashlib.sha256(atlas_bytes).hexdigest() != ATLAS_SHA256:
        fail("native mission-site atlas digest differs")
    width, height, pixels = decode_native_png(atlas_bytes)
    if (width, height) != (384, 384):
        fail("native mission-site atlas geometry differs")
    colors = set(
        zip(
            pixels[0::4],
            pixels[1::4],
            pixels[2::4],
            pixels[3::4],
        )
    )
    if len(colors) > 16 or {color[3] for color in colors} != {0, 255}:
        fail("native mission-site palette or alpha differs")
    cells = native_cells(pixels)
    if (
        len(cells) != 36
        or len(cells) != len(set(cells))
        or not all(
            any(cell[index] != 0 for index in range(3, len(cell), 4))
            for cell in cells
        )
    ):
        fail("native mission-site cell coverage differs")

    if not isinstance(campaign, dict):
        fail("campaign content must be an object")
    missions = campaign.get("missions")
    site_kits = campaign.get("site_kits")
    areas = campaign.get("areas")
    if (
        not isinstance(missions, list)
        or len(missions) != 12
        or [
            mission.get("id")
            for mission in missions
            if isinstance(mission, dict)
        ] != MISSION_IDS
        or [
            mission.get("target_area")
            for mission in missions
            if isinstance(mission, dict)
        ] != TARGET_AREAS
    ):
        fail("authored mission order or targets differ")
    if (
        not isinstance(site_kits, list)
        or len(site_kits) != 12
        or [
            site.get("id")
            for site in site_kits
            if isinstance(site, dict)
        ] != SITE_IDS
        or [
            site.get("mission")
            for site in site_kits
            if isinstance(site, dict)
        ] != MISSION_IDS
        or [
            site.get("security_tier")
            for site in site_kits
            if isinstance(site, dict)
        ] != SECURITY_TIERS
        or any(
            site.get("battlefield") != index
            or site.get("routes") != [
                "quiet", "loud", "technical", "magical", "matrix"
            ]
            for index, site in enumerate(site_kits)
            if isinstance(site, dict)
        )
    ):
        fail("authored site-kit order or route coverage differs")
    if (
        not isinstance(areas, list)
        or len(areas) <= 10
        or not isinstance(areas[10], dict)
        or areas[10].get("id") != "mercy-protocol-ward"
        or areas[10].get("kind") != "mission-instance"
        or areas[10].get("district") != "kestrel-lab"
    ):
        fail("authored mission instance differs")

    if not isinstance(manifest, dict):
        fail("graphics manifest must be an object")
    manifest_atlases = manifest.get("atlases")
    matches = [
        item
        for item in manifest_atlases
        if isinstance(item, dict)
        and item.get("id") == "mission-sites-native"
    ] if isinstance(manifest_atlases, list) else []
    if len(matches) != 1:
        fail("graphics manifest omits native mission sites")
    manifest_atlas = matches[0]
    if (
        manifest_atlas.get("path") != expected_atlas["path"]
        or manifest_atlas.get("source") != expected_atlas["source"]
        or manifest_atlas.get("sha256") != ATLAS_SHA256
        or manifest_atlas.get("alpha_required") is not True
        or manifest_atlas.get("grid") != {
            "columns": 6,
            "rows": 6,
            "width": 384,
            "height": 384,
            "cell_width": 64,
            "cell_height": 64,
        }
    ):
        fail("native mission-site graphics manifest contract differs")

    for name, expected in (
        ("MISSION_IDS", tuple(MISSION_IDS)),
        ("SITE_IDS", tuple(SITE_IDS)),
        ("PARTS", tuple(PARTS)),
    ):
        if generator_constant(generator_source, name) != expected:
            fail(f"native mission-site generator {name} differs")
    require_tokens(
        generator_source,
        (
            "CELL = 64",
            "COLUMNS = 6",
            "ROWS = 6",
            "def draw_site_cell(",
            "DRAWERS = (",
            "def validate_pixels(",
            '"--check"',
            "colors<=16",
        ),
        "native mission-site generator",
    )

    require_tokens(
        render_source,
        (
            "#define MISSION_SITE_ART_COLUMNS 6",
            "#define MISSION_SITE_ART_ROWS 6",
            "#define MISSION_SITE_ART_CELL_WIDTH 64u",
            "#define MISSION_SITE_ART_CELL_HEIGHT 64u",
            "#define MISSION_SITE_ART_PARTS 3",
            "NATIVE_MISSION_SITES[CHUM_MISSION_COUNT]",
            "NATIVE_MERCY_INSTANCE_SITE",
            "10, 336, 160, 272, 64, 496, 208",
        ),
        "native mission-site runtime constants",
    )
    for index, values in enumerate(COORDINATES):
        profile = (
            f"{{{TARGET_AREAS[index]}, "
            f"{values[0][0]}, {values[0][1]}, "
            f"{values[1][0]}, {values[1][1]}, "
            f"{values[2][0]}, {values[2][1]}}}"
        )
        if profile not in render_source:
            fail(f"native mission-site runtime placement differs: {index}")
    cell_body = function_body(
        render_source, "static bool mission_site_art_cell("
    )
    require_tokens(
        cell_body,
        (
            "index % MISSION_SITE_ART_COLUMNS",
            "index / MISSION_SITE_ART_COLUMNS",
            "kilix_asset_atlas_cell(",
        ),
        "native mission-site cell selection",
    )
    graphics_body = function_body(
        render_source, "bool game_graphics_init(void)"
    )
    require_tokens(
        graphics_body,
        (
            '"mission-sites-native"',
            "MISSION_SITE_ART_COLUMNS",
            "MISSION_SITE_ART_ROWS",
            "MISSION_SITE_ART_CELL_WIDTH",
            "MISSION_SITE_ART_CELL_HEIGHT",
            "&game_mission_site_atlas",
        ),
        "native mission-site graphics loading",
    )
    profile_body = function_body(
        render_source,
        "native_mission_site_profile_for(",
    )
    require_tokens(
        profile_body,
        (
            "game->story_contract.state != CHUM_CONTRACT_ACTIVE",
            "game->mission_phase < 1",
            "site_kit->mission_id != mission_id",
            "profile->area_index != mission->target_area",
            "game->story_contract.target_area != mission->target_area",
            "mission_id == 2",
            "NATIVE_MERCY_INSTANCE_SITE.area_index",
            "area->kind == CHUM_AREA_MISSION_INSTANCE",
        ),
        "native mission-site activation",
    )
    collector_body = function_body(
        render_source,
        "static void collect_native_mission_depth_items(",
    )
    require_tokens(
        collector_body,
        (
            "profile->objective_x",
            "profile->security_x",
            "profile->extraction_x",
            "MISSION_SITE_ART_PARTS",
            "push_world_depth_item(",
            "world_depth_key_for_pixel(",
        ),
        "native mission-site depth mapping",
    )
    draw_body = function_body(
        render_source,
        "static void draw_static_world_depth_item(",
    )
    require_tokens(
        draw_body,
        (
            "case WORLD_DEPTH_NATIVE_MISSION:",
            "draw_native_mission_site_cell(",
            "game->extraction_ready",
            "game->mission_phase >= 4",
        ),
        "native mission-site depth drawing",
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
    environment_body = function_body(
        render_source,
        "static void draw_scrolling_world_environment(",
    )
    require_tokens(
        environment_body,
        (
            "draw_district_ambient_layer(",
        ),
        "scrolling-world mission-site layer",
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
        "exploration mission-site depth pass",
    )
    require_tokens(
        tactical_body,
        ("draw_tactical_world_depth_layer(",),
        "encounter mission-site depth pass",
    )

    fixture_body = function_body(
        main_source, "static bool prepare_mission_site_fixture("
    )
    require_tokens(
        fixture_body,
        (
            "positions[CHUM_MISSION_COUNT][3][2]",
            "site_kit->battlefield_id != mission_id",
            "game->mission_id = mission_id",
            "game->mission_phase = 2",
            "game->area_id = mission->target_area",
            "game_contract_begin_story(game, mission_id)",
        ),
        "native mission-site fixture",
    )
    instance_fixture_body = function_body(
        main_source,
        "static bool prepare_mission_site_instance_fixture(",
    )
    require_tokens(
        instance_fixture_body,
        (
            "positions[3][2]",
            "prepare_mission_site_fixture(game, 2, part)",
            "game->area_id = 10",
        ),
        "native mission-site instance fixture",
    )
    test_body = function_body(
        main_source, "static int mission_sites_test("
    )
    require_tokens(
        test_body,
        (
            "static const uint32_t expected[52]",
            "mission_id * 3 + part",
            "game_begin_encounter(&game)",
            "prepare_mission_site_instance_fixture(",
            "mission-site-02-instance-%s-world",
            "mission-site-02-instance-encounter",
            "for (other = fixture + 1; other < 52; ++other)",
            "print_mission_site_hashes(",
            "mission-site-%02d-%s-world",
            "mission-site-%02d-encounter",
        ),
        "native mission-site replay",
    )
    for digest in WORLD_CRCS + ENCOUNTER_CRCS + INSTANCE_CRCS:
        if f"UINT32_C(0x{digest})" not in test_body:
            fail(f"mission-site replay hash differs: {digest}")
    branch = (
        '    if (argc == 3 && '
        'strcmp(argv[1], "--mission-sites-test") == 0)\n'
        "        return mission_sites_test(argv[2]);\n"
    )
    if branch not in main_source:
        fail("mission-site replay branch is missing")
    if main_source.find(branch) < main_source.find("game_graphics_init()"):
        fail("mission-site replay must initialize graphics")

    require_tokens(
        makefile,
        (
            "MISSION_SITE_LANDMARK_POLICY := "
            "packaging/mission-site-landmark-policy.json",
            "MISSION_SITE_LANDMARK_CHECKER := "
            "tools/check_mission_site_landmark_policy.py",
            "NATIVE_MISSION_SITE_GENERATOR := "
            "tools/generate_native_mission_sites.py",
            "test-mission-sites: $(BIN) | build",
            "./$(BIN) --mission-sites-test build/mission-sites",
            "mission-site-landmark-policy:",
            "native-mission-sites:",
            "$(NATIVE_MISSION_SITE_GENERATOR) --check",
            "--archive $(DIST_ARCHIVE)",
        ),
        "mission-site landmark build wiring",
    )
    require_tokens(
        readme,
        (
            "`docs/mission-site-landmarks.md`",
            "`packaging/mission-site-landmark-policy.json`",
            "`make test-mission-sites`",
            "`./chumrunner --mission-sites-test build/mission-sites`",
        ),
        "mission-site landmark public documentation",
    )
    require_tokens(
        document,
        (
            "# Mission-site landmarks",
            "36 final-resolution 64×64 cells",
            "objective, security, and extraction",
            "one source pixel per logical world pixel",
            "collect_native_mission_depth_items",
            "draw_scrolling_world_depth_layer",
            "ground-contact Y",
            "explicit kind and",
            "make test-mission-sites",
            "52 fixtures at 960×540",
            "release archive",
        ),
        "mission-site landmark guide",
    )
    for support in SUPPORT_PATHS:
        if f'"{support}"' not in package_source:
            fail(f"release package omits mission-site support: {support}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict)
        else None
    )
    if not isinstance(required, list):
        fail("release provenance has no required archive paths")
    for support in (
        *SUPPORT_PATHS,
        "assets/graphics/atlases/mission-sites-native.png",
    ):
        if support not in required:
            fail(
                f"release provenance omits mission-site support: "
                f"{support}"
            )
    return {
        "missions": 12,
        "sites": 12,
        "parts": 3,
        "cells": 36,
        "renders": 52,
        "support": len(SUPPORT_PATHS),
    }


def capture_names() -> set[str]:
    return {
        *(
            f"mission-site-{mission:02d}-{part}-world"
            for mission in range(12)
            for part in PARTS
        ),
        *(
            f"mission-site-{mission:02d}-encounter"
            for mission in range(12)
        ),
        *(
            f"mission-site-02-instance-{part}-world"
            for part in PARTS
        ),
        "mission-site-02-instance-encounter",
    }


def ppm_size(path: Path) -> tuple[int, int]:
    with path.open("rb") as stream:
        magic = stream.readline()
        dimensions = stream.readline()
        maximum = stream.readline()
    if magic != b"P6\n" or maximum != b"255\n":
        fail(f"mission-site capture format differs: {path.name}")
    try:
        width_text, height_text = dimensions.split()
        return int(width_text), int(height_text)
    except (ValueError, TypeError) as error:
        fail(f"mission-site capture dimensions differ: {error}")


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
    fail("mission-site replay cannot locate packaged graphics")


def run_replay(
    binary: Path, marker: str, asset_root: Path | None = None
) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"mission-site binary does not exist: {binary}")
    environment = asset_environment(executable, asset_root)
    environment.update(
        {
            "USER": f"mission-sites-{marker}",
            "LOGNAME": f"mission-sites-{marker}",
            "HOSTNAME": f"mission-sites-{marker}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-mission-sites-{marker}-"
    ) as directory:
        prefix = Path(directory) / "capture"
        completed = subprocess.run(
            [
                str(executable),
                "--mission-sites-test",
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
            fail("mission-site replay capture inventory differs")
        for capture in expected:
            if capture.stat().st_size <= 32:
                fail("mission-site replay wrote an empty capture")
            if ppm_size(capture) != (960, 540):
                fail("mission-site replay capture size differs")
    if completed.returncode != 0:
        fail(
            "mission-site replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("mission-site replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("mission-site replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("mission-site process replays are not byte-identical")


def verify_generator(root: Path) -> None:
    completed = subprocess.run(
        [
            sys.executable,
            str(root / "tools/generate_native_mission_sites.py"),
            "--check",
        ],
        cwd=root,
        check=False,
        capture_output=True,
        text=True,
        timeout=45,
    )
    expected = (
        "PASS native-mission-sites size=384x384 cells=6x6 "
        "missions=12 parts=3 colors<=16\n"
    )
    if (
        completed.returncode != 0
        or completed.stderr
        or completed.stdout != expected
    ):
        fail("native mission-site generator check differs")


def verify_archive(archive_path: Path) -> None:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        members = archive.getmembers()
        roots = {
            PurePosixPath(member.name).parts[0]
            for member in members
            if PurePosixPath(member.name).parts
        }
        if len(roots) != 1:
            fail("release archive must have one mission-site root")
        prefix = next(iter(roots))
        names = {member.name for member in members}
        required = {
            f"{prefix}/chumrunner",
            f"{prefix}/assets/graphics/manifest.json",
            f"{prefix}/assets/graphics/atlases/mission-sites-native.png",
            *(f"{prefix}/{path}" for path in SUPPORT_PATHS),
        }
        missing = required - names
        if missing:
            fail(f"archive omits mission-site support: {sorted(missing)}")
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-mission-sites-archive-"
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
                    fail("archive has an unsafe mission-site member")
                destination = destination_root.joinpath(*parts)
                if member.isdir():
                    destination.mkdir(parents=True, exist_ok=True)
                    continue
                if not member.isfile():
                    fail("archive has an unsupported member type")
                stream = archive.extractfile(member)
                if stream is None:
                    fail("archive mission-site member cannot be read")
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
            root / "assets/graphics/atlases/mission-sites-native.png"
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
            root / "tools/generate_native_mission_sites.py"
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
            load_json(args.policy, "mission-site landmark policy"),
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
        print(f"FAIL mission-site-landmark-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS mission-site-landmark-policy "
        f"missions={counts['missions']} sites={counts['sites']} "
        f"parts={counts['parts']} cells={counts['cells']} "
        f"renders={counts['renders']} support={counts['support']} "
        f"archive={archive_replays}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
