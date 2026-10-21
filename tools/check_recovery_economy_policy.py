#!/usr/bin/env python3
"""Validate healing, stabilization, and post-run recovery economics."""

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
    "constants",
    "healing_routes",
    "stabilization_paths",
    "persistent_wounds",
    "armor_model",
    "soak",
    "acceptance",
    "native_test",
}
CONSTANTS = {
    "rest_credits": 20,
    "rest_hours": 8,
    "clinic_credits": 45,
    "crew_wipe_hours": 12,
}
HEALING_ROUTES = (
    {
        "id": "medpatch",
        "scope": "single-runner",
        "effect": "physical-condition",
        "resource": "owned-consumable",
        "cost": 1,
        "power": 30,
        "price": 18,
    },
    {
        "id": "stitch-light",
        "scope": "caster",
        "effect": "physical-condition",
        "resource": "stun-drain",
        "minimum_cost": 1,
        "training_price": 80,
    },
    {
        "id": "safehouse-rest",
        "scope": "active-roster",
        "effect": "partial-condition-and-recovery-step",
        "resource": "credits-and-time",
        "credits": 20,
        "hours": 8,
    },
    {
        "id": "trauma-clinic",
        "scope": "single-runner",
        "effect": "full-condition-and-recovery",
        "resource": "credits",
        "credits": 45,
    },
)
STABILIZATION_PATHS = (
    {
        "id": "encounter-victory",
        "trigger": "downed-runner-after-victory",
        "result": "recovering",
        "physical_condition": "one-quarter-maximum-minimum-one",
        "stun": "below-maximum",
        "recovery_runs": 1,
    },
    {
        "id": "total-crew-loss",
        "trigger": "no-conscious-runner",
        "result": "safehouse-active-wounded",
        "physical_condition": "one-half-maximum-minimum-one",
        "stun": "one-half-maximum",
        "credits": 0,
        "hours": 12,
        "reputation": "minus-one-if-positive",
    },
)
PERSISTENT_WOUNDS = {
    "fields": ["hp", "stun", "runner_state", "recovery_runs"],
    "save_version": 17,
    "roundtrips": 1,
    "clearing_routes": ["safehouse-rest", "trauma-clinic"],
}
ARMOR_MODEL = {
    "degradation": "not-used",
    "behavior": "static-mitigation",
    "mutation_checks": 1,
}
SOAK = {
    "profiles": [
        {
            "id": "zero-credit-resume",
            "starting_credits": 0,
            "followup": "playable-work",
        },
        {
            "id": "exact-rest-budget",
            "starting_credits": 20,
            "followup": "safehouse-rest",
        },
        {
            "id": "exact-clinic-budget",
            "starting_credits": 45,
            "followup": "trauma-clinic",
        },
    ],
    "cycles_per_profile": 256,
    "total_cycles": 768,
    "zero_credit_recoveries": 256,
    "costed_recoveries": 768,
}
ACCEPTANCE = {
    "healing_routes": 4,
    "stabilization_paths": 2,
    "persistent_wound_checks": 4,
    "resource_cost_checks": 4,
    "soak_profiles": 3,
    "soak_cycles": 768,
    "zero_credit_recoveries": 256,
    "costed_recoveries": 768,
    "static_armor_checks": 1,
    "roundtrips": 1,
}
NATIVE_TEST = {
    "function": "game_recovery_economy_selftest",
    "command": "--recovery-economy-test",
    "make_target": "test-recovery-economy",
    **ACCEPTANCE,
}
PROFILE_EVIDENCE = {
    "content/campaign.json",
    "src/game.h",
    "src/game.c",
    "src/contracts.c",
    "src/main.c",
    "src/render.c",
    "packaging/recovery-economy-policy.json",
    "packaging/failure-recovery-matrix.json",
    "tools/check_recovery_economy_policy.py",
    "tests/test_recovery_economy_policy.py",
    "Makefile",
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
            f"{label} keys differ: "
            f"missing={sorted(keys - set(value))} "
            f"extra={sorted(set(value) - keys)}"
        )
    return value


