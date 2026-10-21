#!/usr/bin/env python3
"""Validate the runner-owned loadout and quick-action acceptance contract."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "ownership_families",
    "quick_actions",
    "operations",
    "save_contract",
    "native_test",
}
FAMILY_KEYS = {
    "id",
    "ownership_field",
    "selection_field",
    "transferability",
}
QUICK_KEYS = {
    "id",
    "value",
    "modes",
    "input",
    "ownership_guard",
    "runtime",
}
FAMILIES = (
    {
        "id": "consumables",
        "ownership_field": "inventory",
        "selection_field": "none",
        "transferability": "full",
    },
    {
        "id": "ammunition",
        "ownership_field": "ammo",
        "selection_field": "weapon_ammo",
        "transferability": "single-or-authored-bundle",
    },
    {
        "id": "weapons",
        "ownership_field": "owned_equipment_mask",
        "selection_field": "weapon_id",
        "transferability": "unequipped-only",
    },
    {
        "id": "armor",
        "ownership_field": "owned_equipment_mask",
        "selection_field": "armor_id",
        "transferability": "unequipped-only",
    },
    {
        "id": "cyberware",
        "ownership_field": "owned_equipment_mask",
        "selection_field": "installed_cyberware_mask",
        "transferability": "uninstalled-only",
    },
    {
        "id": "cyberdecks",
        "ownership_field": "deck_id",
        "selection_field": "deck_id",
        "transferability": "runner-bound",
    },
    {
        "id": "spells",
        "ownership_field": "known_spell_mask",
        "selection_field": "active_spell",
        "transferability": "learned-knowledge",
    },
    {
        "id": "programs",
        "ownership_field": "program_library_mask",
        "selection_field": "active_program_mask",
        "transferability": "licensed-library",
    },
)
QUICK_ACTIONS = (
    {
        "id": "weapon-cycle",
        "value": 0,
        "modes": ["world"],
        "input": "z",
        "ownership_guard": "owned_equipment_mask",
        "runtime": "game_cycle_loadout",
    },
    {
        "id": "armor-cycle",
        "value": 1,
        "modes": ["world"],
        "input": "x",
        "ownership_guard": "owned_equipment_mask",
        "runtime": "game_cycle_loadout",
    },
    {
        "id": "spell-cycle",
        "value": 2,
        "modes": ["world", "encounter"],
        "input": "c",
        "ownership_guard": "known_spell_mask",
        "runtime": "game_spell_select",
    },
    {
        "id": "spell-cast",
        "value": 3,
        "modes": ["encounter"],
        "input": "l",
        "ownership_guard": "known_spell_mask-and-active_spell",
        "runtime": "game_spell_cast",
    },
    {
        "id": "spell-release",
        "value": 4,
        "modes": ["world", "encounter"],
        "input": "u",
        "ownership_guard": "sustained_spell",
        "runtime": "game_spell_release",
    },
    {
        "id": "program-spoof",
        "value": 5,
        "modes": ["matrix"],
        "input": "1",
        "ownership_guard": "active_program_mask",
        "runtime": "game_matrix_action",
    },
    {
        "id": "program-sleaze",
        "value": 6,
        "modes": ["matrix"],
        "input": "2",
        "ownership_guard": "active_program_mask",
        "runtime": "game_matrix_action",
    },
    {
        "id": "program-spike",
        "value": 7,
        "modes": ["matrix"],
        "input": "3",
        "ownership_guard": "active_program_mask",
        "runtime": "game_matrix_action",
    },
)
OPERATIONS = {
    "transfer_api": "game_inventory_transfer",
    "equip_api": "game_equip",
    "spell_training_api": "game_spell_learn",
    "program_loadout_api": "game_program_toggle",
    "quick_action_api": "game_quick_action",
    "equipped_transfer_rejection": "atomic",
    "spell_program_isolation": "runner-local",
}
DURABLE_FIELDS = (
    "inventory",
    "ammo",
    "weapon_ammo",
    "owned_equipment_mask",
    "weapon_id",
    "armor_id",
    "cyberware_id",
    "deck_id",
    "known_spell_mask",
    "active_spell",
    "program_library_mask",
    "active_program_mask",
)
SAVE_CONTRACT = {
    "version": 17,
    "bytes": 4096,
    "runner_state_encoding": "existing-fields",
    "durable_fields": list(DURABLE_FIELDS),
    "roundtrips": 1,
}
NATIVE_TEST = {
    "function": "game_runner_loadout_selftest",
    "command": "--runner-loadout-test",
    "make_target": "test-runner-loadouts",
    "runners": 3,
    "ownership_families": 8,
    "transfer_paths": 4,
    "loadout_paths": 9,
    "quick_actions": 8,
    "ownership_rejections": 4,
    "controller_quick_actions": 8,
    "controller_rejections": 2,
    "roundtrips": 1,
}
PROFILE_EVIDENCE = {
    "src/game.h",
    "src/game.c",
    "src/main.c",
    "src/render.c",
    "packaging/runner-loadout-policy.json",
    "tools/check_runner_loadout_policy.py",
    "tests/test_runner_loadout_policy.py",
    "Makefile",
}


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(value: object, keys: set[str], label: str) -> dict[str, object]:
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
    start = source.find(marker)
    if start < 0:
        fail(f"function is missing: {marker}")
    brace = source.find("{", start)
    if brace < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    index = brace
    while index < len(source):
        char = source[index]
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
        index += 1
    fail(f"function body is unterminated: {marker}")


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    profile: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "runner loadout policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-RUNNER-010":
        fail("requirement_id must be CR-RUNNER-010")

    families = root["ownership_families"]
    if not isinstance(families, list) or len(families) != len(FAMILIES):
        fail(f"ownership_families must contain exactly {len(FAMILIES)} entries")
    for index, (actual_value, expected) in enumerate(
        zip(families, FAMILIES, strict=True)
    ):
        actual = exact_object(
            actual_value, FAMILY_KEYS, f"ownership family {index}"
        )
        if actual != expected:
            fail(f"ownership family differs: {actual.get('id')}")

    quick_actions = root["quick_actions"]
    if not isinstance(quick_actions, list) or (
        len(quick_actions) != len(QUICK_ACTIONS)
    ):
        fail(f"quick_actions must contain exactly {len(QUICK_ACTIONS)} entries")
    for index, (actual_value, expected) in enumerate(
        zip(quick_actions, QUICK_ACTIONS, strict=True)
    ):
        actual = exact_object(actual_value, QUICK_KEYS, f"quick action {index}")
        if actual != expected:
            fail(f"quick action differs: {actual.get('id')}")

    operations = exact_object(root["operations"], set(OPERATIONS), "operations")
    if operations != OPERATIONS:
        fail("operations differ from the locked loadout boundary")
    save_contract = exact_object(
        root["save_contract"], set(SAVE_CONTRACT), "save_contract"
    )
    if save_contract != SAVE_CONTRACT:
        fail("save_contract differs from the locked v17 loadout encoding")
    native = exact_object(
        root["native_test"], set(NATIVE_TEST), "native_test"
    )
    if native != NATIVE_TEST:
        fail("native_test differs from the locked runner-loadout replay")

    for token in (
        "CHUM_QUICK_WEAPON_CYCLE = 0",
        "CHUM_QUICK_ARMOR_CYCLE = 1",
        "CHUM_QUICK_SPELL_CYCLE = 2",
        "CHUM_QUICK_SPELL_CAST = 3",
        "CHUM_QUICK_SPELL_RELEASE = 4",
        "CHUM_QUICK_PROGRAM_SPOOF = 5",
        "CHUM_QUICK_PROGRAM_SLEAZE = 6",
        "CHUM_QUICK_PROGRAM_SPIKE = 7",
        "game_quick_action(",
        "game_runner_loadout_selftest(",
    ):
        if token not in header:
            fail(f"public runner-loadout contract is missing: {token}")
    for field in DURABLE_FIELDS:
        if re.search(rf"\b{re.escape(field)}\b", header) is None:
            fail(f"runner ownership field is missing: {field}")
    report_match = re.search(
        r"typedef\s+struct\s+chum_runner_loadout_report\s*\{"
        r"(.*?)\}\s*chum_runner_loadout_report\s*;",
        header,
        flags=re.DOTALL,
    )
    if report_match is None:
        fail("chum_runner_loadout_report declaration is missing")
    for field in (
        "runners",
        "ownership_families",
        "transfer_paths",
        "loadout_paths",
        "quick_actions",
        "ownership_rejections",
        "roundtrips",
    ):
        if re.search(rf"\bint\s+{field}\s*;", report_match.group(1)) is None:
            fail(f"runner loadout report field is missing: {field}")

    equip = function_body(game_source, "bool game_equip(")
    for token in ("owned_equipment_mask", "member_inventory_accessible("):
        if token not in equip:
            fail(f"equipment ownership guard is missing: {token}")
    transfer = function_body(game_source, "game_event game_inventory_transfer(")
    for token in ("owner_has_capacity(", "equipment_is_equipped("):
        if token not in transfer:
            fail(f"runner transfer guard is missing: {token}")
    spell_learn = function_body(game_source, "game_event game_spell_learn(")
    for token in ("known_spell_mask", "active_spell", "game->credits -="):
        if token not in spell_learn:
            fail(f"spell ownership path is missing: {token}")
    spell_select = function_body(game_source, "game_event game_spell_select(")
    for token in ("known_spell_mask", "member->active_spell = spell_id"):
        if token not in spell_select:
            fail(f"spell selection guard is missing: {token}")
    spell_cast = function_body(game_source, "game_event game_spell_cast(")
    for token in ("known_spell_mask", "spell_bit(member->active_spell)"):
        if token not in spell_cast:
            fail(f"spell cast ownership guard is missing: {token}")
    program_toggle = function_body(
        game_source, "game_event game_program_toggle("
    )
    for token in (
        "program_library_mask",
        "active_program_mask",
        "game_program_memory_used(",
        "game->credits -=",
    ):
        if token not in program_toggle:
            fail(f"program loadout path is missing: {token}")
    matrix_action = function_body(
        game_source, "game_event game_matrix_action("
    )
    if "(operator->active_program_mask & bit) == 0u" not in matrix_action:
        fail("Matrix quick execution does not enforce active program ownership")

    quick = function_body(game_source, "game_event game_quick_action(")
    for token in (
        "GAME_MODE_WORLD",
        "GAME_MODE_ENCOUNTER",
        "GAME_MODE_MATRIX",
        "game_cycle_loadout(game, CHUM_SLOT_WEAPON)",
        "game_cycle_loadout(game, CHUM_SLOT_ARMOR)",
        "game_spell_select(game, game->active_crew, 1)",
        "game_spell_cast(game, game->active_crew)",
        "game_spell_release(game, game->active_crew)",
        "game_matrix_action(game, CHUM_PROGRAM_SPOOF)",
        "game_matrix_action(game, CHUM_PROGRAM_SLEAZE)",
        "game_matrix_action(game, CHUM_PROGRAM_SPIKE)",
    ):
        if token not in quick:
            fail(f"semantic quick-action route is missing: {token}")

    validation = function_body(game_source, "bool game_validate(")
    for token in (
        "~member->program_library_mask",
        "member->known_spell_mask == 0u",
        "spell_bit(member->active_spell)",
        "game_program_memory_used(member) > deck->memory",
    ):
        if token not in validation:
            fail(f"runner loadout validation is missing: {token}")
    encode = function_body(game_source, "size_t game_save_encode(")
    for field in DURABLE_FIELDS:
        if f"member->{field}" not in encode:
            fail(f"runner loadout save encoding is missing: {field}")
    if "#define GAME_SAVE_VERSION UINT32_C(17)" not in game_source:
        fail("v17 save version changed")

    replay = function_body(
        game_source, "bool game_runner_loadout_selftest("
    )
    for token in (
        "result.runners != CHUM_CREW_COUNT",
        "result.ownership_families != 8",
        "result.transfer_paths != 4",
        "result.loadout_paths != 9",
        "result.quick_actions != 8",
        "result.ownership_rejections != 4",
        "result.roundtrips != 1",
        "game_inventory_transfer(",
        "game_equip(",
        "game_spell_learn(",
        "game_program_toggle(",
        "game_quick_action(",
        "game_save_encode(",
        "game_save_decode(",
    ):
        if token not in replay:
            fail(f"native runner-loadout coverage is missing: {token}")

    handle = function_body(main_source, "void handle_key(")
    for token in (
        "game_quick_action(game, CHUM_QUICK_WEAPON_CYCLE)",
        "game_quick_action(game, CHUM_QUICK_ARMOR_CYCLE)",
        "game_quick_action(game, CHUM_QUICK_SPELL_CYCLE)",
        "game_quick_action(game, CHUM_QUICK_SPELL_CAST)",
        "game_quick_action(game, CHUM_QUICK_SPELL_RELEASE)",
        "game_quick_action(game, CHUM_QUICK_PROGRAM_SPOOF)",
        "game_quick_action(game, CHUM_QUICK_PROGRAM_SLEAZE)",
        "game_quick_action(game, CHUM_QUICK_PROGRAM_SPIKE)",
    ):
        if token not in handle:
            fail(f"controller quick-action route is missing: {token}")
    controller = function_body(
        main_source, "static bool runner_loadout_controller_selftest("
    )
    for token in (
        "result.quick_actions != 8",
        "result.ownership_rejections != 2",
        "result.controller_events != 10",
        "controller_press(&game, 'z'",
        "controller_press(&game, 'x'",
        "controller_press(&game, 'c'",
        "controller_press(&game, 'l'",
        "controller_press(&game, 'u'",
        "controller_press(&game, '1'",
        "controller_press(&game, '2'",
        "controller_press(&game, '3'",
    ):
        if token not in controller:
            fail(f"controller runner-loadout replay is missing: {token}")
    if NATIVE_TEST["command"] not in main_source or (
        "PASS runner-loadouts" not in main_source
    ):
        fail("runner-loadout CLI report is missing")

    for token in ("Z/X GEAR", "LCAST", "1/2/3 QUICK"):
        if token not in render_source:
            fail(f"rendered quick-action prompt is missing: {token}")
    for token in (
        "runner-owned",
        "quick-action",
        "make runner-loadout-policy",
        "make test-runner-loadouts",
    ):
        if token.lower() not in readme.lower():
            fail(f"README runner-loadout documentation is missing: {token}")
    for token in (
        "test-runner-loadouts:",
        "./$(BIN) --runner-loadout-test",
        "runner-loadout-policy:",
    ):
        if token not in makefile:
            fail(f"runner-loadout Make wiring is missing: {token}")

    if not isinstance(profile, dict) or not isinstance(
        profile.get("requirements"), list
    ):
        fail("full parity profile has no requirements list")
    profile_row = next(
        (
            row
            for row in profile["requirements"]
            if isinstance(row, dict) and row.get("id") == "CR-RUNNER-010"
        ),
        None,
    )
    if profile_row is None or profile_row.get("status") != "DONE":
        fail("CR-RUNNER-010 is not DONE in the parity profile")
    evidence = profile_row.get("evidence")
    if not isinstance(evidence, list) or not PROFILE_EVIDENCE.issubset(
        set(evidence)
    ):
        fail("CR-RUNNER-010 evidence is incomplete")
    policy_path = "packaging/runner-loadout-policy.json"
    if not isinstance(provenance, dict) or (
        policy_path not in provenance.get("required_archive_paths", [])
    ):
        fail("release provenance does not require the runner-loadout policy")
    if f'"{policy_path}"' not in package_source:
        fail("release package omits the runner-loadout policy")

    return {
        "families": len(families),
        "quick_actions": len(quick_actions),
        "transfers": int(native["transfer_paths"]),
        "loadouts": int(native["loadout_paths"]),
        "controller": int(native["controller_quick_actions"]),
        "roundtrips": int(native["roundtrips"]),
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
            main_source=read_source(root, "src/main.c"),
            render_source=read_source(root, "src/render.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            profile=json.loads(
                (root / "packaging/full-parity-profile.json").read_text(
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
        print(f"runner loadout policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS runner-loadout-policy "
        f"families={report['families']} quick={report['quick_actions']} "
        f"transfers={report['transfers']} loadouts={report['loadouts']} "
        f"controller={report['controller']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
