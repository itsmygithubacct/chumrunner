#!/usr/bin/env python3
"""Validate the measured world scroll extent and camera route."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path, PurePosixPath
import re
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
    "command",
    "document",
    "extent",
    "camera",
    "route",
    "measured",
    "native_test",
    "acceptance",
}
EXTENT_KEYS = {
    "header",
    "renderer",
    "authoring",
    "world_columns",
    "world_rows",
    "tile_size",
    "world_width",
    "world_height",
    "view_width",
    "view_height",
    "minimum_viewports",
    "extent_x_centi",
    "extent_y_centi",
}
CAMERA_KEYS = {
    "origin",
    "consumer",
    "accessor",
    "sample_type",
    "focus_x",
    "focus_y",
    "clamped_before_floor",
    "floor_call",
    "clamp_x",
    "clamp_y",
}
ROUTE_KEYS = {
    "function",
    "walk",
    "diagonal_walk",
    "held_movement",
    "area_id",
    "stops",
    "stop_names",
    "diagonal_updates",
    "walk_update_ceiling",
}
MEASURED_KEYS = {
    "camera_min_x",
    "camera_max_x",
    "camera_min_y",
    "camera_max_y",
    "travel_x",
    "travel_y",
    "travel_x_centi",
    "travel_y_centi",
    "integer_samples",
    "clamped_samples",
    "subcell_samples",
    "east_clamp_reached",
    "south_clamp_reached",
}
NATIVE_KEYS = {
    "function",
    "entry",
    "report",
    "runs_before_graphics_init",
    "deterministic_process_pairs",
    "asset_root_independent",
}
ACCEPTANCE_KEYS = {
    "make_target",
    "policy_target",
    "archive_replay",
    "support_files",
}

REQUIREMENT_ID = "CR-PRESENT-002"
COMMAND = "--world-scroll-test"
COLUMNS_MACRO = "GAME_WORLD_COLUMNS"
ROWS_MACRO = "GAME_WORLD_ROWS"
TILE_MACRO = "WORLD_TILE_SIZE"
VIEW_WIDTH_MACRO = "WORLD_VIEW_WIDTH"
VIEW_HEIGHT_MACRO = "WORLD_VIEW_HEIGHT"
STOP_NAMES = ["west", "north", "east", "south", "centre"]
EXPECTED_EXTENT = {
    "header": "src/game.h",
    "renderer": "src/render.c",
    "authoring": "tools/compile_game_content.py",
    "world_columns": 20,
    "world_rows": 16,
    "tile_size": 32,
    "world_width": 640,
    "world_height": 512,
    "view_width": 258,
    "view_height": 224,
    "minimum_viewports": 2,
    "extent_x_centi": 248,
    "extent_y_centi": 228,
}
EXPECTED_CAMERA = {
    "origin": "scrolling_world_camera",
    "consumer": "configure_scrolling_world_view",
    "accessor": "game_world_camera_sample",
    "sample_type": "game_world_camera",
    "focus_x": "game_player_world_position_x",
    "focus_y": "game_player_world_position_y",
    "clamped_before_floor": True,
    "floor_call": "floorf",
    "clamp_x": 382,
    "clamp_y": 288,
}
EXPECTED_ROUTE = {
    "function": "world_scroll_selftest",
    "walk": "world_scroll_walk",
    "diagonal_walk": "world_scroll_walk_diagonal",
    "held_movement": "game_set_movement_input",
    "area_id": 0,
    "stops": 5,
    "stop_names": STOP_NAMES,
    "diagonal_updates": 3,
    "walk_update_ceiling": 512,
}
EXPECTED_MEASURED = {
    "camera_min_x": 0,
    "camera_max_x": 382,
    "camera_min_y": 0,
    "camera_max_y": 228,
    "travel_x": 382,
    "travel_y": 228,
    "travel_x_centi": 148,
    "travel_y_centi": 101,
    "integer_samples": 5,
    "clamped_samples": 5,
    "subcell_samples": 1,
    "east_clamp_reached": True,
    "south_clamp_reached": False,
}
EXPECTED_NATIVE = {
    "function": "world_scroll_selftest",
    "entry": "world_scroll_test",
    "report": "world_scroll_report",
    "runs_before_graphics_init": True,
    "deterministic_process_pairs": 2,
    "asset_root_independent": True,
}
SUPPORT_PATHS = (
    "docs/world-scroll.md",
    "packaging/world-scroll-policy.json",
)
EXPECTED_ACCEPTANCE = {
    "make_target": "test-world-scroll",
    "policy_target": "world-scroll-policy",
    "archive_replay": True,
    "support_files": list(SUPPORT_PATHS),
}
EXPECTED_OUTPUT = (
    "PASS world-scroll world=640x512 view=258x224 extent=2.48x2.28 "
    "clamp=382x288 stops=5 camera-x=0..382 camera-y=0..228 "
    "travel=382x228 views=1.48x1.01 integer=5 clamped=5 subcell=1\n"
)
BOGUS_ASSET_DIRECTORY = "no-such-asset-root"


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


def integer_macro(source: str, macro: str) -> int:
    match = re.search(rf"#define {re.escape(macro)} (\d+)\b", source)
    if not match:
        fail(f"macro is missing: {macro}")
    return int(match.group(1))


def live_call_sites(source: str, name: str, body: str) -> int:
    """Count calls to name outside its own definition.

    A definition that computes the camera proves nothing if no frame ever
    calls it, so every camera function must have a call site somewhere
    other than its own body.
    """
    outside = source.replace(body, "", 1)
    calls = [
        match for match in
        re.finditer(rf"(?<![A-Za-z0-9_]){re.escape(name)}\s*\(", outside)
        if "static" not in outside[
            max(0, match.start() - 40):match.start()
        ]
    ]
    if f"if (0) {name}" in source:
        fail(f"camera call is disabled: {name}")
    return len(calls)


def validate(
    policy: object,
    *,
    game_header: str,
    main_source: str,
    render_source: str,
    authoring_source: str,
    makefile: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "world scroll policy")
    if root["schema_version"] != 1:
        fail("world scroll schema must be 1")
    if root["requirement_id"] != REQUIREMENT_ID:
        fail("world scroll requirement ID differs")
    if root["command"] != COMMAND:
        fail("world scroll command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("world scroll document differs")
    if exact_object(
        root["extent"], EXTENT_KEYS, "world scroll extent"
    ) != EXPECTED_EXTENT:
        fail("world scroll extent contract differs")
    if exact_object(
        root["camera"], CAMERA_KEYS, "world scroll camera"
    ) != EXPECTED_CAMERA:
        fail("world scroll camera contract differs")
    if exact_object(
        root["route"], ROUTE_KEYS, "world scroll route"
    ) != EXPECTED_ROUTE:
        fail("world scroll route contract differs")
    if exact_object(
        root["measured"], MEASURED_KEYS, "world scroll measurement"
    ) != EXPECTED_MEASURED:
        fail("world scroll measurement contract differs")
    if exact_object(
        root["native_test"], NATIVE_KEYS, "world scroll native test"
    ) != EXPECTED_NATIVE:
        fail("world scroll native-test contract differs")
    if exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "world scroll acceptance"
    ) != EXPECTED_ACCEPTANCE:
        fail("world scroll acceptance contract differs")

    # Re-derive the geometry from the sources rather than trusting the
    # policy: the requirement is about the shipped world, not the ledger.
    columns = integer_macro(game_header, COLUMNS_MACRO)
    rows = integer_macro(game_header, ROWS_MACRO)
    tile = integer_macro(render_source, TILE_MACRO)
    view_width = integer_macro(render_source, VIEW_WIDTH_MACRO)
    view_height = integer_macro(render_source, VIEW_HEIGHT_MACRO)
    if columns != EXPECTED_EXTENT["world_columns"]:
        fail(f"{COLUMNS_MACRO} differs: header={columns}")
    if rows != EXPECTED_EXTENT["world_rows"]:
        fail(f"{ROWS_MACRO} differs: header={rows}")
    if tile != EXPECTED_EXTENT["tile_size"]:
        fail(f"{TILE_MACRO} differs: renderer={tile}")
    if view_width != EXPECTED_EXTENT["view_width"]:
        fail(f"{VIEW_WIDTH_MACRO} differs: renderer={view_width}")
    if view_height != EXPECTED_EXTENT["view_height"]:
        fail(f"{VIEW_HEIGHT_MACRO} differs: renderer={view_height}")
    world_width = columns * tile
    world_height = rows * tile
    if (
        world_width != EXPECTED_EXTENT["world_width"]
        or world_height != EXPECTED_EXTENT["world_height"]
    ):
        fail(
            "world scroll geometry differs: "
            f"derived={world_width}x{world_height}"
        )
    minimum = int(EXPECTED_EXTENT["minimum_viewports"])
    if (
        world_width <= minimum * view_width
        or world_height <= minimum * view_height
    ):
        fail(
            "world does not exceed "
            f"{minimum} viewports on both axes: "
            f"{world_width}x{world_height} against "
            f"{view_width}x{view_height}"
        )
    if (
        world_width * 100 // view_width != EXPECTED_EXTENT["extent_x_centi"]
        or world_height * 100 // view_height
        != EXPECTED_EXTENT["extent_y_centi"]
    ):
        fail("world scroll extent ratio differs from the derived geometry")
    if (
        world_width - view_width != EXPECTED_CAMERA["clamp_x"]
        or world_height - view_height != EXPECTED_CAMERA["clamp_y"]
    ):
        fail("camera clamp differs from the derived geometry")
    measured = EXPECTED_MEASURED
    if (
        measured["travel_x"] != measured["camera_max_x"]
        - measured["camera_min_x"]
        or measured["travel_y"] != measured["camera_max_y"]
        - measured["camera_min_y"]
    ):
        fail("measured camera travel is not the measured camera range")
    if (
        measured["travel_x"] <= view_width
        or measured["travel_y"] <= view_height
    ):
        fail("measured camera travel does not exceed one viewport")
    if (
        measured["travel_x"] * 100 // view_width
        != measured["travel_x_centi"]
        or measured["travel_y"] * 100 // view_height
        != measured["travel_y_centi"]
    ):
        fail("measured camera travel ratio differs")
    if measured["camera_max_x"] != EXPECTED_CAMERA["clamp_x"]:
        fail("measured camera never reached the east clamp")
    if measured["camera_max_y"] > EXPECTED_CAMERA["clamp_y"]:
        fail("measured camera escaped the south clamp")
    if bool(measured["south_clamp_reached"]) != (
        measured["camera_max_y"] == EXPECTED_CAMERA["clamp_y"]
    ):
        fail("south clamp disclosure disagrees with the measurement")
    if measured["subcell_samples"] < 1:
        fail("route never sampled a subcell camera position")
    if measured["integer_samples"] != EXPECTED_ROUTE["stops"] or (
        measured["clamped_samples"] != EXPECTED_ROUTE["stops"]
    ):
        fail("route did not clamp and floor every recorded stop")

    # The camera route walks one area, so the "every major area" half
    # of the requirement is carried by the authoring compiler that
    # refuses to build any area with different dimensions.
    require_tokens(
        authoring_source,
        (
            f"WORLD_W = {columns}\n",
            f"WORLD_H = {rows}\n",
            'check_rows(area.get("map"), WORLD_H, WORLD_W,',
        ),
        "authored area geometry",
    )
    require_tokens(
        game_header,
        (
            "typedef struct game_world_camera {",
            "float origin_x;",
            "float origin_y;",
            "float clamped_x;",
            "float clamped_y;",
            "} game_world_camera;",
            "bool game_world_camera_sample(",
        ),
        "camera sample contract",
    )

    origin_body = function_body(
        render_source,
        f"void {EXPECTED_CAMERA['origin']}(",
    )
    require_tokens(
        origin_body,
        (
            f"{EXPECTED_CAMERA['focus_x']}(game)",
            f"{EXPECTED_CAMERA['focus_y']}(game)",
            f"(float)({COLUMNS_MACRO} * {TILE_MACRO})",
            f"(float)({ROWS_MACRO} * {TILE_MACRO})",
            f"float max_x = world_width - (float){VIEW_WIDTH_MACRO};",
            f"float max_y = world_height - (float){VIEW_HEIGHT_MACRO};",
            "if (max_x < 0.0f) max_x = 0.0f;",
            "if (max_y < 0.0f) max_y = 0.0f;",
            "if (camera_x < 0.0f) camera_x = 0.0f;",
            "if (camera_y < 0.0f) camera_y = 0.0f;",
            "if (camera_x > max_x) camera_x = max_x;",
            "if (camera_y > max_y) camera_y = max_y;",
            "camera->clamped_x = camera_x;",
            "camera->clamped_y = camera_y;",
            f"camera_x = {EXPECTED_CAMERA['floor_call']}(camera_x);",
            f"camera_y = {EXPECTED_CAMERA['floor_call']}(camera_y);",
            "camera->origin_x = camera_x;",
            "camera->origin_y = camera_y;",
            "camera->max_x = (int)max_x;",
            "camera->max_y = (int)max_y;",
        ),
        "clamped integer camera",
    )
    # Order matters: a floor applied before the clamp would round a
    # camera the clamp then overwrites, and a clamp captured after the
    # floor would hide a fractional camera from the instrument.
    floor_offset = origin_body.find(
        f"camera_x = {EXPECTED_CAMERA['floor_call']}(camera_x);"
    )
    for token in (
        "if (camera_x < 0.0f) camera_x = 0.0f;",
        "if (camera_x > max_x) camera_x = max_x;",
        "if (camera_y > max_y) camera_y = max_y;",
        "camera->clamped_x = camera_x;",
        "camera->clamped_y = camera_y;",
    ):
        if origin_body.find(token) > floor_offset:
            fail(f"camera clamp must run before the floor: {token}")
    if origin_body.find("camera->origin_x = camera_x;") < floor_offset:
        fail("camera origin must be published after the floor")

    consumer_body = function_body(
        render_source,
        f"void {EXPECTED_CAMERA['consumer']}(",
    )
    require_tokens(
        consumer_body,
        (
            f"{EXPECTED_CAMERA['origin']}(game, &camera);",
            "camera.origin_x * view->scale",
            "camera.origin_y * view->scale",
            "ki_td_view_set_offset(view, offset_x, offset_y);",
        ),
        "scrolling world view",
    )
    accessor_body = function_body(
        render_source,
        f"bool {EXPECTED_CAMERA['accessor']}(",
    )
    require_tokens(
        accessor_body,
        (
            "if (!game || !camera) return false;",
            f"{EXPECTED_CAMERA['origin']}(game, camera);",
            "return true;",
        ),
        "camera accessor",
    )
    # The instrument must observe the camera the frame uses, so the
    # origin helper needs a live call from both the frame path and the
    # accessor, and the frame path itself needs a live call from the
    # renderer entry point.
    if live_call_sites(
        render_source, EXPECTED_CAMERA["origin"], origin_body
    ) < 2:
        fail("camera origin is not shared by the frame and the accessor")
    if live_call_sites(
        render_source, EXPECTED_CAMERA["consumer"], consumer_body
    ) < 1:
        fail("scrolling world view is never configured")
    render_body = function_body(render_source, "bool game_render(")
    if f"{EXPECTED_CAMERA['consumer']}(" not in render_body:
        fail("game_render never configures the scrolling world view")
    if live_call_sites(
        main_source, EXPECTED_CAMERA["accessor"], accessor_body
    ) < 1:
        fail("camera accessor is never called by the instrument")

    require_tokens(
        main_source,
        (
            f"typedef struct {EXPECTED_NATIVE['report']} {{",
            "int camera_min_x;",
            "int camera_max_x;",
            "int camera_min_y;",
            "int camera_max_y;",
            "int travel_x;",
            "int travel_y;",
            "int integer_samples;",
            "int clamped_samples;",
            "int subcell_samples;",
            f"}} {EXPECTED_NATIVE['report']};",
            f"#define WORLD_SCROLL_WALK_UPDATES "
            f"{EXPECTED_ROUTE['walk_update_ceiling']}",
            f"#define WORLD_SCROLL_DIAGONAL_UPDATES "
            f"{EXPECTED_ROUTE['diagonal_updates']}",
        ),
        "world scroll report",
    )
    walk_body = function_body(
        main_source, f"static bool {EXPECTED_ROUTE['walk']}(")
    require_tokens(
        walk_body,
        (
            f"if (!{EXPECTED_ROUTE['held_movement']}"
            "(game, dx, dy, true)) return false;",
            "game_update(game);",
            "if (game->mode != GAME_MODE_WORLD) break;",
            "(dx != 0 ? game->player_x : game->player_y) != target_cell)",
            f"(void){EXPECTED_ROUTE['held_movement']}"
            "(game, dx, dy, false);",
            "return game->mode == GAME_MODE_WORLD && "
            f"game->area_id == {EXPECTED_ROUTE['area_id']};",
        ),
        "world scroll walk",
    )
    diagonal_body = function_body(
        main_source, f"static bool {EXPECTED_ROUTE['diagonal_walk']}(")
    require_tokens(
        diagonal_body,
        (
            f"{EXPECTED_ROUTE['held_movement']}(game, dx, 0, true)",
            f"{EXPECTED_ROUTE['held_movement']}(game, 0, dy, true)",
            "game_update(game);",
            "return game->mode == GAME_MODE_WORLD && "
            f"game->area_id == {EXPECTED_ROUTE['area_id']};",
        ),
        "world scroll diagonal walk",
    )
    selftest_body = function_body(
        main_source, f"static bool {EXPECTED_ROUTE['function']}(")
    require_tokens(
        selftest_body,
        tuple(f'"{name}"' for name in STOP_NAMES) + (
            f"{EXPECTED_CAMERA['accessor']}(&game, &metrics)",
            "if (game.mode != GAME_MODE_WORLD)",
            f"if (metrics.world_width <= {minimum} * metrics.view_width ||",
            f"metrics.world_height <= {minimum} * metrics.view_height)",
            "metrics.max_x != metrics.world_width - metrics.view_width",
            f"{EXPECTED_ROUTE['walk']}(&game, -1, 0, -1)",
            f"{EXPECTED_ROUTE['walk']}(&game, 0, -1, -1)",
            f"{EXPECTED_ROUTE['walk']}(&game, 1, 0, -1)",
            f"{EXPECTED_ROUTE['walk']}(&game, 0, 1, -1)",
            f"{EXPECTED_ROUTE['diagonal_walk']}(",
            "game.player_x != WORLD_SCROLL_CENTRE_COLUMN ||",
            "game.player_y != WORLD_SCROLL_CENTRE_ROW ||",
            "camera->origin_x > (float)camera->max_x",
            "camera->origin_y > (float)camera->max_y",
            "camera->clamped_x > (float)camera->max_x",
            f"camera->origin_x != {EXPECTED_CAMERA['floor_call']}"
            "(camera->clamped_x)",
            f"camera->origin_y != {EXPECTED_CAMERA['floor_call']}"
            "(camera->clamped_y)",
            "report->clamped_samples++;",
            "report->integer_samples++;",
            "report->subcell_samples++;",
            "if (report->travel_x <= metrics.view_width ||",
            "report->travel_y <= metrics.view_height)",
            "if (report->camera_max_x != metrics.max_x)",
            "if (report->subcell_samples < 1)",
        ),
        "world scroll route",
    )
    if f"static bool {EXPECTED_ROUTE['function']}" not in main_source:
        fail("world scroll route function is missing")
    for forbidden in (
        "game.player_x =",
        "game.player_y =",
        "game.player_offset_x =",
        "game.player_offset_y =",
    ):
        if forbidden in selftest_body:
            fail(
                "route must walk the player, not teleport it: "
                f"{forbidden}"
            )
    entry_body = function_body(
        main_source, f"int {EXPECTED_NATIVE['entry']}(")
    require_tokens(
        entry_body,
        (
            f"{EXPECTED_NATIVE['report']} report = {{0}};",
            'FAIL world-scroll: %s\\n"',
            '"PASS world-scroll world=%dx%d view=%dx%d "',
            '"extent=%d.%02dx%d.%02d "',
            '"clamp=%dx%d stops=%d camera-x=%d..%d camera-y=%d..%d "',
            '"travel=%dx%d views=%d.%02dx%d.%02d integer=%d clamped=%d "',
            '"subcell=%d\\n"',
            "report.subcell_samples",
            "return EXIT_FAILURE;",
            "return EXIT_SUCCESS;",
        ),
        "world scroll native output",
    )
    branch = (
        '    if (argc == 2 && '
        f'strcmp(argv[1], "{COMMAND}") == 0)\n'
        f"        return {EXPECTED_NATIVE['entry']}();\n"
    )
    if branch not in main_source:
        fail("world scroll replay branch is missing")
    if main_source.find(branch) > main_source.find("game_graphics_init()"):
        fail("world scroll replay must run before graphics init")
    usage_body = function_body(main_source, "static void usage(")
    if COMMAND not in usage_body:
        fail("world scroll command is not published in usage")

    require_tokens(
        makefile,
        (
            "WORLD_SCROLL_POLICY := packaging/world-scroll-policy.json",
            "WORLD_SCROLL_CHECKER := tools/check_world_scroll_policy.py",
            f"{EXPECTED_ACCEPTANCE['make_target']}: $(BIN)",
            f"./$(BIN) {COMMAND}",
            f"{EXPECTED_ACCEPTANCE['policy_target']}:",
        ),
        "world scroll Makefile wiring",
    )
    if makefile.count("$(WORLD_SCROLL_CHECKER)") < 3:
        fail("world scroll checker is not used by source and archive gates")
    # The shared "--binary ... --archive ..." token appears once per
    # sibling checker, so it must be matched on this checker's own
    # invocation rather than anywhere in the file.
    invocations = [
        segment for segment in makefile.split("$(PYTHON) ")
        if segment.startswith("$(WORLD_SCROLL_CHECKER)")
    ]
    if not any(
        "--binary ./$(RELEASE_BIN)" in segment
        and "--archive $(DIST_ARCHIVE)" in segment
        for segment in invocations
    ):
        fail(
            "world scroll archive gate does not pass --binary and "
            "--archive to this checker"
        )
    if makefile.count(EXPECTED_ACCEPTANCE["make_target"]) < 3:
        fail("world scroll target is not aggregated and declared phony")

    require_tokens(
        document,
        (
            "# World scroll",
            REQUIREMENT_ID,
            "make test-world-scroll",
            f"`{COLUMNS_MACRO}`",
            f"`{ROWS_MACRO}`",
            "640x512",
            "258x224",
            "two viewport",
            "clamped integer camera tracking",
            "subcell",
            "diagonal",
            "268",
        ),
        "world scroll documentation",
    )
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in package_source:
            fail(f"release package omits world scroll support: {path}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict) else None
    )
    if not isinstance(required, list) or any(
        path not in required for path in SUPPORT_PATHS
    ):
        fail("release provenance omits world scroll support")

    return {
        "world": world_width,
        "height": world_height,
        "view": view_width,
        "extent_x_centi": int(EXPECTED_EXTENT["extent_x_centi"]),
        "extent_y_centi": int(EXPECTED_EXTENT["extent_y_centi"]),
        "stops": int(EXPECTED_ROUTE["stops"]),
        "travel_x": int(measured["travel_x"]),
        "travel_y": int(measured["travel_y"]),
        "subcell": int(measured["subcell_samples"]),
        "support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, marker: str) -> str:
    binary = binary.resolve()
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-world-scroll-{marker}-"
    ) as directory:
        environment = os.environ.copy()
        environment["CHUMRUNNER_ASSET_ROOT"] = str(
            Path(directory) / BOGUS_ASSET_DIRECTORY
        )
        completed = subprocess.run(
            [str(binary), COMMAND],
            cwd=directory,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "world scroll replay failed: "
            f"exit={completed.returncode} "
            f"stderr={completed.stderr.strip()}"
        )
    if completed.stderr:
        fail("world scroll replay wrote diagnostics")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("world scroll replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "first")
    second = run_replay(binary, "second")
    if first != second:
        fail("world scroll process replays differ")


def run_archive_replay(archive_path: Path) -> None:
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-world-scroll-archive-"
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
                *(f"{root_name}/{path}" for path in SUPPORT_PATHS),
            }
            if not required.issubset(names):
                fail("archive omits world scroll runtime or support")
            for member in members:
                output = destination / member.name
                output.parent.mkdir(parents=True, exist_ok=True)
                stream = archive.extractfile(member)
                if stream is None:
                    fail(f"archive member cannot be read: {member.name}")
                output.write_bytes(stream.read())
                output.chmod(member.mode & 0o777)
        verify_binary_replays(destination / root_name / "chumrunner")


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    return {
        "game_header": text("src/game.h"),
        "main_source": text("src/main.c"),
        "render_source": text("src/render.c"),
        "authoring_source": text("tools/compile_game_content.py"),
        "makefile": text("Makefile"),
        "document": text("docs/world-scroll.md"),
        "package_source": text("tools/package_release.py"),
        "provenance": json.loads(
            text("packaging/release-provenance.json")
        ),
    }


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
        print(f"FAIL world-scroll-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS world-scroll-policy "
        + " ".join(
            f"{key.replace('_', '-')}={value}"
            for key, value in counts.items()
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