def exact_sequence(
    value: object, expected: tuple[dict[str, object], ...], label: str
) -> list[object]:
    if not isinstance(value, list) or len(value) != len(expected):
        fail(f"{label} must contain exactly {len(expected)} entries")
    if value != list(expected):
        fail(f"{label} differs from the locked recovery contract")
    return value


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


def record_by_id(
    content: object, collection: str, record_id: str
) -> dict[str, object]:
    if not isinstance(content, dict):
        fail("campaign content must be an object")
    records = content.get(collection)
    if not isinstance(records, list):
        fail(f"campaign content has no {collection} list")
    matches = [
        record
        for record in records
        if isinstance(record, dict) and record.get("id") == record_id
    ]
    if len(matches) != 1:
        fail(f"{collection} must contain exactly one {record_id}")
    return matches[0]


def validate(
    policy: object,
    *,
    content: object,
    header: str,
    game_source: str,
    contracts_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    profile: object,
    failure_matrix: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "recovery economy policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-COMBAT-010":
        fail("requirement_id must be CR-COMBAT-010")

    constants = exact_object(
        root["constants"], set(CONSTANTS), "recovery constants"
    )
    if constants != CONSTANTS:
        fail("recovery constants differ from the locked cost contract")
    routes = exact_sequence(
        root["healing_routes"], HEALING_ROUTES, "healing_routes"
    )
    stabilization = exact_sequence(
        root["stabilization_paths"],
        STABILIZATION_PATHS,
        "stabilization_paths",
    )
    wounds = exact_object(
        root["persistent_wounds"],
        set(PERSISTENT_WOUNDS),
        "persistent_wounds",
    )
    if wounds != PERSISTENT_WOUNDS:
        fail("persistent_wounds differs from the locked save contract")
    armor = exact_object(
        root["armor_model"], set(ARMOR_MODEL), "armor_model"
    )
    if armor != ARMOR_MODEL:
        fail("armor_model differs from static mitigation")
    soak = exact_object(root["soak"], set(SOAK), "soak")
    if soak != SOAK:
        fail("soak differs from the locked recovery profiles")
    acceptance = exact_object(
        root["acceptance"], set(ACCEPTANCE), "acceptance"
    )
    if acceptance != ACCEPTANCE:
        fail("acceptance differs from the locked recovery coverage")
    native = exact_object(
        root["native_test"], set(NATIVE_TEST), "native_test"
    )
    if native != NATIVE_TEST:
        fail("native_test differs from the locked recovery replay")

    medpatch = record_by_id(content, "items", "medpatch")
    if (
        medpatch.get("kind") != "consumable"
        or medpatch.get("power") != 30
        or medpatch.get("price") != 18
    ):
        fail("medpatch must remain a priced finite healing consumable")
    healing_spell = record_by_id(content, "spells", "stitch-light")
    if (
        healing_spell.get("role") != "healing"
        or healing_spell.get("drain") != 4
        or healing_spell.get("price") != 80
    ):
        fail("stitch-light must retain training price and Stun drain")

    for token in (
        "CHUM_RECOVERY_REST_COST = 20",
        "CHUM_RECOVERY_REST_HOURS = 8",
        "CHUM_RECOVERY_CLINIC_COST = 45",
        "CHUM_RECOVERY_WIPE_HOURS = 12",
        "typedef struct chum_recovery_economy_report",
        "game_recovery_economy_selftest(",
    ):
        if token not in header:
            fail(f"public recovery contract is missing: {token}")
    report_match = re.search(
        r"typedef\s+struct\s+chum_recovery_economy_report\s*\{"
        r"(.*?)\}\s*chum_recovery_economy_report\s*;",
        header,
        flags=re.DOTALL,
    )
    if report_match is None:
        fail("chum_recovery_economy_report declaration is missing")
    for field in ACCEPTANCE:
        if re.search(
            rf"\bint\s+{re.escape(field)}\s*;", report_match.group(1)
        ) is None:
            fail(f"recovery report field is missing: {field}")

    inventory_use = function_body(
        game_source, "game_event game_inventory_use("
    )
    for token in (
        "member->inventory[item_id]--",
        "game_content_item(item_id)->power",
        "member->hp < member->max_hp",
    ):
        if token not in inventory_use:
            fail(f"finite medpatch route is missing: {token}")
    spell_cast = function_body(game_source, "game_event game_spell_cast(")
    for token in (
        "drain = spell_drain(member, spell)",
        "add_stun(game, crew_index, drain)",
        "spell->role == CHUM_SPELL_HEALING",
        "member->hp += maximum_int(0, restored)",
    ):
        if token not in spell_cast:
            fail(f"healing spell cost is missing: {token}")
    rest = function_body(
        game_source,
        "game_event rest_at_safehouse(game_state *game)\n{",
    )
    for token in (
        "CHUM_RECOVERY_REST_COST",
        "game->credits -= cost",
        "game_advance_campaign_time(game, CHUM_RECOVERY_REST_HOURS)",
        "member->runner_state = CHUM_RUNNER_RECOVERING",
        "member->recovery_runs = 1",
    ):
        if token not in rest:
            fail(f"safehouse recovery route is missing: {token}")
    clinic = function_body(
        game_source, "static game_event clinic_service("
    )
    for token in (
        "CHUM_RECOVERY_CLINIC_COST",
        "game->credits -= cost",
        "member->hp = member->max_hp",
        "member->stun = 0",
        "member->runner_state = CHUM_RUNNER_ACTIVE",
        "member->recovery_runs = 0",
    ):
        if token not in clinic:
            fail(f"clinic recovery route is missing: {token}")
    victory = function_body(
        game_source, "void finish_encounter(game_state *game)\n{"
    )
    for token in (
        "member->max_hp / 4",
        "member->max_stun / 2",
        "member->runner_state = CHUM_RUNNER_RECOVERING",
        "member->recovery_runs = 1",
    ):
        if token not in victory:
            fail(f"victory stabilization is missing: {token}")
    crew_loss = function_body(
        game_source,
        "void restore_crew_after_failure(game_state *game)\n{",
    )
    for token in (
        "member->max_hp / 2",
        "member->max_stun / 2",
        "game->reputation--",
        "game_advance_campaign_time(game, CHUM_RECOVERY_WIPE_HOURS)",
    ):
        if token not in crew_loss:
            fail(f"crew-loss recovery cost is missing: {token}")
    damage = function_body(
        game_source, "void damage_crew(game_state *game,"
    )
    if "raw_damage - member_armor(target)" not in damage:
        fail("static armor mitigation is missing")
    if "armor_id =" in damage or "owned_equipment_mask" in damage:
        fail("armor damage unexpectedly mutates an undeclared condition")

    if "#define GAME_SAVE_VERSION UINT32_C(17)" not in game_source:
        fail("persistent wound policy requires save version 17")
    for token in (
        "write_int(payload, &offset, member->hp)",
        "write_int(payload, &offset, member->stun)",
        "write_int(payload, &offset, member->recovery_runs)",
        "write_int(payload, &offset, (int)member->runner_state)",
        "&member->hp",
        "&member->stun",
        "&member->recovery_runs",
        "member->runner_state = (chum_runner_state)runner_state",
    ):
        if token not in game_source:
            fail(f"persistent wound save field is missing: {token}")

    if "CHUM_CAMPAIGN_HOUR_MAX 999999" not in contracts_source:
        fail("campaign time does not retain a bounded recovery cost")
    replay = function_body(
        game_source, "bool game_recovery_economy_selftest("
    )
    for token in (
        "result.healing_routes != 4",
        "result.stabilization_paths != 2",
        "result.persistent_wound_checks != 4",
        "result.resource_cost_checks != 4",
        "result.soak_profiles != 3",
        "result.soak_cycles != 768",
        "result.zero_credit_recoveries != 256",
        "result.costed_recoveries != 768",
        "result.static_armor_checks != 1",
        "result.roundtrips != 1",
        "game_inventory_use(&game, 0, 0)",
        "game_spell_cast(&game, 0)",
        "finish_encounter(&game)",
        "restore_crew_after_failure(&game)",
        "game_begin_encounter(&game)",
        "game_save_encode(&game, first)",
    ):
        if token not in replay:
            fail(f"native recovery soak is missing: {token}")

    if not isinstance(failure_matrix, dict) or not isinstance(
        failure_matrix.get("cases"), list
    ):
        fail("failure recovery matrix has no cases")
    combat_hours = [
        case.get("expected_costs", {}).get("campaign_hours")
        for case in failure_matrix["cases"]
        if isinstance(case, dict) and case.get("category") == "combat-loss"
    ]
    if combat_hours != [12, 12, 12, 12, 13, 12]:
        fail("combat-loss matrix does not include crew-wipe recovery time")

    if NATIVE_TEST["command"] not in main_source:
        fail("recovery-economy CLI command is missing")
    if "PASS recovery-economy" not in main_source:
        fail("recovery-economy CLI report is missing")
    for token in (
        "test-recovery-economy:",
        "./$(BIN) --recovery-economy-test",
        "recovery-economy-policy:",
    ):
        if token not in makefile:
            fail(f"recovery-economy Make wiring is missing: {token}")
    for token in (
        "CHUM_RECOVERY_REST_COST",
        "CHUM_RECOVERY_CLINIC_COST",
    ):
        if token not in render_source:
            fail(f"rendered recovery price is not shared: {token}")
    for token in (
        "12 recovery hours",
        "static rather than degradable",
        "make recovery-economy-policy",
        "make test-recovery-economy",
    ):
        if token.lower() not in readme.lower():
            fail(f"README recovery documentation is missing: {token}")

    if not isinstance(profile, dict) or not isinstance(
        profile.get("requirements"), list
    ):
        fail("full parity profile has no requirements list")
    profile_row = next(
        (
            row
            for row in profile["requirements"]
            if isinstance(row, dict) and row.get("id") == "CR-COMBAT-010"
        ),
        None,
    )
    if profile_row is None or profile_row.get("status") != "DONE":
        fail("CR-COMBAT-010 is not DONE in the parity profile")
    evidence = profile_row.get("evidence")
    if not isinstance(evidence, list) or not PROFILE_EVIDENCE.issubset(
        set(evidence)
    ):
        fail("CR-COMBAT-010 evidence is incomplete")
    policy_path = "packaging/recovery-economy-policy.json"
    if not isinstance(provenance, dict) or (
        policy_path not in provenance.get("required_archive_paths", [])
    ):
        fail("release provenance does not require the recovery policy")
    if f'"{policy_path}"' not in package_source:
        fail("release package omits the recovery policy")

    return {
        "healing": len(routes),
        "stabilization": len(stabilization),
        "wounds": int(acceptance["persistent_wound_checks"]),
        "resource_costs": int(acceptance["resource_cost_checks"]),
        "profiles": len(soak["profiles"]),
        "cycles": int(soak["total_cycles"]),
        "zero_credit": int(soak["zero_credit_recoveries"]),
        "costed": int(soak["costed_recoveries"]),
        "static_armor": int(armor["mutation_checks"]),
        "roundtrips": int(wounds["roundtrips"]),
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
            content=json.loads(
                (root / "content/campaign.json").read_text(encoding="utf-8")
            ),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            contracts_source=(root / "src/contracts.c").read_text(
                encoding="utf-8"
            ),
            main_source=read_source(root, "src/main.c"),
            render_source=read_source(root, "src/render.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            profile=json.loads(
                (root / "packaging/full-parity-profile.json").read_text(
                    encoding="utf-8"
                )
            ),
            failure_matrix=json.loads(
                (root / "packaging/failure-recovery-matrix.json").read_text(
                    encoding="utf-8"
                )
            ),
            provenance=json.loads(
                (root / "packaging/release-provenance.json").read_text(
                    encoding="utf-8"
                )
            ),
            package_source=(root / "tools/package_release.py").read_text(
                encoding="utf-8"
            ),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"recovery economy policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS recovery-economy-policy "
        f"healing={report['healing']} "
        f"stabilization={report['stabilization']} "
        f"wounds={report['wounds']} "
        f"resource-costs={report['resource_costs']} "
        f"profiles={report['profiles']} cycles={report['cycles']} "
        f"zero-credit={report['zero_credit']} "
        f"costed={report['costed']} "
        f"static-armor={report['static_armor']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
