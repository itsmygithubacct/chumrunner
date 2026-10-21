#!/usr/bin/env python3
"""Validate the crew-loyalty event, threshold, and persistence contract."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "bounds",
    "sources",
    "thresholds",
    "persistence",
    "native_test",
}
BOUND_KEYS = {
    "minimum",
    "maximum",
    "authored_delta_minimum",
    "authored_delta_maximum",
}
SOURCE_KEYS = {"id", "events", "runtime", "scope"}
THRESHOLD_KEYS = {
    "id",
    "minimum",
    "maximum",
    "contract_fee_percent",
    "ending_eligible",
}
PERSISTENCE_KEYS = {
    "save_version",
    "payload_bytes",
    "field",
    "roundtrips",
}
NATIVE_KEYS = {
    "function",
    "command",
    "make_target",
    "sources",
    "table_cases",
    "positive_cases",
    "negative_cases",
    "clamp_cases",
    "threshold_checks",
    "integration_paths",
    "roundtrips",
}
EXPECTED_BOUNDS = {
    "minimum": 0,
    "maximum": 10,
    "authored_delta_minimum": -5,
    "authored_delta_maximum": 5,
}
EXPECTED_SOURCES = [
    {
        "id": "pay",
        "events": {"pay": 1},
        "runtime": "runner_contract_service",
        "scope": "paid-rehiring",
    },
    {
        "id": "abandonment",
        "events": {"abandonment": -1},
        "runtime": "escape_encounter",
        "scope": "downed-runner-on-withdrawal",
    },
    {
        "id": "friendly-harm",
        "events": {"friendly_harm": -2},
        "runtime": "use_tactical_item",
        "scope": "allied-frag-blast",
    },
    {
        "id": "mission-outcome",
        "events": {
            "success": 1,
            "partial": -1,
            "failure": -2,
            "expired": -1,
        },
        "runtime": "apply_generated_contract_loyalty",
        "scope": "generated-contract-settlement",
    },
    {
        "id": "dialogue-choice",
        "events": {"dialogue": "authored--5-to-5"},
        "runtime": "game_dialogue_choose",
        "scope": "authored-runner-choice",
    },
    {
        "id": "dismissal",
        "events": {"dismissal": -1},
        "runtime": "runner_contract_service",
        "scope": "dismissed-runner",
    },
]
EXPECTED_THRESHOLDS = [
    {
        "id": "strained",
        "minimum": 0,
        "maximum": 2,
        "contract_fee_percent": 150,
        "ending_eligible": False,
    },
    {
        "id": "professional",
        "minimum": 3,
        "maximum": 6,
        "contract_fee_percent": 100,
        "ending_eligible": False,
    },
    {
        "id": "trusted",
        "minimum": 7,
        "maximum": 10,
        "contract_fee_percent": 80,
        "ending_eligible": True,
    },
]
EXPECTED_PERSISTENCE = {
    "save_version": 17,
    "payload_bytes": 4096,
    "field": "crew[].loyalty",
    "roundtrips": 1,
}
EXPECTED_NATIVE = {
    "function": "game_loyalty_selftest",
    "command": "--loyalty-test",
    "make_target": "test-loyalty",
    "sources": 6,
    "table_cases": 12,
    "positive_cases": 3,
    "negative_cases": 6,
    "clamp_cases": 3,
    "threshold_checks": 9,
    "integration_paths": 6,
    "roundtrips": 1,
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


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    contract_source: str,
    render_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    package_source: str,
    profile: object,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "loyalty policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-RUNNER-007":
        fail("requirement_id must be CR-RUNNER-007")
    bounds = exact_object(checked["bounds"], BOUND_KEYS, "bounds")
    if bounds != EXPECTED_BOUNDS:
        fail("loyalty bounds contract differs")

    sources = checked["sources"]
    if not isinstance(sources, list) or len(sources) != 6:
        fail("sources must contain exactly six records")
    normalized_sources = [
        exact_object(source, SOURCE_KEYS, f"source {index}")
        for index, source in enumerate(sources)
    ]
    if normalized_sources != EXPECTED_SOURCES:
        fail("loyalty source contract differs")

    thresholds = checked["thresholds"]
    if not isinstance(thresholds, list) or len(thresholds) != 3:
        fail("thresholds must contain exactly three records")
    normalized_thresholds = [
        exact_object(threshold, THRESHOLD_KEYS, f"threshold {index}")
        for index, threshold in enumerate(thresholds)
    ]
    if normalized_thresholds != EXPECTED_THRESHOLDS:
        fail("loyalty threshold contract differs")
    if thresholds[0]["minimum"] != bounds["minimum"] or \
            thresholds[-1]["maximum"] != bounds["maximum"] or \
            any(
                thresholds[index]["maximum"] + 1 !=
                thresholds[index + 1]["minimum"]
                for index in range(len(thresholds) - 1)
            ):
        fail("loyalty thresholds are not contiguous")

    persistence = exact_object(
        checked["persistence"], PERSISTENCE_KEYS, "persistence"
    )
    if persistence != EXPECTED_PERSISTENCE:
        fail("loyalty persistence contract differs")
    native = exact_object(
        checked["native_test"], NATIVE_KEYS, "native_test"
    )
    if native != EXPECTED_NATIVE:
        fail("native loyalty-test contract differs")

    require_tokens(
        header,
        (
            "typedef enum chum_loyalty_event",
            "typedef enum chum_loyalty_band",
            "typedef struct chum_loyalty_report",
            "game_loyalty_change(",
            "game_runner_contract_cost(",
            "game_loyalty_selftest(",
        ),
        "public loyalty API",
    )
    change = function_body(game_source, "int game_loyalty_change(")
    require_tokens(
        change,
        (
            "loyalty_event_delta(",
            "clamp_int(",
            "0, CHUM_MAX_LOYALTY",
        ),
        "bounded loyalty mutation",
    )
    band = function_body(
        game_source, "chum_loyalty_band game_loyalty_band_for("
    )
    require_tokens(
        band,
        (
            "loyalty <= 2",
            "CHUM_LOYALTY_STRAINED",
            "loyalty <= 6",
            "CHUM_LOYALTY_PROFESSIONAL",
            "CHUM_LOYALTY_TRUSTED",
        ),
        "loyalty thresholds",
    )
    quote = function_body(
        game_source, "int member_contract_cost("
    )
    require_tokens(
        quote,
        (
            "CHUM_LOYALTY_STRAINED",
            "fee / 2",
            "CHUM_LOYALTY_TRUSTED",
            "fee / 5",
        ),
        "contract quote thresholds",
    )
    runner_quote = function_body(
        game_source, "int game_runner_contract_cost("
    )
    recruit_quote = function_body(
        game_source, "int game_recruit_contract_cost("
    )
    require_tokens(
        runner_quote,
        ("member_contract_cost(&game->crew[crew_index])",),
        "active-runner contract quote",
    )
    require_tokens(
        recruit_quote,
        ("member_contract_cost(game_roster_member(game, runner_id))",),
        "reserve-runner contract quote",
    )
    service = function_body(
        game_source, "static game_event runner_contract_service("
    )
    require_tokens(
        service,
        (
            "game_runner_contract_cost(",
            "CHUM_LOYALTY_PAY",
            "CHUM_LOYALTY_DISMISSAL",
        ),
        "pay and dismissal integrations",
    )
    escape = function_body(
        game_source, "game_event escape_encounter("
    )
    require_tokens(
        escape,
        ("CHUM_LOYALTY_ABANDONMENT", "game_loyalty_change("),
        "abandonment integration",
    )
    item = function_body(
        game_source, "static game_event use_tactical_item("
    )
    require_tokens(
        item,
        (
            "CHUM_LOYALTY_FRIENDLY_HARM",
            "friendly->hp",
            "friendly->status = CHUM_STATUS_BURNING",
        ),
        "friendly-harm integration",
    )
    dialogue = function_body(
        game_source, "game_event game_dialogue_choose("
    )
    require_tokens(
        dialogue,
        ("CHUM_LOYALTY_DIALOGUE", "game_loyalty_change("),
        "dialogue integration",
    )
    finale = function_body(
        game_source, "int finale_ending_cinematic("
    )
    require_tokens(
        finale,
        ("game_loyalty_band_for(", "CHUM_LOYALTY_TRUSTED"),
        "trusted-ending threshold",
    )
    outcome = function_body(
        contract_source,
        "static void apply_generated_contract_loyalty(",
    )
    require_tokens(
        outcome,
        (
            "CHUM_CONTRACT_GENERATED",
            "CHUM_LOYALTY_MISSION_SUCCESS",
            "CHUM_LOYALTY_MISSION_PARTIAL",
            "CHUM_LOYALTY_MISSION_FAILURE",
            "CHUM_LOYALTY_ABANDONMENT",
            "game_loyalty_change(",
        ),
        "mission-outcome integration",
    )
    selftest = function_body(
        game_source, "bool game_loyalty_selftest("
    )
    require_tokens(
        selftest,
        (
            "static const loyalty_case cases[]",
            "CHUM_LOYALTY_PAY",
            "CHUM_LOYALTY_ABANDONMENT",
            "CHUM_LOYALTY_FRIENDLY_HARM",
            "CHUM_LOYALTY_MISSION_SUCCESS",
            "CHUM_LOYALTY_MISSION_PARTIAL",
            "CHUM_LOYALTY_MISSION_FAILURE",
            "CHUM_LOYALTY_DIALOGUE",
            "CHUM_LOYALTY_DISMISSAL",
            "game_save_encode(",
            "game_save_decode(",
            "memcmp(",
        ),
        "table-driven loyalty selftest",
    )
    require_tokens(
        render_source,
        (
            "game_loyalty_band_name(",
            "game_recruit_contract_cost(",
        ),
        "visible loyalty threshold",
    )
    require_tokens(
        main_source,
        ("--loyalty-test", "loyalty_test()"),
        "loyalty command",
    )
    require_tokens(
        makefile,
        (
            "LOYALTY_POLICY :=",
            "test-loyalty:",
            "loyalty-policy:",
            "--loyalty-test",
        ),
        "loyalty make targets",
    )
    require_tokens(
        readme,
        (
            "STRAINED",
            "PROFESSIONAL",
            "TRUSTED",
            "make loyalty-policy",
        ),
        "public loyalty documentation",
    )
    if '"packaging/loyalty-policy.json"' not in package_source:
        fail("release package omits loyalty policy")

    if not isinstance(profile, dict) or \
            not isinstance(profile.get("requirements"), list):
        fail("full parity profile is invalid")
    matching = [
        row for row in profile["requirements"]
        if isinstance(row, dict) and row.get("id") == "CR-RUNNER-007"
    ]
    if len(matching) != 1 or matching[0].get("status") != "DONE":
        fail("CR-RUNNER-007 is not DONE in the parity profile")
    evidence = matching[0].get("evidence")
    for path in (
        "packaging/loyalty-policy.json",
        "tools/check_loyalty_policy.py",
        "tests/test_loyalty_policy.py",
    ):
        if not isinstance(evidence, list) or path not in evidence:
            fail(f"CR-RUNNER-007 evidence is missing: {path}")

    return {
        "sources": len(sources),
        "thresholds": len(thresholds),
        "table_cases": native["table_cases"],
        "integration_paths": native["integration_paths"],
        "roundtrips": persistence["roundtrips"],
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        report = validate(
            json.loads(args.policy.read_text(encoding="utf-8")),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            contract_source=(
                root / "src/contracts.c"
            ).read_text(encoding="utf-8"),
            render_source=read_source(root, "src/render.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            package_source=(
                root / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
            profile=json.loads(
                (root / "packaging/full-parity-profile.json").read_text(
                    encoding="utf-8"
                )
            ),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"loyalty policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS loyalty-policy "
        f"sources={report['sources']} thresholds={report['thresholds']} "
        f"cases={report['table_cases']} "
        f"integrations={report['integration_paths']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
