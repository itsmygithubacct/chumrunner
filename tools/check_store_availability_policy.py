#!/usr/bin/env python3
"""Validate authored store classes and availability gates."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys
from typing import Any


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "availability_dimensions",
    "store_classes",
    "native_test",
}
CLASS_KEYS = {
    "id",
    "display_name",
    "vendor_id",
    "policy",
    "district_id",
    "unlock_stage",
    "faction_id",
    "required_contact_id",
    "minimum_faction_reputation",
    "minimum_global_reputation",
    "fulfillment_hours",
    "faction_favor_cost",
    "open_hour",
    "close_hour",
    "qualification",
    "stock",
}
STOCK_KEYS = {"items", "ammunition", "equipment"}
VENDOR_KEYS = {
    "id",
    "name",
    "policy",
    "area",
    "unlock_stage",
    "faction",
    "required_contact",
    "minimum_faction_reputation",
    "minimum_global_reputation",
    "markup",
    "fulfillment_hours",
    "faction_favor_cost",
    "open_hour",
    "close_hour",
    "items",
    "ammunition",
    "equipment",
}
NATIVE_KEYS = {
    "function",
    "command",
    "make_target",
    "stores",
    "classes",
    "admissions",
    "district_rejections",
    "progression_rejections",
    "qualification_rejections",
    "contact_rejections",
    "faction_rejections",
    "reputation_rejections",
    "schedule_rejections",
    "transaction_rechecks",
}
EXPECTED_DIMENSIONS = [
    "contact",
    "faction",
    "district",
    "progression",
    "cadence",
]
EXPECTED_CLASSES = [
    {
        "id": "legal-general",
        "display_name": "LEGAL/GENERAL",
        "vendor_id": "null-cooperative",
        "policy": "general",
        "district_id": "null-market",
        "unlock_stage": 0,
        "faction_id": "free-runners",
        "required_contact_id": None,
        "minimum_faction_reputation": -5,
        "minimum_global_reputation": 0,
        "fulfillment_hours": 0,
        "faction_favor_cost": 0,
        "open_hour": 0,
        "close_hour": 0,
        "qualification": "none",
        "stock": {
            "items": ["medpatch", "edge-stim"],
            "ammunition": ["heavy-pistol-rounds"],
            "equipment": [
                "mesh-coat",
                "dock-leathers",
                "hushweave-jacket",
                "courier-harness",
                "rain-shell",
                "medica-apron",
            ],
        },
    },
    {
        "id": "weapons-armor",
        "display_name": "WEAPONS/ARMOR",
        "vendor_id": "razor-counter",
        "policy": "weapons",
        "district_id": "azure-transit",
        "unlock_stage": 1,
        "faction_id": "tide-assembly",
        "required_contact_id": None,
        "minimum_faction_reputation": -3,
        "minimum_global_reputation": 0,
        "fulfillment_hours": 0,
        "faction_favor_cost": 0,
        "open_hour": 0,
        "close_hour": 0,
        "qualification": "none",
        "stock": {
            "items": ["frag-charge", "ap-ammo"],
            "ammunition": [
                "heavy-pistol-rounds",
                "needle-caseless",
                "drone-rifle-rounds",
            ],
            "equipment": [
                "predator",
                "needle-smg",
                "drone-rifle",
                "mesh-coat",
                "dermal-plate",
                "tide-knife",
                "breaker-baton",
                "dockhand-gauntlet",
                "gull-pistol",
                "hush-pistol",
                "quay-revolver",
                "rain-carbine",
                "cinder-burst",
                "sump-sweeper",
                "glass-needle",
                "rail-lantern",
                "mercy-stunner",
                "cinder-vest",
                "brine-plates",
                "riot-mantle",
                "relay-harness",
                "breaker-suit",
            ],
        },
    },
    {
        "id": "technical-deck",
        "display_name": "TECHNICAL/DECK",
        "vendor_id": "signal-house",
        "policy": "technical",
        "district_id": "kestrel-lab",
        "unlock_stage": 2,
        "faction_id": "signal-union",
        "required_contact_id": None,
        "minimum_faction_reputation": -4,
        "minimum_global_reputation": 0,
        "fulfillment_hours": 1,
        "faction_favor_cost": 0,
        "open_hour": 6,
        "close_hour": 22,
        "qualification": "matrix-or-security-12",
        "stock": {
            "items": ["ap-ammo"],
            "ammunition": [
                "needle-caseless",
                "drone-rifle-rounds",
            ],
            "equipment": [
                "ghost-link",
                "control-rig",
                "echo-lens",
                "hush-pistol",
                "glass-needle",
                "signal-cloak",
                "relay-harness",
                "quicksilver-relay",
                "whisper-jack",
                "handline-rig",
                "subdermal-mesh",
                "clot-governor",
                "salt-eye",
            ],
        },
    },
    {
        "id": "magic",
        "display_name": "MAGIC",
        "vendor_id": "ember-exchange",
        "policy": "magical",
        "district_id": "brine-ward",
        "unlock_stage": 2,
        "faction_id": "signal-union",
        "required_contact_id": None,
        "minimum_faction_reputation": -3,
        "minimum_global_reputation": 0,
        "fulfillment_hours": 1,
        "faction_favor_cost": 0,
        "open_hour": 16,
        "close_hour": 6,
        "qualification": "magic-12",
        "stock": {
            "items": ["medpatch", "edge-stim"],
            "ammunition": [],
            "equipment": [
                "unaugmented",
                "hushweave-jacket",
                "signal-cloak",
                "glass-fiber",
            ],
        },
    },
    {
        "id": "restricted-underground",
        "display_name": "RESTRICTED/UNDERGROUND",
        "vendor_id": "undertow-cache",
        "policy": "restricted",
        "district_id": "sump-gardens",
        "unlock_stage": 4,
        "faction_id": "sump-compact",
        "required_contact_id": "edda-moss-contact",
        "minimum_faction_reputation": 0,
        "minimum_global_reputation": 4,
        "fulfillment_hours": 2,
        "faction_favor_cost": 1,
        "open_hour": 18,
        "close_hour": 4,
        "qualification": "contact-and-reputation",
        "stock": {
            "items": ["frag-charge", "ap-ammo", "edge-stim"],
            "ammunition": [
                "heavy-pistol-rounds",
                "needle-caseless",
                "drone-rifle-rounds",
            ],
            "equipment": [
                "dermal-plate",
                "reflex-rig",
                "dermal-weave",
                "pain-buffer",
                "bloom-caster",
                "rail-lantern",
                "riot-mantle",
                "vault-shell",
                "breaker-suit",
                "glass-fiber",
                "tideglass-carapace",
                "storm-reflex",
                "abyss-bridge",
                "swarm-crown",
                "bulkhead-lattice",
                "anchor-heart",
                "horizon-array",
            ],
        },
    },
]
EXPECTED_NATIVE = {
    "function": "game_store_availability_selftest",
    "command": "--store-availability-test",
    "make_target": "test-store-availability",
    "stores": 5,
    "classes": 5,
    "admissions": 5,
    "district_rejections": 5,
    "progression_rejections": 4,
    "qualification_rejections": 2,
    "contact_rejections": 2,
    "faction_rejections": 1,
    "reputation_rejections": 1,
    "schedule_rejections": 3,
    "transaction_rechecks": 1,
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


def exact_list(value: object, label: str) -> list[Any]:
    if not isinstance(value, list):
        fail(f"{label} must be a list")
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
    campaign: object,
    compiler_source: str,
    header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    package_source: str,
) -> dict[str, int]:
    checked = exact_object(
        policy, ROOT_KEYS, "store availability policy"
    )
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-ECO-003":
        fail("requirement_id must be CR-ECO-003")
    if checked["availability_dimensions"] != EXPECTED_DIMENSIONS:
        fail("availability dimensions differ")

    classes = exact_list(checked["store_classes"], "store_classes")
    normalized_classes = []
    for index, record in enumerate(classes):
        store_class = exact_object(
            record, CLASS_KEYS, f"store class {index}"
        )
        exact_object(
            store_class["stock"], STOCK_KEYS, f"store stock {index}"
        )
        normalized_classes.append(store_class)
    if normalized_classes != EXPECTED_CLASSES:
        fail("store class contract differs")
    if len({record["id"] for record in normalized_classes}) != len(
        normalized_classes
    ):
        fail("store class IDs must be unique")

    native = exact_object(
        checked["native_test"], NATIVE_KEYS, "native_test"
    )
    if native != EXPECTED_NATIVE:
        fail("native store availability contract differs")

    if not isinstance(campaign, dict):
        fail("campaign must be an object")
    campaign_root = campaign
    areas = exact_list(campaign_root.get("areas"), "campaign areas")
    factions = exact_list(
        campaign_root.get("factions"), "campaign factions"
    )
    contacts = exact_list(
        campaign_root.get("contacts"), "campaign contacts"
    )
    vendors = exact_list(
        campaign_root.get("vendors"), "campaign vendors"
    )
    if len(vendors) != len(normalized_classes):
        fail("campaign store count differs")
    area_ids = [
        area.get("id") if isinstance(area, dict) else None
        for area in areas
    ]
    faction_ids = {
        faction.get("id")
        for faction in factions
        if isinstance(faction, dict)
    }
    contacts_by_id = {
        contact.get("id"): contact
        for contact in contacts
        if isinstance(contact, dict)
    }
    for index, (vendor_value, store_class) in enumerate(
        zip(vendors, normalized_classes, strict=True)
    ):
        vendor = exact_object(
            vendor_value, VENDOR_KEYS, f"campaign vendor {index}"
        )
        area_id = vendor["area"]
        if (
            not isinstance(area_id, int)
            or area_id < 0
            or area_id >= len(area_ids)
        ):
            fail(f"campaign vendor {index} district is invalid")
        if {
            "vendor_id": vendor["id"],
            "policy": vendor["policy"],
            "district_id": area_ids[area_id],
            "unlock_stage": vendor["unlock_stage"],
            "faction_id": vendor["faction"],
            "required_contact_id": vendor["required_contact"],
            "minimum_faction_reputation":
                vendor["minimum_faction_reputation"],
            "minimum_global_reputation":
                vendor["minimum_global_reputation"],
            "fulfillment_hours": vendor["fulfillment_hours"],
            "faction_favor_cost": vendor["faction_favor_cost"],
            "open_hour": vendor["open_hour"],
            "close_hour": vendor["close_hour"],
            "stock": {
                "items": vendor["items"],
                "ammunition": vendor["ammunition"],
                "equipment": vendor["equipment"],
            },
        } != {
            "vendor_id": store_class["vendor_id"],
            "policy": store_class["policy"],
            "district_id": store_class["district_id"],
            "unlock_stage": store_class["unlock_stage"],
            "faction_id": store_class["faction_id"],
            "required_contact_id": store_class["required_contact_id"],
            "minimum_faction_reputation":
                store_class["minimum_faction_reputation"],
            "minimum_global_reputation":
                store_class["minimum_global_reputation"],
            "fulfillment_hours": store_class["fulfillment_hours"],
            "faction_favor_cost": store_class["faction_favor_cost"],
            "open_hour": store_class["open_hour"],
            "close_hour": store_class["close_hour"],
            "stock": store_class["stock"],
        }:
            fail(f"campaign vendor {index} differs from policy")
        if vendor["faction"] not in faction_ids:
            fail(f"campaign vendor {index} faction is invalid")
        contact_id = vendor["required_contact"]
        if contact_id is not None:
            contact = contacts_by_id.get(contact_id)
            if not isinstance(contact, dict):
                fail(f"campaign vendor {index} contact is invalid")
            if (
                contact.get("area") != vendor["area"]
                or contact.get("faction") != vendor["faction"]
            ):
                fail(
                    f"campaign vendor {index} contact relation differs"
                )

    require_tokens(
        compiler_source,
        (
            '"faction", "required_contact"',
            '"minimum_faction_reputation", '
            '"minimum_global_reputation"',
            '"open_hour", "close_hour"',
            "vendor {index} required_contact must share its district",
            "vendor {index} required_contact must share its faction",
            "public policy must remain available ",
            "specialist policy requires ",
            "vendors must cover all five store policies exactly once",
            'contact_index[vendor["required_contact"]]',
            "faction_index[vendor['faction']]",
        ),
        "content compiler",
    )
    require_tokens(
        header,
        (
            "CHUM_VENDOR_GENERAL",
            "CHUM_VENDOR_WEAPONS",
            "CHUM_VENDOR_TECHNICAL",
            "CHUM_VENDOR_MAGICAL",
            "CHUM_VENDOR_RESTRICTED",
            "int faction_id;",
            "int required_contact_id;",
            "int minimum_faction_reputation;",
            "int minimum_global_reputation;",
            "typedef struct chum_store_availability_report",
            "game_store_availability_selftest(",
        ),
        "store availability API",
    )

    names = function_body(
        game_source, "const char *game_vendor_policy_name("
    )
    for store_class in normalized_classes:
        require_tokens(
            names,
            (f'"{store_class["display_name"]}"',),
            "store class names",
        )
    access = function_body(
        game_source, "static bool vendor_policy_accessible("
    )
    require_tokens(
        access,
        (
            "current_district_id(game) != vendor->area_id",
            "!local_hour_in_window(",
            "vendor->open_hour",
            "vendor->close_hour",
            "game->mission_stage < vendor->unlock_stage",
            "game->faction_reputation[vendor->faction_id]",
            "vendor->minimum_faction_reputation",
            "game->reputation < vendor->minimum_global_reputation",
            "vendor->required_contact_id >= 0",
            "game_contact_available(game, vendor->required_contact_id)",
            "derived.matrix_score >= 12",
            "derived.security_score >= 12",
            "derived.magic_score >= 12",
        ),
        "runtime availability",
    )
    buy = function_body(
        game_source, "game_event game_vendor_buy("
    )
    require_tokens(
        buy,
        (
            "vendor_policy_accessible(game, vendor)",
            "vendor_stocked(vendor, section, record_id)",
            "owner_has_capacity(",
            "game->credits < price",
        ),
        "store transaction",
    )
    selftest = function_body(
        game_source, "bool game_store_availability_selftest("
    )
    require_tokens(
        selftest,
        (
            "store_prepare_vendor_access(",
            "vendor_policy_accessible(",
            "game_open_vendor(",
            "game_vendor_buy(",
            "result.stores != 5",
            "result.classes != 5",
            "result.admissions != 5",
            "result.district_rejections != 5",
            "result.progression_rejections != 4",
            "result.qualification_rejections != 2",
            "result.contact_rejections != 2",
            "result.faction_rejections != 1",
            "result.reputation_rejections != 1",
            "result.schedule_rejections != 3",
            "result.transaction_rechecks != 1",
        ),
        "native store availability selftest",
    )
    vendor_view = function_body(
        render_source, "static void draw_vendor("
    )
    require_tokens(
        vendor_view,
        (
            "game_vendor_policy_name(vendor->policy)",
            "vendor->open_hour",
            "vendor->close_hour",
            "vendor->markup",
            'stocked ? "C " : "LOCK "',
        ),
        "store presentation",
    )
    require_tokens(
        main_source,
        (
            "--store-availability-test",
            "store_availability_test(",
            "PASS store-availability",
        ),
        "store availability CLI",
    )
    require_tokens(
        makefile,
        (
            "test-store-availability:",
            "store-availability-policy:",
            "$(STORE_AVAILABILITY_CHECKER)",
        ),
        "store availability build",
    )
    require_tokens(
        readme,
        (
            "packaging/store-availability-policy.json",
            "make test-store-availability",
        ),
        "store availability documentation",
    )
    require_tokens(
        package_source,
        ('"packaging/store-availability-policy.json"',),
        "release package",
    )

    return {
        "stores": len(vendors),
        "classes": len(normalized_classes),
        "dimensions": len(EXPECTED_DIMENSIONS),
        "admissions": native["admissions"],
        "rejections": (
            native["district_rejections"]
            + native["progression_rejections"]
            + native["qualification_rejections"]
            + native["contact_rejections"]
            + native["faction_rejections"]
            + native["reputation_rejections"]
            + native["schedule_rejections"]
        ),
        "transaction_rechecks": native["transaction_rechecks"],
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Validate Chumrunner's authored store availability policy"
        )
    )
    parser.add_argument(
        "policy",
        type=Path,
        help="path to store-availability-policy.json",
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
            campaign=json.loads(
                (root / "content/campaign.json").read_text(
                    encoding="utf-8"
                )
            ),
            compiler_source=(
                root / "tools/compile_game_content.py"
            ).read_text(encoding="utf-8"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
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
        print(
            f"store availability policy error: {error}",
            file=sys.stderr,
        )
        return 1
    print(
        "PASS store-availability-policy "
        f"stores={result['stores']} "
        f"classes={result['classes']} "
        f"dimensions={result['dimensions']} "
        f"admitted={result['admissions']} "
        f"rejections={result['rejections']} "
        f"transaction={result['transaction_rechecks']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
