#!/usr/bin/env python3
"""Validate controller-only coverage of the inventory verb contract."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys
from typing import Any


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "controller_boundary",
    "verbs",
    "invalid_cases",
    "protected_records",
    "native_test",
}
BOUNDARY_KEYS = {
    "input_handler",
    "event_type",
    "action",
    "direct_action_calls_in_replay",
}
VERB_KEYS = {"id", "mode", "keys", "outcome"}
INVALID_KEYS = {"id", "mode", "key", "invariant"}
PROTECTED_KEYS = {
    "id",
    "mode",
    "storage",
    "predicate",
    "rejected_operations",
}
NATIVE_KEYS = {
    "function",
    "command",
    "make_target",
    "verbs",
    "invalid_cases",
    "protected_rejections",
    "controller_events",
}
EXPECTED_BOUNDARY = {
    "input_handler": "handle_key",
    "event_type": "kittykb_event",
    "action": "KITTYKB_ACTION_PRESS",
    "direct_action_calls_in_replay": False,
}
EXPECTED_VERBS = [
    {
        "id": "inspect",
        "mode": "inventory",
        "keys": ["I", "A", "D", "W", "S", "X"],
        "outcome": "selection-and-detail-view",
    },
    {
        "id": "use",
        "mode": "inventory",
        "keys": ["U", "ENTER"],
        "outcome": "context-safe-consumption",
    },
    {
        "id": "equip",
        "mode": "inventory",
        "keys": ["ENTER"],
        "outcome": "owned-loadout-selection",
    },
    {
        "id": "trade",
        "mode": "inventory",
        "keys": ["T"],
        "outcome": "stash-or-next-runner-transfer",
    },
    {
        "id": "split-ammunition",
        "mode": "inventory",
        "keys": ["T"],
        "outcome": "single-round-transfer",
    },
    {
        "id": "distribute-ammunition",
        "mode": "inventory",
        "keys": ["R"],
        "outcome": "authored-bundle-transfer",
    },
    {
        "id": "drop",
        "mode": "inventory",
        "keys": ["G"],
        "outcome": "permanent-owned-record-removal",
    },
    {
        "id": "sell",
        "mode": "vendor",
        "keys": ["Z"],
        "outcome": "owned-record-credit-exchange",
    },
]
EXPECTED_INVALID = [
    {
        "id": "use-at-full-health",
        "mode": "inventory",
        "key": "U",
        "invariant": "item-and-health-unchanged",
    },
    {
        "id": "equip-unowned-weapon",
        "mode": "inventory",
        "key": "ENTER",
        "invariant": "equipped-weapon-unchanged",
    },
    {
        "id": "trade-equipped-weapon",
        "mode": "inventory",
        "key": "T",
        "invariant": "source-and-destination-ownership-unchanged",
    },
    {
        "id": "split-empty-ammunition",
        "mode": "inventory",
        "key": "T",
        "invariant": "source-and-destination-ammunition-unchanged",
    },
    {
        "id": "distribute-short-ammunition-bundle",
        "mode": "inventory",
        "key": "R",
        "invariant": "source-and-destination-ammunition-unchanged",
    },
    {
        "id": "drop-equipped-weapon",
        "mode": "inventory",
        "key": "G",
        "invariant": "equipment-ownership-unchanged",
    },
    {
        "id": "sell-equipped-armor",
        "mode": "vendor",
        "key": "Z",
        "invariant": "equipment-and-credits-unchanged",
    },
    {
        "id": "drop-key-item",
        "mode": "terminal",
        "key": "G",
        "invariant": "key-item-mask-unchanged",
    },
    {
        "id": "sell-key-item",
        "mode": "terminal",
        "key": "Z",
        "invariant": "key-item-mask-unchanged",
    },
    {
        "id": "delete-mission-file",
        "mode": "terminal",
        "key": "G",
        "invariant": "matrix-file-mask-unchanged",
    },
    {
        "id": "sell-mission-file",
        "mode": "terminal",
        "key": "Z",
        "invariant": "matrix-file-mask-and-credits-unchanged",
    },
]
EXPECTED_PROTECTED = [
    {
        "id": "mission-key-items",
        "mode": "terminal",
        "storage": "key_item_mask",
        "predicate": "all-records-protected",
        "rejected_operations": ["drop", "sell"],
    },
    {
        "id": "mission-bound-files",
        "mode": "terminal",
        "storage": "matrix_file_mask",
        "predicate": "mission_bound",
        "rejected_operations": ["delete", "sell"],
    },
]
EXPECTED_NATIVE = {
    "function": "inventory_verbs_controller_selftest",
    "command": "--inventory-verbs-test",
    "make_target": "test-inventory-verbs",
    "verbs": 8,
    "invalid_cases": 11,
    "protected_rejections": 4,
    "controller_events": 52,
}
FORBIDDEN_REPLAY_CALLS = (
    "game_open_inventory(",
    "game_open_vendor(",
    "game_open_terminal(",
    "game_economy_move(",
    "game_economy_toggle_section(",
    "game_terminal_move(",
    "game_action(",
    "game_inventory_use(",
    "game_equip(",
    "game_inventory_transfer(",
    "game_inventory_drop(",
    "game_vendor_sell(",
    "game_matrix_file_delete(",
    "game_matrix_file_sell(",
)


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


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def validate(
    policy: object,
    *,
    game_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    package_source: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "inventory verbs policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-ECO-002":
        fail("requirement_id must be CR-ECO-002")

    boundary = exact_object(
        checked["controller_boundary"],
        BOUNDARY_KEYS,
        "controller_boundary",
    )
    if boundary != EXPECTED_BOUNDARY:
        fail("controller boundary contract differs")

    verbs = checked["verbs"]
    if not isinstance(verbs, list):
        fail("verbs must be a list")
    normalized_verbs = [
        exact_object(record, VERB_KEYS, f"verb {index}")
        for index, record in enumerate(verbs)
    ]
    if normalized_verbs != EXPECTED_VERBS:
        fail("inventory verb contract differs")
    if len({record["id"] for record in normalized_verbs}) != len(
        normalized_verbs
    ):
        fail("inventory verb IDs must be unique")

    invalid = checked["invalid_cases"]
    if not isinstance(invalid, list):
        fail("invalid_cases must be a list")
    normalized_invalid = [
        exact_object(record, INVALID_KEYS, f"invalid case {index}")
        for index, record in enumerate(invalid)
    ]
    if normalized_invalid != EXPECTED_INVALID:
        fail("invalid case contract differs")
    if len({record["id"] for record in normalized_invalid}) != len(
        normalized_invalid
    ):
        fail("invalid case IDs must be unique")

    protected = checked["protected_records"]
    if not isinstance(protected, list):
        fail("protected_records must be a list")
    normalized_protected = [
        exact_object(record, PROTECTED_KEYS, f"protected record {index}")
        for index, record in enumerate(protected)
    ]
    if normalized_protected != EXPECTED_PROTECTED:
        fail("protected record contract differs")

    native = exact_object(
        checked["native_test"], NATIVE_KEYS, "native_test"
    )
    if native != EXPECTED_NATIVE:
        fail("native inventory verb contract differs")

    handler = function_body(main_source, "static void handle_key(")
    require_tokens(
        handler,
        (
            "GAME_MODE_INVENTORY",
            "game_open_inventory(",
            "game_economy_move(",
            "game_economy_toggle_section(",
            "game_inventory_transfer(",
            "ammo->bundle",
            "game_inventory_drop(",
            "game_action(",
            "GAME_MODE_VENDOR",
            "game_open_vendor(",
            "game_vendor_sell(",
            "GAME_MODE_TERMINAL",
            "game_open_terminal(",
            "game_matrix_file_delete(",
            "game_matrix_file_sell(",
        ),
        "controller handler",
    )

    controller = function_body(
        main_source, "static void controller_press("
    )
    require_tokens(
        controller,
        (
            "kittykb_event event",
            "event.key = key;",
            "event.shifted_key = key;",
            "event.base_layout_key = key;",
            "event.action = KITTYKB_ACTION_PRESS;",
            "handle_key(&event, game, NULL, NULL, false);",
            "(*event_count)++",
        ),
        "controller boundary",
    )

    replay = function_body(
        main_source,
        "static bool inventory_verbs_controller_selftest(",
    )
    for forbidden in FORBIDDEN_REPLAY_CALLS:
        if forbidden in replay:
            fail(
                "controller replay bypasses input handler with "
                f"direct action call: {forbidden}"
            )
    require_tokens(
        replay,
        (
            "controller_press(",
            "game.key_item_mask",
            "game.crew[0].matrix_file_mask",
            "result.verbs != 8",
            "result.invalid_cases != 11",
            "result.protected_rejections != 4",
            "result.controller_events != 52",
        ),
        "controller replay",
    )
    if replay.count("result.verbs++;") != native["verbs"]:
        fail("controller replay verb count differs")
    if replay.count("result.invalid_cases++;") != native["invalid_cases"]:
        fail("controller replay invalid-case count differs")
    if (
        replay.count("result.protected_rejections++;")
        != native["protected_rejections"]
    ):
        fail("controller replay protected-rejection count differs")

    inventory_view = function_body(
        render_source, "static void draw_inventory("
    )
    require_tokens(
        inventory_view,
        (
            "game->economy_owner",
            "game->economy_section",
            "game->economy_cursor",
            "game_inventory_load(",
            "draw_equipment_preview(",
            "ammo->bundle",
            "item->power",
            "T MOVE 1",
            "R MOVE AMMO BUNDLE",
            "G DROP",
        ),
        "inventory presentation",
    )
    equipment_preview = function_body(
        render_source, "static void draw_equipment_preview("
    )
    require_tokens(
        equipment_preview,
        (
            "game_equipment_preview(",
            '"EQUIPPED"',
            '"OWNED"',
        ),
        "shared inventory equipment presentation",
    )
    terminal_view = function_body(
        render_source, "static void draw_terminal("
    )
    require_tokens(
        terminal_view,
        (
            "CHUM_TERMINAL_KEY_ITEMS",
            "game->key_item_mask",
            "member->matrix_file_mask",
            'file->mission_bound ? "MISSION" : "TRADE"',
            "T TRANSFER G DELETE Z SELL",
        ),
        "protected-record presentation",
    )
    delete_file = function_body(
        game_source, "game_event game_matrix_file_delete("
    )
    sell_file = function_body(
        game_source, "game_event game_matrix_file_sell("
    )
    require_tokens(
        delete_file,
        ("file->mission_bound", "Mission-bound data cannot be deleted."),
        "mission-file delete protection",
    )
    require_tokens(
        sell_file,
        ("file->mission_bound", "Mission-bound data cannot be sold."),
        "mission-file sale protection",
    )

    require_tokens(
        main_source,
        (
            "--inventory-verbs-test",
            "inventory_verbs_test(",
            "PASS inventory-verbs",
        ),
        "inventory verbs CLI",
    )
    require_tokens(
        makefile,
        (
            "test-inventory-verbs:",
            "inventory-verbs-policy:",
            "$(INVENTORY_VERBS_CHECKER)",
        ),
        "inventory verbs build",
    )
    require_tokens(
        readme,
        (
            "packaging/inventory-verbs-policy.json",
            "make test-inventory-verbs",
        ),
        "inventory verbs documentation",
    )
    require_tokens(
        package_source,
        ('"packaging/inventory-verbs-policy.json"',),
        "release package",
    )

    return {
        "verbs": len(normalized_verbs),
        "invalid_cases": len(normalized_invalid),
        "protected_records": len(normalized_protected),
        "protected_rejections": native["protected_rejections"],
        "controller_events": native["controller_events"],
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Validate Chumrunner's controller-only inventory verb policy"
        )
    )
    parser.add_argument(
        "policy",
        type=Path,
        help="path to inventory-verbs-policy.json",
    )
    parser.add_argument(
        "--project-root",
        type=Path,
        default=Path("."),
        help="project root containing source and tests",
    )
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        result = validate(
            json.loads(
                args.policy.resolve().read_text(encoding="utf-8")
            ),
            game_source=(root / "src/game.c").read_text(
                encoding="utf-8"
            ),
            main_source=(root / "src/main.c").read_text(
                encoding="utf-8"
            ),
            render_source=(root / "src/render.c").read_text(
                encoding="utf-8"
            ),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            package_source=(
                root / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"inventory verbs policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS inventory-verbs-policy "
        f"verbs={result['verbs']} "
        f"invalid={result['invalid_cases']} "
        f"protected-records={result['protected_records']} "
        f"protected={result['protected_rejections']} "
        f"controller-events={result['controller_events']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
