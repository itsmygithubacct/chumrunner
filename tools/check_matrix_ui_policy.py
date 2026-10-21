#!/usr/bin/env python3
"""Validate the complete Matrix UI, input, and small-window contract."""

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
    "requirement_id",
    "visible_fields",
    "presentation_contract",
    "animation_contract",
    "topology_contract",
    "program_contract",
    "resource_contract",
    "input_contract",
    "native_art_contract",
    "render_contract",
    "native_test",
}
VISIBLE_FIELDS = [
    "topology",
    "current-node",
    "exits",
    "active-programs",
    "ice",
    "trace",
    "resources",
    "objective",
    "action-costs",
]
PRESENTATION = {
    "default_view": "forward-perspective-stage",
    "embodied_persona": True,
    "directional_portals": ["up", "right", "down", "left"],
    "ice_is_embodied_when_active": True,
    "node_architecture_is_type_specific": True,
    "topology_map": "optional-overlay",
    "map_toggle_cost_ap": 0,
    "program_icons_are_role_coded": True,
}
ANIMATION = {
    "ice_families": 5,
    "ice_states": [
        "idle",
        "entrance",
        "attack",
        "block",
        "damage",
        "defeated",
    ],
    "ice_state_cells": 30,
    "persona_states": ["idle", "action", "travel", "hit", "shield"],
    "travel_directions": ["up", "right", "down", "left"],
    "semantic_labels": ["> ROUTE", "! ICE"],
    "reduced_motion_preserves_state": True,
}
TOPOLOGY = {
    "columns": 7,
    "rows": 5,
    "semantic_cues": [
        "persona-chevron",
        "exit-arrow",
        "objective-ring",
        "ice-cross",
        "unmapped-cut-square",
        "embodied-persona",
        "perspective-link-portals",
    ],
    "link_labels": ["U", "R", "D", "L"],
    "current_node_is_color_independent": True,
    "exit_coordinates_are_explicit": True,
}
PROGRAMS = {
    "catalog_programs": 12,
    "baseline_active_programs": 5,
    "hot_load_delta": 1,
    "states": ["active", "stored", "cooldown"],
    "cost_labels": ["MOVE 1AP", "RUN1AP", "LOAD"],
}
RESOURCES = {
    "fields": [
        "action-points",
        "persona",
        "shield",
        "deck-condition",
        "trace-stage",
        "trace-percent",
        "memory",
        "storage",
        "ice-integrity",
        "blocking-state",
    ],
    "objective_includes_required_program": True,
}
INPUT = {
    "keyboard_actions": ["route", "toggle-map", "run"],
    "controller_actions": [
        "route",
        "cycle-command",
        "cycle-program",
        "hot-load",
        "run",
        "toggle-map",
        "disconnect",
    ],
    "keyboard_presses": 4,
    "controller_presses": 21,
    "device_specific_prompts": True,
}
NATIVE_ART = {
    "atlas_id": "matrix-native",
    "path": "assets/graphics/atlases/matrix-native.png",
    "generator": "tools/generate_native_matrix.py",
    "sha256":
        "8558d0894dfb7bfa5f6b5baca088d233aeb36c67d449cd95f957fdd9fea59b84",
    "columns": 8,
    "rows": 7,
    "width": 384,
    "height": 448,
    "cell_width": 48,
    "cell_height": 64,
    "node_cells": 8,
    "ice_state_cells": 30,
    "support_cells": 18,
    "total_cells": 56,
    "max_colors": 16,
    "final_resolution": True,
}
RENDERS = [
    {
        "id": "matrix-small-keyboard",
        "width": 640,
        "height": 400,
        "device": "keyboard",
        "crc32": "e3a82196",
    },
    {
        "id": "matrix-small-controller",
        "width": 640,
        "height": 400,
        "device": "controller",
        "crc32": "065e60ed",
    },
    {
        "id": "matrix-workflow-controller",
        "width": 960,
        "height": 540,
        "device": "controller",
        "crc32": "e3fab37e",
    },
    {
        "id": "matrix-travel",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "224d4f86",
    },
    {
        "id": "matrix-travel-reduced",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "334e6ef4",
    },
    {
        "id": "matrix-ice-idle",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "8d52e7db",
    },
    {
        "id": "matrix-ice-entrance",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "0c32d666",
    },
    {
        "id": "matrix-ice-attack",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "cd67d8ec",
    },
    {
        "id": "matrix-ice-block",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "572046b0",
    },
    {
        "id": "matrix-ice-damage",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "62167b00",
    },
    {
        "id": "matrix-ice-defeated",
        "width": 960,
        "height": 540,
        "device": "keyboard",
        "crc32": "a8cd33b3",
    },
]
NATIVE = {
    "function": "matrix_ui_test",
    "command": "--matrix-ui-test",
    "make_target": "test-matrix-ui",
    "visible_fields": 9,
    "semantic_cues": 7,
    "baseline_active_programs": 5,
    "hot_load_delta": 1,
    "cost_labels": 3,
    "keyboard_presses": 4,
    "controller_presses": 21,
    "unique_viewports": 2,
    "render_fixtures": 11,
    "ice_state_cells": 30,
    "travel_directions": 4,
}
EXPECTED_OUTPUT = (
    "PASS matrix-ui fields=9 cues=7 active=5+1 costs=3 "
    "keyboard=4 controller=21 viewports=2 renders=11 "
    "ice-states=30 travel=4 "
    "hashes="
    + "/".join(render["crc32"] for render in RENDERS)
    + "\n"
)
# Each lock is recorded once, in RENDERS; the header macros and
# the native output must both agree with that record.
HASH_MACROS = dict(
    zip(
        (
            "GAME_EXPECTED_MATRIX_UI_KEYBOARD_CRC",
            "GAME_EXPECTED_MATRIX_UI_CONTROLLER_CRC",
            "GAME_EXPECTED_MATRIX_UI_WORKFLOW_CRC",
            "GAME_EXPECTED_MATRIX_TRAVEL_CRC",
            "GAME_EXPECTED_MATRIX_TRAVEL_REDUCED_CRC",
            "GAME_EXPECTED_MATRIX_ICE_IDLE_CRC",
            "GAME_EXPECTED_MATRIX_ICE_ENTRANCE_CRC",
            "GAME_EXPECTED_MATRIX_ICE_ATTACK_CRC",
            "GAME_EXPECTED_MATRIX_ICE_BLOCK_CRC",
            "GAME_EXPECTED_MATRIX_ICE_DAMAGE_CRC",
            "GAME_EXPECTED_MATRIX_ICE_DEFEATED_CRC",
        ),
        (render["crc32"] for render in RENDERS),
        strict=True,
    )
)
SUPPORT_PATHS = (
    "docs/matrix-ui.md",
    "packaging/matrix-ui-policy.json",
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


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing}")


