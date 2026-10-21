#!/usr/bin/env python3
"""Validate the exhaustive gameplay failure and recovery contract."""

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
    "currency",
    "cases",
    "travel_fallback",
    "native_test",
}
CASE_KEYS = {
    "id",
    "category",
    "trigger",
    "terminal_state",
    "expected_costs",
}
COST_KEYS = {
    "credits",
    "campaign_hours",
    "reputation",
    "loyalty",
    "deck_condition",
}
TRAVEL_FALLBACK = {
    "area_count": 8,
    "zero_credit_return_routes": 7,
    "paid_return_fare": 8,
    "refused_fare_credit_delta": 0,
    "physical_route_credit_delta": 0,
    "physical_route_hours": 1,
}
NATIVE_TEST = {
    "function": "game_failure_selftest",
    "command": "--failure-test",
    "make_target": "test-failures",
    "cases": 10,
    "combat_losses": 6,
    "run_failures": 3,
    "travel_exhaustion": 1,
    "roundtrips": 16,
}
EXPECTED_CASES = (
    {
        "id": "enemy-crew-wipe",
        "category": "combat-loss",
        "trigger": "enemy_turn",
        "terminal_state": "safehouse-active",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": 12,
            "reputation": -1,
            "loyalty": 0,
            "deck_condition": 0,
        },
    },
    {
        "id": "battlefield-hazard-wipe",
        "category": "combat-loss",
        "trigger": "move_tactical",
        "terminal_state": "safehouse-active",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": 12,
            "reputation": -1,
            "loyalty": 0,
            "deck_condition": 0,
        },
    },
    {
        "id": "spell-drain-wipe",
        "category": "combat-loss",
        "trigger": "game_spell_cast",
        "terminal_state": "safehouse-active",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": 12,
            "reputation": -1,
            "loyalty": 0,
            "deck_condition": 0,
        },
    },
    {
        "id": "role-channel-wipe",
        "category": "combat-loss",
        "trigger": "game_tactical_action",
        "terminal_state": "safehouse-active",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": 12,
            "reputation": -1,
            "loyalty": 0,
            "deck_condition": 0,
        },
    },
    {
        "id": "facility-magic-drain-wipe",
        "category": "combat-loss",
        "trigger": "game_facility_magic",
        "terminal_state": "safehouse-active",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": 13,
            "reputation": -1,
            "loyalty": 0,
            "deck_condition": 0,
        },
    },
    {
        "id": "matrix-dumpshock-wipe",
        "category": "combat-loss",
        "trigger": "game_matrix_disconnect",
        "terminal_state": "safehouse-active",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": 12,
            "reputation": -1,
            "loyalty": 0,
            "deck_condition": "-max(4, matrix_tier * 2)",
        },
    },
    {
        "id": "tactical-withdrawal",
        "category": "run-failure",
        "trigger": "escape_encounter",
        "terminal_state": "world-retry",
        "expected_costs": {
            "credits": (
                "-(8 + alert * 4 + reinforcement_waves * 3 + "
                "escape_pressure * 2)"
            ),
            "campaign_hours": "1 + (alert >= alarmed)",
            "reputation": 0,
            "loyalty": -1,
            "deck_condition": 0,
        },
    },
    {
        "id": "contract-failure-settlement",
        "category": "run-failure",
        "trigger": "game_contract_settle",
        "terminal_state": "settled-new-work",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": 0,
            "reputation": -1,
            "loyalty": -2,
            "deck_condition": 0,
        },
    },
    {
        "id": "contract-expiry-settlement",
        "category": "run-failure",
        "trigger": "game_advance_campaign_time",
        "terminal_state": "settled-new-work",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": "deadline + 1",
            "reputation": -1,
            "loyalty": -1,
            "deck_condition": 0,
        },
    },
    {
        "id": "zero-credit-return-routes",
        "category": "travel-exhaustion",
        "trigger": "transit_service",
        "terminal_state": "previous-district",
        "expected_costs": {
            "credits": 0,
            "campaign_hours": 1,
            "reputation": 0,
            "loyalty": 0,
            "deck_condition": 0,
        },
    },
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
    index = start
    while index < len(source):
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
        index += 1
    fail(f"function body is unterminated: {marker}")


