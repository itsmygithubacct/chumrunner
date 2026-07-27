#!/usr/bin/env python3
"""Validate the data-driven world-area action contract."""

from __future__ import annotations

import argparse
from collections import Counter
import json
from pathlib import Path
import re
import sys
from typing import Any


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "counts",
    "verbs",
    "effects",
    "marker_bindings",
    "fixture_actions",
    "native_test",
}
COUNT_KEYS = {
    "areas",
    "actions",
    "action_triggers",
    "step_triggers",
}
VERB_KEYS = {"id", "trigger", "effects", "count"}
EFFECT_KEYS = {"id", "count"}
MARKER_KEYS = {"tiles", "effects"}
FIXTURE_KEYS = {"id", "verb"}
NATIVE_KEYS = {
    "function",
    "command",
    "make_target",
    "areas",
    "actions",
    "verbs",
    "action_triggers",
    "step_triggers",
    "fixture_executions",
}
EXPECTED_COUNTS = {
    "areas": 30,
    "actions": 174,
    "action_triggers": 100,
    "step_triggers": 74,
}
EXPECTED_VERBS = [
    {
        "id": "inspect",
        "trigger": "action",
        "effects": ["message"],
        "count": 30,
    },
    {
        "id": "converse",
        "trigger": "action",
        "effects": ["dialogue", "contact"],
        "count": 33,
    },
    {
        "id": "use",
        "trigger": "action",
        "effects": ["safehouse", "transit", "matrix", "service", "vendor"],
        "count": 37,
    },
    {
        "id": "enter",
        "trigger": "step",
        "effects": ["travel"],
        "count": 29,
    },
    {
        "id": "leave",
        "trigger": "step",
        "effects": ["travel"],
        "count": 29,
    },
    {
        "id": "context",
        "trigger": "step",
        "effects": ["objective", "extraction"],
        "count": 16,
    },
]
EXPECTED_EFFECTS = [
    {"id": "message", "count": 30},
    {"id": "dialogue", "count": 13},
    {"id": "contact", "count": 20},
    {"id": "safehouse", "count": 2},
    {"id": "transit", "count": 7},
    {"id": "matrix", "count": 11},
    {"id": "service", "count": 12},
    {"id": "vendor", "count": 5},
    {"id": "travel", "count": 58},
    {"id": "objective", "count": 9},
    {"id": "extraction", "count": 7},
]
EXPECTED_MARKERS = [
    {"tiles": "c", "effects": ["message"]},
    {"tiles": "N", "effects": ["dialogue", "contact"]},
    {"tiles": "P", "effects": ["safehouse"]},
    {"tiles": "T", "effects": ["matrix"]},
    {"tiles": "S", "effects": ["service"]},
    {"tiles": "V", "effects": ["vendor"]},
    {"tiles": "<>I", "effects": ["travel"]},
    {"tiles": "J", "effects": ["objective"]},
    {"tiles": "E", "effects": ["extraction"]},
]
EXPECTED_FIXTURES = [
    {"id": "null-market-inspect", "verb": "inspect"},
    {"id": "mara-velle-converse", "verb": "converse"},
    {"id": "null-market-safehouse", "verb": "use"},
    {"id": "null-market-to-mara-back-room", "verb": "enter"},
    {"id": "mara-back-room-to-null-market", "verb": "leave"},
    {"id": "mara-back-room-contact", "verb": "converse"},
    {"id": "purl-exchange-vendor", "verb": "use"},
    {"id": "ro-ferry-office-service", "verb": "use"},
    {"id": "kestrel-lab-extraction", "verb": "context"},
]
EXPECTED_NATIVE = {
    "function": "game_area_action_selftest",
    "command": "--area-action-test",
    "make_target": "test-area-actions",
    "areas": 30,
    "actions": 174,
    "verbs": 6,
    "action_triggers": 100,
    "step_triggers": 74,
    "fixture_executions": 9,
}
SEMANTIC_GLYPHS = (
    "'c'", "'N'", "'P'", "'T'", "'J'", "'E'", "'<'", "'>'", "'I'",
)
PUBLIC_SERVICE_GLYPHS = ("'S'", "'V'")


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