def run_replay(binary: Path, marker: str) -> None:
    binary = binary.resolve()
    environment = os.environ.copy()
    for candidate in (binary.parent, binary.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate)
            break
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-matrix-ui-{marker}-"
    ) as directory:
        prefix = Path(directory) / "capture"
        completed = subprocess.run(
            [
                str(binary),
                "--matrix-ui-test",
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
                "Matrix UI replay failed: "
                f"exit={completed.returncode} "
                f"stderr={completed.stderr.strip()}"
            )
        if completed.stderr or completed.stdout != EXPECTED_OUTPUT:
            fail("Matrix UI replay output differs")
        expected_captures = {
            prefix.with_suffix(".matrix-small-keyboard.ppm"),
            prefix.with_suffix(".matrix-small-controller.ppm"),
            prefix.with_suffix(".matrix-workflow-controller.ppm"),
            prefix.with_suffix(".matrix-travel.ppm"),
            prefix.with_suffix(".matrix-travel-reduced.ppm"),
            prefix.with_suffix(".matrix-ice-idle.ppm"),
            prefix.with_suffix(".matrix-ice-entrance.ppm"),
            prefix.with_suffix(".matrix-ice-attack.ppm"),
            prefix.with_suffix(".matrix-ice-block.ppm"),
            prefix.with_suffix(".matrix-ice-damage.ppm"),
            prefix.with_suffix(".matrix-ice-defeated.ppm"),
        }
        if not all(path.is_file() and path.stat().st_size > 0
                   for path in expected_captures):
            fail("Matrix UI replay did not write all captures")


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    input_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
    ci_source: str,
    graphics_manifest: object,
    matrix_generator: str,
    matrix_atlas_sha256: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "Matrix UI policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-MATRIX-014":
        fail("requirement_id differs")
    if checked["visible_fields"] != VISIBLE_FIELDS:
        fail("visible field contract differs")
    if exact_object(
        checked["presentation_contract"],
        set(PRESENTATION),
        "presentation contract",
    ) != PRESENTATION:
        fail("presentation contract differs")
    if exact_object(
        checked["animation_contract"],
        set(ANIMATION),
        "animation contract",
    ) != ANIMATION:
        fail("animation contract differs")
    if exact_object(
        checked["topology_contract"], set(TOPOLOGY), "topology contract"
    ) != TOPOLOGY:
        fail("topology contract differs")
    if exact_object(
        checked["program_contract"], set(PROGRAMS), "program contract"
    ) != PROGRAMS:
        fail("program contract differs")
    if exact_object(
        checked["resource_contract"], set(RESOURCES), "resource contract"
    ) != RESOURCES:
        fail("resource contract differs")
    if exact_object(
        checked["input_contract"], set(INPUT), "input contract"
    ) != INPUT:
        fail("input contract differs")
    if exact_object(
        checked["native_art_contract"],
        set(NATIVE_ART),
        "native art contract",
    ) != NATIVE_ART:
        fail("native art contract differs")
    if not isinstance(graphics_manifest, dict):
        fail("graphics manifest must be an object")
    manifest = graphics_manifest
    atlases = manifest["atlases"]
    if not isinstance(atlases, list):
        fail("graphics manifest atlases must be a list")
    matrix_entries = [
        entry for entry in atlases
        if isinstance(entry, dict) and
        entry.get("id") == NATIVE_ART["atlas_id"]
    ]
    if len(matrix_entries) != 1:
        fail("graphics manifest must contain one native Matrix atlas")
    matrix_entry = matrix_entries[0]
    if (
        matrix_entry.get("path") != NATIVE_ART["path"]
        or matrix_entry.get("source") != NATIVE_ART["generator"]
        or matrix_entry.get("sha256") != NATIVE_ART["sha256"]
        or matrix_entry.get("alpha_required") is not True
        or matrix_entry.get("grid") != {
            "columns": NATIVE_ART["columns"],
            "rows": NATIVE_ART["rows"],
            "width": NATIVE_ART["width"],
            "height": NATIVE_ART["height"],
            "cell_width": NATIVE_ART["cell_width"],
            "cell_height": NATIVE_ART["cell_height"],
        }
        or matrix_entry.get("row_labels") != [
            "node-architecture",
            "ice-idle",
            "ice-entrance",
            "ice-attack",
            "ice-block",
            "ice-damage",
            "ice-defeated",
        ]
        or not isinstance(matrix_entry.get("column_labels"), list)
        or len(matrix_entry["column_labels"]) != 8
    ):
        fail("native Matrix manifest entry differs")
    if matrix_atlas_sha256 != NATIVE_ART["sha256"]:
        fail("native Matrix atlas digest differs")
    require_tokens(
        matrix_generator,
        (
            "CELL_WIDTH = 48",
            "CELL_HEIGHT = 64",
            "COLUMNS = 8",
            "ROWS = 7",
            "NODE_DRAWERS = (",
            "ICE_BASE_DRAWERS = (",
            "ICE_STATE_LABELS = (",
            "draw_ice_state(",
            '"--check"',
            "colors<=16",
        ),
        "native Matrix generator",
    )
    render_contract = exact_object(
        checked["render_contract"],
        {"unique_viewports", "renders"},
        "render contract",
    )
    if (
        render_contract["unique_viewports"] != 2
        or render_contract["renders"] != RENDERS
    ):
        fail("Matrix UI render contract differs")
    if exact_object(
        checked["native_test"], set(NATIVE), "native test"
    ) != NATIVE:
        fail("Matrix UI native-test contract differs")

    require_tokens(
        header,
        (
            "#define CHUM_PROGRAM_COUNT 12",
            "#define CHUM_MATRIX_COLUMNS 7",
            "#define CHUM_MATRIX_ROWS 5",
            "bool game_matrix_node_mapped(",
            "game_event game_matrix_program_select(",
            "game_event game_matrix_load_program(",
            "game_event game_matrix_toggle_map(",
            "int matrix_map_visible;",
            "CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL = 7",
            "CHUM_SPECIAL_FEEDBACK_MATRIX_ICE = 8",
            "CHUM_MATRIX_VISUAL_IDLE = 0",
            "CHUM_MATRIX_VISUAL_DEFEATED = 5",
        ),
        "public Matrix UI contract",
    )
    for macro, digest in HASH_MACROS.items():
        token = f"#define {macro} UINT32_C(0x{digest})"
        if token not in header:
            fail(f"Matrix UI hash macro differs: {macro}")

    draw_body = function_body(
        render_source, "void draw_matrix("
    )
    node_body = function_body(
        render_source, "static void draw_matrix_node_shape("
    )
    rail_body = function_body(
        render_source, "void draw_matrix_rail("
    )
    stage_body = function_body(
        render_source, "static void draw_matrix_perspective_stage("
    )
    persona_body = function_body(
        render_source, "static void draw_matrix_persona("
    )
    ice_body = function_body(
        render_source, "static void draw_matrix_ice_actor("
    )
    architecture_body = function_body(
        render_source, "static void draw_matrix_node_architecture("
    )
    overlay_body = function_body(
        render_source, "static void draw_matrix_topology_overlay("
    )
    program_icon_body = function_body(
        render_source, "static void draw_matrix_program_icon("
    )
    require_tokens(
        draw_body,
        (
            "draw_matrix_perspective_stage(",
            "draw_matrix_topology_overlay(",
            "game->matrix_map_visible != 0",
            '"NODE %.9s %d,%d LINKS %s EXIT %d,%d"',
            '"AP%d/%d P%d/%d+%d D%d/%d"',
            '"TRACE %.9s %d%% MOVE 1AP"',
            '">%.8s %.5s R%d CD%d %s"',
            '"RUN1AP LOAD%dAP MEM%d/%d STORE%d/%d"',
            '"OBJ %.8s>%.6s ICE %.6s:%d B%d"',
            "operator->active_program_mask",
        ),
        "complete embodied Matrix renderer",
    )
    require_tokens(
        stage_body,
        (
            "matrix_fill_quad(",
            "draw_matrix_node_architecture(",
            "draw_matrix_ice_actor(",
            "draw_matrix_persona(",
            "draw_matrix_portal_glyph(",
            '"^ U"',
            '"R >"',
            '"v D"',
            '"< L"',
            "game->matrix_blocked != 0",
        ),
        "forward-perspective Matrix stage",
    )
    require_tokens(
        persona_body,
        (
            "matrix_art_cell(art_column, art_row, &actor)",
            "ki_td_soft_rgba_pixel_art(",
            "draw_matrix_program_icon(",
            "game->matrix_shield > 0",
            "CHUM_SPECIAL_FEEDBACK_COOLDOWN",
            "CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL",
            "CHUM_SPECIAL_FEEDBACK_MATRIX_ICE",
            "CHUM_MATRIX_VISUAL_ATTACK",
            "game->cinematic_reduced_motion",
            "start_x[4]",
        ),
        "embodied Matrix persona",
    )
    require_tokens(
        ice_body,
        (
            "matrix_art_cell(column, row, &actor)",
            "ki_td_soft_rgba_pixel_art(",
            "CHUM_ICE_PROBE",
            "CHUM_ICE_BLOCKER",
            "CHUM_ICE_ATTACK",
            "CHUM_ICE_SUPPRESSOR",
            "CHUM_ICE_BLACK",
            "CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL",
            "CHUM_SPECIAL_FEEDBACK_MATRIX_ICE",
            "CHUM_MATRIX_VISUAL_ENTRANCE",
            "CHUM_MATRIX_VISUAL_BLOCK",
            "CHUM_MATRIX_VISUAL_DAMAGE",
            "CHUM_MATRIX_VISUAL_DEFEATED",
        ),
        "embodied Matrix ICE families",
    )
    require_tokens(
        architecture_body,
        (
            "matrix_node_art_column(node)",
            "matrix_art_cell(column, 0, &architecture)",
            "ki_td_soft_rgba_pixel_art(",
        ),
        "native Matrix node architecture",
    )
    require_tokens(
        overlay_body,
        (
            '"TOPOLOGY 7x5 // M CLOSE"',
            "draw_matrix_node_shape(",
            "matrix_node_center_x(",
            "matrix_node_center_y(",
            "game_matrix_node_mapped(game, x, y)",
        ),
        "optional shape-coded topology overlay",
    )
    require_tokens(
        program_icon_body,
        (
            "CHUM_PROGRAM_ATTACK",
            "CHUM_PROGRAM_DEFENSE",
            "CHUM_PROGRAM_MASKING",
            "CHUM_PROGRAM_SENSING",
            "CHUM_PROGRAM_UTILITY",
        ),
        "role-coded Matrix program icons",
    )
    require_tokens(
        node_body,
        (
            "if (!mapped)",
            "case 'E':",
            "case 'O':",
            "case 'I':",
            "case 'X':",
            "if (current)",
        ),
        "shape-coded Matrix topology",
    )
    require_tokens(
        rail_body,
        (
            '"PROGRAMS"',
            '"%.5s C%d"',
            "draw_object_art(",
            "program_art_index(",
            "operator->active_program_mask",
            '"MEM %02d/%02d"',
            '"STORE%02d/%02d"',
            '"VIEW MAP"',
            '"VIEW STAGE"',
        ),
        "complete active-program rail",
    )

    move_body = function_body(
        game_source,
        "game_event move_matrix(game_state *game, int dx, int dy)\n{",
    )
    load_body = function_body(
        game_source, "game_event game_matrix_load_program("
    )
    action_body = function_body(
        game_source, "game_event game_matrix_action("
    )
    toggle_body = function_body(
        game_source, "game_event game_matrix_toggle_map("
    )
    require_tokens(
        move_body,
        (
            "game->matrix_ap--;",
            "matrix_open(game, next_x, next_y)",
            "start_matrix_travel_feedback(game, dx, dy);",
        ),
        "Matrix movement cost",
    )
    spawn_body = function_body(
        game_source, "void matrix_spawn_ice("
    )
    turn_body = function_body(
        game_source, "game_event matrix_turn("
    )
    require_tokens(
        spawn_body,
        (
            "CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL",
            "game->special_feedback.target = game->matrix_ice_id;",
            "CHUM_MATRIX_VISUAL_ENTRANCE",
        ),
        "Matrix ICE entrance animation",
    )
    require_tokens(
        turn_body,
        (
            "start_matrix_ice_feedback(",
            "CHUM_MATRIX_VISUAL_BLOCK",
            "CHUM_MATRIX_VISUAL_ATTACK",
        ),
        "Matrix ICE response animation",
    )
    require_tokens(
        load_body,
        (
            "cost = maximum_int(1, program->load_cost - deck->load_speed);",
            "game->matrix_ap -= cost;",
            "operator->active_program_mask |= bit;",
        ),
        "Matrix hot-load cost",
    )
    require_tokens(
        action_body,
        (
            "game->matrix_ap--;",
            "operator->program_cooldown[(int)program_id] =",
            "program->refresh_cost;",
        ),
        "Matrix execution cost",
    )
    require_tokens(
        toggle_body,
        (
            "game->matrix_map_visible =",
            '"Topology overlay opened;',
            '"Topology overlay closed;',
        ),
        "zero-cost Matrix map toggle",
    )
    if "matrix_ap" in toggle_body:
        fail("Matrix map toggle must not consume action points")

    require_tokens(
        input_source,
        (
            "static const game_input_command MATRIX_COMMANDS[]",
            '"PREVIOUS PROGRAM"',
            '"NEXT PROGRAM"',
            '"LOAD PROGRAM"',
            '"MAP OVERLAY"',
            "bind_axis(map, GAME_INPUT_RIGHT, 0u, 1)",
            "bind_axis(map, GAME_INPUT_RIGHT, 6u, 1)",
            "bind_button(map, GAME_INPUT_CONFIRM, 0u)",
            "bind_button(map, GAME_INPUT_CANCEL, 1u)",
            "bind_button(map, GAME_INPUT_COMMAND_EXECUTE, 2u)",
            "bind_button(map, GAME_INPUT_COMMAND_NEXT, 5u)",
        ),
        "Matrix controller command coverage",
    )

    test_body = function_body(main_source, "int matrix_ui_test(")
    require_tokens(
        test_body,
        (
            '"matrix-small-keyboard"',
            '"matrix-small-controller"',
            '"matrix-workflow-controller"',
            '"matrix-travel"',
            '"matrix-travel-reduced"',
            '"matrix-ice-idle"',
            '"matrix-ice-entrance"',
            '"matrix-ice-attack"',
            '"matrix-ice-block"',
            '"matrix-ice-damage"',
            '"matrix-ice-defeated"',
            "640, 400",
            "960, 540",
            "matrix_ui_prepare_travel(",
            "matrix_ui_prepare_animation(",
            "CHUM_MATRIX_VISUAL_DEFEATED",
            "matrix_ui_keyboard_press(",
            "matrix_ui_controller_right(",
            "matrix_ui_controller_button(",
            "CHUM_PROGRAM_SIPHON",
            '"LOAD PROGRAM"',
            '"MAP OVERLAY"',
            "workflow.matrix_map_visible",
            "controller_presses != 21",
            "PASS matrix-ui fields=9 cues=7 active=5+1 costs=3 ",
            "ice-states=30 travel=4 ",
        ),
        "native Matrix UI replay",
    )
    branch = (
        '    if (argc == 3 && strcmp(argv[1], "--matrix-ui-test") == 0)\n'
        "        return matrix_ui_test(argv[2]);\n"
    )
    if branch not in main_source:
        fail("Matrix UI replay branch is missing")
    if main_source.find(branch) < main_source.find("game_graphics_init()"):
        fail("Matrix UI replay must initialize graphics")
    require_tokens(
        render_source,
        (
            "D-PAD MOVE/SELECT A ACT B BACK LB/RB CMD X %.24s",
            "WASD ROUTE M MAP Q/E SELECT ENTER RUN L LOAD 1/2/3 QUICK ESC OUT",
            '"PAD X CMD"',
            '"KEY M MAP"',
        ),
        "device-specific Matrix prompts",
    )

    require_tokens(
        makefile,
        (
            "MATRIX_UI_POLICY := packaging/matrix-ui-policy.json",
            "MATRIX_UI_CHECKER := tools/check_matrix_ui_policy.py",
            "test-matrix-ui: $(BIN) | build",
            "./$(BIN) --matrix-ui-test build/matrix-ui",
            "--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)",
            "chumrunner-0.66.0.tar.gz",
        ),
        "Matrix UI build and archive integration",
    )
    require_tokens(
        readme,
        (
            "Matrix interface",
            "make test-matrix-ui",
            "active program",
            "MOVE 1AP",
        ),
        "public Matrix UI documentation",
    )
    require_tokens(
        document,
        (
            "forward-perspective stage",
            "optional 7x5 topology overlay",
            "embodied persona",
            "persona chevron",
            "`MOVE 1AP`",
            "lists every active program",
            "640x400",
            "controller",
            "make test-matrix-ui",
        ),
        "Matrix UI acceptance document",
    )
    for support in SUPPORT_PATHS:
        if f'"{support}"' not in package_source:
            fail(f"release package omits Matrix UI support: {support}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict)
        else None
    )
    if not isinstance(required, list):
        fail("release provenance has no required_archive_paths")
    for support in SUPPORT_PATHS:
        if support not in required:
            fail(f"release provenance omits Matrix UI support: {support}")
    require_tokens(
        ci_source,
        (
            "dist/chumrunner-0.66.0.tar.gz",
            "dist/chumrunner-0.66.0.tar.gz.sha256",
        ),
        "CI release artifact",
    )
    return {
        "fields": len(VISIBLE_FIELDS),
        "cues": len(TOPOLOGY["semantic_cues"]),
        "active": int(PROGRAMS["baseline_active_programs"]),
        "hot_load": int(PROGRAMS["hot_load_delta"]),
        "costs": len(PROGRAMS["cost_labels"]),
        "keyboard": int(INPUT["keyboard_presses"]),
        "controller": int(INPUT["controller_presses"]),
        "viewports": int(render_contract["unique_viewports"]),
        "renders": len(RENDERS),
        "art_cells": int(NATIVE_ART["total_cells"]),
        "ice_states": int(ANIMATION["ice_state_cells"]),
        "travel": len(ANIMATION["travel_directions"]),
        "archive_support": len(SUPPORT_PATHS),
    }


def archive_replay(archive_path: Path) -> None:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        members = archive.getmembers()
        roots = {
            PurePosixPath(member.name).parts[0]
            for member in members
            if PurePosixPath(member.name).parts
        }
        if len(roots) != 1:
            fail("release archive must have one root")
        root = next(iter(roots))
        names = {member.name for member in members}
        for support in SUPPORT_PATHS:
            if f"{root}/{support}" not in names:
                fail(f"archive omits Matrix UI support: {support}")
        binary_name = f"{root}/chumrunner"
        if binary_name not in names:
            fail("archive omits executable")
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-matrix-ui-"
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
                    fail("archive has an unsafe Matrix UI replay member")
                destination = destination_root.joinpath(*parts)
                if member.isdir():
                    destination.mkdir(parents=True, exist_ok=True)
                    continue
                if not member.isfile():
                    fail("archive has an unsupported member type")
                stream = archive.extractfile(member)
                if stream is None:
                    fail("archive member cannot be read")
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(stream.read())
                destination.chmod(member.mode & 0o777)
            run_replay(destination_root / binary_name, "archive")


def load_inputs(root: Path) -> dict[str, object]:
    return {
        "header": (root / "src/game.h").read_text(encoding="utf-8"),
        "game_source": read_source(root, "src/game.c"),
        "main_source": read_source(root, "src/main.c"),
        "render_source": read_source(root, "src/render.c"),
        "input_source": (root / "src/input.c").read_text(encoding="utf-8"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "document": (
            root / "docs/matrix-ui.md"
        ).read_text(encoding="utf-8"),
        "package_source": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
        "provenance": json.loads(
            (root / "packaging/release-provenance.json").read_text(
                encoding="utf-8"
            )
        ),
        "ci_source": (
            root / ".github/workflows/ci.yml"
        ).read_text(encoding="utf-8"),
        "graphics_manifest": json.loads(
            (root / "assets/graphics/manifest.json").read_text(
                encoding="utf-8"
            )
        ),
        "matrix_generator": (
            root / "tools/generate_native_matrix.py"
        ).read_text(encoding="utf-8"),
        "matrix_atlas_sha256": hashlib.sha256(
            (root / "assets/graphics/atlases/matrix-native.png").read_bytes()
        ).hexdigest(),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    try:
        result = validate(
            json.loads(args.policy.read_text(encoding="utf-8")),
            **load_inputs(args.project_root.resolve()),
        )
        if args.binary:
            run_replay(args.binary, "source")
        if args.archive:
            archive_replay(args.archive)
    except (
        OSError,
        ValueError,
        json.JSONDecodeError,
        subprocess.SubprocessError,
        tarfile.TarError,
    ) as error:
        print(f"FAIL matrix-ui-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS matrix-ui-policy "
        f"fields={result['fields']} "
        f"cues={result['cues']} "
        f"active={result['active']}+{result['hot_load']} "
        f"costs={result['costs']} "
        f"keyboard={result['keyboard']} "
        f"controller={result['controller']} "
        f"viewports={result['viewports']} "
        f"renders={result['renders']} "
        f"art-cells={result['art_cells']} "
        f"ice-states={result['ice_states']} "
        f"travel={result['travel']} "
        f"archive-support={result['archive_support']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