def validate(
    matrix: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    makefile: str,
) -> dict[str, int]:
    root = exact_object(matrix, ROOT_KEYS, "failure recovery matrix")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-WORLD-007":
        fail("requirement_id must be CR-WORLD-007")
    if root["currency"] != "credits":
        fail("currency must be credits")

    cases = root["cases"]
    if not isinstance(cases, list):
        fail("cases must be a list")
    if len(cases) != len(EXPECTED_CASES):
        fail(f"cases must contain exactly {len(EXPECTED_CASES)} entries")
    seen: set[str] = set()
    for index, (actual_value, expected) in enumerate(
        zip(cases, EXPECTED_CASES, strict=True)
    ):
        actual = exact_object(actual_value, CASE_KEYS, f"case {index}")
        exact_object(
            actual["expected_costs"], COST_KEYS,
            f"case {actual.get('id')} expected_costs",
        )
        identifier = actual.get("id")
        if not isinstance(identifier, str) or not re.fullmatch(
            r"[a-z0-9]+(?:-[a-z0-9]+)*", identifier
        ):
            fail(f"case {index} id is invalid")
        if identifier in seen:
            fail(f"duplicate case id: {identifier}")
        seen.add(identifier)
        if actual != expected:
            fail(f"case contract differs: {identifier}")

    travel = exact_object(
        root["travel_fallback"],
        set(TRAVEL_FALLBACK),
        "travel_fallback",
    )
    if travel != TRAVEL_FALLBACK:
        fail("travel_fallback differs from the locked route and cost contract")
    native = exact_object(
        root["native_test"], set(NATIVE_TEST), "native_test"
    )
    if native != NATIVE_TEST:
        fail("native_test differs from the locked replay contract")

    report_match = re.search(
        r"typedef\s+struct\s+chum_failure_report\s*\{(.*?)\}\s*"
        r"chum_failure_report\s*;",
        header,
        flags=re.DOTALL,
    )
    if report_match is None:
        fail("chum_failure_report declaration is missing")
    for field in (
        "cases",
        "combat_losses",
        "run_failures",
        "travel_exhaustion",
        "zero_credit_routes",
        "roundtrips",
    ):
        if re.search(rf"\bint\s+{field}\s*;", report_match.group(1)) is None:
            fail(f"chum_failure_report field is missing: {field}")
    if "bool game_failure_selftest(" not in header:
        fail("game_failure_selftest declaration is missing")

    replay = function_body(game_source, "bool game_failure_selftest(")
    for case in EXPECTED_CASES:
        if f'"{case["id"]}"' not in replay:
            fail(f"native replay is missing case: {case['id']}")
    for token in (
        "result.cases != 10",
        "result.combat_losses != 6",
        "result.run_failures != 3",
        "result.travel_exhaustion != 1",
        "result.roundtrips != 16",
        "failure_round_trip(",
    ):
        if token not in replay:
            fail(f"native replay coverage assertion is missing: {token}")

    recovery = function_body(
        game_source,
        "void restore_crew_after_failure(game_state *game)\n{",
    )
    for token in (
        "game->area_id = 0",
        "game->mode = GAME_MODE_WORLD",
        "game->facility_route = CHUM_FACILITY_FAILED",
        "game->reputation--",
        "game_advance_campaign_time(game, CHUM_RECOVERY_WIPE_HOURS)",
    ):
        if token not in recovery:
            fail(f"safehouse recovery operation is missing: {token}")
    for marker in (
        "game_event game_facility_magic(",
        "game_event game_spell_cast(",
        "game_event game_tactical_action(",
        "game_event game_matrix_disconnect(",
    ):
        if "restore_crew_after_failure(" not in function_body(
            game_source, marker
        ):
            fail(f"total-loss recovery is missing from {marker}")

    if NATIVE_TEST["command"] not in main_source:
        fail("failure test command is not wired into the CLI")
    if "PASS failure-recovery" not in main_source:
        fail("failure test report is not wired into the CLI")
    if re.search(
        rf"^{re.escape(str(NATIVE_TEST['make_target']))}\s*:",
        makefile,
        flags=re.MULTILINE,
    ) is None:
        fail("failure test Make target is missing")
    if "./$(BIN) --failure-test" not in makefile:
        fail("failure test command is missing from the Make target")

    return {
        "cases": len(cases),
        "combat_losses": sum(
            case["category"] == "combat-loss" for case in cases
        ),
        "run_failures": sum(
            case["category"] == "run-failure" for case in cases
        ),
        "travel_exhaustion": sum(
            case["category"] == "travel-exhaustion" for case in cases
        ),
        "zero_credit_routes": travel["zero_credit_return_routes"],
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
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"failure recovery matrix error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS failure-recovery-matrix "
        f"cases={report['cases']} combat={report['combat_losses']} "
        f"runs={report['run_failures']} travel={report['travel_exhaustion']} "
        f"zero-credit-routes={report['zero_credit_routes']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
