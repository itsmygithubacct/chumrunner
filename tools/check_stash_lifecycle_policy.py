#!/usr/bin/env python3
"""Validate shared-stash and personal-loadout lifecycle behavior."""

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
    "capacities",
    "storage_domains",
    "access_states",
    "lifecycle_invariants",
    "protected_records",
    "save_contract",
    "native_test",
}
CAPACITY_KEYS = {
    "shared_slots",
    "personal_slots",
    "personal_capacity_model",
}
DOMAIN_KEYS = {"id", "scope", "field"}
ACCESS_KEYS = {"id", "value", "inventory_access"}
LIFECYCLE_KEYS = {
    "shared_holdings",
    "personal_holdings",
    "dismissal",
    "incapacitation",
    "capture",
    "permanent_loss",
}
PROTECTED_KEYS = {"id", "field", "protection"}
SAVE_KEYS = {
    "current_version",
    "payload_bytes",
    "legacy_version",
    "legacy_shared_consumables",
    "legacy_personal_equipment",
    "legacy_ammunition",
    "legacy_key_items",
    "canonical_states",
}
NATIVE_KEYS = {
    "function",
    "command",
    "make_target",
    "storage_domains",
    "lifecycle_states",
    "ownership_preservations",
    "accessible_states",
    "locked_states",
    "transfer_checks",
    "protected_checks",
    "migration_checks",
    "roundtrips",
}
EXPECTED_CAPACITIES = {
    "shared_slots": 96,
    "personal_slots": 12,
    "personal_capacity_model": "base-plus-equipped-armor-carry-bonus",
}
EXPECTED_DOMAINS = [
    {
        "id": "shared-consumables",
        "scope": "group-stash",
        "field": "inventory",
    },
    {
        "id": "shared-ammunition",
        "scope": "group-stash",
        "field": "stash_ammo",
    },
    {
        "id": "shared-equipment",
        "scope": "group-stash",
        "field": "stash_equipment_mask",
    },
    {
        "id": "personal-loadout",
        "scope": "runner",
        "field": "inventory+ammo+weapon_ammo+owned_equipment_mask",
    },
    {
        "id": "protected-key-items",
        "scope": "campaign",
        "field": "key_item_mask",
    },
    {
        "id": "protected-matrix-data",
        "scope": "runner-deck",
        "field": "matrix_file_mask",
    },
]
EXPECTED_ACCESS = [
    {"id": "active", "value": 0, "inventory_access": True},
    {"id": "available", "value": 1, "inventory_access": True},
    {"id": "recovering", "value": 2, "inventory_access": True},
    {"id": "incapacitated", "value": 3, "inventory_access": True},
    {"id": "captured", "value": 4, "inventory_access": False},
    {"id": "lost", "value": 5, "inventory_access": False},
]
EXPECTED_LIFECYCLE = {
    "shared_holdings": "unchanged-by-runner-state",
    "personal_holdings": "remain-with-owner",
    "dismissal": "available-runner-may-transfer-at-safehouse",
    "incapacitation": "incapacitated-runner-may-transfer-at-safehouse",
    "capture": "holdings-persist-but-access-is-atomic-rejection",
    "permanent_loss": "holdings-persist-but-access-is-atomic-rejection",
}
EXPECTED_PROTECTED = [
    {
        "id": "mission-key-items",
        "field": "key_item_mask",
        "protection": "campaign-scoped-and-not-a-stash-record",
    },
    {
        "id": "mission-bound-data",
        "field": "matrix_file_mask",
        "protection": "delete-and-sale-rejected",
    },
]
EXPECTED_SAVE = {
    "current_version": 17,
    "payload_bytes": 4096,
    "legacy_version": 6,
    "legacy_shared_consumables": "preserved",
    "legacy_personal_equipment": "preserved",
    "legacy_ammunition": "deterministic-authored-normalization",
    "legacy_key_items": "reconstructed-from-mission-history",
    "canonical_states": [
        "active",
        "available",
        "recovering",
        "incapacitated",
        "captured",
        "lost",
    ],
}
EXPECTED_NATIVE = {
    "function": "game_stash_lifecycle_selftest",
    "command": "--stash-lifecycle-test",
    "make_target": "test-stash-lifecycle",
    "storage_domains": 6,
    "lifecycle_states": 6,
    "ownership_preservations": 6,
    "accessible_states": 4,
    "locked_states": 2,
    "transfer_checks": 6,
    "protected_checks": 4,
    "migration_checks": 6,
    "roundtrips": 6,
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


def uint_define(source: str, name: str) -> int:
    match = re.search(
        rf"^\s*#define\s+{re.escape(name)}\s+"
        rf"(?:UINT32_C\()?(\d+)(?:\))?[uUlL]*\s*$",
        source,
        re.MULTILINE,
    )
    if not match:
        fail(f"integer define is missing: {name}")
    return int(match.group(1))


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def profile_requirement(
    profile: object, requirement_id: str
) -> dict[str, Any]:
    if not isinstance(profile, dict):
        fail("parity profile must be an object")
    requirements = profile.get("requirements")
    if not isinstance(requirements, list):
        fail("parity profile requirements must be a list")
    for record in requirements:
        if isinstance(record, dict) and record.get("id") == requirement_id:
            return record
    fail(f"parity profile is missing {requirement_id}")


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    profile: object,
    inventory_policy: object,
    roster_policy: object,
    verbs_policy: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "stash lifecycle policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-ECO-007":
        fail("requirement_id must be CR-ECO-007")

    capacities = exact_object(
        root["capacities"], CAPACITY_KEYS, "capacities"
    )
    if capacities != EXPECTED_CAPACITIES:
        fail("stash lifecycle capacity contract differs")
    if (
        uint_define(header, "CHUM_STASH_CAPACITY")
        != capacities["shared_slots"]
        or uint_define(header, "CHUM_PERSONAL_CAPACITY")
        != capacities["personal_slots"]
    ):
        fail("runtime stash lifecycle capacities differ")

    domains = root["storage_domains"]
    if not isinstance(domains, list):
        fail("storage_domains must be a list")
    normalized_domains = [
        exact_object(record, DOMAIN_KEYS, f"storage domain {index}")
        for index, record in enumerate(domains)
    ]
    if normalized_domains != EXPECTED_DOMAINS:
        fail("storage domain contract differs")

    access = root["access_states"]
    if not isinstance(access, list):
        fail("access_states must be a list")
    normalized_access = [
        exact_object(record, ACCESS_KEYS, f"access state {index}")
        for index, record in enumerate(access)
    ]
    if normalized_access != EXPECTED_ACCESS:
        fail("runner-state access contract differs")

    lifecycle = exact_object(
        root["lifecycle_invariants"],
        LIFECYCLE_KEYS,
        "lifecycle_invariants",
    )
    if lifecycle != EXPECTED_LIFECYCLE:
        fail("lifecycle invariant contract differs")

    protected = root["protected_records"]
    if not isinstance(protected, list):
        fail("protected_records must be a list")
    normalized_protected = [
        exact_object(record, PROTECTED_KEYS, f"protected record {index}")
        for index, record in enumerate(protected)
    ]
    if normalized_protected != EXPECTED_PROTECTED:
        fail("protected record contract differs")

    save = exact_object(root["save_contract"], SAVE_KEYS, "save_contract")
    if save != EXPECTED_SAVE:
        fail("stash lifecycle save contract differs")
    if (
        uint_define(game_source, "GAME_SAVE_VERSION")
        != save["current_version"]
        or uint_define(header, "GAME_SAVE_BYTES")
        != save["payload_bytes"]
        or uint_define(game_source, "GAME_V6_VERSION")
        != save["legacy_version"]
    ):
        fail("runtime stash lifecycle save format differs")

    native = exact_object(root["native_test"], NATIVE_KEYS, "native_test")
    if native != EXPECTED_NATIVE:
        fail("native stash lifecycle contract differs")

    access_body = function_body(
        game_source, "bool member_inventory_accessible("
    )
    require_tokens(
        access_body,
        (
            "CHUM_RUNNER_CAPTURED",
            "CHUM_RUNNER_LOST",
        ),
        "runner-state access",
    )
    inventory_transfer = function_body(
        game_source, "game_event game_inventory_transfer("
    )
    require_tokens(
        inventory_transfer,
        (
            "member_inventory_accessible(&game->crew[from_owner])",
            "member_inventory_accessible(&game->crew[to_owner])",
            "owner_has_capacity(",
            "Captured or lost runner inventory is inaccessible.",
        ),
        "physical inventory access",
    )
    for marker, tokens, label in (
        (
            "game_event game_matrix_file_acquire(",
            ("member_inventory_accessible(member)",),
            "Matrix-file acquisition access",
        ),
        (
            "game_event game_matrix_file_transfer(",
            (
                "member_inventory_accessible(source)",
                "member_inventory_accessible(destination)",
            ),
            "Matrix-file transfer access",
        ),
        (
            "game_event game_matrix_file_delete(",
            (
                "member_inventory_accessible(member)",
                "file->mission_bound",
            ),
            "Matrix-file delete protection",
        ),
        (
            "game_event game_matrix_file_sell(",
            (
                "member_inventory_accessible(member)",
                "file->mission_bound",
            ),
            "Matrix-file sale protection",
        ),
    ):
        require_tokens(
            function_body(game_source, marker), tokens, label
        )

    encoder = function_body(game_source, "size_t game_save_encode(")
    decoder = function_body(
        game_source, "static bool decode_production("
    )
    require_tokens(
        encoder,
        (
            "game->inventory[index]",
            "game->stash_ammo[index]",
            "game->stash_equipment_mask",
            "member->inventory[record]",
            "member->ammo[record]",
            "member->owned_equipment_mask",
            "game->key_item_mask",
            "member->matrix_file_mask",
        ),
        "stash lifecycle save encoder",
    )
    require_tokens(
        decoder,
        (
            "&restored.inventory[index]",
            "&restored.stash_ammo[index]",
            "&restored.stash_equipment_mask",
            "&member->inventory[record]",
            "&member->ammo[record]",
            "&member->owned_equipment_mask",
            "&restored.key_item_mask",
            "&member->matrix_file_mask",
        ),
        "stash lifecycle save decoder",
    )
    migration = function_body(
        game_source,
        "static void normalize_migrated_economy(game_state *game)\n{",
    )
    require_tokens(
        migration,
        (
            "game->stash_ammo[index] = game_content_ammo(index)->bundle",
            "game->stash_equipment_mask = 0u",
            "member->weapon_ammo[member->weapon_id] = weapon->magazine",
            "member->ammo[weapon->ammo_id]",
        ),
        "legacy stash normalization",
    )

    selftest = function_body(
        game_source, "bool game_stash_lifecycle_selftest("
    )
    require_tokens(
        selftest,
        (
            "stash_lifecycle_prepare_state(",
            "member_inventory_accessible(",
            "stash_lifecycle_round_trip(",
            "game_inventory_transfer(",
            "game_matrix_file_delete(",
            "game_matrix_file_sell(",
            "GAME_V6_VERSION",
            "game_save_decode(&restored, v6",
            "result.storage_domains != 6",
            "result.lifecycle_states != 6",
            "result.ownership_preservations != 6",
            "result.accessible_states != 4",
            "result.locked_states != 2",
            "result.transfer_checks != 6",
            "result.protected_checks != 4",
            "result.migration_checks != 6",
            "result.roundtrips != 6",
        ),
        "native stash lifecycle replay",
    )
    seed = function_body(
        game_source, "static bool stash_lifecycle_seed("
    )
    require_tokens(
        seed,
        (
            "member->owned_equipment_mask |= equipment_bit(39)",
            "member->integrated_cyberware_mask |= equipment_bit(39)",
        ),
        "high equipment lifecycle coverage",
    )
    prepare_state = function_body(
        game_source, "static bool stash_lifecycle_prepare_state("
    )
    require_tokens(
        prepare_state,
        (
            "game_service_purchase(",
            "CHUM_SERVICE_RUNNER_CONTRACT",
            "CHUM_SERVICE_REST",
            "failure_down_member(",
            "setup_infiltration_fixture(",
            "CHUM_PERMANENT_LOSS_FLAG",
            "escape_encounter(",
        ),
        "normal-action lifecycle transitions",
    )

    require_tokens(
        header,
        (
            "typedef struct chum_stash_lifecycle_report",
            "game_stash_lifecycle_selftest(",
        ),
        "stash lifecycle API",
    )
    require_tokens(
        main_source,
        (
            "stash_lifecycle_test(",
            "--stash-lifecycle-test",
            "PASS stash-lifecycle",
            "0.65.0",
        ),
        "stash lifecycle CLI",
    )
    require_tokens(
        makefile,
        (
            "test-stash-lifecycle:",
            "stash-lifecycle-policy:",
            "$(STASH_LIFECYCLE_CHECKER)",
            "./$(BIN) --stash-lifecycle-test",
        ),
        "stash lifecycle build wiring",
    )
    require_tokens(
        readme,
        (
            "packaging/stash-lifecycle-policy.json",
            "make stash-lifecycle-policy",
            "make test-stash-lifecycle",
            "dismissed",
            "incapacitated runners",
            "mission-bound data",
        ),
        "stash lifecycle documentation",
    )

    if not isinstance(inventory_policy, dict):
        fail("inventory ownership policy must be an object")
    if inventory_policy.get("capacities", {}).get("stash_slots") != 96:
        fail("inventory ownership policy differs on stash capacity")
    if inventory_policy.get("capacities", {}).get("personal_slots") != 12:
        fail("inventory ownership policy differs on personal capacity")
    if (
        inventory_policy.get("capacities", {}).get(
            "personal_capacity_model"
        )
        != "base-plus-equipped-armor-carry-bonus"
    ):
        fail("inventory ownership policy differs on capacity model")
    if not isinstance(roster_policy, dict):
        fail("roster consequence policy must be an object")
    roster_states = roster_policy.get("states")
    if not isinstance(roster_states, list):
        fail("roster consequence policy has no state list")
    roster_access = [
        {
            "id": state.get("id"),
            "value": state.get("value"),
            "inventory_access": state.get("inventory_access"),
        }
        for state in roster_states
        if isinstance(state, dict)
    ]
    if roster_access != EXPECTED_ACCESS:
        fail("roster consequence policy differs on inventory access")
    if not isinstance(verbs_policy, dict):
        fail("inventory verbs policy must be an object")
    protected_ids = {
        record.get("id")
        for record in verbs_policy.get("protected_records", [])
        if isinstance(record, dict)
    }
    if protected_ids != {"mission-key-items", "mission-bound-files"}:
        fail("inventory verbs policy differs on protected records")

    requirement = profile_requirement(profile, "CR-ECO-007")
    if requirement.get("status") != "DONE":
        fail("CR-ECO-007 is not sealed DONE in the parity profile")
    evidence = requirement.get("evidence")
    required_evidence = {
        "src/game.h",
        "src/game.c",
        "src/main.c",
        "packaging/stash-lifecycle-policy.json",
        "tools/check_stash_lifecycle_policy.py",
        "tests/test_stash_lifecycle_policy.py",
        "Makefile",
    }
    if not isinstance(evidence, list) or not required_evidence.issubset(
        set(evidence)
    ):
        fail("CR-ECO-007 parity evidence is incomplete")

    policy_path = "packaging/stash-lifecycle-policy.json"
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if not isinstance(archive_paths, list) or policy_path not in archive_paths:
        fail("release provenance does not require the stash lifecycle policy")
    if f'"{policy_path}"' not in package_source:
        fail("release package omits the stash lifecycle policy")

    return {
        "domains": len(normalized_domains),
        "states": len(normalized_access),
        "preserved": int(native["ownership_preservations"]),
        "accessible": int(native["accessible_states"]),
        "locked": int(native["locked_states"]),
        "transfers": int(native["transfer_checks"]),
        "protected": int(native["protected_checks"]),
        "migrations": int(native["migration_checks"]),
        "roundtrips": int(native["roundtrips"]),
    }


def load_json(path: Path) -> object:
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate Chumrunner's stash lifecycle policy"
    )
    parser.add_argument(
        "policy",
        type=Path,
        help="path to stash-lifecycle-policy.json",
    )
    parser.add_argument(
        "--project-root",
        type=Path,
        default=Path("."),
        help="project root containing source and policies",
    )
    args = parser.parse_args()
    project = args.project_root.resolve()
    try:
        result = validate(
            load_json(args.policy.resolve()),
            header=(project / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(project, "src/game.c"),
            main_source=read_source(project, "src/main.c"),
            makefile=(project / "Makefile").read_text(encoding="utf-8"),
            readme=(project / "README.md").read_text(encoding="utf-8"),
            profile=load_json(
                project / "packaging/full-parity-profile.json"
            ),
            inventory_policy=load_json(
                project / "packaging/inventory-ownership-policy.json"
            ),
            roster_policy=load_json(
                project / "packaging/roster-consequence-policy.json"
            ),
            verbs_policy=load_json(
                project / "packaging/inventory-verbs-policy.json"
            ),
            provenance=load_json(
                project / "packaging/release-provenance.json"
            ),
            package_source=(
                project / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"stash lifecycle policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS stash-lifecycle-policy "
        f"domains={result['domains']} states={result['states']} "
        f"preserved={result['preserved']} "
        f"accessible={result['accessible']} locked={result['locked']} "
        f"transfers={result['transfers']} "
        f"protected={result['protected']} "
        f"migrations={result['migrations']} "
        f"roundtrips={result['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