def exact_list(
    value: object,
    expected: list[dict[str, object]],
    keys: set[str],
    label: str,
) -> list[dict[str, Any]]:
    if not isinstance(value, list) or len(value) != len(expected):
        fail(f"{label} count differs")
    checked = [
        exact_object(record, keys, f"{label} {index}")
        for index, record in enumerate(value)
    ]
    if checked != expected:
        fail(f"{label} contract differs")
    return checked


def function_body(source: str, marker: str) -> str:
    search = 0
    while True:
        offset = source.find(marker, search)
        if offset < 0:
            fail(f"function is missing: {marker}")
        start = source.find("{", offset)
        semicolon = source.find(";", offset)
        if start >= 0 and (semicolon < 0 or start < semicolon):
            break
        search = offset + len(marker)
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


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def action_positions(
    actions: list[dict[str, Any]], effect: str
) -> set[tuple[int, int]]:
    return {
        (action["at"][0], action["at"][1])
        for action in actions
        if action.get("effect") == effect
        and isinstance(action.get("at"), list)
        and len(action["at"]) == 2
    }


def validate(
    policy: object,
    campaign: object,
    *,
    compiler_source: str,
    header: str,
    content_source: str,
    game_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    package_source: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "area action policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-WORLD-002":
        fail("requirement_id must be CR-WORLD-002")
    counts = exact_object(checked["counts"], COUNT_KEYS, "counts")
    if counts != EXPECTED_COUNTS:
        fail("area action counts differ")
    verbs = exact_list(
        checked["verbs"], EXPECTED_VERBS, VERB_KEYS, "verbs"
    )
    effects = exact_list(
        checked["effects"], EXPECTED_EFFECTS, EFFECT_KEYS, "effects"
    )
    markers = exact_list(
        checked["marker_bindings"],
        EXPECTED_MARKERS,
        MARKER_KEYS,
        "marker_bindings",
    )
    fixtures = exact_list(
        checked["fixture_actions"],
        EXPECTED_FIXTURES,
        FIXTURE_KEYS,
        "fixture_actions",
    )
    native = exact_object(
        checked["native_test"], NATIVE_KEYS, "native_test"
    )
    if native != EXPECTED_NATIVE:
        fail("native area action contract differs")

    if not isinstance(campaign, dict):
        fail("campaign must be an object")
    areas = campaign.get("areas")
    if not isinstance(areas, list) or len(areas) != counts["areas"]:
        fail("campaign area count differs")
    authored: list[dict[str, Any]] = []
    identifiers: set[str] = set()
    for area_index, area in enumerate(areas):
        if not isinstance(area, dict):
            fail(f"campaign area {area_index} must be an object")
        rows = area.get("map")
        actions = area.get("actions")
        if not isinstance(rows, list) or not isinstance(actions, list):
            fail(f"campaign area {area_index} omits map or actions")
        for action_index, action in enumerate(actions):
            if not isinstance(action, dict):
                fail(
                    f"campaign area {area_index} action "
                    f"{action_index} is invalid"
                )
            identifier = action.get("id")
            if not isinstance(identifier, str) or identifier in identifiers:
                fail("campaign area action IDs are invalid")
            identifiers.add(identifier)
            authored.append(action)
        for binding in markers:
            positions = {
                (x, y)
                for y, row in enumerate(rows)
                if isinstance(row, str)
                for x, tile in enumerate(row)
                if tile in binding["tiles"]
            }
            authored_positions = set().union(*(
                action_positions(actions, effect)
                for effect in binding["effects"]
            ))
            marker_matches = (
                authored_positions <= positions
                and len(authored_positions) == 1
                if binding["effects"] == ["message"]
                else positions == authored_positions
            )
            if not marker_matches:
                fail(
                    f"campaign area {area_index} "
                    f"{'/'.join(binding['effects'])} "
                    "marker coverage differs"
                )
    if len(authored) != counts["actions"]:
        fail("campaign action count differs")

    verb_counts = Counter(action.get("verb") for action in authored)
    effect_counts = Counter(action.get("effect") for action in authored)
    trigger_counts = Counter(action.get("trigger") for action in authored)
    for verb in verbs:
        if verb_counts[verb["id"]] != verb["count"]:
            fail(f"campaign {verb['id']} action count differs")
        for action in authored:
            if action.get("verb") != verb["id"]:
                continue
            if (
                action.get("trigger") != verb["trigger"]
                or action.get("effect") not in verb["effects"]
            ):
                fail(f"campaign {verb['id']} action contract differs")
    if set(verb_counts) != {verb["id"] for verb in verbs}:
        fail("campaign verb coverage differs")
    for effect in effects:
        if effect_counts[effect["id"]] != effect["count"]:
            fail(f"campaign {effect['id']} effect count differs")
    if set(effect_counts) != {effect["id"] for effect in effects}:
        fail("campaign effect coverage differs")
    if (
        trigger_counts["action"] != counts["action_triggers"]
        or trigger_counts["step"] != counts["step_triggers"]
        or set(trigger_counts) != {"action", "step"}
    ):
        fail("campaign trigger counts differ")
    actions_by_id = {action["id"]: action for action in authored}
    for fixture in fixtures:
        action = actions_by_id.get(fixture["id"])
        if not action or action.get("verb") != fixture["verb"]:
            fail(f"campaign fixture action differs: {fixture['id']}")

    require_tokens(
        compiler_source,
        (
            "AREA_ACTION_FIELDS",
            '"actions"',
            "area actions must cover all six verbs",
            "area converse actions must cover every dialogue",
            "CHUM_GENERATED_AREA_ACTIONS_",
            "area_action_verb_ids",
            "area_action_trigger_ids",
            "area_action_effect_ids",
        ),
        "content compiler",
    )
    require_tokens(
        header,
        (
            "#define CHUM_AREA_ACTION_COUNT 174",
            "typedef enum chum_area_action_verb",
            "typedef enum chum_area_action_trigger",
            "typedef enum chum_area_action_effect",
            "typedef struct chum_area_action",
            "const chum_area_action *actions;",
            "typedef struct chum_area_action_report",
            "game_area_action_selftest(",
        ),
        "area action API",
    )
    require_tokens(
        content_source,
        (
            "area_action_count",
            "area_action_verb_mask",
            "action->trigger",
            "action->effect",
            "action->target_id",
            "CHUM_AREA_ACTION_COUNT",
        ),
        "compiled action validation",
    )

    dispatch = function_body(
        game_source, "static game_event execute_area_action("
    )
    require_tokens(
        dispatch,
        tuple(
            f"CHUM_AREA_EFFECT_{effect['id'].upper()}"
            for effect in effects
        ),
        "generic action dispatcher",
    )
    cell_entry = function_body(
        game_source, "static game_event enter_world_cell("
    )
    require_tokens(
        cell_entry,
        (
            "area_action_at(",
            "CHUM_AREA_TRIGGER_STEP",
            "nearby_area_action(",
            "CHUM_AREA_TRIGGER_ACTION",
            "execute_area_action(",
        ),
        "world movement action route",
    )
    move = function_body(game_source, "game_event game_move(")
    require_tokens(
        move,
        (
            "face_movement(game, dx, dy);",
            "snap_player_position(game);",
            "tile_walkable(game, next_x, next_y)",
            "enter_world_cell(game, next_x, next_y, 0, 0, 12u)",
        ),
        "discrete world movement adapter",
    )
    continuous = function_body(
        game_source,
        "static void update_world_movement(game_state *game)\n{",
    )
    require_tokens(
        continuous,
        ("enter_world_cell(",),
        "continuous world movement adapter",
    )
    interact = function_body(game_source, "game_event game_action(")
    require_tokens(
        interact,
        (
            "nearby_area_action(",
            "CHUM_AREA_TRIGGER_ACTION",
            "execute_area_action(",
        ),
        "world interaction action route",
    )
    matrix = function_body(game_source, "game_event game_enter_matrix(")
    safehouse = function_body(
        game_source, "static bool safehouse_access("
    )
    transit = function_body(
        game_source, "static bool transit_stop_access("
    )
    require_tokens(
        matrix,
        ("nearby_area_effect(game, CHUM_AREA_EFFECT_MATRIX)",),
        "Matrix action route",
    )
    require_tokens(
        safehouse,
        ("nearby_area_effect(game, CHUM_AREA_EFFECT_SAFEHOUSE)",),
        "safehouse action route",
    )
    require_tokens(
        transit,
        ("nearby_area_effect(game, CHUM_AREA_EFFECT_TRANSIT)",),
        "transit action route",
    )
    for label, body in (
        ("world movement", move),
        ("world interaction", interact),
        ("Matrix entry", matrix),
        ("safehouse access", safehouse),
        ("transit access", transit),
    ):
        glyphs = (
            SEMANTIC_GLYPHS
            if label == "Matrix entry"
            else SEMANTIC_GLYPHS + PUBLIC_SERVICE_GLYPHS
        )
        for glyph in glyphs:
            if glyph in body:
                fail(
                    f"{label} reintroduces glyph-specific action dispatch: "
                    f"{glyph}"
                )
    for obsolete in ("nearby_world_tile(", "nearby_contact("):
        if obsolete in game_source:
            fail(f"obsolete action dispatch remains: {obsolete}")

    selftest = function_body(
        game_source, "bool game_area_action_selftest("
    )
    require_tokens(
        selftest,
        tuple(f'"{fixture["id"]}"' for fixture in fixtures)
        + (
            "game_action(",
            "game_move(",
            "result.actions != CHUM_AREA_ACTION_COUNT",
            "result.action_triggers != 100",
            "result.step_triggers != 74",
            "result.fixture_executions != 9",
        ),
        "native area action selftest",
    )
    require_tokens(
        main_source,
        (
            "static int area_action_test(void)",
            "--area-action-test",
            "PASS area-actions",
        ),
        "area action CLI",
    )
    if (
        re.search(
            r"^test-area-actions:\s*\$\(BIN\)",
            makefile,
            flags=re.MULTILINE,
        )
        is None
        or "./$(BIN) --area-action-test" not in makefile
        or "$(AREA_ACTION_CHECKER)" not in makefile
    ):
        fail("area action Make targets are missing")
    if (
        "inspect, converse, use, enter, leave, and context" not in readme
        or "area-action-policy.json" not in readme
    ):
        fail("README does not describe authored area actions")
    if '"packaging/area-action-policy.json"' not in package_source:
        fail("release package omits the area action policy")

    return {
        "areas": len(areas),
        "actions": len(authored),
        "verbs": len(verb_counts),
        "effects": len(effect_counts),
        "marker_bindings": len(markers),
        "fixtures": len(fixtures),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    args = parser.parse_args()
    root = args.project_root.resolve()
    policy_path = args.policy
    if not policy_path.is_absolute():
        policy_path = root / policy_path
    try:
        report = validate(
            json.loads(policy_path.read_text(encoding="utf-8")),
            json.loads(
                (root / "content/campaign.json").read_text(
                    encoding="utf-8"
                )
            ),
            compiler_source=(
                root / "tools/compile_game_content.py"
            ).read_text(encoding="utf-8"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            content_source=(
                root / "src/content.c"
            ).read_text(encoding="utf-8"),
            game_source=(
                root / "src/game.c"
            ).read_text(encoding="utf-8"),
            main_source=(
                root / "src/main.c"
            ).read_text(encoding="utf-8"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            package_source=(
                root / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
        )
    except (OSError, UnicodeError, json.JSONDecodeError, ValueError) as error:
        print(f"area action policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS area-action-policy "
        f"areas={report['areas']} actions={report['actions']} "
        f"verbs={report['verbs']} effects={report['effects']} "
        f"markers={report['marker_bindings']} "
        f"fixtures={report['fixtures']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
