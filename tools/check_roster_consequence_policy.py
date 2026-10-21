#!/usr/bin/env python3
"""Validate the locked runner-state and roster-consequence contract."""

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
    "configuration",
    "states",
    "loss_modes",
    "transitions",
    "recovery",
    "access_locks",
    "save_contract",
    "native_test",
}
CONFIGURATION = {
    "default_mode": "recovery",
    "selection_mode": "new-game-onboarding",
    "storage_field": "consequence_flags",
    "storage_bit": 31,
    "lock_after_onboarding_page": 0,
}
STATE_KEYS = {
    "id",
    "value",
    "condition",
    "recovery_runs",
    "deployed",
    "recoverable",
    "inventory_access",
}
STATES = (
    {
        "id": "active",
        "value": 0,
        "condition": "hp-positive-and-stun-below-maximum",
        "recovery_runs": 0,
        "deployed": True,
        "recoverable": True,
        "inventory_access": True,
    },
    {
        "id": "available",
        "value": 1,
        "condition": "hp-positive-and-stun-below-maximum",
        "recovery_runs": 0,
        "deployed": False,
        "recoverable": True,
        "inventory_access": True,
    },
    {
        "id": "recovering",
        "value": 2,
        "condition": "hp-positive-and-stun-below-maximum",
        "recovery_runs": "positive",
        "deployed": False,
        "recoverable": True,
        "inventory_access": True,
    },
    {
        "id": "incapacitated",
        "value": 3,
        "condition": "hp-zero-or-stun-at-maximum",
        "recovery_runs": 0,
        "deployed": False,
        "recoverable": True,
        "inventory_access": True,
    },
    {
        "id": "captured",
        "value": 4,
        "condition": "hp-zero-and-stun-at-maximum",
        "recovery_runs": 0,
        "deployed": False,
        "recoverable": True,
        "inventory_access": False,
    },
    {
        "id": "lost",
        "value": 5,
        "condition": "hp-zero-and-stun-at-maximum",
        "recovery_runs": 0,
        "deployed": False,
        "recoverable": False,
        "inventory_access": False,
    },
)
MODE_KEYS = {
    "id",
    "flag_set",
    "companion_withdrawal",
    "player_withdrawal",
}
LOSS_MODES = (
    {
        "id": "recovery",
        "flag_set": False,
        "companion_withdrawal": "captured",
        "player_withdrawal": "captured",
    },
    {
        "id": "permanent",
        "flag_set": True,
        "companion_withdrawal": "lost",
        "player_withdrawal": "captured",
    },
)
TRANSITION_KEYS = {"from", "trigger", "to", "scope"}
TRANSITIONS = (
    ("active", "zero-physical-or-maximum-stun", "incapacitated", "all"),
    ("incapacitated", "encounter-victory", "recovering", "all"),
    ("recovering", "recovery-runs-reach-zero", "active", "all"),
    ("incapacitated", "crew-wipe-recovery", "active", "all"),
    (
        "incapacitated",
        "tactical-withdrawal",
        "captured",
        "recovery-mode",
    ),
    ("captured", "contract-desk-recovery", "recovering", "all"),
    (
        "incapacitated",
        "tactical-withdrawal",
        "lost",
        "permanent-mode-companion",
    ),
    (
        "incapacitated",
        "tactical-withdrawal",
        "captured",
        "permanent-mode-player",
    ),
    ("active", "dismissal", "available", "companion"),
    ("available", "paid-rehire", "active", "companion"),
)
RECOVERY = {
    "service": "runner-contract",
    "quote": "max(40, fee / 2)",
    "paid_cost": "credits-minus-quote",
    "debt_cost": "credits-to-zero-and-reputation-minus-one-floor-zero",
    "result": "recovering",
    "recovery_runs": 2,
}
ACCESS_LOCKS = (
    "captured-clinic",
    "captured-rest",
    "captured-inventory",
    "lost-contract-recovery",
    "lost-clinic",
    "lost-rest",
    "lost-inventory",
)
SAVE_CONTRACT = {
    "version": 17,
    "bytes": 4096,
    "runner_state_encoding": "existing-int32",
    "configuration_encoding": "consequence-flags-bit-31",
    "legacy_default": "recovery",
    "roundtrip_states": ["captured", "lost"],
}
NATIVE_TEST = {
    "function": "game_roster_consequence_selftest",
    "command": "--roster-consequence-test",
    "make_target": "test-roster-consequences",
    "states": 6,
    "loss_modes": 2,
    "transition_checks": 12,
    "zero_hp_cases": 6,
    "recovery_paths": 2,
    "access_locks": 5,
    "roundtrips": 2,
}
PROFILE_EVIDENCE = {
    "src/game.h",
    "src/game.c",
    "src/contracts.c",
    "src/main.c",
    "src/render.c",
    "packaging/roster-consequence-policy.json",
    "tools/check_roster_consequence_policy.py",
    "tests/test_roster_consequence_policy.py",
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
    policy: object,
    *,
    header: str,
    game_source: str,
    contracts_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    profile: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "roster consequence policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-RUNNER-009":
        fail("requirement_id must be CR-RUNNER-009")

    configuration = exact_object(
        root["configuration"], set(CONFIGURATION), "configuration"
    )
    if configuration != CONFIGURATION:
        fail("configuration differs from the locked new-game contract")

    states = root["states"]
    if not isinstance(states, list) or len(states) != len(STATES):
        fail(f"states must contain exactly {len(STATES)} entries")
    for index, (actual_value, expected) in enumerate(
        zip(states, STATES, strict=True)
    ):
        actual = exact_object(actual_value, STATE_KEYS, f"state {index}")
        if actual != expected:
            fail(f"state contract differs: {actual.get('id')}")

    modes = root["loss_modes"]
    if not isinstance(modes, list) or len(modes) != len(LOSS_MODES):
        fail(f"loss_modes must contain exactly {len(LOSS_MODES)} entries")
    for index, (actual_value, expected) in enumerate(
        zip(modes, LOSS_MODES, strict=True)
    ):
        actual = exact_object(actual_value, MODE_KEYS, f"loss mode {index}")
        if actual != expected:
            fail(f"loss mode contract differs: {actual.get('id')}")

    transitions = root["transitions"]
    if not isinstance(transitions, list) or len(transitions) != len(TRANSITIONS):
        fail(f"transitions must contain exactly {len(TRANSITIONS)} entries")
    for index, (actual_value, expected) in enumerate(
        zip(transitions, TRANSITIONS, strict=True)
    ):
        actual = exact_object(
            actual_value, TRANSITION_KEYS, f"transition {index}"
        )
        observed = (
            actual["from"],
            actual["trigger"],
            actual["to"],
            actual["scope"],
        )
        if observed != expected:
            fail(f"transition contract differs at index {index}")

    recovery = exact_object(root["recovery"], set(RECOVERY), "recovery")
    if recovery != RECOVERY:
        fail("recovery differs from the locked paid/debt contract")
    access_locks = root["access_locks"]
    if access_locks != list(ACCESS_LOCKS):
        fail("access_locks differ from the locked absence rules")
    save_contract = exact_object(
        root["save_contract"], set(SAVE_CONTRACT), "save_contract"
    )
    if save_contract != SAVE_CONTRACT:
        fail("save_contract differs from the locked v17 encoding")
    native = exact_object(
        root["native_test"], set(NATIVE_TEST), "native_test"
    )
    if native != NATIVE_TEST:
        fail("native_test differs from the locked replay contract")

    for token in (
        "CHUM_RUNNER_ACTIVE = 0",
        "CHUM_RUNNER_AVAILABLE = 1",
        "CHUM_RUNNER_RECOVERING = 2",
        "CHUM_RUNNER_INCAPACITATED = 3",
        "CHUM_RUNNER_CAPTURED = 4",
        "CHUM_RUNNER_LOST = 5",
        "CHUM_ROSTER_LOSS_RECOVERY = 0",
        "CHUM_ROSTER_LOSS_PERMANENT = 1",
        "game_roster_loss_mode_select(",
        "game_roster_loss_mode_for(",
        "game_runner_recovery_cost(",
        "game_roster_consequence_selftest(",
    ):
        if token not in header:
            fail(f"public roster contract is missing: {token}")
    report_match = re.search(
        r"typedef\s+struct\s+chum_roster_consequence_report\s*\{"
        r"(.*?)\}\s*chum_roster_consequence_report\s*;",
        header,
        flags=re.DOTALL,
    )
    if report_match is None:
        fail("chum_roster_consequence_report declaration is missing")
    for field in (
        "states",
        "loss_modes",
        "transitions",
        "zero_hp_cases",
        "recovery_paths",
        "access_locks",
        "roundtrips",
    ):
        if re.search(rf"\bint\s+{field}\s*;", report_match.group(1)) is None:
            fail(f"roster consequence report field is missing: {field}")

    if (
        "#define CHUM_PERMANENT_LOSS_FLAG UINT32_C(0x80000000)"
        not in game_source
    ):
        fail("permanent-loss configuration flag is missing")
    names = function_body(game_source, "const char *game_runner_state_name(")
    for token in ('"CAPTURED"', '"LOST"', "state <= CHUM_RUNNER_LOST"):
        if token not in names:
            fail(f"runner state naming is incomplete: {token}")
    selection = function_body(
        game_source, "game_event game_roster_loss_mode_select("
    )
    for token in (
        "game->mode != GAME_MODE_NEW_GAME",
        "game->onboarding_page != 0",
        "CHUM_PERMANENT_LOSS_FLAG",
    ):
        if token not in selection:
            fail(f"loss-mode selection lock is missing: {token}")
    recovery_cost = function_body(
        game_source, "int game_runner_recovery_cost("
    )
    for token in ("maximum_int(40, member->fee / 2)",):
        if token not in recovery_cost:
            fail(f"runner recovery quote is missing: {token}")

    escape = function_body(
        game_source,
        "game_event escape_encounter(game_state *game)\n{",
    )
    for token in (
        "CHUM_RUNNER_INCAPACITATED",
        "CHUM_LOYALTY_ABANDONMENT",
        "CHUM_RUNNER_CAPTURED",
        "CHUM_RUNNER_LOST",
        "index > 0",
        "CHUM_ROSTER_LOSS_PERMANENT",
        "member->hp = 0",
        "member->stun = member->max_stun",
    ):
        if token not in escape:
            fail(f"withdrawal roster consequence is missing: {token}")
    contract_service = function_body(
        game_source, "static game_event runner_contract_service("
    )
    for token in (
        "member->runner_state == CHUM_RUNNER_CAPTURED",
        "game_runner_recovery_cost(",
        "game->credits = 0",
        "game->reputation = maximum_int(0, game->reputation - 1)",
        "member->runner_state = CHUM_RUNNER_RECOVERING",
        "member->recovery_runs = 2",
        "member->runner_state == CHUM_RUNNER_LOST",
    ):
        if token not in contract_service:
            fail(f"captured-runner recovery is missing: {token}")

    roster_helper = function_body(
        game_source, "bool member_on_active_roster("
    )
    for token in (
        "CHUM_RUNNER_ACTIVE",
        "CHUM_RUNNER_RECOVERING",
        "CHUM_RUNNER_INCAPACITATED",
    ):
        if token not in roster_helper:
            fail(f"active roster helper is missing: {token}")
    inventory_helper = function_body(
        game_source, "bool member_inventory_accessible("
    )
    for token in ("CHUM_RUNNER_CAPTURED", "CHUM_RUNNER_LOST"):
        if token not in inventory_helper:
            fail(f"absent-runner inventory lock is missing: {token}")
    restore_after_failure = function_body(
        game_source, "void restore_crew_after_failure(game_state *game)\n{"
    )
    for token in ("member_on_active_roster(", "next_living_crew("):
        if token not in restore_after_failure:
            fail(f"failure recovery is missing: {token}")
    for marker in (
        "game_event rest_at_safehouse(game_state *game)\n{",
    ):
        if "member_on_active_roster(" not in function_body(game_source, marker):
            fail(f"absent runners are not excluded by {marker}")
    if "member_inventory_accessible(" not in function_body(
        game_source, "game_event game_inventory_transfer("
    ):
        fail("inventory transfer does not lock captured/lost runners")

    validation = function_body(game_source, "bool game_validate(")
    for token in (
        "member->runner_state > CHUM_RUNNER_LOST",
        "member->hp <= 0",
        "member->stun >= member->max_stun",
        "member->runner_state == CHUM_RUNNER_CAPTURED",
        "member->runner_state == CHUM_RUNNER_LOST",
        "member->hp != 0",
        "member->stun != member->max_stun",
        "member->availability != 0",
        "selected active crew member is not conscious",
    ):
        if token not in validation:
            fail(f"zero-HP/state validation is missing: {token}")

    encode = function_body(game_source, "size_t game_save_encode(")
    for token in (
        "game->consequence_flags",
        "(int)member->runner_state",
        "GAME_SAVE_VERSION UINT32_C(17)",
    ):
        if token == "GAME_SAVE_VERSION UINT32_C(17)":
            if "#define GAME_SAVE_VERSION UINT32_C(17)" not in game_source:
                fail("v17 save version changed")
        elif token not in encode:
            fail(f"roster save encoding is missing: {token}")

    replay = function_body(
        game_source, "bool game_roster_consequence_selftest("
    )
    for token in (
        "result.states != 6",
        "result.loss_modes != 2",
        "result.transitions != 12",
        "result.zero_hp_cases != 6",
        "result.recovery_paths != 2",
        "result.access_locks != 5",
        "result.roundtrips != 2",
        "prepare_roster_withdrawal(",
        "roster_consequence_round_trip(",
        "CHUM_ROSTER_LOSS_RECOVERY",
        "CHUM_ROSTER_LOSS_PERMANENT",
    ):
        if token not in replay:
            fail(f"native roster coverage is missing: {token}")

    contract_loyalty = function_body(
        contracts_source, "static void apply_generated_contract_loyalty("
    )
    if "CHUM_RUNNER_CAPTURED" in contract_loyalty or (
        "CHUM_RUNNER_LOST" in contract_loyalty
    ):
        fail("absent runners receive generated-contract loyalty")
    if "CHUM_RUNNER_INCAPACITATED" not in contract_loyalty:
        fail("contract loyalty roster predicate is missing")
    if "game_roster_loss_mode_for(" not in render_source or (
        "game_runner_recovery_cost(" not in render_source
    ):
        fail("loss mode or captured-runner quote is not rendered")
    if "event_letter(event, 'l')" not in main_source:
        fail("new-game loss-mode input is missing")
    if NATIVE_TEST["command"] not in main_source or (
        "PASS roster-consequences" not in main_source
    ):
        fail("roster consequence CLI report is missing")
    if re.search(
        rf"^{re.escape(NATIVE_TEST['make_target'])}\s*:",
        makefile,
        flags=re.MULTILINE,
    ) is None:
        fail("roster consequence Make target is missing")
    for token in (
        "./$(BIN) --roster-consequence-test",
        "roster-consequence-policy:",
        "test-roster-consequences",
    ):
        if token not in makefile:
            fail(f"roster consequence Make wiring is missing: {token}")

    for token in (
        "CAPTURED",
        "LOST",
        "permanent",
        "recovery lead",
        "make roster-consequence-policy",
    ):
        if token.lower() not in readme.lower():
            fail(f"README roster documentation is missing: {token}")

    if not isinstance(profile, dict) or not isinstance(
        profile.get("requirements"), list
    ):
        fail("full parity profile has no requirements list")
    profile_row = next(
        (
            row
            for row in profile["requirements"]
            if isinstance(row, dict) and row.get("id") == "CR-RUNNER-009"
        ),
        None,
    )
    if profile_row is None or profile_row.get("status") != "DONE":
        fail("CR-RUNNER-009 is not DONE in the parity profile")
    evidence = profile_row.get("evidence")
    if not isinstance(evidence, list) or not PROFILE_EVIDENCE.issubset(
        set(evidence)
    ):
        fail("CR-RUNNER-009 evidence is incomplete")

    if not isinstance(provenance, dict) or (
        "packaging/roster-consequence-policy.json"
        not in provenance.get("required_archive_paths", [])
    ):
        fail("release provenance does not require the roster policy")
    if '"packaging/roster-consequence-policy.json"' not in package_source:
        fail("release package omits the roster policy")

    return {
        "states": len(states),
        "modes": len(modes),
        "transitions": len(transitions),
        "access_locks": len(access_locks),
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
        print(f"roster consequence policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS roster-consequence-policy "
        f"states={report['states']} modes={report['modes']} "
        f"transitions={report['transitions']} "
        f"access-locks={report['access_locks']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
