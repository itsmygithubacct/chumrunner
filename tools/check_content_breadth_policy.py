#!/usr/bin/env python3
"""Validate Chumrunner's locked production-content breadth contract."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys
import tarfile
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


SPELL_ROLES = (
    "offensive",
    "defensive",
    "healing",
    "detection",
    "concealment",
    "manipulation",
)
HOSTILE_ROLES = (
    "assault",
    "ranged",
    "cover",
    "hunter",
    "sentry",
    "support",
    "breacher",
    "suppressor",
    "controller",
    "saboteur",
    "adept",
    "matrix-linked",
)
HOSTILE_KINDS = (
    "human",
    "security",
    "creature",
    "drone",
    "magic",
    "matrix-linked",
)
HOSTILE_TACTICS = ("pressure", "guard", "opportunist")
RUN_FAMILIES = (
    "bodyguard-run",
    "bounty-run",
    "courier-run",
    "enforcement-run",
    "matrix-run",
    "acquisition-run",
    "extraction-run",
)
RUN_APPROACHES = ("discreet", "standard", "contested")
CONTACT_ROLES = (
    "broker",
    "employer",
    "runner",
    "transport",
    "medicine",
    "gear",
    "information",
)
CONTACT_ROLE_COUNTS = {
    "broker": 1,
    "employer": 4,
    "runner": 10,
    "transport": 4,
    "medicine": 3,
    "gear": 4,
    "information": 5,
}
RECRUIT_ROUTES = ("physical", "social", "technical", "magic")
WEAPON_ROLES = (
    "melee",
    "sidearm",
    "automatic",
    "long-range",
    "area",
    "nonlethal",
)
CYBERWARE_EFFECTS = (
    "reflex",
    "matrix",
    "control",
    "armor",
    "resilience",
    "sensor",
)
SITE_ROUTES = ("quiet", "loud", "technical", "magical", "matrix")
SITE_SECURITY_TIERS = (2, 3, 4, 5)
RUN_MECHANIC_FIELDS = (
    "reward_delta",
    "risk_delta",
    "opposition_delta",
    "deadline_delta",
    "quiet_bonus_percent",
    "collateral_pay_percent",
    "optional_bonus_percent",
)
EXPECTED_HASH = "f90ba0a4"
EXPECTED_OUTPUT = (
    "PASS content-breadth spells=18 spell-roles=6 spell-variants=3 "
    "hostiles=36 hostile-roles=12 kinds=6 tactics=3 "
    "hostile-variants=3 run-templates=21 run-families=7 "
    "run-variants=3 approaches=3 routes=21 roundtrips=21 "
    "contacts=31 contact-roles=7 discoveries=19 availability=62 "
    "contact-roundtrips=1 runners=10 runner-routes=4 hires=9 "
    "runner-roundtrips=9 equipment=51 weapons=16 weapon-roles=6 "
    "armor=16 armor-tradeoffs=16 cyberware=18 cyberware-effects=6 "
    "suppliers=51 equipment-behaviors=11 equipment-roundtrips=1 "
    "site-kits=12 site-route-types=5 site-routes=60 "
    "site-security-tiers=4 site-roundtrips=60 "
    "turns=1000 hash=f90ba0a4"
)
SUPPORT_PATHS = (
    "docs/content-breadth.md",
    "packaging/content-breadth-policy.json",
)


def fail(message: str) -> None:
    raise ValueError(message)


def load_json(path: Path) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        fail(f"cannot load {path}: {error}")


def exact_object(value: object, keys: set[str], label: str) -> dict[str, object]:
    if not isinstance(value, dict) or set(value) != keys:
        fail(f"{label} fields differ")
    return value


def exact_strings(value: object, expected: tuple[str, ...], label: str) -> None:
    if not isinstance(value, list) or value != list(expected):
        fail(f"{label} differs")


def require_tokens(source: str, tokens: tuple[str, ...], label: str) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} is missing {missing[0]!r}")


def load_inputs(root: Path) -> dict[str, object]:
    return {
        "campaign": load_json(root / "content/campaign.json"),
        "game_header": (root / "src/game.h").read_text(encoding="utf-8"),
        "game_source": read_source(root, "src/game.c"),
        "contracts_source": (
            root / "src/contracts.c"
        ).read_text(encoding="utf-8"),
        "content_source": (root / "src/content.c").read_text(encoding="utf-8"),
        "compiler_source": (
            root / "tools/compile_game_content.py"
        ).read_text(encoding="utf-8"),
        "main_source": read_source(root, "src/main.c"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "document": (
            root / "docs/content-breadth.md"
        ).read_text(encoding="utf-8"),
        "provenance": load_json(root / "packaging/release-provenance.json"),
        "package_source": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
    }


def validate(
    policy: object,
    *,
    campaign: object,
    game_header: str,
    game_source: str,
    contracts_source: str,
    content_source: str,
    compiler_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    document: str,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(
        policy,
        {
            "schema_version",
            "contract",
            "release",
            "spells",
            "hostiles",
            "run_templates",
            "contacts",
            "recruitable_runners",
            "equipment",
            "site_kits",
            "runtime",
            "release_support",
        },
        "content breadth policy",
    )
    if (
        root["schema_version"] != 1
        or root["contract"] != "chumrunner-content-breadth-v1"
        or root["release"] != "0.66.0"
    ):
        fail("content breadth policy identity differs")

    spells_policy = exact_object(
        root["spells"],
        {"records", "roles", "variants_per_role"},
        "spell policy",
    )
    exact_strings(spells_policy["roles"], SPELL_ROLES, "spell roles")
    if (
        spells_policy["records"] != 18
        or spells_policy["variants_per_role"] != 3
    ):
        fail("spell breadth targets differ")

    hostiles_policy = exact_object(
        root["hostiles"],
        {
            "records",
            "roles",
            "setting_kinds",
            "tactics",
            "variants_per_role",
            "tactics_per_role",
        },
        "hostile policy",
    )
    exact_strings(hostiles_policy["roles"], HOSTILE_ROLES, "hostile roles")
    exact_strings(
        hostiles_policy["setting_kinds"],
        HOSTILE_KINDS,
        "hostile setting kinds",
    )
    exact_strings(
        hostiles_policy["tactics"],
        HOSTILE_TACTICS,
        "hostile tactics",
    )
    if (
        hostiles_policy["records"] != 36
        or hostiles_policy["variants_per_role"] != 3
        or hostiles_policy["tactics_per_role"] != 3
    ):
        fail("hostile breadth targets differ")

    run_policy = exact_object(
        root["run_templates"],
        {"records", "families", "approaches", "variants_per_family"},
        "run-template policy",
    )
    exact_strings(run_policy["families"], RUN_FAMILIES, "run families")
    exact_strings(run_policy["approaches"], RUN_APPROACHES, "run approaches")
    if (
        run_policy["records"] != 21
        or run_policy["variants_per_family"] != 3
    ):
        fail("run-template breadth targets differ")

    contact_policy = exact_object(
        root["contacts"],
        {"records", "roles", "role_counts", "visit_discoveries"},
        "contact policy",
    )
    exact_strings(contact_policy["roles"], CONTACT_ROLES, "contact roles")
    if (
        contact_policy["records"] != 31
        or contact_policy["role_counts"] != CONTACT_ROLE_COUNTS
        or contact_policy["visit_discoveries"] != 19
    ):
        fail("contact breadth targets differ")

    recruit_policy = exact_object(
        root["recruitable_runners"],
        {"records", "routes", "active_cap", "hireable"},
        "recruitable-runner policy",
    )
    exact_strings(
        recruit_policy["routes"],
        RECRUIT_ROUTES,
        "recruitable-runner routes",
    )
    if (
        recruit_policy["records"] != 10
        or recruit_policy["active_cap"] != 3
        or recruit_policy["hireable"] != 9
    ):
        fail("recruitable-runner breadth targets differ")

    equipment_policy = exact_object(
        root["equipment"],
        {
            "records",
            "weapon_records",
            "weapon_roles",
            "armor_records",
            "unique_armor_tradeoffs",
            "cyberware_records",
            "cyberware_effects",
            "variants_per_cyberware_effect",
            "supplier_routes",
        },
        "equipment policy",
    )
    exact_strings(
        equipment_policy["weapon_roles"],
        WEAPON_ROLES,
        "weapon roles",
    )
    exact_strings(
        equipment_policy["cyberware_effects"],
        CYBERWARE_EFFECTS,
        "cyberware effects",
    )
    if (
        equipment_policy["records"] != 51
        or equipment_policy["weapon_records"] != 16
        or equipment_policy["armor_records"] != 16
        or equipment_policy["unique_armor_tradeoffs"] != 16
        or equipment_policy["cyberware_records"] != 18
        or equipment_policy["variants_per_cyberware_effect"] != 3
        or equipment_policy["supplier_routes"] != 51
    ):
        fail("equipment breadth targets differ")

    site_policy = exact_object(
        root["site_kits"],
        {"records", "routes", "routes_per_kit", "security_tiers"},
        "site-kit policy",
    )
    exact_strings(site_policy["routes"], SITE_ROUTES, "site-kit routes")
    if (
        site_policy["records"] != 12
        or site_policy["routes_per_kit"] != 5
        or site_policy["security_tiers"] != list(SITE_SECURITY_TIERS)
    ):
        fail("site-kit breadth targets differ")

    runtime = exact_object(
        root["runtime"],
        {
            "function",
            "command",
            "make_target",
            "seeded_enemy_turns",
            "seeded_template_routes",
            "canonical_template_roundtrips",
            "contact_discovery_routes",
            "contact_availability_routes",
            "canonical_contact_roundtrips",
            "recruit_hires",
            "canonical_recruit_roundtrips",
            "equipment_behavior_routes",
            "canonical_equipment_roundtrips",
            "site_route_replays",
            "canonical_site_roundtrips",
            "hash",
            "expected_output",
        },
        "content breadth runtime",
    )
    if runtime != {
        "function": "game_content_breadth_selftest",
        "command": "--content-breadth-test",
        "make_target": "test-content-breadth",
        "seeded_enemy_turns": 1000,
        "seeded_template_routes": 21,
        "canonical_template_roundtrips": 21,
        "contact_discovery_routes": 19,
        "contact_availability_routes": 62,
        "canonical_contact_roundtrips": 1,
        "recruit_hires": 9,
        "canonical_recruit_roundtrips": 9,
        "equipment_behavior_routes": 11,
        "canonical_equipment_roundtrips": 1,
        "site_route_replays": 60,
        "canonical_site_roundtrips": 60,
        "hash": EXPECTED_HASH,
        "expected_output": EXPECTED_OUTPUT,
    }:
        fail("content breadth runtime contract differs")
    exact_strings(root["release_support"], SUPPORT_PATHS, "release support")

    campaign_root = exact_object(
        campaign,
        set(campaign) if isinstance(campaign, dict) else set(),
        "campaign",
    )
    spells = campaign_root.get("spells")
    enemies = campaign_root.get("enemies")
    templates = campaign_root.get("run_templates")
    contacts = campaign_root.get("contacts")
    recruits = campaign_root.get("recruitable_runners")
    runner_ai_profiles = campaign_root.get("runner_ai_profiles")
    equipment = campaign_root.get("equipment")
    vendors = campaign_root.get("vendors")
    site_kits = campaign_root.get("site_kits")
    missions = campaign_root.get("missions")
    battlefields = campaign_root.get("battlefields")
    if not isinstance(spells, list) or len(spells) != 18:
        fail("campaign spell record count differs")
    if not isinstance(enemies, list) or len(enemies) != 36:
        fail("campaign hostile record count differs")
    if not isinstance(templates, list) or len(templates) != 21:
        fail("campaign run-template record count differs")
    if not isinstance(contacts, list) or len(contacts) != 31:
        fail("campaign contact record count differs")
    if not isinstance(recruits, list) or len(recruits) != 10:
        fail("campaign recruitable-runner record count differs")
    if not isinstance(runner_ai_profiles, list) or not runner_ai_profiles:
        fail("campaign runner-AI profiles are missing")
    if not isinstance(equipment, list) or len(equipment) != 51:
        fail("campaign equipment record count differs")
    if not isinstance(vendors, list) or not vendors:
        fail("campaign vendor records are missing")
    if not isinstance(site_kits, list) or len(site_kits) != 12:
        fail("campaign site-kit record count differs")
    if not isinstance(missions, list) or len(missions) != 12:
        fail("campaign mission records are missing")
    if not isinstance(battlefields, list) or len(battlefields) != 12:
        fail("campaign site-kit battlefields are missing")

    spell_counts = {role: 0 for role in SPELL_ROLES}
    spell_ids: set[str] = set()
    for record in spells:
        if not isinstance(record, dict):
            fail("campaign spell record is not an object")
        identifier = record.get("id")
        role = record.get("role")
        if not isinstance(identifier, str) or identifier in spell_ids:
            fail("campaign spell IDs are invalid or duplicated")
        if role not in spell_counts:
            fail("campaign spell role is invalid")
        spell_ids.add(identifier)
        spell_counts[str(role)] += 1
    if set(spell_counts.values()) != {3}:
        fail("campaign does not provide three spells per role")

    enemy_counts = {role: 0 for role in HOSTILE_ROLES}
    enemy_tactics = {role: set() for role in HOSTILE_ROLES}
    enemy_ids: set[str] = set()
    kinds: set[str] = set()
    tactics: set[str] = set()
    for record in enemies:
        if not isinstance(record, dict):
            fail("campaign hostile record is not an object")
        identifier = record.get("id")
        role = record.get("ai")
        kind = record.get("kind")
        tactic = record.get("tactic")
        if not isinstance(identifier, str) or identifier in enemy_ids:
            fail("campaign hostile IDs are invalid or duplicated")
        if role not in enemy_counts:
            fail("campaign hostile role is invalid")
        if kind not in HOSTILE_KINDS:
            fail("campaign hostile kind is invalid")
        if tactic not in HOSTILE_TACTICS:
            fail("campaign hostile tactic is invalid")
        enemy_ids.add(identifier)
        enemy_counts[str(role)] += 1
        enemy_tactics[str(role)].add(str(tactic))
        kinds.add(str(kind))
        tactics.add(str(tactic))
    if set(enemy_counts.values()) != {3}:
        fail("campaign does not provide three hostiles per role")
    if any(values != set(HOSTILE_TACTICS) for values in enemy_tactics.values()):
        fail("campaign hostile role lacks the full tactic matrix")
    if kinds != set(HOSTILE_KINDS) or tactics != set(HOSTILE_TACTICS):
        fail("campaign hostile coverage is incomplete")

    template_counts = {family: 0 for family in RUN_FAMILIES}
    template_approaches = {family: set() for family in RUN_FAMILIES}
    template_signatures = {family: set() for family in RUN_FAMILIES}
    template_ids: set[str] = set()
    for index, record in enumerate(templates):
        if not isinstance(record, dict):
            fail("campaign run-template record is not an object")
        identifier = record.get("id")
        family = record.get("family")
        approach = record.get("approach")
        if not isinstance(identifier, str) or identifier in template_ids:
            fail("campaign run-template IDs are invalid or duplicated")
        if not isinstance(family, str) or family not in template_counts:
            fail("campaign run-template family is invalid")
        if not isinstance(approach, str) or approach not in RUN_APPROACHES:
            fail("campaign run-template approach is invalid")
        if RUN_FAMILIES[index // 3] != family:
            fail("campaign run templates are not grouped by family")
        signature = tuple(record.get(field) for field in RUN_MECHANIC_FIELDS)
        if (
            not all(type(value) is int for value in signature)
            or signature in template_signatures[str(family)]
        ):
            fail("campaign run-template mechanics are invalid or duplicated")
        template_ids.add(identifier)
        template_counts[str(family)] += 1
        template_approaches[str(family)].add(str(approach))
        template_signatures[str(family)].add(signature)
    if set(template_counts.values()) != {3}:
        fail("campaign does not provide three templates per run family")
    if any(
        approaches != set(RUN_APPROACHES)
        for approaches in template_approaches.values()
    ):
        fail("campaign run families lack the full approach matrix")

    contact_counts = {role: 0 for role in CONTACT_ROLES}
    contact_discoveries = 0
    contact_ids: set[str] = set()
    contacts_by_id: dict[str, dict[str, object]] = {}
    for record in contacts:
        if not isinstance(record, dict):
            fail("campaign contact record is not an object")
        identifier = record.get("id")
        role = record.get("role")
        if not isinstance(identifier, str) or identifier in contact_ids:
            fail("campaign contact IDs are invalid or duplicated")
        if not isinstance(role, str) or role not in contact_counts:
            fail("campaign contact role is invalid")
        if ((record.get("kind") == "runner") != (role == "runner")):
            fail("campaign contact runner kind and role differ")
        if type(record.get("discover_on_visit")) is not bool:
            fail("campaign contact discovery flag is invalid")
        contact_ids.add(identifier)
        contacts_by_id[identifier] = record
        contact_counts[role] += 1
        contact_discoveries += int(record["discover_on_visit"])
    if contact_counts != CONTACT_ROLE_COUNTS:
        fail("campaign contact role coverage differs")
    if contact_discoveries != 19:
        fail("campaign contact discovery coverage differs")

    runner_ai_ids = {
        record.get("id")
        for record in runner_ai_profiles
        if isinstance(record, dict) and isinstance(record.get("id"), str)
    }
    if len(runner_ai_ids) != len(runner_ai_profiles):
        fail("campaign runner-AI profile IDs are invalid or duplicated")
    recruit_ids: set[str] = set()
    recruit_contacts: set[str] = set()
    recruit_routes: set[str] = set()
    recruit_player_characters = 0
    linked_attributes = (2, 0, 3, 5, 2, 4)
    for index, record in enumerate(recruits):
        if not isinstance(record, dict):
            fail("campaign recruitable-runner record is not an object")
        identifier = record.get("id")
        if not isinstance(identifier, str) or identifier in recruit_ids:
            fail("campaign recruitable-runner IDs are invalid or duplicated")
        for field in (
            "name",
            "specialty",
            "summary",
            "preferred_tactics",
            "low_tide_callback",
        ):
            if not isinstance(record.get(field), str) or not record[field]:
                fail(f"campaign recruitable-runner {field} is invalid")
        if type(record.get("player_character")) is not bool:
            fail("campaign recruitable-runner player flag is invalid")
        route = record.get("route")
        if not isinstance(route, str) or route not in RECRUIT_ROUTES:
            fail("campaign recruitable-runner route is invalid")
        contact_id = record.get("contact")
        contact = (
            contacts_by_id.get(contact_id)
            if isinstance(contact_id, str)
            else None
        )
        if (
            contact is None
            or contact_id in recruit_contacts
            or contact.get("kind") != "runner"
            or contact.get("role") != "runner"
        ):
            fail("campaign recruitable-runner contact is invalid or duplicated")
        if (
            record.get("ai_profile") not in runner_ai_ids
            or contact.get("ai_profile") != record.get("ai_profile")
            or contact.get("name") != record.get("name")
        ):
            fail("campaign recruitable-runner contact profile differs")
        for field, minimum, maximum in (
            ("unlock_stage", 0, 11),
            ("loyalty", 1, 10),
            ("availability", 1, 100),
            ("fee", 0, 999),
        ):
            value = record.get(field)
            if type(value) is not int or value < minimum or value > maximum:
                fail(f"campaign recruitable-runner {field} is invalid")
        attributes = record.get("attributes")
        skills = record.get("skills")
        if (
            not isinstance(attributes, list)
            or len(attributes) != 6
            or any(
                type(value) is not int or value < 1 or value > 8
                for value in attributes
            )
        ):
            fail("campaign recruitable-runner attributes are invalid")
        if (
            not isinstance(skills, list)
            or len(skills) != 6
            or any(
                type(value) is not int or value < 0 or value > 8
                for value in skills
            )
        ):
            fail("campaign recruitable-runner skills are invalid")
        if any(
            value > attributes[linked_attributes[value_index]] + 1
            for value_index, value in enumerate(skills)
        ):
            fail("campaign recruitable-runner skill prerequisite differs")
        recruit_ids.add(identifier)
        recruit_contacts.add(contact_id)
        recruit_routes.add(route)
        recruit_player_characters += int(record["player_character"])
    if (
        recruit_player_characters != 1
        or not recruits[0]["player_character"]
    ):
        fail("campaign recruitable-runner player coverage differs")
    if recruit_routes != set(RECRUIT_ROUTES):
        fail("campaign recruitable-runner route coverage differs")

    equipment_ids: set[str] = set()
    equipment_slots: dict[str, str] = {}
    slot_counts = {"weapon": 0, "armor": 0, "cyberware": 0}
    weapon_roles: set[str] = set()
    armor_signatures: set[tuple[int, int, int]] = set()
    cyberware_counts = {effect: 0 for effect in CYBERWARE_EFFECTS}
    installable_cyberware = 0
    for record in equipment:
        if not isinstance(record, dict):
            fail("campaign equipment record is not an object")
        identifier = record.get("id")
        slot = record.get("slot")
        if not isinstance(identifier, str) or identifier in equipment_ids:
            fail("campaign equipment IDs are invalid or duplicated")
        if not isinstance(slot, str) or slot not in slot_counts:
            fail("campaign equipment slot is invalid")
        equipment_ids.add(identifier)
        equipment_slots[identifier] = slot
        slot_counts[slot] += 1
        if slot == "weapon":
            role = record.get("weapon_role")
            if not isinstance(role, str) or role not in WEAPON_ROLES:
                fail("campaign weapon role is invalid")
            weapon_roles.add(role)
        elif record.get("weapon_role") != "none":
            fail("campaign non-weapon role is invalid")
        if slot == "armor":
            signature = (
                record.get("power"),
                record.get("carry_bonus"),
                record.get("stealth_modifier"),
            )
            if not all(type(value) is int for value in signature):
                fail("campaign armor tradeoff is invalid")
            if signature in armor_signatures:
                fail("campaign armor tradeoff is duplicated")
            armor_signatures.add(signature)
        if slot == "cyberware":
            effect = record.get("cyberware_effect")
            capacity = record.get("capacity_cost")
            if effect == "none" and capacity == 0:
                continue
            if (
                not isinstance(effect, str)
                or effect not in cyberware_counts
                or type(capacity) is not int
                or capacity < 1
            ):
                fail("campaign cyberware effect is invalid")
            cyberware_counts[effect] += 1
            installable_cyberware += 1
    if slot_counts != {"weapon": 16, "armor": 16, "cyberware": 19}:
        fail("campaign equipment family counts differ")
    if weapon_roles != set(WEAPON_ROLES):
        fail("campaign weapon role coverage differs")
    if len(armor_signatures) != 16:
        fail("campaign armor tradeoff coverage differs")
    if (
        installable_cyberware != 18
        or set(cyberware_counts.values()) != {3}
    ):
        fail("campaign cyberware effect coverage differs")
    for record in recruits:
        for field, slot in (
            ("weapon", "weapon"),
            ("armor", "armor"),
            ("cyberware", "cyberware"),
        ):
            if equipment_slots.get(record.get(field)) != slot:
                fail("campaign recruitable-runner loadout is invalid")
    stocked_equipment: set[str] = set()
    for vendor in vendors:
        stock = vendor.get("equipment") if isinstance(vendor, dict) else None
        if not isinstance(stock, list) or not all(
            isinstance(identifier, str) for identifier in stock
        ):
            fail("campaign vendor equipment stock is invalid")
        stocked_equipment.update(stock)
    if stocked_equipment != equipment_ids:
        fail("campaign equipment supplier coverage differs")

    mission_ids = [
        record.get("id") if isinstance(record, dict) else None
        for record in missions
    ]
    site_ids: set[str] = set()
    site_security_tiers: set[int] = set()
    for index, record in enumerate(site_kits):
        if not isinstance(record, dict):
            fail("campaign site-kit record is not an object")
        identifier = record.get("id")
        if not isinstance(identifier, str) or identifier in site_ids:
            fail("campaign site-kit IDs are invalid or duplicated")
        if record.get("mission") != mission_ids[index]:
            fail("campaign site-kit mission coverage differs")
        if record.get("battlefield") != index:
            fail("campaign site-kit battlefield coverage differs")
        if record.get("routes") != list(SITE_ROUTES):
            fail("campaign site-kit route coverage differs")
        security_tier = record.get("security_tier")
        if (
            type(security_tier) is not int
            or security_tier not in SITE_SECURITY_TIERS
        ):
            fail("campaign site-kit security tier is invalid")
        site_ids.add(identifier)
        site_security_tiers.add(security_tier)
    if site_security_tiers != set(SITE_SECURITY_TIERS):
        fail("campaign site-kit security coverage differs")
    for battlefield in battlefields:
        if not isinstance(battlefield, list):
            fail("campaign site-kit battlefield is invalid")
        for feature in "dhot":
            if sum(
                row.count(feature)
                for row in battlefield
                if isinstance(row, str)
            ) != 1:
                fail("campaign site-kit battlefield feature coverage differs")

    require_tokens(
        compiler_source,
        (
            'spells = require_list(root, "spells", 18)',
            'enemies = require_list(root, "enemies", 36)',
            'run_templates = require_list(root, "run_templates", 21)',
            'contacts = require_list(root, "contacts", 31)',
            'recruitable_runners = require_list(root, "recruitable_runners", 10)',
            'equipment = require_list(root, "equipment", 51)',
            'site_kits = require_list(root, "site_kits", 12)',
            'battlefields = require_list(root, "battlefields", 12)',
            '"kind", "tactic",',
            '"breacher", "suppressor", "controller", "saboteur", "adept",',
            '"enemy roles must provide exactly three variants"',
            '"enemy role variants must cover all three tactics"',
            '"spells must provide three records for every functional role"',
            '"run families must provide exactly three templates"',
            '"run family templates must cover all three approaches"',
            '"contacts must cover every operational role"',
            '"contacts must provide exactly 19 visit discoveries"',
            '"recruitable runners must use unique contacts"',
            '"recruitable runners must cover every operational route"',
            '"equipment must provide 16 weapons, 16 armor, and 19 cyber records"',
            '"weapons must cover melee, sidearm, automatic, long-range, area, and nonlethal"',
            '"armor records must have distinct protection/carry/stealth tradeoffs"',
            '"cyberware must provide three records for each active effect"',
            '"every equipment record must have at least one supplier route"',
            '"site kits must cover every mission and battlefield"',
            '"site kits must cover four security tiers"',
            '"site-kit battlefield feature coverage differs"',
            "CHUM_GENERATED_RUN_TEMPLATES[CHUM_RUN_TEMPLATE_COUNT]",
            "CHUM_GENERATED_RECRUITABLE_RUNNERS",
            "CHUM_GENERATED_SITE_KITS[CHUM_SITE_KIT_COUNT]",
            "contact_role_ids = {",
        ),
        "content compiler breadth contract",
    )
    require_tokens(
        game_header,
        (
            "#define CHUM_SPELL_COUNT 18",
            "#define CHUM_ENEMY_ARCHETYPE_COUNT 36",
            "#define CHUM_ENEMY_ROLE_COUNT 12",
            "#define CHUM_ENEMY_KIND_COUNT 6",
            "#define CHUM_ENEMY_TACTIC_COUNT 3",
            "#define CHUM_RUN_TEMPLATE_VARIANTS 3",
            "#define CHUM_RUN_TEMPLATE_COUNT 21",
            "#define CHUM_CONTACT_COUNT 31",
            "#define CHUM_CONTACT_ROLE_COUNT 7",
            "#define CHUM_RECRUITABLE_RUNNER_COUNT 10",
            "#define CHUM_WEAPON_COUNT 16",
            "#define CHUM_ARMOR_COUNT 16",
            "#define CHUM_INSTALLABLE_CYBERWARE_COUNT 18",
            "#define CHUM_CYBERWARE_RECORD_COUNT 19",
            "#define CHUM_EQUIPMENT_COUNT 51",
            "#define CHUM_SITE_KIT_COUNT 12",
            "#define CHUM_SITE_ROUTE_COUNT 5",
            "CHUM_AI_BREACHER = 6",
            "CHUM_AI_MATRIX_LINKED = 11",
            "CHUM_ENEMY_OPPORTUNIST = 2",
            "chum_enemy_kind kind;",
            "chum_enemy_tactic tactic;",
            "typedef struct chum_run_template",
            "chum_run_approach approach;",
            "typedef enum chum_contact_role",
            "chum_contact_role role;",
            "bool discover_on_visit;",
            "typedef enum chum_recruit_route",
            "CHUM_RECRUIT_ROUTE_COUNT = 4",
            "typedef struct chum_recruitable_runner",
            "const char *preferred_tactics;",
            "const char *low_tide_callback;",
            "typedef enum chum_weapon_role",
            "CHUM_WEAPON_ROLE_COUNT = 6",
            "chum_weapon_role weapon_role;",
            "int carry_bonus;",
            "int stealth_modifier;",
            "typedef enum chum_site_route",
            "typedef struct chum_site_kit",
            "uint32_t route_mask;",
        ),
        "runtime breadth types",
    )
    require_tokens(
        content_source,
        (
            "spell_role_counts[index] != 3",
            "enemy_role_counts[index] != 3",
            "compiled enemy role variants are incomplete",
            "compiled enemy setting-kind coverage is incomplete",
            "compiled run-template coverage is incomplete",
            "compiled contact role coverage is incomplete",
            "compiled contact discovery coverage is incomplete",
            "game_content_recruitable_runner(int index)",
            "compiled recruitable runner invalid",
            "recruitable runner coverage is incomplete",
            "compiled weapon metadata invalid",
            "compiled non-armor metadata invalid",
            "compiled cyberware metadata invalid",
            "game_content_run_template(int index)",
            "game_content_site_kit(int index)",
            "compiled site-kit metadata invalid",
            "compiled site-kit security coverage is incomplete",
            "compiled site-kit battlefield features invalid",
        ),
        "compiled-content breadth validation",
    )
    require_tokens(
        game_source,
        (
            "most_vulnerable_living_crew(",
            "archetype->tactic == CHUM_ENEMY_GUARD",
            "archetype->ai == CHUM_AI_BREACHER",
            "archetype->ai == CHUM_AI_SUPPRESSOR",
            "if (archetype->ai == CHUM_AI_CONTROLLER) {",
            "archetype->ai == CHUM_AI_SABOTEUR",
            "archetype->ai == CHUM_AI_ADEPT",
            "archetype->ai == CHUM_AI_MATRIX_LINKED",
            "game_content_breadth_selftest(",
            "seeded AI replay did not cover every hostile variant",
            "content-breadth run-template coverage is incomplete",
            "content-breadth contact role coverage is incomplete",
            "content-breadth visit contact was not discovered",
            "content-breadth contact save roundtrip is not canonical",
            "content-breadth recruit route coverage is incomplete",
            "content-breadth recruit hire route failed",
            "content-breadth recruit active cap differs",
            "content-breadth recruit runtime coverage is incomplete",
            "content-breadth recruit %d payload is not canonical",
            "content-breadth equipment family coverage is incomplete",
            "content-breadth armor tradeoff is duplicated",
            "content-breadth cyberware effects are incomplete",
            "content-breadth equipment lacks a supplier route",
            "content-breadth area weapon behavior failed",
            "content-breadth nonlethal weapon behavior failed",
            "content-breadth cyberware effect behavior failed",
            "content-breadth equipment save roundtrip is not canonical",
            "content-breadth site-kit coverage is incomplete",
            "content-breadth site route roundtrip is not canonical",
            "replay_site_kit_route(",
            "game_contract_world_selftest(error, error_size)",
        ),
        "hostile behavior breadth",
    )
    require_tokens(
        contracts_source,
        (
            "game_contract_template_index(",
            "template->reward_delta",
            "template->risk_delta",
            "template->opposition_delta",
            "template->deadline_delta",
            "template->quiet_bonus_percent",
            "template->collateral_pay_percent",
            "template->optional_bonus_percent",
            "not every run template was playable",
            "game_contact_role_name(",
        ),
        "run-template behavior breadth",
    )
    require_tokens(
        main_source,
        (
            'strcmp(argv[1], "--content-breadth-test") == 0',
            "return content_breadth_test();",
            "PASS content-breadth spells=%d",
            "discoveries=%d",
            "runners=%d runner-routes=%d hires=%d runner-roundtrips=%d",
            "equipment=%d weapons=%d weapon-roles=%d",
            "equipment-behaviors=%d equipment-roundtrips=%d",
            "site-kits=%d site-route-types=%d site-routes=%d",
            "site-security-tiers=%d site-roundtrips=%d",
        ),
        "content breadth command",
    )
    command = (
        '    if (argc == 2 && strcmp(argv[1], "--content-breadth-test") == 0)\n'
        "        return content_breadth_test();\n"
    )
    graphics = "    graphics_ready = game_graphics_init();\n"
    if (
        command not in main_source
        or graphics not in main_source
        or main_source.index(command) > main_source.index(graphics)
    ):
        fail("content breadth replay must run before graphics initialization")
    require_tokens(
        makefile,
        (
            "test-content-breadth:",
            "./$(BIN) --content-breadth-test",
            "content-breadth-policy:",
            "$(CONTENT_BREADTH_CHECKER)",
        ),
        "content breadth Make wiring",
    )
    for text, label in (
        (readme, "README"),
        (document, "content breadth document"),
    ):
        require_tokens(
            text,
            (
                "18",
                "36",
                "12 tactical roles",
                "21",
                "31 contacts",
                "seven operational roles",
                "10 recruitable runners",
                "three active runners",
                "physical",
                "social",
                "51 equipment records",
                "16 weapons",
                "16 armor",
                "18 installable cyberware",
                "12 site kits",
                "60",
                "quiet",
                "loud",
                "technical",
                "magical",
                "Matrix",
                "discreet",
                "contested",
                "pressure",
                "opportunist",
            ),
            label,
        )

    provenance_root = exact_object(
        provenance,
        set(provenance) if isinstance(provenance, dict) else set(),
        "release provenance",
    )
    archive_paths = provenance_root.get("required_archive_paths")
    if not isinstance(archive_paths, list) or any(
        path not in archive_paths for path in SUPPORT_PATHS
    ):
        fail("provenance omits content breadth support")
    if any(f'"{path}"' not in package_source for path in SUPPORT_PATHS):
        fail("release package omits content breadth support")

    return {
        "spells": len(spells),
        "spell_roles": len(spell_counts),
        "hostiles": len(enemies),
        "hostile_roles": len(enemy_counts),
        "kinds": len(kinds),
        "tactics": len(tactics),
        "run_templates": len(templates),
        "run_families": len(template_counts),
        "run_approaches": len(RUN_APPROACHES),
        "contacts": len(contacts),
        "contact_roles": len(contact_counts),
        "contact_discoveries": contact_discoveries,
        "recruitable_runners": len(recruits),
        "recruit_routes": len(recruit_routes),
        "equipment": len(equipment),
        "weapon_roles": len(weapon_roles),
        "armor_tradeoffs": len(armor_signatures),
        "cyberware_effects": len(cyberware_counts),
        "equipment_suppliers": len(stocked_equipment),
        "site_kits": len(site_kits),
        "site_route_types": len(SITE_ROUTES),
        "site_security_tiers": len(site_security_tiers),
        "support": len(SUPPORT_PATHS),
    }


def replay(binary: Path) -> str:
    environment = {
        "HOME": "/nonexistent",
        "LANG": "C",
        "LC_ALL": "C",
        "PATH": os.environ.get("PATH", "/usr/bin:/bin"),
    }
    completed = subprocess.run(
        [str(binary.resolve()), "--content-breadth-test"],
        check=False,
        capture_output=True,
        text=True,
        env=environment,
        timeout=60,
    )
    output = completed.stdout.strip()
    if completed.returncode != 0:
        fail(
            "content breadth replay failed: "
            f"{completed.stderr.strip() or output}"
        )
    if output != EXPECTED_OUTPUT or completed.stderr:
        fail("content breadth replay output differs")
    return output


def replay_archive(archive: Path) -> str:
    if not archive.is_file():
        fail(f"release archive is missing: {archive}")
    expected_prefix = archive.name.removesuffix(".tar.gz")
    executable_name = (
        PurePosixPath(expected_prefix) / "chumrunner"
    ).as_posix()
    try:
        with tarfile.open(archive, "r:gz") as bundle:
            member = bundle.getmember(executable_name)
            if not member.isfile():
                fail("packaged content breadth executable is not a file")
            source = bundle.extractfile(member)
            if source is None:
                fail("packaged content breadth executable cannot be read")
            payload = source.read()
    except (OSError, KeyError, tarfile.TarError) as error:
        fail(f"cannot inspect release archive: {error}")
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-content-breadth-"
    ) as directory:
        executable = Path(directory) / "chumrunner"
        executable.write_bytes(payload)
        executable.chmod(0o755)
        return replay(executable)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument(
        "--project-root",
        type=Path,
        default=Path(__file__).resolve().parents[1],
    )
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    try:
        policy = load_json(args.policy)
        result = validate(policy, **load_inputs(args.project_root))
        native = 0
        packaged = 0
        if args.binary is not None:
            replay(args.binary)
            native = 1
        if args.archive is not None:
            replay_archive(args.archive)
            packaged = 1
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"content breadth policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS content-breadth-policy "
        f"spells={result['spells']} roles={result['spell_roles']} "
        f"hostiles={result['hostiles']} "
        f"hostile-roles={result['hostile_roles']} "
        f"kinds={result['kinds']} tactics={result['tactics']} "
        f"run-templates={result['run_templates']} "
        f"run-families={result['run_families']} "
        f"approaches={result['run_approaches']} "
        f"contacts={result['contacts']} "
        f"contact-roles={result['contact_roles']} "
        f"runners={result['recruitable_runners']} "
        f"runner-routes={result['recruit_routes']} "
        f"equipment={result['equipment']} "
        f"weapon-roles={result['weapon_roles']} "
        f"armor-tradeoffs={result['armor_tradeoffs']} "
        f"cyberware-effects={result['cyberware_effects']} "
        f"site-kits={result['site_kits']} "
        f"site-routes={result['site_route_types']} "
        f"site-security-tiers={result['site_security_tiers']} "
        f"native={native} archive={packaged} hash={EXPECTED_HASH}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
