#!/usr/bin/env python3
"""Validate the bounded per-runner inventory ownership contract."""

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
    "ownership_families",
    "operations",
    "save_contract",
    "native_test",
}
CAPACITY_KEYS = {
    "personal_slots",
    "personal_capacity_model",
    "stash_slots",
    "cyberware_points",
    "consumable_model",
    "ammunition_model",
    "equipment_model",
    "program_model",
}
FAMILY_KEYS = {
    "id",
    "ownership_field",
    "equipped_field",
    "capacity_model",
}
OPERATION_KEYS = {
    "transferable",
    "equippable",
    "equipped_record_protection",
    "capacity_rejection",
    "program_ownership",
}
SAVE_KEYS = {
    "current_version",
    "payload_bytes",
    "persisted_since",
    "durable_fields",
}
NATIVE_KEYS = {
    "function",
    "command",
    "make_target",
    "runners",
    "ownership_families",
    "capacity_rejections",
    "transfer_checks",
    "equip_checks",
    "roundtrips",
}
EXPECTED_CAPACITIES = {
    "personal_slots": 12,
    "personal_capacity_model": "base-plus-equipped-armor-carry-bonus",
    "stash_slots": 96,
    "cyberware_points": 6,
    "consumable_model": "one-slot-per-unit",
    "ammunition_model": "ceiling-quantity-over-authored-bundle",
    "equipment_model": "one-slot-per-owned-record",
    "program_model": "active-size-within-equipped-deck-memory",
}
EXPECTED_FAMILIES = [
    {
        "id": "consumables",
        "ownership_field": "inventory",
        "equipped_field": None,
        "capacity_model": "unit",
    },
    {
        "id": "ammunition",
        "ownership_field": "ammo",
        "equipped_field": "weapon_ammo",
        "capacity_model": "authored-bundle",
    },
    {
        "id": "weapons",
        "ownership_field": "owned_equipment_mask",
        "equipped_field": "weapon_id",
        "capacity_model": "owned-record",
    },
    {
        "id": "armor",
        "ownership_field": "owned_equipment_mask",
        "equipped_field": "armor_id",
        "capacity_model": "owned-record",
    },
    {
        "id": "cyberware",
        "ownership_field": "owned_equipment_mask",
        "equipped_field": "installed_cyberware_mask",
        "capacity_model": "owned-record-and-install-points",
    },
    {
        "id": "cyberdeck",
        "ownership_field": "deck_id",
        "equipped_field": "deck_id",
        "capacity_model": "one-equipped-deck",
    },
    {
        "id": "programs",
        "ownership_field": "program_library_mask",
        "equipped_field": "active_program_mask",
        "capacity_model": "equipped-deck-memory",
    },
]
EXPECTED_OPERATIONS = {
    "transferable": [
        "consumables",
        "ammunition",
        "weapons",
        "armor",
        "uninstalled-cyberware",
    ],
    "equippable": [
        "weapons",
        "armor",
        "cyberware",
        "cyberdeck",
        "programs",
    ],
    "equipped_record_protection": True,
    "capacity_rejection": "atomic",
    "program_ownership": "licensed-library-active-subset",
}
EXPECTED_SAVE = {
    "current_version": 17,
    "payload_bytes": 4096,
    "persisted_since": 6,
    "durable_fields": [
        "inventory",
        "ammo",
        "weapon_ammo",
        "owned_equipment_mask",
        "weapon_id",
        "armor_id",
        "cyberware_id",
        "installed_cyberware_mask",
        "deck_id",
        "deck_condition",
        "program_library_mask",
        "active_program_mask",
    ],
}
EXPECTED_NATIVE = {
    "function": "game_inventory_ownership_selftest",
    "command": "--inventory-ownership-test",
    "make_target": "test-inventory-ownership",
    "runners": 3,
    "ownership_families": 7,
    "capacity_rejections": 3,
    "transfer_checks": 4,
    "equip_checks": 6,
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


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    package_source: str,
) -> dict[str, int]:
    checked = exact_object(
        policy, ROOT_KEYS, "inventory ownership policy"
    )
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-ECO-001":
        fail("requirement_id must be CR-ECO-001")

    capacities = exact_object(
        checked["capacities"], CAPACITY_KEYS, "capacities"
    )
    if capacities != EXPECTED_CAPACITIES:
        fail("capacity contract differs")
    if (
        uint_define(header, "CHUM_PERSONAL_CAPACITY")
        != capacities["personal_slots"]
        or uint_define(header, "CHUM_STASH_CAPACITY")
        != capacities["stash_slots"]
        or uint_define(header, "CHUM_CYBERWARE_CAPACITY")
        != capacities["cyberware_points"]
    ):
        fail("runtime capacity defines differ")

    families = checked["ownership_families"]
    if not isinstance(families, list):
        fail("ownership_families must be a list")
    normalized = [
        exact_object(record, FAMILY_KEYS, f"ownership family {index}")
        for index, record in enumerate(families)
    ]
    if normalized != EXPECTED_FAMILIES:
        fail("ownership family contract differs")
    if len({record["id"] for record in normalized}) != len(normalized):
        fail("ownership family IDs must be unique")

    operations = exact_object(
        checked["operations"], OPERATION_KEYS, "operations"
    )
    if operations != EXPECTED_OPERATIONS:
        fail("ownership operation contract differs")

    save = exact_object(
        checked["save_contract"], SAVE_KEYS, "save_contract"
    )
    if save != EXPECTED_SAVE:
        fail("ownership save contract differs")
    if (
        uint_define(game_source, "GAME_SAVE_VERSION")
        != save["current_version"]
        or uint_define(header, "GAME_SAVE_BYTES")
        != save["payload_bytes"]
    ):
        fail("runtime save format differs")

    native = exact_object(
        checked["native_test"], NATIVE_KEYS, "native_test"
    )
    if native != EXPECTED_NATIVE:
        fail("native ownership contract differs")

    carried = function_body(game_source, "static int carried_load(")
    require_tokens(
        carried,
        (
            "equipment_mask",
            "items[index]",
            "ammo[index]",
            "ammunition->bundle",
        ),
        "carried-load",
    )
    transfer = function_body(
        game_source, "game_event game_inventory_transfer("
    )
    require_tokens(
        transfer,
        (
            "owner_has_capacity(",
            "CHUM_INVENTORY_ITEMS",
            "CHUM_INVENTORY_AMMO",
            "CHUM_INVENTORY_EQUIPMENT",
            "equipment_is_equipped(",
            "source[record_id] -= quantity",
            "destination[record_id] += quantity",
        ),
        "inventory transfer",
    )
    equip = function_body(game_source, "bool game_equip(")
    require_tokens(
        equip,
        (
            "member->owned_equipment_mask",
            "member->weapon_id",
            "member->armor_id",
            "CHUM_PERSONAL_CAPACITY + equipment->carry_bonus",
        ),
        "equipment ownership",
    )
    cyberware = function_body(
        game_source, "game_event game_cyberware_install("
    )
    require_tokens(
        cyberware,
        (
            "member->owned_equipment_mask",
            "member->installed_cyberware_mask",
            "CHUM_CYBERWARE_CAPACITY",
        ),
        "cyberware ownership",
    )
    programs = function_body(
        game_source, "game_event game_program_toggle("
    )
    require_tokens(
        programs,
        (
            "member->deck_id",
            "member->program_library_mask",
            "member->active_program_mask",
            "game_program_memory_used(member)",
        ),
        "program ownership",
    )
    validation = function_body(game_source, "bool game_validate(")
    require_tokens(
        validation,
        (
            "member->owned_equipment_mask",
            "member->installed_cyberware_mask",
            "member->program_library_mask",
            "member->active_program_mask",
            "game_inventory_capacity(game, index)",
        ),
        "save validation",
    )

    encoder = function_body(game_source, "size_t game_save_encode(")
    decoder = function_body(
        game_source, "static bool decode_production("
    )
    for field in save["durable_fields"]:
        require_tokens(
            encoder, (f"member->{field}",), "save encoder"
        )
        require_tokens(
            decoder, (f"member->{field}",), "save decoder"
        )

    selftest = function_body(
        game_source, "bool game_inventory_ownership_selftest("
    )
    require_tokens(
        selftest,
        (
            "game_inventory_transfer(",
            "game_equip(",
            "game_cyberware_install(",
            "game_program_toggle(",
            "game_save_encode(",
            "game_save_decode(",
            "game_inventory_capacity(&game, owner)",
            "result.ownership_families = 7;",
            "result.capacity_rejections != CHUM_CREW_COUNT",
            "memcmp(first, second",
        ),
        "native ownership selftest",
    )
    require_tokens(
        header,
        (
            "typedef struct chum_inventory_ownership_report",
            "game_inventory_ownership_selftest(",
        ),
        "ownership API",
    )
    require_tokens(
        main_source,
        (
            "--inventory-ownership-test",
            "inventory_ownership_test(",
            "PASS inventory-ownership",
        ),
        "ownership CLI",
    )
    require_tokens(
        makefile,
        (
            "test-inventory-ownership:",
            "inventory-ownership-policy:",
            "$(INVENTORY_OWNERSHIP_CHECKER)",
        ),
        "ownership build",
    )
    require_tokens(
        readme,
        (
            "packaging/inventory-ownership-policy.json",
            "make test-inventory-ownership",
        ),
        "ownership documentation",
    )
    require_tokens(
        package_source,
        ('"packaging/inventory-ownership-policy.json"',),
        "release package",
    )

    return {
        "runners": native["runners"],
        "ownership_families": len(families),
        "capacity_models": 4,
        "transfer_checks": native["transfer_checks"],
        "equip_checks": native["equip_checks"],
        "roundtrips": native["roundtrips"],
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Validate Chumrunner's bounded inventory ownership policy"
        )
    )
    parser.add_argument(
        "policy",
        type=Path,
        help="path to inventory-ownership-policy.json",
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
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            package_source=(
                root / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"inventory ownership policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS inventory-ownership-policy "
        f"runners={result['runners']} "
        f"families={result['ownership_families']} "
        f"capacity-models={result['capacity_models']} "
        f"transfers={result['transfer_checks']} "
        f"equip={result['equip_checks']} "
        f"roundtrips={result['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
