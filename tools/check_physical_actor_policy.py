#!/usr/bin/env python3
"""Validate native directional physical-actor art and runtime evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys
import tarfile
import tempfile
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_ids",
    "command",
    "document",
    "cell",
    "atlases",
    "coverage",
    "runtime",
    "captures",
    "acceptance",
}
CELL_KEYS = {
    "width",
    "height",
    "directions",
    "states",
    "palette_colors_maximum",
    "alpha_values",
    "runtime_scale",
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
    "cells",
    "row_labels",
}
COVERAGE_KEYS = {
    "recruitable_runners",
    "principal_contacts",
    "hostile_roles",
    "runner_rows_are_stable_ids",
    "hostile_rows_are_ai_roles",
    "every_cell_nonempty",
    "every_cell_unique",
}
RUNTIME_KEYS = {
    "exploration_row_mapping",
    "encounter_runner_row_mapping",
    "encounter_hostile_row_mapping",
    "exploration_size",
    "encounter_size",
    "same_physical_scale",
    "feet_anchored",
    "direction_follows_movement_or_target",
    "state_follows_authoritative_gameplay",
    "reduced_motion_keeps_direction_and_state",
    "reduced_motion_suppresses_optional_gait",
    "procedural_fallbacks_retained",
}
CAPTURE_KEYS = {"id", "size", "crc32"}
ACCEPTANCE_KEYS = {
    "make_target",
    "generator_target",
    "generator_check",
    "native_render_replay",
    "deterministic_process_pairs",
    "archive_replay",
    "support_files",
}

DIRECTIONS = ["down", "left", "right", "up"]
STATES = [
    "idle",
    "walk-a",
    "walk-b",
    "aim",
    "action",
    "support",
    "hit",
    "reload",
    "down",
]
RUNNER_ROWS = [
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
]
HOSTILE_ROWS = [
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
]
EXPECTED_CELL = {
    "width": 28,
    "height": 32,
    "directions": DIRECTIONS,
    "states": STATES,
    "palette_colors_maximum": 24,
    "alpha_values": [0, 255],
    "runtime_scale": "one-source-pixel-per-logical-pixel",
}
EXPECTED_ATLASES = [
    {
        "id": "actors-native",
        "path": "assets/graphics/atlases/actors-native.png",
        "source": "tools/generate_native_actors.py",
        "sha256": (
            "110f37c1e4096196983def22477469ec9e9a0ca3d099ddceb"
            "fb2937ec23d81a0"
        ),
        "columns": 36,
        "rows": 11,
        "width": 1008,
        "height": 352,
        "cells": 396,
        "row_labels": RUNNER_ROWS,
    },
    {
        "id": "hostiles-native",
        "path": "assets/graphics/atlases/hostiles-native.png",
        "source": "tools/generate_native_actors.py",
        "sha256": (
            "a2c467fb455be210a75cc5f9e54d2e7dfe54f7eeb766a95d1"
            "31af51d36ea45f0"
        ),
        "columns": 36,
        "rows": 12,
        "width": 1008,
        "height": 384,
        "cells": 432,
        "row_labels": HOSTILE_ROWS,
    },
]
EXPECTED_COVERAGE = {
    "recruitable_runners": 10,
    "principal_contacts": 1,
    "hostile_roles": 12,
    "runner_rows_are_stable_ids": True,
    "hostile_rows_are_ai_roles": True,
    "every_cell_nonempty": True,
    "every_cell_unique": True,
}
EXPECTED_RUNTIME = {
    "exploration_row_mapping": "runner-id",
    "encounter_runner_row_mapping": "runner-id",
    "encounter_hostile_row_mapping": "ai-role",
    "exploration_size": [28, 32],
    "encounter_size": [28, 32],
    "same_physical_scale": True,
    "feet_anchored": True,
    "direction_follows_movement_or_target": True,
    "state_follows_authoritative_gameplay": True,
    "reduced_motion_keeps_direction_and_state": True,
    "reduced_motion_suppresses_optional_gait": True,
    "procedural_fallbacks_retained": True,
}
EXPECTED_CAPTURES = [
    {"id": "physical-direction-down", "size": [960, 540],
     "crc32": "9298b767"},
    {"id": "physical-direction-left", "size": [960, 540],
     "crc32": "5aa36ba7"},
    {"id": "physical-direction-right", "size": [960, 540],
     "crc32": "1b692b31"},
    {"id": "physical-direction-up", "size": [960, 540],
     "crc32": "3c0fd8a7"},
    {"id": "physical-runners-a", "size": [960, 540],
     "crc32": "d202f1d8"},
    {"id": "physical-runners-b", "size": [960, 540],
     "crc32": "c2e3a4b5"},
    {"id": "physical-runners-c", "size": [960, 540],
     "crc32": "ee349ff7"},
    {"id": "physical-runners-d", "size": [960, 540],
     "crc32": "830a6d32"},
    {"id": "physical-hostiles-a", "size": [960, 540],
     "crc32": "67280591"},
    {"id": "physical-hostiles-b", "size": [960, 540],
     "crc32": "4505d4c0"},
    {"id": "physical-hostiles-c", "size": [960, 540],
     "crc32": "81586703"},
    {"id": "physical-hostiles-d", "size": [960, 540],
     "crc32": "7fb8957e"},
    {"id": "physical-mara", "size": [960, 540],
     "crc32": "4864d09e"},
]
SUPPORT_PATHS = (
    "docs/physical-actors.md",
    "packaging/physical-actor-policy.json",
    "tools/generate_native_actors.py",
)
EXPECTED_ACCEPTANCE = {
    "make_target": "test-physical-actors",
    "generator_target": "native-actors",
    "generator_check": True,
    "native_render_replay": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "support_files": list(SUPPORT_PATHS),
}
EXPECTED_OUTPUT = (
    "PASS physical-actors runners=10 principal=1 hostiles=12 "
    "directions=4 states=9 renders=13 "
    "down=9298b767 left=5aa36ba7 right=1b692b31 up=3c0fd8a7 "
    "runner-a=d202f1d8 runner-b=c2e3a4b5 runner-c=ee349ff7 "
    "runner-d=830a6d32 hostile-a=67280591 hostile-b=4505d4c0 "
    "hostile-c=81586703 hostile-d=7fb8957e mara=4864d09e\n"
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
    start = source.find(marker)
    if start < 0:
        fail(f"function is missing: {marker}")
    brace = source.find("{", start)
    if brace < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    quote = ""
    escaped = False
    for index in range(brace, len(source)):
        character = source[index]
        if quote:
            if escaped:
                escaped = False
            elif character == "\\":
                escaped = True
            elif character == quote:
                quote = ""
        elif character in {'"', "'"}:
            quote = character
        elif character == "{":
            depth += 1
        elif character == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def validate(
    policy: object,
    *,
    manifest: object,
    atlas_bytes: dict[str, bytes],
    header: str,
    main_source: str,
    render_source: str,
    generator_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "physical actor policy")
    if root["schema_version"] != 1:
        fail("physical actor policy schema must be 1")
    if root["requirement_ids"] != [
        "CR-PRESENT-006",
        "CR-PRESENT-007",
        "CR-FEEL-003",
    ]:
        fail("physical actor requirement IDs differ")
    if root["command"] != "--physical-actors-test build/physical-actors":
        fail("physical actor command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("physical actor document differs")

    cell = exact_object(root["cell"], CELL_KEYS, "physical actor cell")
    if cell != EXPECTED_CELL:
        fail("physical actor direction/state contract differs")
    coverage = exact_object(
        root["coverage"], COVERAGE_KEYS, "physical actor coverage"
    )
    if coverage != EXPECTED_COVERAGE:
        fail("physical actor coverage contract differs")
    runtime = exact_object(
        root["runtime"], RUNTIME_KEYS, "physical actor runtime"
    )
    if runtime != EXPECTED_RUNTIME:
        fail("physical actor runtime contract differs")
    acceptance = exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "physical actor acceptance"
    )
    if acceptance != EXPECTED_ACCEPTANCE:
        fail("physical actor acceptance contract differs")

    atlases = root["atlases"]
    if not isinstance(atlases, list) or len(atlases) != 2:
        fail("physical actor atlas contract differs")
    checked_atlases = [
        exact_object(item, ATLAS_KEYS, "physical actor atlas")
        for item in atlases
    ]
    if checked_atlases != EXPECTED_ATLASES:
        fail("physical actor atlas contract differs")

    captures = root["captures"]
    if not isinstance(captures, list) or len(captures) != 13:
        fail("physical actor capture contract differs")
    checked_captures = [
        exact_object(item, CAPTURE_KEYS, "physical actor capture")
        for item in captures
    ]
    if checked_captures != EXPECTED_CAPTURES:
        fail("physical actor capture contract differs")

    if not isinstance(manifest, dict):
        fail("graphics manifest must be an object")
    manifest_atlases = manifest.get("atlases")
    if not isinstance(manifest_atlases, list):
        fail("graphics manifest has no atlases")
    by_id = {
        item.get("id"): item
        for item in manifest_atlases
        if isinstance(item, dict)
    }
    columns = [
        f"{direction}-{state}"
        for direction in DIRECTIONS
        for state in STATES
    ]
    for expected in EXPECTED_ATLASES:
        item = by_id.get(expected["id"])
        if not isinstance(item, dict):
            fail(f"graphics manifest omits {expected['id']}")
        expected_grid = {
            "columns": expected["columns"],
            "rows": expected["rows"],
            "width": expected["width"],
            "height": expected["height"],
            "cell_width": 28,
            "cell_height": 32,
        }
        if (
            item.get("path") != expected["path"]
            or item.get("source") != expected["source"]
            or item.get("sha256") != expected["sha256"]
            or item.get("grid") != expected_grid
            or item.get("row_labels") != expected["row_labels"]
            or item.get("column_labels") != columns
            or item.get("alpha_required") is not True
        ):
            fail(f"graphics manifest {expected['id']} contract differs")
        data = atlas_bytes.get(expected["path"])
        if data is None:
            fail(f"native atlas bytes are missing: {expected['path']}")
        if hashlib.sha256(data).hexdigest() != expected["sha256"]:
            fail(f"native atlas digest differs: {expected['id']}")

    require_tokens(
        generator_source,
        (
            "CELL_WIDTH = 28",
            "CELL_HEIGHT = 32",
            'DIRECTION_LABELS = ("down", "left", "right", "up")',
            '"walk-a",',
            '"walk-b",',
            '"aim",',
            '"action",',
            '"support",',
            '"hit",',
            '"reload",',
            '"mara-velle",',
            '"matrix-linked",',
            "RUNNER_ROWS = len(RUNNER_LABELS)",
            "HOSTILE_ROWS = len(HOSTILE_LABELS)",
            "def render_runners() -> bytes:",
            "def render_hostiles() -> bytes:",
            "for direction in range(len(DIRECTION_LABELS)):",
            "for state in range(len(STATE_LABELS)):",
            '"--check"',
            '"colors<=16"',
        ),
        "native actor generator",
    )
    require_tokens(
        render_source,
        (
            "#define WORLD_ACTOR_WIDTH 28",
            "#define WORLD_ACTOR_HEIGHT 32",
            "#define PHYSICAL_ACTOR_DIRECTIONS 4",
            "#define PHYSICAL_ACTOR_STATES 9",
            "#define PHYSICAL_RUNNER_ROWS 11",
            "#define PHYSICAL_HOSTILE_ROWS CHUM_ENEMY_ROLE_COUNT",
            "#define PHYSICAL_ACTOR_CELL_WIDTH 28u",
            "#define PHYSICAL_ACTOR_CELL_HEIGHT 32u",
            "PHYSICAL_ACTOR_IDLE = 0",
            "PHYSICAL_ACTOR_WALK_A = 1",
            "PHYSICAL_ACTOR_WALK_B = 2",
            "PHYSICAL_ACTOR_AIM = 3",
            "PHYSICAL_ACTOR_ACTION = 4",
            "PHYSICAL_ACTOR_SUPPORT = 5",
            "PHYSICAL_ACTOR_HIT = 6",
            "PHYSICAL_ACTOR_RELOAD = 7",
            "PHYSICAL_ACTOR_DOWN = 8",
        ),
        "native actor runtime constants",
    )
    cell_body = function_body(
        render_source, "static bool physical_actor_cell("
    )
    require_tokens(
        cell_body,
        (
            "column = (int)direction * PHYSICAL_ACTOR_STATES + (int)state;",
            "kilix_asset_atlas_cell(",
            "(uint32_t)column",
            "(uint32_t)row",
        ),
        "native actor cell selection",
    )
    graphics_body = function_body(
        render_source, "bool game_graphics_init(void)"
    )
    require_tokens(
        graphics_body,
        (
            '"hostiles-native"',
            '"actors-native"',
            "PHYSICAL_ACTOR_COLUMNS",
            "PHYSICAL_HOSTILE_ROWS",
            "PHYSICAL_RUNNER_ROWS",
            "PHYSICAL_ACTOR_CELL_WIDTH",
            "PHYSICAL_ACTOR_CELL_HEIGHT",
        ),
        "native actor graphics loading",
    )
    walk_body = function_body(
        render_source, "physical_actor_state physical_walk_state("
    )
    require_tokens(
        walk_body,
        (
            "game->cinematic_reduced_motion",
            "PHYSICAL_ACTOR_IDLE",
            "PHYSICAL_ACTOR_WALK_B : PHYSICAL_ACTOR_WALK_A",
        ),
        "native actor reduced-motion gait",
    )
    world_body = function_body(
        render_source, "static bool crew_world_cell("
    )
    require_tokens(
        world_body,
        (
            "runner_id = crew_runner_identity(game, crew_index);",
            "runner_id, game->player_facing",
            "physical_walk_state(game, moving)",
        ),
        "native exploration actor mapping",
    )
    contact_body = function_body(
        render_source, "static void draw_contact_actor("
    )
    require_tokens(
        contact_body,
        (
            "if (identity == 0)",
            "CHUM_RECRUITABLE_RUNNER_COUNT",
            "GAME_PLAYER_DOWN, PHYSICAL_ACTOR_IDLE",
            "WORLD_ACTOR_WIDTH, WORLD_ACTOR_HEIGHT",
        ),
        "native principal contact mapping",
    )
    crew_direction = function_body(
        render_source, "static game_player_facing encounter_crew_direction("
    )
    require_tokens(
        crew_direction,
        (
            "game->player_facing",
            "game->standard_attack_target",
            "game->standard_aim_target",
            "game->special_feedback.target",
            "game->enemy_attack_actor",
            "physical_direction_from_delta(",
        ),
        "encounter runner direction mapping",
    )
    enemy_direction = function_body(
        render_source, "static game_player_facing encounter_enemy_direction("
    )
    require_tokens(
        enemy_direction,
        (
            "game->encounter_enemy_offset_x[enemy_index]",
            "game->enemy_attack_target",
            "game->special_feedback.target",
            "physical_direction_from_delta(",
        ),
        "encounter hostile direction mapping",
    )
    for marker, label in (
        (
            "static physical_actor_state encounter_crew_state(",
            "encounter runner state mapping",
        ),
        (
            "static physical_actor_state encounter_enemy_state(",
            "encounter hostile state mapping",
        ),
    ):
        body = function_body(render_source, marker)
        require_tokens(
            body,
            (
                "PHYSICAL_ACTOR_DOWN",
                "PHYSICAL_ACTOR_HIT",
                "PHYSICAL_ACTOR_RELOAD",
                "PHYSICAL_ACTOR_SUPPORT",
                "PHYSICAL_ACTOR_ACTION",
                "PHYSICAL_ACTOR_AIM",
                "physical_walk_state(game, moving)",
            ),
            label,
        )
    tactical_body = function_body(
        render_source, "void draw_tactical("
    )
    require_tokens(
        tactical_body,
        ("draw_tactical_world_depth_layer(",),
        "same-scale tactical actor mapping",
    )
    depth_body = function_body(
        render_source, "static void draw_tactical_world_depth_layer("
    )
    require_tokens(
        depth_body,
        (
            "draw_tactical_crew_actor(",
            "draw_tactical_enemy_actor(",
        ),
        "same-scale tactical actor mapping",
    )
    tactical_crew_body = function_body(
        render_source, "static void draw_tactical_crew_actor("
    )
    require_tokens(
        tactical_crew_body,
        (
            "runner_id = crew_runner_identity(game, index);",
            "encounter_crew_direction(game, index)",
            "encounter_crew_state(game, index, down, hurt)",
            "WORLD_ACTOR_WIDTH, WORLD_ACTOR_HEIGHT",
        ),
        "same-scale tactical actor mapping",
    )
    tactical_enemy_body = function_body(
        render_source, "static void draw_tactical_enemy_actor("
    )
    require_tokens(
        tactical_enemy_body,
        (
            "visual_row = archetype ? (int)archetype->ai : 0;",
            "hostile_cell(",
            "encounter_enemy_direction(game, index)",
            "encounter_enemy_state(",
            "WORLD_ACTOR_WIDTH, WORLD_ACTOR_HEIGHT",
        ),
        "same-scale tactical actor mapping",
    )

    macro_tokens = (
        ("ACTOR_DIRECTION_DOWN", "9298b767"),
        ("ACTOR_DIRECTION_LEFT", "5aa36ba7"),
        ("ACTOR_DIRECTION_RIGHT", "1b692b31"),
        ("ACTOR_DIRECTION_UP", "3c0fd8a7"),
        ("RUNNER_CATALOG_A", "d202f1d8"),
        ("RUNNER_CATALOG_B", "c2e3a4b5"),
        ("RUNNER_CATALOG_C", "ee349ff7"),
        ("RUNNER_CATALOG_D", "830a6d32"),
        ("HOSTILE_CATALOG_A", "67280591"),
        ("HOSTILE_CATALOG_B", "4505d4c0"),
        ("HOSTILE_CATALOG_C", "81586703"),
        ("HOSTILE_CATALOG_D", "7fb8957e"),
        ("MARA_ACTOR", "4864d09e"),
    )
    require_tokens(
        header,
        tuple(
            f"#define GAME_EXPECTED_{name}_CRC UINT32_C(0x{crc})"
            for name, crc in macro_tokens
        ),
        "physical actor capture constants",
    )
    test_body = function_body(
        main_source, "int physical_actor_test("
    )
    require_tokens(
        test_body,
        tuple(f'"{capture["id"]}"' for capture in EXPECTED_CAPTURES)
        + (
            "static const int runner_groups[4][CHUM_CREW_COUNT]",
            "{0, 1, 2}",
            "{3, 4, 5}",
            "{6, 7, 8}",
            "{9, 3, 7}",
            "hostile_archetypes[CHUM_ENEMY_ROLE_COUNT]",
            "0, 1, 2, 3, 4, 5, 18, 21, 24, 27, 30, 33",
            "game.area_id = 8;",
            "for (fixture = 0; fixture < 13; ++fixture)",
            "PASS physical-actors runners=10 principal=1 hostiles=12",
            "directions=4 states=9 renders=13",
        ),
        "native physical actor replay",
    )
    branch = (
        '    if (argc == 3 && strcmp(argv[1], "--physical-actors-test") == 0)\n'
        "        return physical_actor_test(argv[2]);\n"
    )
    if branch not in main_source:
        fail("physical actor replay branch is missing")
    if main_source.find(branch) < main_source.find("game_graphics_init()"):
        fail("physical actor replay must initialize graphics")

    require_tokens(
        makefile,
        (
            "PHYSICAL_ACTOR_POLICY := packaging/physical-actor-policy.json",
            "PHYSICAL_ACTOR_CHECKER := tools/check_physical_actor_policy.py",
            "NATIVE_ACTOR_GENERATOR := tools/generate_native_actors.py",
            "test-physical-actors: $(BIN) | build",
            "./$(BIN) --physical-actors-test build/physical-actors",
            "physical-actor-policy:",
            "native-actors:",
            "$(NATIVE_ACTOR_GENERATOR) --check",
            "--archive $(DIST_ARCHIVE)",
        ),
        "physical actor build wiring",
    )
    require_tokens(
        readme,
        (
            "`docs/physical-actors.md`",
            "`packaging/physical-actor-policy.json`",
            "`make test-physical-actors`",
            "`./chumrunner --physical-actors-test build/physical-actors`",
        ),
        "physical actor public documentation",
    )
    require_tokens(
        document,
        (
            "# Native Physical Actors",
            "28×32",
            "all ten recruitable runners plus Mara Velle",
            "twelve behavior roles",
            "four directions",
            "nine gameplay",
            "396 runner/contact cells",
            "432 hostile cells",
            "make test-physical-actors",
            "./chumrunner --physical-actors-test build/physical-actors",
            "packaged game and packaged graphics",
        ),
        "physical actor guide",
    )
    for support in SUPPORT_PATHS:
        if f'"{support}"' not in package_source:
            fail(f"release package omits physical actor support: {support}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict)
        else None
    )
    if not isinstance(required, list):
        fail("release provenance has no required_archive_paths")
    for support in SUPPORT_PATHS:
        if support not in required:
            fail(f"release provenance omits physical actor support: {support}")
    records = (
        provenance.get("provenance_records")
        if isinstance(provenance, dict)
        else None
    )
    graphics_record = next(
        (
            item
            for item in records
            if isinstance(item, dict)
            and item.get("path") == "assets/graphics/manifest.json"
        ),
        None,
    ) if isinstance(records, list) else None
    if not isinstance(graphics_record, dict):
        fail("release provenance omits graphics manifest")
    if {
        "assets/graphics/atlases/actors-native.png",
        "assets/graphics/atlases/hostiles-native.png",
    } - set(required):
        fail("release provenance omits native actor atlases")

    return {
        "runner_cells": EXPECTED_ATLASES[0]["cells"],
        "hostile_cells": EXPECTED_ATLASES[1]["cells"],
        "directions": len(DIRECTIONS),
        "states": len(STATES),
        "renders": len(EXPECTED_CAPTURES),
        "support": len(SUPPORT_PATHS),
    }


def asset_environment(binary: Path) -> dict[str, str]:
    environment = os.environ.copy()
    for candidate in (binary.parent, binary.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate)
            return environment
    fail("physical actor replay cannot locate packaged graphics")


def run_replay(binary: Path, marker: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"physical actor binary does not exist: {binary}")
    environment = asset_environment(executable)
    environment.update(
        {
            "USER": f"actors-{marker}",
            "LOGNAME": f"actors-{marker}",
            "HOSTNAME": f"actors-{marker}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-physical-actors-{marker}-"
    ) as directory:
        prefix = Path(directory) / "capture"
        completed = subprocess.run(
            [
                str(executable),
                "--physical-actors-test",
                str(prefix),
            ],
            cwd=executable.parent,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=45,
        )
        captures = {
            prefix.with_suffix(f".{item['id']}.ppm")
            for item in EXPECTED_CAPTURES
        }
        actual = set(Path(directory).glob("capture.*.ppm"))
        if actual != captures:
            fail("physical actor replay capture inventory differs")
        if any(path.stat().st_size <= 32 for path in captures):
            fail("physical actor replay wrote an empty capture")
    if completed.returncode != 0:
        fail(
            "physical actor replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("physical actor replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("physical actor replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("physical actor process replays are not byte-identical")


def verify_generator(root: Path) -> None:
    completed = subprocess.run(
        [
            sys.executable,
            str(root / "tools/generate_native_actors.py"),
            "--check",
        ],
        cwd=root,
        check=False,
        capture_output=True,
        text=True,
        timeout=45,
    )
    expected = (
        "PASS native-actors cell=28x32 directions=4 states=9 "
        "runners=11 hostiles=12 colors<=16\n"
    )
    if (
        completed.returncode != 0
        or completed.stderr
        or completed.stdout != expected
    ):
        fail("native actor generator check differs")


def verify_archive(archive_path: Path) -> None:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        members = archive.getmembers()
        roots = {
            PurePosixPath(member.name).parts[0]
            for member in members
            if PurePosixPath(member.name).parts
        }
        if len(roots) != 1:
            fail("release archive must have one physical actor root")
        prefix = next(iter(roots))
        names = {member.name for member in members}
        required = {
            f"{prefix}/chumrunner",
            f"{prefix}/assets/graphics/manifest.json",
            f"{prefix}/assets/graphics/atlases/actors-native.png",
            f"{prefix}/assets/graphics/atlases/hostiles-native.png",
            *(f"{prefix}/{path}" for path in SUPPORT_PATHS),
        }
        missing = required - names
        if missing:
            fail(f"archive omits physical actor support: {sorted(missing)}")
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-physical-actors-archive-"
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
                    fail("archive has an unsafe physical actor member")
                destination = destination_root.joinpath(*parts)
                if member.isdir():
                    destination.mkdir(parents=True, exist_ok=True)
                    continue
                if not member.isfile():
                    fail("archive has an unsupported member type")
                stream = archive.extractfile(member)
                if stream is None:
                    fail("archive physical actor member cannot be read")
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(stream.read())
                destination.chmod(member.mode & 0o777)
            run_replay(
                destination_root / prefix / "chumrunner", "archive"
            )


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        fail(f"cannot read {label}: {error}")


def load_inputs(root: Path) -> dict[str, object]:
    manifest = load_json(
        root / "assets/graphics/manifest.json", "graphics manifest"
    )
    atlas_bytes = {
        expected["path"]: (root / expected["path"]).read_bytes()
        for expected in EXPECTED_ATLASES
    }
    return {
        "manifest": manifest,
        "atlas_bytes": atlas_bytes,
        "header": (root / "src/game.h").read_text(encoding="utf-8"),
        "main_source": read_source(root, "src/main.c"),
        "render_source": read_source(root, "src/render.c"),
        "generator_source": (
            root / "tools/generate_native_actors.py"
        ).read_text(encoding="utf-8"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "document": (root / SUPPORT_PATHS[0]).read_text(encoding="utf-8"),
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
            load_json(args.policy, "physical actor policy"),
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
        print(f"FAIL physical-actor-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS physical-actor-policy "
        f"runner-cells={counts['runner_cells']} "
        f"hostile-cells={counts['hostile_cells']} "
        f"directions={counts['directions']} states={counts['states']} "
        f"renders={counts['renders']} support={counts['support']} "
        f"archive={archive_replays}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
