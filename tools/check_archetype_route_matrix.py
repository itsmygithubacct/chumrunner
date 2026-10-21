#!/usr/bin/env python3
"""Validate the three-archetype shared story-run acceptance contract."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "shared_run",
    "routes",
    "native_test",
}
SHARED_RUN_KEYS = {
    "mission_id",
    "mission_index",
    "area_id",
    "terminal_state",
    "save_version",
}
ROUTE_KEYS = {
    "archetype_id",
    "tutorial_route",
    "facility_route",
    "driver",
    "gameplay_actions",
    "settlement_outcome",
}
NATIVE_TEST_KEYS = {
    "function",
    "command",
    "make_target",
    "archetypes",
    "tutorials",
    "shared_runs",
    "distinct_routes",
    "starter_driven_routes",
    "roundtrips",
}
EXPECTED_SHARED_RUN = {
    "mission_id": "mercy-protocol",
    "mission_index": 2,
    "area_id": "kestrel-lab",
    "terminal_state": "settled",
    "save_version": 17,
}
EXPECTED_ROUTES = (
    {
        "archetype_id": "iron-jackal",
        "tutorial_route": "combat",
        "facility_route": "tactical",
        "driver": "starter",
        "gameplay_actions": [
            "game_tactical_action",
            "resolve_scripted_encounter",
            "route_world_to",
        ],
        "settlement_outcome": "quiet",
    },
    {
        "archetype_id": "ghost-wire",
        "tutorial_route": "matrix",
        "facility_route": "matrix-assisted",
        "driver": "starter",
        "gameplay_actions": [
            "game_enter_matrix",
            "complete_matrix_objective_script",
            "route_world_to",
        ],
        "settlement_outcome": "quiet",
    },
    {
        "archetype_id": "ember-seer",
        "tutorial_route": "magic",
        "facility_route": "magical",
        "driver": "starter",
        "gameplay_actions": [
            "game_spell_select",
            "game_facility_magic",
            "route_world_to",
        ],
        "settlement_outcome": "quiet",
    },
)
EXPECTED_NATIVE_TEST = {
    "function": "game_archetype_route_selftest",
    "command": "--archetype-route-test",
    "make_target": "test-archetype-routes",
    "archetypes": 3,
    "tutorials": 3,
    "shared_runs": 3,
    "distinct_routes": 3,
    "starter_driven_routes": 3,
    "roundtrips": 3,
}


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    if set(value) != keys:
        fail(
            f"{label} fields differ: "
            f"missing={sorted(keys - set(value))} "
            f"extra={sorted(set(value) - keys)}"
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
    quote = ""
    escaped = False
    for index in range(start, len(source)):
        char = source[index]
        if quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = ""
        elif char in {'"', "'"}:
            quote = char
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def validate(
    matrix: object,
    *,
    campaign: object,
    header: str,
    game_source: str,
    main_source: str,
    makefile: str,
) -> dict[str, int]:
    root = exact_object(matrix, ROOT_KEYS, "route matrix")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-RUNNER-001":
        fail("requirement_id must be CR-RUNNER-001")

    shared_run = exact_object(
        root["shared_run"], SHARED_RUN_KEYS, "shared_run"
    )
    if shared_run != EXPECTED_SHARED_RUN:
        fail("shared story-run contract differs")
    routes = root["routes"]
    if not isinstance(routes, list) or len(routes) != 3:
        fail("routes must contain exactly three entries")
    for index, route in enumerate(routes):
        checked = exact_object(route, ROUTE_KEYS, f"route {index}")
        if checked != EXPECTED_ROUTES[index]:
            fail(f"route {index} contract differs")
    if len({route["archetype_id"] for route in routes}) != 3:
        fail("archetype routes must be unique")
    if len({route["facility_route"] for route in routes}) != 3:
        fail("facility routes must be distinct")
    if any(route["driver"] != "starter" for route in routes):
        fail("every shared route must be starter-driven")

    native = exact_object(
        root["native_test"], NATIVE_TEST_KEYS, "native_test"
    )
    if native != EXPECTED_NATIVE_TEST:
        fail("native test contract differs")

    content = exact_object(
        campaign,
        set(campaign) if isinstance(campaign, dict) else set(),
        "campaign",
    )
    missions = content.get("missions")
    areas = content.get("areas")
    archetypes = content.get("starter_archetypes")
    if not isinstance(missions, list) or not isinstance(areas, list) or \
            not isinstance(archetypes, list):
        fail("campaign omits route-matrix content collections")
    mission_index = shared_run["mission_index"]
    if mission_index >= len(missions) or \
            missions[mission_index].get("id") != shared_run["mission_id"]:
        fail("shared mission does not match authored campaign order")
    target_area = missions[mission_index].get("target_area")
    if not isinstance(target_area, int) or target_area >= len(areas) or \
            areas[target_area].get("id") != shared_run["area_id"]:
        fail("shared mission target area differs from the route matrix")
    if [entry.get("id") for entry in archetypes] != [
            route["archetype_id"] for route in routes
    ]:
        fail("starter archetype order differs from the route matrix")

    if "typedef struct chum_archetype_route_report" not in header or \
            "game_archetype_route_selftest(" not in header:
        fail("archetype route report API is missing")
    begin = function_body(
        game_source, "static bool begin_archetype_story_run("
    )
    for token in (
        "game_begin_new_game(",
        "game_tutorial_attempt(",
        "game_action(",
        "game_dialogue_choice(",
        "CHUM_CONTRACT_ACTIVE",
    ):
        if token not in begin:
            fail(f"shared route setup omits normal gameplay step: {token}")
    finish = function_body(
        game_source, "static bool finish_archetype_story_run("
    )
    for token in (
        "route_world_to(game, 'E')",
        "CHUM_CONTRACT_SETTLED",
        "game_save_encode(",
        "game_save_decode(",
        "memcmp(",
    ):
        if token not in finish:
            fail(f"shared route completion evidence is missing: {token}")
    replay = function_body(
        game_source, "bool game_archetype_route_selftest("
    )
    for token in (
        "CHUM_ARCHETYPE_IRON_JACKAL",
        "resolve_scripted_encounter(",
        "CHUM_ARCHETYPE_GHOST_WIRE",
        "game_enter_matrix(",
        "complete_matrix_objective_script(",
        "CHUM_ARCHETYPE_EMBER_SEER",
        "game_spell_select(",
        "game_facility_magic(",
    ):
        if token not in replay:
            fail(f"native replay omits archetype route evidence: {token}")
    if "int archetype_route_test(void)" not in main_source or \
            'strcmp(argv[1], "--archetype-route-test")' not in main_source:
        fail("archetype route command is missing")
    if re.search(
        r"^test-archetype-routes:\s*\$\(BIN\)",
        makefile,
        flags=re.MULTILINE,
    ) is None or "./$(BIN) --archetype-route-test" not in makefile:
        fail("archetype route Make target is missing")
    if "$(ARCHETYPE_ROUTE_MATRIX_CHECKER)" not in makefile:
        fail("archetype route policy checker is not wired into Make")

    return {
        "archetypes": len(routes),
        "tutorials": native["tutorials"],
        "shared_runs": native["shared_runs"],
        "distinct_routes": len(
            {route["facility_route"] for route in routes}
        ),
        "starter_driven_routes": sum(
            route["driver"] == "starter" for route in routes
        ),
        "roundtrips": native["roundtrips"],
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("matrix", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        report = validate(
            json.loads(args.matrix.read_text(encoding="utf-8")),
            campaign=json.loads(
                (root / "content/campaign.json").read_text(
                    encoding="utf-8"
                )
            ),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"archetype route matrix error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS archetype-route-matrix "
        f"archetypes={report['archetypes']} "
        f"tutorials={report['tutorials']} "
        f"shared-runs={report['shared_runs']} "
        f"distinct-routes={report['distinct_routes']} "
        f"starter-driven={report['starter_driven_routes']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
