#!/usr/bin/env python3
"""Validate Chumrunner campaign JSON and emit a deterministic C header."""

from __future__ import annotations

import argparse
from collections import deque
import json
from pathlib import Path
import re
import sys


WORLD_W = 20
WORLD_H = 16
BATTLE_W = 10
BATTLE_H = 7
MATRIX_W = 7
MATRIX_H = 5
DISTRICT_COUNT = 8
CONTRACT_GOAL_MAX = 7
MISSION_GOAL_COUNT = 52
AREA_VISIT_COUNT = 6
AREA_VISIT_MAX_PER_AREA = 8
AREA_VISIT_ACTION_MESSAGE_MAX = 4
WORLD_TILES = set("#.P~NcJTDE<>ISV")
BATTLE_TILES = set(".#cdhot")
MATRIX_TILES = set(".#SIOCDGXUE")
CONTENT_ID = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*\Z")
CREW_SPAWNS = ((1, 1), (1, 3), (1, 5))
ENEMY_SPAWNS = ((8, 1), (8, 5), (6, 3))
ROOT_FIELDS = frozenset({
    "schema_version", "areas", "factions", "contacts", "clues",
    "run_families", "run_templates", "key_items", "missions", "dialogues",
    "interludes",
    "items", "equipment", "spells", "cyberdecks", "programs",
    "matrix_files", "matrix_ice", "matrix_objectives", "matrix_systems",
    "ammunition", "vendors", "runner_ai_profiles", "recruitable_runners",
    "starter_archetypes",
    "enemies", "site_kits", "battlefields", "matrix",
})
RECORD_SCHEMAS = {
    "areas": (
        frozenset({
            "id", "name", "kind", "district", "map", "entry",
            "actions", "links",
        }),
        frozenset({"host_contact", "vendor", "services", "visits"}),
    ),
    "factions": (
        frozenset({"id", "name", "base_pay", "hostile_below", "allied_at"}),
        frozenset(),
    ),
    "contacts": (
        frozenset({
            "id", "name", "kind", "role", "discover_on_visit",
            "faction", "area",
            "minimum_reputation", "ai_profile", "run_families",
        }),
        frozenset(),
    ),
    "clues": (
        frozenset({
            "id", "title", "summary", "use", "source_contact",
            "contact", "unlock_area",
        }),
        frozenset(),
    ),
    "run_families": (
        frozenset({
            "id", "name", "objective", "optional_objective",
            "base_reward", "base_risk", "objectives",
            "optional_objectives", "quiet_outcome", "alternate_outcome",
            "goal_texts",
        }),
        frozenset(),
    ),
    "run_templates": (
        frozenset({
            "id", "family", "approach", "name", "objective",
            "optional_objective", "reward_delta", "risk_delta",
            "opposition_delta", "deadline_delta", "quiet_bonus_percent",
            "collateral_pay_percent", "optional_bonus_percent",
        }),
        frozenset(),
    ),
    "key_items": (
        frozenset({"id", "name", "summary"}),
        frozenset(),
    ),
    "missions": (
        frozenset({
            "id", "name", "brief", "objective", "matrix_success",
            "target_area", "reward", "cinematic_id", "cinematic_trigger",
            "cinematic_requires_supportive", "family", "employer_contact",
            "faction", "matrix_system", "risk", "deadline_hours", "goals",
        }),
        frozenset(),
    ),
    "dialogues": (
        frozenset({"id", "speaker", "prompt", "area", "choices"}),
        frozenset(),
    ),
    "interludes": (
        frozenset({
            "id", "title", "trigger_after_mission", "next_cinematic",
            "pages",
        }),
        frozenset(),
    ),
    "items": (
        frozenset({"id", "kind", "name", "power", "price"}),
        frozenset(),
    ),
    "equipment": (
        frozenset({
            "id", "name", "slot", "power", "price", "accuracy",
            "magazine", "noise", "range", "optimal_range", "action_cost",
            "ammo", "weapon_role", "carry_bonus", "stealth_modifier",
            "capacity_cost", "cyberware_effect",
        }),
        frozenset(),
    ),
    "spells": (
        frozenset({
            "id", "name", "role", "potency", "drain", "range",
            "sustained", "price",
        }),
        frozenset(),
    ),
    "cyberdecks": (
        frozenset({
            "id", "name", "tier", "processing", "attack", "memory",
            "storage", "load_speed", "max_condition", "upgrade_slots",
            "price",
        }),
        frozenset(),
    ),
    "programs": (
        frozenset({
            "id", "name", "role", "effect", "rating", "size",
            "load_cost", "refresh_cost", "minimum_tier", "price",
        }),
        frozenset(),
    ),
    "matrix_files": (
        frozenset({"id", "name", "size", "value", "mission_bound"}),
        frozenset(),
    ),
    "matrix_ice": (
        frozenset({
            "id", "name", "family", "integrity", "trace", "deck_damage",
            "stun_damage", "persona_damage", "blocking",
        }),
        frozenset(),
    ),
    "matrix_objectives": (
        frozenset({
            "id", "name", "kind", "required_effect", "file", "quiet",
        }),
        frozenset(),
    ),
    "matrix_systems": (
        frozenset({
            "id", "name", "owner", "tier", "objective", "alert", "rows",
        }),
        frozenset(),
    ),
    "ammunition": (
        frozenset({"id", "name", "price", "bundle"}),
        frozenset(),
    ),
    "vendors": (
        frozenset({
            "id", "name", "policy", "area", "unlock_stage", "markup",
            "faction", "required_contact",
            "minimum_faction_reputation", "minimum_global_reputation",
            "fulfillment_hours", "faction_favor_cost",
            "open_hour", "close_hour",
            "items", "ammunition", "equipment",
        }),
        frozenset(),
    ),
    "runner_ai_profiles": (
        frozenset({
            "id", "specialty", "posture", "risk_tolerance",
            "preferred_range", "retreat_rule", "retreat_hp_percent",
        }),
        frozenset(),
    ),
    "recruitable_runners": (
        frozenset({
            "id", "name", "specialty", "summary", "preferred_tactics",
            "low_tide_callback", "player_character", "route", "contact",
            "ai_profile", "unlock_stage", "attributes", "skills",
            "weapon", "armor", "cyberware", "loyalty", "availability",
            "fee",
        }),
        frozenset(),
    ),
    "starter_archetypes": (
        frozenset({
            "id", "name", "specialty", "summary", "attributes", "skills",
            "weapon", "armor", "cyberware", "ai_profile",
        }),
        frozenset(),
    ),
    "enemies": (
        frozenset({
            "id", "name", "ai", "hp", "armor", "damage", "range",
            "preferred_range", "perception", "morale", "visual_row",
            "kind", "tactic",
        }),
        frozenset(),
    ),
    "site_kits": (
        frozenset({
            "id", "name", "mission", "battlefield", "security_tier",
            "routes",
        }),
        frozenset(),
    ),
}
AREA_LINK_FIELDS = frozenset({
    "at", "destination", "arrival", "gate", "gate_value",
})
AREA_ACTION_FIELDS = frozenset({
    "id", "verb", "trigger", "effect", "at", "range", "target",
    "message",
})
AREA_ACTION_OPTIONAL_FIELDS = frozenset({"contract_opportunity"})
AREA_VISIT_REQUIRED_FIELDS = frozenset({
    "id", "minimum_stage", "maximum_stage", "presentation",
    "population_mask", "action_messages",
})
AREA_VISIT_OPTIONAL_FIELDS = frozenset({
    "required_dialogue", "required_choice",
})
AREA_VISIT_ACTION_MESSAGE_FIELDS = frozenset({"action", "message"})
DIALOGUE_CHOICE_REQUIRED_FIELDS = frozenset({
    "label", "result", "outcome", "starts_contract",
})
DIALOGUE_CHOICE_OPTIONAL_FIELDS = frozenset({
    "skill", "difficulty", "credit_delta", "required_clue",
    "required_key_item",
    "consume_key_item", "grant_key_item", "grant_clue", "grant_contact",
    "requires_dialogue", "requires_choice", "faction",
    "faction_reputation", "contact", "contact_reputation", "loyalty_crew",
    "loyalty_delta", "attribute", "attribute_difficulty",
    "requires_runner", "runner_state", "requires_mission",
    "mission_outcome", "requires_route", "minimum_faction",
    "minimum_faction_reputation",
    "requires_optional_objective", "requires_alarm_history",
    "hide_when_unavailable",
})
INTERLUDE_PAGE_FIELDS = frozenset({"speaker", "lines"})
MISSION_GOAL_FIELDS = frozenset({
    "id", "text", "trigger", "reveal_after",
})


def fail(message: str) -> None:
    raise ValueError(message)


def check_object_fields(
    value: object,
    label: str,
    required: frozenset[str],
    optional: frozenset[str] = frozenset(),
) -> dict[str, object]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    actual = set(value)
    missing = sorted(required - actual)
    unexpected = sorted(actual - required - optional)
    if missing or unexpected:
        fail(
            f"{label} fields are invalid: "
            f"missing={missing} unexpected={unexpected}"
        )
    return value


def check_text(value: object, label: str, maximum: int) -> str:
    if (not isinstance(value, str) or not value or len(value) > maximum or
            any(ord(character) < 32 or ord(character) > 126 for character in value)):
        fail(f"{label} must be 1-{maximum} printable ASCII characters")
    return value


def check_integer(value: object, label: str, minimum: int, maximum: int) -> int:
    if type(value) is not int or not minimum <= value <= maximum:
        fail(f"{label} must be an integer from {minimum} to {maximum}")
    return value


def check_rows(rows: object, height: int, width: int, tiles: set[str], label: str) -> list[str]:
    if not isinstance(rows, list) or len(rows) != height:
        fail(f"{label} must contain exactly {height} rows")
    for number, row in enumerate(rows):
        if not isinstance(row, str) or len(row) != width:
            fail(f"{label} row {number} must be {width} characters")
        unknown = set(row) - tiles
        if unknown:
            fail(f"{label} row {number} has unknown tiles: {sorted(unknown)}")
    return rows


def positions(rows: list[str], wanted: str) -> set[tuple[int, int]]:
    return {(x, y) for y, row in enumerate(rows)
            for x, tile in enumerate(row) if tile == wanted}


def reachable(rows: list[str], start: tuple[int, int], doors_open: bool) -> set[tuple[int, int]]:
    blocked = set("#~") if doors_open else set("#~Dd")
    found = {start}
    pending = deque([start])
    while pending:
        x, y = pending.popleft()
        for dx, dy in ((1, 0), (0, 1), (0, -1), (-1, 0)):
            candidate = (x + dx, y + dy)
            if (candidate in found or not (0 <= candidate[0] < len(rows[0]) and
                                           0 <= candidate[1] < len(rows))):
                continue
            if rows[candidate[1]][candidate[0]] in blocked:
                continue
            found.add(candidate)
            pending.append(candidate)
    return found


def require_list(root: dict[str, object], key: str, count: int | None = None) -> list[object]:
    value = root.get(key)
    if not isinstance(value, list) or (count is not None and len(value) != count):
        suffix = f" with {count} entries" if count is not None else ""
        fail(f"{key} must be a list{suffix}")
    return value


def validate(root: object) -> dict[str, object]:
    if (not isinstance(root, dict) or type(root.get("schema_version")) is not int or
            root.get("schema_version") != 1):
        fail("campaign schema_version must be 1")
    root_fields = set(root)
    if root_fields != ROOT_FIELDS:
        fail(
            "campaign fields are invalid: "
            f"missing={sorted(ROOT_FIELDS - root_fields)} "
            f"unexpected={sorted(root_fields - ROOT_FIELDS)}"
        )
    areas = require_list(root, "areas", 30)
    missions = require_list(root, "missions", 12)
    dialogues = require_list(root, "dialogues", 12)
    interludes = require_list(root, "interludes", 2)
    items = require_list(root, "items", 4)
    equipment = require_list(root, "equipment", 51)
    spells = require_list(root, "spells", 18)
    cyberdecks = require_list(root, "cyberdecks", 3)
    programs = require_list(root, "programs", 12)
    matrix_files = require_list(root, "matrix_files", 8)
    matrix_ice = require_list(root, "matrix_ice", 5)
    matrix_objectives = require_list(root, "matrix_objectives", 8)
    matrix_systems = require_list(root, "matrix_systems", 13)
    ammunition = require_list(root, "ammunition", 3)
    vendors = require_list(root, "vendors", 5)
    factions = require_list(root, "factions", 5)
    runner_ai_profiles = require_list(root, "runner_ai_profiles", 3)
    recruitable_runners = require_list(root, "recruitable_runners", 10)
    contacts = require_list(root, "contacts", 31)
    clues = require_list(root, "clues", 14)
    run_families = require_list(root, "run_families", 7)
    run_templates = require_list(root, "run_templates", 21)
    key_items = require_list(root, "key_items", 12)
    starter_archetypes = require_list(root, "starter_archetypes", 3)
    enemies = require_list(root, "enemies", 36)
    site_kits = require_list(root, "site_kits", 12)
    battlefields = require_list(root, "battlefields", 12)
    for group_name, (required, optional) in RECORD_SCHEMAS.items():
        for index, record in enumerate(require_list(root, group_name)):
            check_object_fields(
                record,
                f"{group_name} entry {index}",
                required,
                optional,
            )
    ids: set[str] = set()
    for group_name in (
            "areas", "missions", "dialogues", "interludes", "items",
            "equipment", "spells", "cyberdecks", "programs", "matrix_files",
            "matrix_ice", "matrix_objectives", "matrix_systems",
            "ammunition", "vendors", "runner_ai_profiles",
            "recruitable_runners",
            "starter_archetypes", "enemies", "factions", "contacts",
            "clues", "run_families", "run_templates", "key_items",
            "site_kits"):
        for record in require_list(root, group_name):
            if not isinstance(record, dict):
                fail(f"{group_name} entries must be objects")
            identifier = record.get("id")
            if (not isinstance(identifier, str) or len(identifier) > 48 or
                    CONTENT_ID.fullmatch(identifier) is None):
                fail(f"{group_name} entries require lowercase kebab-case ids")
            if identifier in ids:
                fail(f"duplicate content id: {identifier}")
            ids.add(identifier)
    faction_index = {
        faction["id"]: index
        for index, faction in enumerate(factions)
    }
    family_index = {
        family["id"]: index
        for index, family in enumerate(run_families)
    }
    runner_ai_profile_index = {
        profile["id"]: index
        for index, profile in enumerate(runner_ai_profiles)
    }
    contact_index = {
        contact["id"]: index
        for index, contact in enumerate(contacts)
    }
    vendor_index = {
        vendor["id"]: index
        for index, vendor in enumerate(vendors)
    }
    matrix_system_index = {
        system["id"]: index
        for index, system in enumerate(matrix_systems)
    }
    dialogue_index = {
        dialogue["id"]: index
        for index, dialogue in enumerate(dialogues)
    }
    recruitable_runner_index = {
        runner["id"]: index
        for index, runner in enumerate(recruitable_runners)
    }
    dialogue_areas = [
        check_integer(
            dialogue.get("area"), f"dialogue {index} area",
            0, DISTRICT_COUNT - 1,
        )
        for index, dialogue in enumerate(dialogues)
    ]
    clue_index = {
        clue["id"]: index
        for index, clue in enumerate(clues)
    }
    key_item_index = {
        key_item["id"]: index
        for index, key_item in enumerate(key_items)
    }
    objective_names = {
        "arrive", "combat", "matrix", "package", "protect", "extract"
    }
    optional_objective_names = {"opportunity"}
    family_signatures: set[tuple[str, ...]] = set()
    for index, faction in enumerate(factions):
        if not isinstance(faction, dict):
            fail(f"faction {index} must be an object")
        check_text(faction.get("name"), f"faction {index} name", 32)
        check_integer(faction.get("base_pay"),
                      f"faction {index} base_pay", 20, 200)
        hostile = check_integer(
            faction.get("hostile_below"),
            f"faction {index} hostile_below", -10, -1
        )
        allied = check_integer(
            faction.get("allied_at"), f"faction {index} allied_at", 1, 10
        )
        if hostile >= allied:
            fail(f"faction {index} reputation thresholds overlap")
    for index, family in enumerate(run_families):
        if not isinstance(family, dict):
            fail(f"run family {index} must be an object")
        check_text(family.get("name"), f"run family {index} name", 24)
        check_text(
            family.get("objective"), f"run family {index} objective", 95
        )
        check_text(
            family.get("optional_objective"),
            f"run family {index} optional_objective",
            95,
        )
        check_integer(
            family.get("base_reward"),
            f"run family {index} base_reward", 20, 500
        )
        check_integer(
            family.get("base_risk"),
            f"run family {index} base_risk", 1, 8
        )
        objectives = family.get("objectives")
        if (not isinstance(objectives, list) or not objectives or
                not all(isinstance(value, str) for value in objectives) or
                len(objectives) != len(set(objectives)) or
                set(objectives) - objective_names or
                "arrive" not in objectives):
            fail(f"run family {index} objectives are invalid")
        signature = tuple(sorted(objectives))
        if signature in family_signatures and index not in (5,):
            fail(f"run family {index} duplicates a mechanical signature")
        family_signatures.add(signature)
        optional_objectives = family.get("optional_objectives")
        if (not isinstance(optional_objectives, list) or
                len(optional_objectives) != 1 or
                not all(
                    isinstance(value, str)
                    for value in optional_objectives
                ) or
                len(optional_objectives) != len(set(optional_objectives)) or
                set(optional_objectives) - optional_objective_names or
                set(optional_objectives).intersection(objectives)):
            fail(f"run family {index} optional objectives are invalid")
        goal_texts = family.get("goal_texts")
        expected_goal_texts = set(objectives) | set(optional_objectives)
        if (not isinstance(goal_texts, dict) or
                set(goal_texts) != expected_goal_texts):
            fail(f"run family {index} goal_texts are invalid")
        for trigger, text in goal_texts.items():
            check_text(
                text, f"run family {index} {trigger} goal text", 72
            )
        for key in ("quiet_outcome", "alternate_outcome"):
            if type(family.get(key)) is not bool:
                fail(f"run family {index} {key} must be a boolean")
    template_approaches = {"discreet", "standard", "contested"}
    template_counts = [0] * len(run_families)
    template_approach_masks = [set() for _ in run_families]
    template_signatures = [set() for _ in run_families]
    for index, template in enumerate(run_templates):
        if not isinstance(template, dict):
            fail(f"run template {index} must be an object")
        family_id = template.get("family")
        if not isinstance(family_id, str) or family_id not in family_index:
            fail(f"run template {index} family is unknown")
        family_id_index = family_index[family_id]
        if family_id_index != index // 3:
            fail("run templates must be grouped three per family")
        approach = template.get("approach")
        if (
            not isinstance(approach, str)
            or approach not in template_approaches
        ):
            fail(f"run template {index} approach is invalid")
        check_text(template.get("name"), f"run template {index} name", 24)
        check_text(
            template.get("objective"),
            f"run template {index} objective",
            95,
        )
        check_text(
            template.get("optional_objective"),
            f"run template {index} optional_objective",
            95,
        )
        reward_delta = check_integer(
            template.get("reward_delta"),
            f"run template {index} reward_delta",
            -50,
            100,
        )
        risk_delta = check_integer(
            template.get("risk_delta"),
            f"run template {index} risk_delta",
            -2,
            3,
        )
        opposition_delta = check_integer(
            template.get("opposition_delta"),
            f"run template {index} opposition_delta",
            -1,
            2,
        )
        deadline_delta = check_integer(
            template.get("deadline_delta"),
            f"run template {index} deadline_delta",
            -8,
            12,
        )
        quiet_bonus = check_integer(
            template.get("quiet_bonus_percent"),
            f"run template {index} quiet_bonus_percent",
            0,
            25,
        )
        collateral_pay = check_integer(
            template.get("collateral_pay_percent"),
            f"run template {index} collateral_pay_percent",
            25,
            75,
        )
        optional_bonus = check_integer(
            template.get("optional_bonus_percent"),
            f"run template {index} optional_bonus_percent",
            5,
            25,
        )
        signature = (
            reward_delta,
            risk_delta,
            opposition_delta,
            deadline_delta,
            quiet_bonus,
            collateral_pay,
            optional_bonus,
        )
        if signature in template_signatures[family_id_index]:
            fail(
                f"run family {family_id_index} templates duplicate "
                "mechanical terms"
            )
        template_signatures[family_id_index].add(signature)
        template_approach_masks[family_id_index].add(approach)
        template_counts[family_id_index] += 1
    if any(count != 3 for count in template_counts):
        fail("run families must provide exactly three templates")
    if any(
        approaches != template_approaches
        for approaches in template_approach_masks
    ):
        fail("run family templates must cover all three approaches")
    family_coverage = 0
    valid_runner_postures = {"hold", "follow", "aggressive"}
    valid_retreat_rules = {"health", "pressure", "isolation"}
    specialties: set[str] = set()
    for index, profile in enumerate(runner_ai_profiles):
        if not isinstance(profile, dict):
            fail(f"runner AI profile {index} must be an object")
        specialty = check_text(
            profile.get("specialty"),
            f"runner AI profile {index} specialty",
            16,
        )
        if specialty in specialties:
            fail("runner AI profile specialties must be unique")
        specialties.add(specialty)
        if profile.get("posture") not in valid_runner_postures:
            fail(f"runner AI profile {index} posture is invalid")
        check_integer(
            profile.get("risk_tolerance"),
            f"runner AI profile {index} risk_tolerance",
            0,
            100,
        )
        check_integer(
            profile.get("preferred_range"),
            f"runner AI profile {index} preferred_range",
            1,
            12,
        )
        if profile.get("retreat_rule") not in valid_retreat_rules:
            fail(f"runner AI profile {index} retreat_rule is invalid")
        check_integer(
            profile.get("retreat_hp_percent"),
            f"runner AI profile {index} retreat_hp_percent",
            1,
            90,
        )
    if (
        {profile["retreat_rule"] for profile in runner_ai_profiles}
        != valid_retreat_rules
    ):
        fail("runner AI profiles must cover every retreat rule")
    contact_role_counts = {
        role: 0 for role in (
            "broker", "employer", "runner", "transport",
            "medicine", "gear", "information",
        )
    }
    visit_discovery_count = 0
    for index, contact in enumerate(contacts):
        if not isinstance(contact, dict):
            fail(f"contact {index} must be an object")
        check_text(contact.get("name"), f"contact {index} name", 32)
        if contact.get("kind") not in {
                "broker", "employer", "runner", "service", "lead"}:
            fail(f"contact {index} kind is invalid")
        if contact.get("role") not in {
                "broker", "employer", "runner", "transport",
                "medicine", "gear", "information"}:
            fail(f"contact {index} role is invalid")
        if ((contact["kind"] == "runner") !=
                (contact["role"] == "runner")):
            fail(f"contact {index} runner kind and role differ")
        contact_role_counts[contact["role"]] += 1
        if type(contact.get("discover_on_visit")) is not bool:
            fail(f"contact {index} discover_on_visit must be a boolean")
        visit_discovery_count += int(contact["discover_on_visit"])
        if contact.get("faction") not in faction_index:
            fail(f"contact {index} faction is unknown")
        check_integer(contact.get("area"), f"contact {index} area",
                      0, DISTRICT_COUNT - 1)
        check_integer(
            contact.get("minimum_reputation"),
            f"contact {index} minimum_reputation", -10, 10
        )
        families = contact.get("run_families")
        if (not isinstance(families, list) or
                not all(value in family_index for value in families) or
                len(families) != len(set(families))):
            fail(f"contact {index} run_families are invalid")
        ai_profile = contact.get("ai_profile")
        if contact["kind"] == "runner":
            if ai_profile not in runner_ai_profile_index:
                fail(f"contact {index} runner ai_profile is invalid")
        elif ai_profile is not None:
            fail(f"contact {index} non-runner ai_profile must be null")
        for family in families:
            family_coverage |= 1 << family_index[family]
    if any(count == 0 for count in contact_role_counts.values()):
        fail("contacts must cover every operational role")
    if visit_discovery_count != 19:
        fail("contacts must provide exactly 19 visit discoveries")
    if family_coverage != (1 << len(run_families)) - 1:
        fail("contacts do not source every run family")
    for index, clue in enumerate(clues):
        if not isinstance(clue, dict):
            fail(f"clue {index} must be an object")
        check_text(clue.get("title"), f"clue {index} title", 32)
        check_text(clue.get("summary"), f"clue {index} summary", 95)
        check_text(clue.get("use"), f"clue {index} use", 95)
        if clue.get("source_contact") not in contact_index:
            fail(f"clue {index} source_contact is unknown")
        if clue.get("contact") not in contact_index:
            fail(f"clue {index} contact is unknown")
        check_integer(
            clue.get("unlock_area"), f"clue {index} unlock_area",
            0, DISTRICT_COUNT - 1
        )
    for index, key_item in enumerate(key_items):
        if not isinstance(key_item, dict):
            fail(f"key item {index} must be an object")
        check_text(key_item.get("name"), f"key item {index} name", 32)
        check_text(
            key_item.get("summary"), f"key item {index} summary", 95
        )
    area_index = {
        area["id"]: index
        for index, area in enumerate(areas)
    }
    area_kinds = {
        "exterior",
        "public-interior",
        "restricted-interior",
        "mission-instance",
    }
    area_gates = {
        "open",
        "mapped",
        "mission-stage",
        "active-mission",
    }
    area_action_verbs = {
        "inspect",
        "converse",
        "use",
        "enter",
        "leave",
        "context",
    }
    area_action_triggers = {"action", "step"}
    area_action_effects = {
        "message",
        "dialogue",
        "safehouse",
        "transit",
        "matrix",
        "travel",
        "objective",
        "extraction",
        "service",
        "vendor",
        "contact",
    }
    area_visit_presentations = {
        "baseline",
        "active",
        "disrupted",
        "monitored",
        "manual",
    }
    area_service_names = {
        "stash",
        "rest",
        "clinic",
        "deck-repair",
        "transit-forward",
        "transit-back",
        "runner-contract",
        "cyberware-install",
        "spell-training",
        "program-loadout",
        "deck-upgrade",
    }
    verb_effects = {
        "inspect": {"message"},
        "converse": {"dialogue", "contact"},
        "use": {"safehouse", "transit", "matrix", "service", "vendor"},
        "enter": {"travel"},
        "leave": {"travel"},
        "context": {"objective", "extraction"},
    }
    area_rows: list[list[str]] = []
    area_reachable: list[set[tuple[int, int]]] = []
    area_links: list[list[dict[str, object]]] = []
    area_actions: list[list[dict[str, object]]] = []
    area_visits: list[list[dict[str, object]]] = []
    kind_counts = {kind: 0 for kind in area_kinds}
    directed_edges: set[tuple[int, int]] = set()
    action_verb_coverage: set[str] = set()
    action_dialogue_targets: set[str] = set()
    hosted_contacts: set[str] = set()
    hosted_roles: set[str] = set()
    public_service_coverage: set[str] = set()
    public_vendor_coverage: set[str] = set()
    public_interiors_by_district = [0] * DISTRICT_COUNT
    for index, area in enumerate(areas):
        if not isinstance(area, dict):
            fail(f"area {index} must be an object")
        check_text(area.get("name"), f"area {index} name", 48)
        kind = area.get("kind")
        if kind not in area_kinds:
            fail(f"area {index} kind is invalid")
        kind_counts[kind] += 1
        district = area.get("district")
        if district not in area_index:
            fail(f"area {index} district is unknown")
        district_id = area_index[district]
        if district_id >= 8 or areas[district_id].get("kind") != "exterior":
            fail(f"area {index} district must reference an exterior")
        if ((kind == "exterior") != (district_id == index)):
            fail(f"area {index} exterior/district ownership is invalid")
        host_contact = area.get("host_contact")
        vendor = area.get("vendor")
        services = area.get("services", [])
        if kind == "public-interior":
            if host_contact not in contact_index:
                fail(f"area {index} public interior host is unknown")
            host = contacts[contact_index[host_contact]]
            if host["area"] != district_id:
                fail(f"area {index} public interior host is out of district")
            if host_contact in hosted_contacts:
                fail(f"area {index} public interior host is duplicated")
            hosted_contacts.add(host_contact)
            hosted_roles.add(host["role"])
            public_interiors_by_district[district_id] += 1
            if (not isinstance(services, list) or
                    not all(
                        isinstance(service, str) and
                        service in area_service_names
                        for service in services) or
                    len(services) != len(set(services))):
                fail(f"area {index} public interior services are invalid")
            public_service_coverage.update(services)
            if vendor is not None:
                if vendor not in vendor_index:
                    fail(f"area {index} public interior vendor is unknown")
                vendor_area = vendors[vendor_index[vendor]].get("area")
                if (type(vendor_area) is int and
                        0 <= vendor_area < DISTRICT_COUNT and
                        vendor_area != district_id):
                    fail(
                        f"area {index} public interior vendor is out of district"
                    )
                public_vendor_coverage.add(vendor)
        elif any(
                field in area
                for field in ("host_contact", "vendor", "services")):
            fail(f"area {index} non-public metadata is invalid")
        rows = check_rows(area.get("map"), WORLD_H, WORLD_W,
                          WORLD_TILES, f"area {index}")
        entry = area.get("entry")
        if (not isinstance(entry, list) or len(entry) != 2 or
                not all(type(value) is int for value in entry)):
            fail(f"area {index} entry must be [x, y]")
        x, y = entry
        if (not (0 <= x < WORLD_W and 0 <= y < WORLD_H) or
                rows[y][x] in "#~D<>I"):
            fail(f"area {index} entry is blocked")
        accessible = reachable(rows, (x, y), doors_open=False)
        if kind == "exterior" and not positions(rows, "N").intersection(
                accessible):
            fail(f"area {index} requires a reachable N tile")
        links = area.get("links")
        if not isinstance(links, list) or not links:
            fail(f"area {index} links must be a non-empty list")
        checked_links: list[dict[str, object]] = []
        linked_positions: set[tuple[int, int]] = set()
        linked_destinations: set[int] = set()
        for link_index, link in enumerate(links):
            checked = check_object_fields(
                link, f"area {index} link {link_index}",
                AREA_LINK_FIELDS,
            )
            source = checked.get("at")
            arrival = checked.get("arrival")
            if (not isinstance(source, list) or len(source) != 2 or
                    not all(type(value) is int for value in source)):
                fail(f"area {index} link {link_index} at must be [x, y]")
            if (not isinstance(arrival, list) or len(arrival) != 2 or
                    not all(type(value) is int for value in arrival)):
                fail(
                    f"area {index} link {link_index} arrival must be [x, y]"
                )
            source_x, source_y = source
            if (not (0 <= source_x < WORLD_W and
                     0 <= source_y < WORLD_H) or
                    rows[source_y][source_x] not in "<>I"):
                fail(f"area {index} link {link_index} source is not a portal")
            source_position = (source_x, source_y)
            if source_position in linked_positions:
                fail(f"area {index} link sources must be unique")
            linked_positions.add(source_position)
            if source_position not in accessible:
                fail(f"area {index} link {link_index} is unreachable")
            destination = checked.get("destination")
            if destination not in area_index:
                fail(f"area {index} link {link_index} destination is unknown")
            destination_id = area_index[destination]
            if destination_id == index or destination_id in linked_destinations:
                fail(f"area {index} link destinations must be unique")
            linked_destinations.add(destination_id)
            gate = checked.get("gate")
            if gate not in area_gates:
                fail(f"area {index} link {link_index} gate is invalid")
            gate_value = check_integer(
                checked.get("gate_value"),
                f"area {index} link {link_index} gate_value",
                0, len(missions),
            )
            if gate in {"open", "mapped"} and gate_value != 0:
                fail(f"area {index} link {link_index} gate_value must be zero")
            if gate == "mission-stage" and gate_value == 0:
                fail(f"area {index} link {link_index} stage gate is inactive")
            if gate == "active-mission" and gate_value >= len(missions):
                fail(f"area {index} link {link_index} mission is invalid")
            checked_links.append(checked)
            directed_edges.add((index, destination_id))
        portal_positions = (
            positions(rows, "<") |
            positions(rows, ">") |
            positions(rows, "I")
        )
        if linked_positions != portal_positions:
            fail(f"area {index} portal tiles and authored links differ")
        actions = area.get("actions")
        if not isinstance(actions, list) or not actions:
            fail(f"area {index} actions must be a non-empty list")
        checked_actions: list[dict[str, object]] = []
        action_signatures: set[
            tuple[int, int, str, str, object]
        ] = set()
        action_positions: dict[str, set[tuple[int, int]]] = {
            effect: set() for effect in area_action_effects
        }
        opportunity_actions = 0
        open_accessible = reachable(rows, (x, y), doors_open=True)
        for action_index, action in enumerate(actions):
            checked = check_object_fields(
                action, f"area {index} action {action_index}",
                AREA_ACTION_FIELDS,
                AREA_ACTION_OPTIONAL_FIELDS,
            )
            identifier = checked.get("id")
            if (not isinstance(identifier, str) or
                    len(identifier) > 48 or
                    CONTENT_ID.fullmatch(identifier) is None):
                fail(
                    f"area {index} action {action_index} requires a "
                    "lowercase kebab-case id"
                )
            if identifier in ids:
                fail(f"duplicate content id: {identifier}")
            ids.add(identifier)
            verb = checked.get("verb")
            if not isinstance(verb, str) or verb not in area_action_verbs:
                fail(f"area {index} action {action_index} verb is invalid")
            trigger = checked.get("trigger")
            if (not isinstance(trigger, str) or
                    trigger not in area_action_triggers):
                fail(
                    f"area {index} action {action_index} trigger is invalid"
                )
            effect = checked.get("effect")
            if (not isinstance(effect, str) or
                    effect not in area_action_effects):
                fail(f"area {index} action {action_index} effect is invalid")
            if effect not in verb_effects[verb]:
                fail(
                    f"area {index} action {action_index} verb/effect "
                    "pair is invalid"
                )
            expected_trigger = (
                "action"
                if verb in {"inspect", "converse", "use"}
                else "step"
            )
            if trigger != expected_trigger:
                fail(
                    f"area {index} action {action_index} trigger does "
                    "not match its verb"
                )
            location = checked.get("at")
            if (not isinstance(location, list) or len(location) != 2 or
                    not all(type(value) is int for value in location)):
                fail(
                    f"area {index} action {action_index} at must be [x, y]"
                )
            action_x, action_y = location
            action_position = (action_x, action_y)
            if (not (0 <= action_x < WORLD_W and
                     0 <= action_y < WORLD_H) or
                    action_position not in open_accessible):
                fail(
                    f"area {index} action {action_index} is unreachable"
                )
            action_range = check_integer(
                checked.get("range"),
                f"area {index} action {action_index} range",
                0, 1,
            )
            if action_range != (1 if verb == "converse" else 0):
                fail(
                    f"area {index} action {action_index} range does "
                    "not match its verb"
                )
            target = checked.get("target")
            if effect == "dialogue":
                if (not isinstance(target, str) or
                        target not in dialogue_index):
                    fail(
                        f"area {index} action {action_index} dialogue "
                        "target is unknown"
                    )
                if dialogue_areas[dialogue_index[target]] != index:
                    fail(
                        f"area {index} action {action_index} dialogue "
                        "target belongs to another area"
                    )
                action_dialogue_targets.add(target)
            elif effect == "travel":
                if not isinstance(target, str) or target not in area_index:
                    fail(
                        f"area {index} action {action_index} travel "
                        "target is unknown"
                    )
                matching_links = [
                    link for link in checked_links
                    if link["at"] == location and
                    link["destination"] == target
                ]
                if len(matching_links) != 1:
                    fail(
                        f"area {index} action {action_index} travel "
                        "target has no matching link"
                    )
            elif target is not None:
                fail(
                    f"area {index} action {action_index} target must "
                    "be null"
                )
            check_text(
                checked.get("message"),
                f"area {index} action {action_index} message",
                95,
            )
            contract_opportunity = checked.get(
                "contract_opportunity", False
            )
            if type(contract_opportunity) is not bool:
                fail(
                    f"area {index} action {action_index} "
                    "contract_opportunity must be a boolean"
                )
            if contract_opportunity:
                if (kind != "exterior" or verb != "inspect" or
                        effect != "message" or trigger != "action"):
                    fail(
                        f"area {index} action {action_index} contract "
                        "opportunity is incompatible"
                    )
                opportunity_actions += 1
            tile = rows[action_y][action_x]
            expected_tiles = {
                "message": "c",
                "dialogue": "N",
                "contact": "N",
                "safehouse": "P",
                "matrix": "T",
                "service": "S",
                "vendor": "V",
                "travel": "<>I",
                "objective": "J",
                "extraction": "E",
            }
            if effect in expected_tiles and tile not in expected_tiles[effect]:
                fail(
                    f"area {index} action {action_index} position does "
                    "not match its effect"
                )
            if effect == "safehouse" and district_id != 0:
                fail(
                    f"area {index} action {action_index} safehouse is "
                    "outside Null Market"
                )
            if effect == "contact" and kind != "public-interior":
                fail(
                    f"area {index} action {action_index} contact is "
                    "outside a public interior"
                )
            if effect == "service" and (
                    kind != "public-interior" or not services):
                fail(
                    f"area {index} action {action_index} service has "
                    "no authored service profile"
                )
            if effect == "vendor" and (
                    kind != "public-interior" or vendor is None):
                fail(
                    f"area {index} action {action_index} vendor has "
                    "no authored supplier"
                )
            if effect == "transit" and (
                    kind != "exterior" or location != entry):
                fail(
                    f"area {index} action {action_index} transit must "
                    "use its exterior entry"
                )
            signature = (
                action_x, action_y, trigger, effect, target
            )
            if signature in action_signatures:
                fail(f"area {index} action signatures must be unique")
            action_signatures.add(signature)
            action_positions[effect].add(action_position)
            action_verb_coverage.add(verb)
            checked_actions.append(checked)
        visits = area.get("visits", [])
        if (not isinstance(visits, list) or
                len(visits) > AREA_VISIT_MAX_PER_AREA or
                ("visits" in area and not visits)):
            fail(
                f"area {index} visits must contain 1-"
                f"{AREA_VISIT_MAX_PER_AREA} entries when present"
            )
        checked_visits: list[dict[str, object]] = []
        action_indices = {
            action["id"]: action_index
            for action_index, action in enumerate(checked_actions)
        }
        visit_conditions: set[tuple[int, int, int, int]] = set()
        for visit_index, visit in enumerate(visits):
            checked = check_object_fields(
                visit,
                f"area {index} visit {visit_index}",
                AREA_VISIT_REQUIRED_FIELDS,
                AREA_VISIT_OPTIONAL_FIELDS,
            )
            identifier = checked.get("id")
            if (not isinstance(identifier, str) or
                    len(identifier) > 48 or
                    CONTENT_ID.fullmatch(identifier) is None):
                fail(
                    f"area {index} visit {visit_index} requires a "
                    "lowercase kebab-case id"
                )
            if identifier in ids:
                fail(f"duplicate content id: {identifier}")
            ids.add(identifier)
            minimum_stage = check_integer(
                checked.get("minimum_stage"),
                f"area {index} visit {visit_index} minimum_stage",
                0,
                len(missions),
            )
            maximum_stage = check_integer(
                checked.get("maximum_stage"),
                f"area {index} visit {visit_index} maximum_stage",
                0,
                len(missions),
            )
            if minimum_stage > maximum_stage:
                fail(
                    f"area {index} visit {visit_index} stage range is invalid"
                )
            has_required_dialogue = "required_dialogue" in checked
            has_required_choice = "required_choice" in checked
            if has_required_dialogue != has_required_choice:
                fail(
                    f"area {index} visit {visit_index} dialogue and choice "
                    "requirements must be paired"
                )
            required_dialogue_id = -1
            required_choice = -1
            if has_required_dialogue:
                required_dialogue = checked.get("required_dialogue")
                if (not isinstance(required_dialogue, str) or
                        required_dialogue not in dialogue_index):
                    fail(
                        f"area {index} visit {visit_index} required_dialogue "
                        "is unknown"
                    )
                required_dialogue_id = dialogue_index[required_dialogue]
                choices = dialogues[required_dialogue_id].get("choices")
                if not isinstance(choices, list) or not choices:
                    fail(
                        f"area {index} visit {visit_index} required_dialogue "
                        "has no choices"
                    )
                required_choice = check_integer(
                    checked.get("required_choice"),
                    f"area {index} visit {visit_index} required_choice",
                    0,
                    len(choices) - 1,
                )
            presentation = checked.get("presentation")
            if (not isinstance(presentation, str) or
                    presentation not in area_visit_presentations):
                fail(
                    f"area {index} visit {visit_index} presentation is invalid"
                )
            check_integer(
                checked.get("population_mask"),
                f"area {index} visit {visit_index} population_mask",
                0,
                15,
            )
            action_messages = checked.get("action_messages")
            if (not isinstance(action_messages, list) or
                    len(action_messages) > AREA_VISIT_ACTION_MESSAGE_MAX):
                fail(
                    f"area {index} visit {visit_index} action_messages must "
                    f"contain at most {AREA_VISIT_ACTION_MESSAGE_MAX} entries"
                )
            messaged_actions: set[int] = set()
            for message_index, message in enumerate(action_messages):
                checked_message = check_object_fields(
                    message,
                    f"area {index} visit {visit_index} action message "
                    f"{message_index}",
                    AREA_VISIT_ACTION_MESSAGE_FIELDS,
                )
                action_id = checked_message.get("action")
                if (not isinstance(action_id, str) or
                        action_id not in action_indices):
                    fail(
                        f"area {index} visit {visit_index} action message "
                        f"{message_index} action is unknown"
                    )
                action_id_index = action_indices[action_id]
                if action_id_index in messaged_actions:
                    fail(
                        f"area {index} visit {visit_index} action messages "
                        "must target distinct actions"
                    )
                messaged_actions.add(action_id_index)
                check_text(
                    checked_message.get("message"),
                    f"area {index} visit {visit_index} action message "
                    f"{message_index} text",
                    95,
                )
            condition = (
                minimum_stage,
                maximum_stage,
                required_dialogue_id,
                required_choice,
            )
            if condition in visit_conditions:
                fail(f"area {index} visit conditions must be unique")
            visit_conditions.add(condition)
            checked_visits.append(checked)
        if checked_visits:
            fallback = checked_visits[-1]
            if (fallback["minimum_stage"] != 0 or
                    fallback["maximum_stage"] != len(missions) or
                    "required_dialogue" in fallback or
                    "required_choice" in fallback or
                    fallback["presentation"] != "baseline"):
                fail(f"area {index} final visit must be the fallback")
            for visit_index, visit in enumerate(checked_visits[:-1]):
                if (visit["minimum_stage"] == 0 and
                        visit["maximum_stage"] == len(missions) and
                        "required_dialogue" not in visit and
                        "required_choice" not in visit):
                    fail(
                        f"area {index} visit {visit_index} shadows its fallback"
                    )
        if positions(rows, "N") != (
                action_positions["dialogue"] |
                action_positions["contact"]):
            fail(f"area {index} N tiles and converse actions differ")
        for marker, effect in (
                ("P", "safehouse"),
                ("T", "matrix"),
                ("S", "service"),
                ("V", "vendor"),
                ("J", "objective"),
                ("E", "extraction")):
            if positions(rows, marker) != action_positions[effect]:
                fail(
                    f"area {index} {marker} tiles and {effect} "
                    "actions differ"
                )
        if portal_positions != action_positions["travel"]:
            fail(f"area {index} portal tiles and travel actions differ")
        if len(action_positions["message"]) != 1:
            fail(f"area {index} must expose exactly one inspect action")
        expected_opportunities = 1 if kind == "exterior" else 0
        if opportunity_actions != expected_opportunities:
            fail(f"area {index} contract opportunity coverage differs")
        expected_transit = 1 if kind == "exterior" and index != 0 else 0
        if len(action_positions["transit"]) != expected_transit:
            fail(f"area {index} transit action coverage differs")
        if kind == "public-interior":
            if len(action_positions["contact"]) != 1:
                fail(
                    f"area {index} public interior must expose one host"
                )
            if len(action_positions["service"]) != int(bool(services)):
                fail(
                    f"area {index} public interior service action differs"
                )
            if len(action_positions["vendor"]) != int(vendor is not None):
                fail(
                    f"area {index} public interior vendor action differs"
                )
            if not (
                    action_positions["safehouse"] or
                    action_positions["service"] or
                    action_positions["vendor"] or
                    action_positions["matrix"]):
                fail(
                    f"area {index} public interior has no operational service"
                )
            if action_positions["safehouse"]:
                public_service_coverage.update(
                    area_service_names -
                    {"transit-forward", "transit-back"}
                )
        area_rows.append(rows)
        area_reachable.append(accessible)
        area_links.append(checked_links)
        area_actions.append(checked_actions)
        area_visits.append(checked_visits)
    if kind_counts != {
            "exterior": 8,
            "public-interior": 20,
            "restricted-interior": 1,
            "mission-instance": 1,
    }:
        fail("area kinds must cover eight districts and 22 interiors")
    if any(count < 2 for count in public_interiors_by_district):
        fail("every district must expose at least two public interiors")
    if hosted_roles != {
            "broker", "employer", "runner", "transport",
            "medicine", "gear", "information",
    }:
        fail("public interior hosts must cover every contact role")
    if len(hosted_contacts) != 20:
        fail("public interiors must expose 20 distinct hosts")
    if public_service_coverage != area_service_names:
        fail("public interiors must cover every service")
    if public_vendor_coverage != set(vendor_index):
        fail("public interiors must cover every vendor")
    if sum(len(links) for links in area_links) != 58:
        fail("area topology must contain exactly 58 directed links")
    if sum(len(actions) for actions in area_actions) != 174:
        fail("area action fixture must contain exactly 174 actions")
    if sum(len(visits) for visits in area_visits) != AREA_VISIT_COUNT:
        fail(
            f"area visit fixture must contain exactly {AREA_VISIT_COUNT} visits"
        )
    if action_verb_coverage != area_action_verbs:
        fail("area actions must cover all six verbs")
    if action_dialogue_targets != set(dialogue_index):
        fail("area converse actions must cover every dialogue")
    for source_id, links in enumerate(area_links):
        for link_index, link in enumerate(links):
            destination_id = area_index[link["destination"]]
            arrival_x, arrival_y = link["arrival"]
            destination_rows = area_rows[destination_id]
            if (not (0 <= arrival_x < WORLD_W and
                     0 <= arrival_y < WORLD_H) or
                    destination_rows[arrival_y][arrival_x] in "#~D<>I"):
                fail(
                    f"area {source_id} link {link_index} arrival is blocked"
                )
            if (destination_id, source_id) not in directed_edges:
                fail(
                    f"area {source_id} link {link_index} has no return link"
                )
            if link["gate"] == "active-mission":
                mission = missions[link["gate_value"]]
                destination_district = area_index[
                    areas[destination_id]["district"]
                ]
                if mission["target_area"] != destination_district:
                    fail(
                        f"area {source_id} link {link_index} mission "
                        "does not target its district"
                    )
    connected = {0}
    pending_areas = deque([0])
    while pending_areas:
        source_id = pending_areas.popleft()
        for edge_source, destination_id in directed_edges:
            if edge_source != source_id or destination_id in connected:
                continue
            connected.add(destination_id)
            pending_areas.append(destination_id)
    if len(connected) != len(areas):
        fail("area topology is not connected from Null Market")
    mission_index = {
        mission["id"]: index
        for index, mission in enumerate(missions)
    }
    mission_goal_count = 0
    for index, mission in enumerate(missions):
        if not isinstance(mission, dict):
            fail(f"mission {index} must be an object")
        check_text(mission.get("name"), f"mission {index} name", 48)
        check_text(mission.get("brief"), f"mission {index} brief", 160)
        check_text(mission.get("objective"), f"mission {index} objective", 160)
        check_text(
            mission.get("matrix_success"),
            f"mission {index} matrix_success",
            95,
        )
        if (type(mission.get("target_area")) is not int or
                mission["target_area"] not in range(DISTRICT_COUNT)):
            fail(f"mission {index} target_area is invalid")
        check_integer(mission.get("reward"), f"mission {index} reward", 1, 9999)
        check_integer(
            mission.get("cinematic_id"),
            f"mission {index} cinematic_id",
            0,
            31,
        )
        if mission.get("cinematic_trigger") not in {
                "completion", "encounter", "matrix"}:
            fail(f"mission {index} cinematic_trigger is invalid")
        if type(mission.get("cinematic_requires_supportive")) is not bool:
            fail(
                f"mission {index} cinematic_requires_supportive must be a boolean"
            )
        if mission.get("family") not in family_index:
            fail(f"mission {index} family is unknown")
        family = run_families[family_index[mission["family"]]]
        goals = mission.get("goals")
        expected_triggers = ["briefing", *family["objectives"]]
        if "extract" not in family["objectives"]:
            expected_triggers.append("extract")
        if (not isinstance(goals, list) or
                len(goals) != len(expected_triggers) or
                len(goals) > CONTRACT_GOAL_MAX):
            fail(
                f"mission {index} goals must cover its briefing, "
                "objectives, and extraction"
            )
        previous_goal_id: str | None = None
        for goal_index, (goal, expected_trigger) in enumerate(
                zip(goals, expected_triggers, strict=True)):
            goal = check_object_fields(
                goal, f"mission {index} goal {goal_index}",
                MISSION_GOAL_FIELDS,
            )
            goal_id = goal.get("id")
            if (not isinstance(goal_id, str) or len(goal_id) > 48 or
                    CONTENT_ID.fullmatch(goal_id) is None):
                fail(f"mission {index} goal {goal_index} id is invalid")
            if goal_id in ids:
                fail(f"duplicate content id: {goal_id}")
            ids.add(goal_id)
            check_text(
                goal.get("text"),
                f"mission {index} goal {goal_index} text", 72,
            )
            if goal.get("trigger") != expected_trigger:
                fail(f"mission {index} goal {goal_index} trigger is invalid")
            if goal.get("reveal_after") != previous_goal_id:
                fail(
                    f"mission {index} goal {goal_index} reveal_after must reference the preceding goal"
                )
            previous_goal_id = goal_id
            mission_goal_count += 1
        if mission.get("employer_contact") not in contact_index:
            fail(f"mission {index} employer_contact is unknown")
        if mission.get("faction") not in faction_index:
            fail(f"mission {index} faction is unknown")
        if mission.get("matrix_system") not in matrix_system_index:
            fail(f"mission {index} matrix_system is unknown")
        employer = contacts[contact_index[mission["employer_contact"]]]
        if mission["family"] not in employer["run_families"]:
            fail(f"mission {index} employer cannot source its run family")
        check_integer(mission.get("risk"), f"mission {index} risk", 1, 10)
        check_integer(
            mission.get("deadline_hours"),
            f"mission {index} deadline_hours", 1, 96
        )
        target_area = mission["target_area"]
        rows = area_rows[target_area]
        accessible = area_reachable[target_area]
        jobs = positions(rows, "J").intersection(accessible)
        terminals = positions(rows, "T").intersection(accessible)
        if not jobs:
            fail(f"mission {index} has no reachable physical objective")
        if not terminals:
            fail(f"mission {index} has no reachable matrix terminal")
        extraction_tiles = positions(rows, "E") | positions(rows, "<") | positions(rows, ">")
        if not extraction_tiles:
            fail(f"mission {index} has no extraction route")
        if not any(extraction_tiles.intersection(reachable(rows, terminal, doors_open=True))
                   for terminal in terminals):
            fail(f"mission {index} extraction route is unreachable")
    if mission_goal_count != MISSION_GOAL_COUNT:
        fail("missions must provide exactly 52 authored goals")
    site_routes = ["quiet", "loud", "technical", "magical", "matrix"]
    site_missions: set[int] = set()
    site_battlefields: set[int] = set()
    site_security_tiers: set[int] = set()
    for index, site_kit in enumerate(site_kits):
        check_text(site_kit.get("name"), f"site kit {index} name", 48)
        mission_name = site_kit.get("mission")
        if mission_name not in mission_index:
            fail(f"site kit {index} mission is unknown")
        mission_id = mission_index[mission_name]
        if mission_id != index or mission_id in site_missions:
            fail(f"site kit {index} mission coverage differs")
        site_missions.add(mission_id)
        battlefield_id = check_integer(
            site_kit.get("battlefield"),
            f"site kit {index} battlefield",
            0,
            len(battlefields) - 1,
        )
        if battlefield_id != index or battlefield_id in site_battlefields:
            fail(f"site kit {index} battlefield coverage differs")
        site_battlefields.add(battlefield_id)
        security_tier = check_integer(
            site_kit.get("security_tier"),
            f"site kit {index} security_tier",
            1,
            5,
        )
        site_security_tiers.add(security_tier)
        if site_kit.get("routes") != site_routes:
            fail(f"site kit {index} must support all five routes")
    if (len(site_missions) != len(missions) or
            len(site_battlefields) != len(battlefields)):
        fail("site kits must cover every mission and battlefield")
    if site_security_tiers != {2, 3, 4, 5}:
        fail("site kits must cover four security tiers")
    dialogue_features: set[str] = set()
    dialogue_has_three_routes = False
    valid_dialogue_skills = {
        "firearms", "close-combat", "matrix", "social", "security", "magic"
    }
    valid_dialogue_attributes = {
        "power", "grit", "reflex", "logic", "will", "presence"
    }
    valid_runner_requirements = {"active", "surviving"}
    valid_mission_requirements = {"completed", "matrix"}
    valid_route_requirements = {
        "quiet", "loud", "technical", "magical", "matrix", "escaped"
    }
    valid_dialogue_outcomes = {"quiet", "loud", "alternate"}
    for index, dialogue in enumerate(dialogues):
        if not isinstance(dialogue, dict):
            fail(f"dialogue {index} must be an object")
        check_text(dialogue.get("speaker"), f"dialogue {index} speaker", 95)
        check_text(dialogue.get("prompt"), f"dialogue {index} prompt", 64)
        dialogue_area = dialogue_areas[index]
        if not positions(area_rows[dialogue_area], "N").intersection(
                area_reachable[dialogue_area]):
            fail(f"dialogue {index} has no reachable contact")
        choices = dialogue.get("choices")
        if not isinstance(choices, list) or not 2 <= len(choices) <= 4:
            fail(f"dialogue {index} choices must contain 2-4 entries")
        if len(choices) == 4 and index != len(dialogues) - 1:
            fail(
                f"dialogue {index} may not use the finale-only fourth choice"
            )
        dialogue_has_three_routes |= len(choices) == 3
        unconditional = False
        for choice_index, choice in enumerate(choices):
            label = f"dialogue {index} choice {choice_index}"
            check_object_fields(
                choice,
                label,
                DIALOGUE_CHOICE_REQUIRED_FIELDS,
                DIALOGUE_CHOICE_OPTIONAL_FIELDS,
            )
            check_text(choice.get("label"), f"{label} label", 32)
            check_text(choice.get("result"), f"{label} result", 95)
            skill = choice.get("skill")
            if skill is not None and skill not in valid_dialogue_skills:
                fail(f"{label} skill is invalid")
            difficulty = check_integer(
                choice.get("difficulty", 0), f"{label} difficulty", 0, 30
            )
            if (skill is None) != (difficulty == 0):
                fail(f"{label} skill and difficulty must both be active")
            if skill is not None:
                dialogue_features.add("skill")
            credit_delta = check_integer(
                choice.get("credit_delta", 0),
                f"{label} credit_delta", -999, 999
            )
            if credit_delta != 0:
                dialogue_features.add("payment")
            required_clue = choice.get("required_clue")
            if (required_clue is not None and
                    required_clue not in clue_index):
                fail(f"{label} required_clue is unknown")
            if required_clue is not None:
                dialogue_features.add("knowledge")
            required_key_item = choice.get("required_key_item")
            if (required_key_item is not None and
                    required_key_item not in key_item_index):
                fail(f"{label} required_key_item is unknown")
            consume_key_item = choice.get("consume_key_item", False)
            if type(consume_key_item) is not bool:
                fail(f"{label} consume_key_item must be a boolean")
            if consume_key_item and required_key_item is None:
                fail(f"{label} cannot consume an unspecified key item")
            grant_key_item = choice.get("grant_key_item")
            if grant_key_item is not None and grant_key_item not in key_item_index:
                fail(f"{label} grant_key_item is unknown")
            if consume_key_item or grant_key_item is not None:
                dialogue_features.add("item")
            grant_clue = choice.get("grant_clue")
            if grant_clue is not None and grant_clue not in clue_index:
                fail(f"{label} grant_clue is unknown")
            grant_contact = choice.get("grant_contact")
            if grant_contact is not None and grant_contact not in contact_index:
                fail(f"{label} grant_contact is unknown")
            if grant_contact is not None:
                dialogue_features.add("contact")
            required_dialogue = choice.get("requires_dialogue")
            required_choice = check_integer(
                choice.get("requires_choice", -1),
                f"{label} requires_choice", -1, 3
            )
            if required_dialogue is None:
                if required_choice != -1:
                    fail(f"{label} requires_choice needs requires_dialogue")
            else:
                if (required_dialogue not in dialogue_index or
                        dialogue_index[required_dialogue] >= index):
                    fail(f"{label} requires_dialogue must reference an earlier dialogue")
                target_choices = dialogues[
                    dialogue_index[required_dialogue]
                ].get("choices")
                if (not isinstance(target_choices, list) or
                        required_choice not in range(len(target_choices))):
                    fail(f"{label} requires_choice is invalid")
                dialogue_features.add("callback")
            has_attribute = "attribute" in choice
            has_attribute_difficulty = "attribute_difficulty" in choice
            attribute = choice.get("attribute")
            attribute_difficulty = choice.get("attribute_difficulty")
            if has_attribute != has_attribute_difficulty:
                fail(
                    f"{label} attribute and attribute_difficulty "
                    "must both be active"
                )
            if has_attribute:
                if (not isinstance(attribute, str) or
                        attribute not in valid_dialogue_attributes):
                    fail(f"{label} attribute is invalid")
                check_integer(
                    attribute_difficulty,
                    f"{label} attribute_difficulty", 1, 8,
                )
                dialogue_features.add("attribute")
            has_required_runner = "requires_runner" in choice
            has_runner_state = "runner_state" in choice
            required_runner = choice.get("requires_runner")
            runner_state = choice.get("runner_state")
            if has_required_runner != has_runner_state:
                fail(
                    f"{label} requires_runner and runner_state "
                    "must both be active"
                )
            if has_required_runner:
                if (not isinstance(required_runner, str) or
                        required_runner not in recruitable_runner_index):
                    fail(f"{label} requires_runner is unknown")
                if (not isinstance(runner_state, str) or
                        runner_state not in valid_runner_requirements):
                    fail(f"{label} runner_state is invalid")
                dialogue_features.add("runner")
            has_required_mission = "requires_mission" in choice
            has_mission_outcome = "mission_outcome" in choice
            required_mission = choice.get("requires_mission")
            mission_outcome = choice.get("mission_outcome")
            if has_required_mission != has_mission_outcome:
                fail(
                    f"{label} requires_mission and mission_outcome "
                    "must both be active"
                )
            if has_required_mission:
                if (not isinstance(required_mission, str) or
                        required_mission not in mission_index):
                    fail(f"{label} requires_mission is unknown")
                if mission_index[required_mission] >= index:
                    fail(
                        f"{label} requires_mission must reference "
                        "an earlier mission"
                    )
                if (not isinstance(mission_outcome, str) or
                        mission_outcome not in valid_mission_requirements):
                    fail(f"{label} mission_outcome is invalid")
                dialogue_features.add("mission")
            required_route = choice.get("requires_route")
            if "requires_route" in choice:
                if (not isinstance(required_route, str) or
                        required_route not in valid_route_requirements):
                    fail(f"{label} requires_route is invalid")
                dialogue_features.add("route")
            has_minimum_faction = "minimum_faction" in choice
            has_minimum_faction_reputation = (
                "minimum_faction_reputation" in choice
            )
            minimum_faction = choice.get("minimum_faction")
            minimum_faction_reputation = choice.get(
                "minimum_faction_reputation"
            )
            if has_minimum_faction != has_minimum_faction_reputation:
                fail(
                    f"{label} minimum_faction and "
                    "minimum_faction_reputation must both be active"
                )
            if has_minimum_faction:
                if (not isinstance(minimum_faction, str) or
                        minimum_faction not in faction_index):
                    fail(f"{label} minimum_faction is unknown")
                check_integer(
                    minimum_faction_reputation,
                    f"{label} minimum_faction_reputation", -10, 10,
                )
                dialogue_features.add("faction-gate")
            requires_optional_objective = choice.get(
                "requires_optional_objective", False
            )
            if type(requires_optional_objective) is not bool:
                fail(f"{label} requires_optional_objective must be a boolean")
            if ("requires_optional_objective" in choice and
                    not requires_optional_objective):
                fail(
                    f"{label} requires_optional_objective must be true "
                    "when authored"
                )
            if requires_optional_objective:
                dialogue_features.add("optional-objective")
            requires_alarm_history = choice.get(
                "requires_alarm_history", False
            )
            if type(requires_alarm_history) is not bool:
                fail(f"{label} requires_alarm_history must be a boolean")
            if ("requires_alarm_history" in choice and
                    not requires_alarm_history):
                fail(
                    f"{label} requires_alarm_history must be true "
                    "when authored"
                )
            if requires_alarm_history:
                dialogue_features.add("alarm-history")
            hide_when_unavailable = choice.get(
                "hide_when_unavailable", False
            )
            if type(hide_when_unavailable) is not bool:
                fail(f"{label} hide_when_unavailable must be a boolean")
            if ("hide_when_unavailable" in choice and
                    not hide_when_unavailable):
                fail(
                    f"{label} hide_when_unavailable must be true "
                    "when authored"
                )
            if hide_when_unavailable:
                dialogue_features.add("hidden")
            faction = choice.get("faction")
            faction_delta = check_integer(
                choice.get("faction_reputation", 0),
                f"{label} faction_reputation", -5, 5
            )
            if (faction is None) != (faction_delta == 0):
                fail(f"{label} faction and reputation must both be active")
            if faction is not None and faction not in faction_index:
                fail(f"{label} faction is unknown")
            contact = choice.get("contact")
            contact_delta = check_integer(
                choice.get("contact_reputation", 0),
                f"{label} contact_reputation", -5, 5
            )
            if (contact is None) != (contact_delta == 0):
                fail(f"{label} contact and reputation must both be active")
            if contact is not None and contact not in contact_index:
                fail(f"{label} contact is unknown")
            loyalty_crew = check_integer(
                choice.get("loyalty_crew", -1),
                f"{label} loyalty_crew", -1, 2
            )
            loyalty_delta = check_integer(
                choice.get("loyalty_delta", 0),
                f"{label} loyalty_delta", -5, 5
            )
            if (loyalty_crew == -1) != (loyalty_delta == 0):
                fail(f"{label} loyalty crew and delta must both be active")
            if choice.get("outcome") not in valid_dialogue_outcomes:
                fail(f"{label} outcome is invalid")
            mission_family = run_families[
                family_index[missions[index]["family"]]
            ]
            if (choice["outcome"] == "quiet" and
                    not mission_family["quiet_outcome"]):
                fail(f"{label} quiet outcome is unsupported by its mission family")
            if (choice["outcome"] == "alternate" and
                    not mission_family["alternate_outcome"]):
                fail(
                    f"{label} alternate outcome is unsupported by its "
                    "mission family"
                )
            if type(choice.get("starts_contract")) is not bool:
                fail(f"{label} starts_contract must be a boolean")
            if choice["starts_contract"]:
                dialogue_features.add("contract")
            has_condition = not (
                skill is None and attribute is None and credit_delta >= 0 and
                    required_clue is None and required_key_item is None and
                    required_dialogue is None and required_runner is None and
                    required_mission is None and required_route is None and
                    minimum_faction is None and
                    not requires_optional_objective and
                    not requires_alarm_history
            )
            if hide_when_unavailable and not has_condition:
                fail(f"{label} cannot hide without a requirement")
            if not has_condition and not hide_when_unavailable:
                unconditional = True
        if not unconditional:
            fail(f"dialogue {index} has no unconditional affordable route")
    required_dialogue_features = {
        "skill", "payment", "item", "contact", "callback", "contract",
        "knowledge", "attribute", "runner", "mission", "faction-gate",
        "route", "optional-objective", "alarm-history", "hidden",
    }
    if not dialogue_has_three_routes:
        fail("dialogues must include at least one three-route choice")
    if not required_dialogue_features.issubset(dialogue_features):
        fail("dialogues do not cover every choice condition/effect family")
    interlude_triggers: set[int] = set()
    for index, interlude in enumerate(interludes):
        if not isinstance(interlude, dict):
            fail(f"interlude {index} must be an object")
        check_text(interlude.get("title"), f"interlude {index} title", 48)
        trigger = interlude.get("trigger_after_mission")
        if type(trigger) is not int or trigger not in range(len(missions)):
            fail(f"interlude {index} trigger_after_mission is invalid")
        if trigger in interlude_triggers:
            fail(f"interlude {index} duplicates a mission trigger")
        interlude_triggers.add(trigger)
        check_integer(interlude.get("next_cinematic"),
                      f"interlude {index} next_cinematic", -1, 31)
        pages = interlude.get("pages")
        if not isinstance(pages, list) or not 1 <= len(pages) <= 8:
            fail(f"interlude {index} pages must contain 1-8 entries")
        for page_index, page in enumerate(pages):
            check_object_fields(
                page,
                f"interlude {index} page {page_index}",
                INTERLUDE_PAGE_FIELDS,
            )
            check_text(page.get("speaker"),
                       f"interlude {index} page {page_index} speaker", 32)
            lines = page.get("lines")
            if not isinstance(lines, list) or not 1 <= len(lines) <= 2:
                fail(
                    f"interlude {index} page {page_index} lines must contain 1-2 entries"
                )
            for line_index, line in enumerate(lines):
                check_text(
                    line,
                    f"interlude {index} page {page_index} line {line_index}",
                    48,
                )
    for index, item in enumerate(items):
        if not isinstance(item, dict) or item.get("kind") != "consumable":
            fail(f"item {index} must be a consumable object")
        check_text(item.get("name"), f"item {index} name", 48)
        check_integer(item.get("power"), f"item {index} power", 1, 99)
        check_integer(item.get("price"), f"item {index} price", 1, 9999)
    ammo_by_id: dict[str, int] = {}
    for index, ammo in enumerate(ammunition):
        if not isinstance(ammo, dict):
            fail(f"ammunition {index} must be an object")
        check_text(ammo.get("name"), f"ammunition {index} name", 48)
        check_integer(ammo.get("price"), f"ammunition {index} price", 1, 9999)
        check_integer(ammo.get("bundle"), f"ammunition {index} bundle", 1, 99)
        ammo_by_id[ammo["id"]] = index
    valid_slots = {"weapon", "armor", "cyberware"}
    valid_weapon_roles = {
        "melee", "sidearm", "automatic", "long-range", "area",
        "nonlethal",
    }
    valid_cyberware_effects = {
        "none", "reflex", "matrix", "control", "armor", "resilience",
        "sensor",
    }
    slot_counts = {slot: 0 for slot in valid_slots}
    weapon_roles: set[str] = set()
    armor_signatures: set[tuple[int, int, int]] = set()
    cyberware_effect_counts = {
        effect: 0
        for effect in valid_cyberware_effects
        if effect != "none"
    }
    for index, item in enumerate(equipment):
        if not isinstance(item, dict) or item.get("slot") not in valid_slots:
            fail(f"equipment {index} slot is invalid")
        slot_counts[item["slot"]] += 1
        check_text(item.get("name"), f"equipment {index} name", 48)
        check_integer(
            item.get("power"),
            f"equipment {index} power",
            1 if item["slot"] == "weapon" else 0,
            99,
        )
        check_integer(item.get("price"), f"equipment {index} price", 0, 9999)
        check_integer(
            item.get("accuracy"), f"equipment {index} accuracy", -9, 9)
        check_integer(
            item.get("magazine"), f"equipment {index} magazine", 0, 99)
        check_integer(item.get("noise"), f"equipment {index} noise", 0, 20)
        capacity_cost = check_integer(
            item.get("capacity_cost"),
            f"equipment {index} capacity_cost",
            0,
            4,
        )
        cyberware_effect = item.get("cyberware_effect")
        if cyberware_effect not in valid_cyberware_effects:
            fail(f"equipment {index} cyberware_effect is invalid")
        weapon_role = item.get("weapon_role")
        carry_bonus = check_integer(
            item.get("carry_bonus"),
            f"equipment {index} carry_bonus",
            0,
            4,
        )
        stealth_modifier = check_integer(
            item.get("stealth_modifier"),
            f"equipment {index} stealth_modifier",
            -3,
            3,
        )
        if item["slot"] == "weapon":
            if weapon_role not in valid_weapon_roles:
                fail(f"equipment {index} weapon_role is invalid")
            weapon_roles.add(weapon_role)
            check_integer(item.get("range"), f"equipment {index} range", 1, 20)
            check_integer(
                item.get("optimal_range"),
                f"equipment {index} optimal_range",
                1,
                item["range"],
            )
            check_integer(
                item.get("action_cost"),
                f"equipment {index} action_cost",
                1,
                3,
            )
            if item.get("ammo") not in ammo_by_id:
                fail(f"equipment {index} weapon ammo reference is invalid")
            if item["magazine"] < 1:
                fail(f"equipment {index} weapon magazine must be positive")
        else:
            if weapon_role != "none":
                fail(f"equipment {index} non-weapon role must be none")
            if (type(item.get("range")) is not int or item["range"] != 0 or
                    type(item.get("optimal_range")) is not int or
                    item["optimal_range"] != 0 or
                    type(item.get("action_cost")) is not int or
                    item["action_cost"] != 0):
                fail(
                    f"equipment {index} non-weapon range must be zero; "
                    "optimal_range/action_cost must be zero"
                )
            if (item.get("ammo") is not None or item["accuracy"] != 0 or
                    item["magazine"] != 0 or item["noise"] != 0):
                fail(f"equipment {index} non-weapon fields must be zero/null")
        if item["slot"] == "armor":
            armor_signatures.add(
                (item["power"], carry_bonus, stealth_modifier)
            )
        elif carry_bonus != 0 or stealth_modifier != 0:
            fail(
                f"equipment {index} non-armor carry/stealth must be zero"
            )
        if item["slot"] != "cyberware":
            if capacity_cost != 0 or cyberware_effect != "none":
                fail(
                    f"equipment {index} non-cyberware capacity/effect "
                    "must be zero/none"
                )
        elif ((capacity_cost == 0) != (cyberware_effect == "none")):
            fail(
                f"equipment {index} cyberware capacity/effect must "
                "both be active or both be absent"
            )
        elif cyberware_effect != "none":
            cyberware_effect_counts[cyberware_effect] += 1
    if slot_counts != {"weapon": 16, "armor": 16, "cyberware": 19}:
        fail("equipment must provide 16 weapons, 16 armor, and 19 cyber records")
    if weapon_roles != valid_weapon_roles:
        fail("weapons must cover melee, sidearm, automatic, long-range, area, and nonlethal")
    if len(armor_signatures) != 16:
        fail("armor records must have distinct protection/carry/stealth tradeoffs")
    if set(cyberware_effect_counts.values()) != {3}:
        fail("cyberware must provide three records for each active effect")
    valid_spell_roles = {
        "offensive", "defensive", "healing", "detection", "concealment",
        "manipulation",
    }
    spell_role_counts = {
        role: 0
        for role in valid_spell_roles
    }
    for index, spell in enumerate(spells):
        if not isinstance(spell, dict) or spell.get("role") not in valid_spell_roles:
            fail(f"spell {index} role is invalid")
        role = spell["role"]
        spell_role_counts[role] += 1
        check_text(spell.get("name"), f"spell {index} name", 32)
        check_integer(spell.get("potency"), f"spell {index} potency", 1, 30)
        check_integer(spell.get("drain"), f"spell {index} drain", 1, 12)
        spell_range = check_integer(
            spell.get("range"), f"spell {index} range", 0, 12)
        if role in {"offensive", "manipulation"} and spell_range == 0:
            fail(f"spell {index} targeted role requires positive range")
        if role not in {"offensive", "manipulation"} and spell_range != 0:
            fail(f"spell {index} untargeted role requires zero range")
        if type(spell.get("sustained")) is not bool:
            fail(f"spell {index} sustained must be a boolean")
        check_integer(spell.get("price"), f"spell {index} price", 1, 999)
    if set(spell_role_counts.values()) != {3}:
        fail("spells must provide three records for every functional role")
    deck_tiers: set[int] = set()
    maximum_memory = 0
    for index, deck in enumerate(cyberdecks):
        if not isinstance(deck, dict):
            fail(f"cyberdeck {index} must be an object")
        check_text(deck.get("name"), f"cyberdeck {index} name", 32)
        tier = check_integer(deck.get("tier"), f"cyberdeck {index} tier", 1, 3)
        deck_tiers.add(tier)
        check_integer(
            deck.get("processing"), f"cyberdeck {index} processing", 1, 12)
        check_integer(deck.get("attack"), f"cyberdeck {index} attack", 1, 12)
        memory = check_integer(
            deck.get("memory"), f"cyberdeck {index} memory", 4, 24)
        maximum_memory = max(maximum_memory, memory)
        check_integer(
            deck.get("storage"), f"cyberdeck {index} storage", 4, 32)
        check_integer(
            deck.get("load_speed"), f"cyberdeck {index} load_speed", 1, 6)
        check_integer(
            deck.get("max_condition"),
            f"cyberdeck {index} max_condition",
            50,
            150,
        )
        check_integer(
            deck.get("upgrade_slots"),
            f"cyberdeck {index} upgrade_slots",
            1,
            6,
        )
        check_integer(deck.get("price"), f"cyberdeck {index} price", 1, 9999)
    if deck_tiers != {1, 2, 3}:
        fail("cyberdecks must cover tiers one through three")
    valid_program_roles = {
        "attack", "defense", "masking", "sensing", "utility"
    }
    expected_program_effects = (
        "spoof", "sleaze", "spike", "shred", "aegis", "mirror",
        "hush", "probe", "atlas", "siphon", "forge", "purge",
    )
    program_roles: set[str] = set()
    for index, program in enumerate(programs):
        if not isinstance(program, dict):
            fail(f"program {index} must be an object")
        if program.get("effect") != expected_program_effects[index]:
            fail(
                "program effects must preserve the stable runtime order "
                "spoof through purge"
            )
        if program.get("role") not in valid_program_roles:
            fail(f"program {index} role is invalid")
        program_roles.add(program["role"])
        check_text(program.get("name"), f"program {index} name", 24)
        check_integer(program.get("rating"), f"program {index} rating", 1, 12)
        check_integer(program.get("size"), f"program {index} size", 1, 6)
        check_integer(
            program.get("load_cost"), f"program {index} load_cost", 1, 8)
        check_integer(
            program.get("refresh_cost"),
            f"program {index} refresh_cost",
            1,
            5,
        )
        check_integer(
            program.get("minimum_tier"),
            f"program {index} minimum_tier",
            1,
            3,
        )
        check_integer(program.get("price"), f"program {index} price", 1, 999)
        if program["size"] > maximum_memory:
            fail(f"program {index} cannot fit any cyberdeck")
    if program_roles != valid_program_roles:
        fail("programs must cover attack, defense, masking, sensing, and utility")
    matrix_file_index = {
        record["id"]: index
        for index, record in enumerate(matrix_files)
    }
    for index, record in enumerate(matrix_files):
        if not isinstance(record, dict):
            fail(f"matrix file {index} must be an object")
        check_text(record.get("name"), f"matrix file {index} name", 32)
        check_integer(record.get("size"), f"matrix file {index} size", 1, 8)
        check_integer(record.get("value"), f"matrix file {index} value", 0, 999)
        if type(record.get("mission_bound")) is not bool:
            fail(f"matrix file {index} mission_bound must be a boolean")
    valid_ice_families = {
        "probe", "blocker", "attack", "suppressor", "black"
    }
    ice_families: set[str] = set()
    for index, record in enumerate(matrix_ice):
        if (not isinstance(record, dict) or
                record.get("family") not in valid_ice_families):
            fail(f"matrix ICE {index} family is invalid")
        ice_families.add(record["family"])
        check_text(record.get("name"), f"matrix ICE {index} name", 32)
        check_integer(
            record.get("integrity"), f"matrix ICE {index} integrity", 1, 99)
        check_integer(record.get("trace"), f"matrix ICE {index} trace", 0, 30)
        check_integer(
            record.get("deck_damage"),
            f"matrix ICE {index} deck_damage",
            0,
            30,
        )
        check_integer(
            record.get("stun_damage"),
            f"matrix ICE {index} stun_damage",
            0,
            20,
        )
        check_integer(
            record.get("persona_damage"),
            f"matrix ICE {index} persona_damage",
            0,
            30,
        )
        if type(record.get("blocking")) is not bool:
            fail(f"matrix ICE {index} blocking must be a boolean")
    if ice_families != valid_ice_families:
        fail("matrix ICE must cover five behavior families")
    valid_objective_kinds = {
        "retrieve", "upload", "alter", "unlock", "operate", "disable",
        "map", "evade",
    }
    matrix_objective_index = {
        record["id"]: index
        for index, record in enumerate(matrix_objectives)
    }
    objective_kinds: set[str] = set()
    for index, record in enumerate(matrix_objectives):
        if (not isinstance(record, dict) or
                record.get("kind") not in valid_objective_kinds):
            fail(f"matrix objective {index} kind is invalid")
        objective_kinds.add(record["kind"])
        check_text(record.get("name"), f"matrix objective {index} name", 32)
        if record.get("required_effect") not in expected_program_effects:
            fail(f"matrix objective {index} required_effect is invalid")
        linked_file = record.get("file")
        if linked_file is not None and linked_file not in matrix_file_index:
            fail(f"matrix objective {index} file is unknown")
        if (record["kind"] == "retrieve") != (linked_file is not None):
            fail("only retrieve objectives require a linked matrix file")
        if type(record.get("quiet")) is not bool:
            fail(f"matrix objective {index} quiet must be a boolean")
    if objective_kinds != valid_objective_kinds:
        fail("matrix objectives must cover all eight common evaluator kinds")
    valid_alerts = {"unaware", "suspicious", "alarmed", "lockdown"}
    for index, system in enumerate(matrix_systems):
        if not isinstance(system, dict):
            fail(f"matrix system {index} must be an object")
        check_text(system.get("name"), f"matrix system {index} name", 32)
        if system.get("owner") not in faction_index:
            fail(f"matrix system {index} owner is unknown")
        check_integer(system.get("tier"), f"matrix system {index} tier", 1, 4)
        if system.get("objective") not in matrix_objective_index:
            fail(f"matrix system {index} objective is unknown")
        if system.get("alert") not in valid_alerts:
            fail(f"matrix system {index} alert is invalid")
        rows = check_rows(
            system.get("rows"), MATRIX_H, MATRIX_W, MATRIX_TILES,
            f"matrix system {index}",
        )
        for role in "SCDGXUEO":
            if not positions(rows, role):
                fail(f"matrix system {index} requires a {role} node")
        if (len(positions(rows, "S")) != 1 or
                len(positions(rows, "O")) != 1 or
                len(positions(rows, "E")) != 1):
            fail(
                f"matrix system {index} requires one start, objective, and exit"
            )
        if not positions(rows, "I"):
            fail(f"matrix system {index} requires at least one ICE node")
        start = next(iter(positions(rows, "S")))
        accessible = reachable(rows, start, doors_open=True)
        if (not positions(rows, "O").intersection(accessible) or
                not positions(rows, "E").intersection(accessible)):
            fail(f"matrix system {index} objective or exit is unreachable")
    if {
            system["objective"] for system in matrix_systems
    } != set(matrix_objective_index):
        fail("matrix systems must cover every objective family")
    equipment_by_id = {
        item["id"]: (index, item["slot"])
        for index, item in enumerate(equipment)
    }
    item_by_id = {item["id"]: index for index, item in enumerate(items)}
    valid_vendor_policies = {
        "general", "weapons", "technical", "magical", "restricted"
    }
    for index, vendor in enumerate(vendors):
        if (not isinstance(vendor, dict) or
                vendor.get("policy") not in valid_vendor_policies):
            fail(f"vendor {index} policy is invalid")
        check_text(vendor.get("name"), f"vendor {index} name", 48)
        check_integer(vendor.get("area"), f"vendor {index} area",
                      0, DISTRICT_COUNT - 1)
        check_integer(vendor.get("unlock_stage"),
                      f"vendor {index} unlock_stage", 0, len(missions))
        faction_id = vendor.get("faction")
        if faction_id not in faction_index:
            fail(f"vendor {index} faction is invalid")
        required_contact = vendor.get("required_contact")
        if required_contact is not None:
            if required_contact not in contact_index:
                fail(f"vendor {index} required_contact is invalid")
            contact = contacts[contact_index[required_contact]]
            if contact["area"] != vendor["area"]:
                fail(
                    f"vendor {index} required_contact must share its district"
                )
            if contact["faction"] != faction_id:
                fail(
                    f"vendor {index} required_contact must share its faction"
                )
        check_integer(
            vendor.get("minimum_faction_reputation"),
            f"vendor {index} minimum_faction_reputation", -10, 10
        )
        check_integer(
            vendor.get("minimum_global_reputation"),
            f"vendor {index} minimum_global_reputation", 0, 10
        )
        if vendor["policy"] == "restricted" and required_contact is None:
            fail(f"vendor {index} restricted policy requires a contact")
        check_integer(vendor.get("markup"), f"vendor {index} markup", 50, 200)
        check_integer(
            vendor.get("fulfillment_hours"),
            f"vendor {index} fulfillment_hours",
            0,
            8,
        )
        open_hour = check_integer(
            vendor.get("open_hour"),
            f"vendor {index} open_hour",
            0,
            23,
        )
        close_hour = check_integer(
            vendor.get("close_hour"),
            f"vendor {index} close_hour",
            0,
            23,
        )
        if (
            vendor["policy"] in {"general", "weapons"}
            and open_hour != close_hour
        ):
            fail(
                f"vendor {index} public policy must remain available "
                "around the clock"
            )
        if (
            vendor["policy"] in {"technical", "magical", "restricted"}
            and open_hour == close_hour
        ):
            fail(
                f"vendor {index} specialist policy requires "
                "a bounded schedule"
            )
        favor_cost = check_integer(
            vendor.get("faction_favor_cost"),
            f"vendor {index} faction_favor_cost",
            0,
            3,
        )
        if vendor["policy"] == "restricted":
            if favor_cost < 1:
                fail(
                    f"vendor {index} restricted policy requires "
                    "a faction favor cost"
                )
        elif favor_cost != 0:
            fail(
                f"vendor {index} non-restricted policy cannot "
                "spend faction favor"
            )
        for key, references in (
                ("items", item_by_id),
                ("ammunition", ammo_by_id),
                ("equipment", equipment_by_id)):
            stock = vendor.get(key)
            if (not isinstance(stock, list) or len(stock) != len(set(stock)) or
                    any(record_id not in references for record_id in stock)):
                fail(f"vendor {index} {key} stock has an invalid reference")
    if {vendor["policy"] for vendor in vendors} != valid_vendor_policies:
        fail("vendors must cover all five store policies exactly once")
    stocked_equipment = {
        equipment_id
        for vendor in vendors
        for equipment_id in vendor["equipment"]
    }
    if stocked_equipment != set(equipment_by_id):
        fail("every equipment record must have at least one supplier route")
    for index, archetype in enumerate(starter_archetypes):
        if not isinstance(archetype, dict):
            fail(f"starter archetype {index} must be an object")
        check_text(archetype.get("name"),
                   f"starter archetype {index} name", 32)
        check_text(archetype.get("specialty"),
                   f"starter archetype {index} specialty", 16)
        check_text(archetype.get("summary"),
                   f"starter archetype {index} summary", 95)
        if archetype.get("ai_profile") not in runner_ai_profile_index:
            fail(f"starter archetype {index} ai_profile is invalid")
        attributes = archetype.get("attributes")
        skills = archetype.get("skills")
        if not isinstance(attributes, list) or len(attributes) != 6:
            fail(f"starter archetype {index} attributes require six entries")
        if not isinstance(skills, list) or len(skills) != 6:
            fail(f"starter archetype {index} skills require six entries")
        for value_index, value in enumerate(attributes):
            check_integer(
                value,
                f"starter archetype {index} attribute {value_index}",
                1,
                8,
            )
        for value_index, value in enumerate(skills):
            check_integer(
                value,
                f"starter archetype {index} skill {value_index}",
                0,
                8,
            )
            if value > attributes[(2, 0, 3, 5, 2, 4)[value_index]] + 1:
                fail(
                    f"starter archetype {index} skill {value_index} "
                    "exceeds its linked attribute prerequisite"
                )
        for key, slot in (
                ("weapon", "weapon"),
                ("armor", "armor"),
                ("cyberware", "cyberware")):
            equipment_id = archetype.get(key)
            if (not isinstance(equipment_id, str) or
                    equipment_by_id.get(equipment_id, (-1, ""))[1] != slot):
                fail(
                    f"starter archetype {index} {key} must reference {slot}"
                )
    recruit_routes = {"physical", "social", "technical", "magic"}
    recruit_route_coverage: set[str] = set()
    recruit_contacts: set[str] = set()
    player_characters = 0
    for index, runner in enumerate(recruitable_runners):
        if not isinstance(runner, dict):
            fail(f"recruitable runner {index} must be an object")
        check_text(runner.get("name"),
                   f"recruitable runner {index} name", 32)
        check_text(runner.get("specialty"),
                   f"recruitable runner {index} specialty", 24)
        check_text(runner.get("summary"),
                   f"recruitable runner {index} summary", 95)
        check_text(runner.get("preferred_tactics"),
                   f"recruitable runner {index} preferred_tactics", 95)
        check_text(runner.get("low_tide_callback"),
                   f"recruitable runner {index} low_tide_callback", 95)
        if type(runner.get("player_character")) is not bool:
            fail(
                f"recruitable runner {index} player_character "
                "must be a boolean"
            )
        player_characters += int(runner["player_character"])
        route = runner.get("route")
        if route not in recruit_routes:
            fail(f"recruitable runner {index} route is invalid")
        recruit_route_coverage.add(route)
        contact = runner.get("contact")
        if contact not in contact_index:
            fail(f"recruitable runner {index} contact is invalid")
        if contact in recruit_contacts:
            fail("recruitable runners must use unique contacts")
        recruit_contacts.add(contact)
        if contacts[contact_index[contact]]["kind"] != "runner":
            fail(
                f"recruitable runner {index} contact must be a runner"
            )
        if runner.get("ai_profile") not in runner_ai_profile_index:
            fail(f"recruitable runner {index} ai_profile is invalid")
        if (
            runner_ai_profile_index[runner["ai_profile"]]
            != runner_ai_profile_index[contacts[contact_index[contact]][
                "ai_profile"
            ]]
        ):
            fail(
                f"recruitable runner {index} contact AI profile differs"
            )
        check_integer(
            runner.get("unlock_stage"),
            f"recruitable runner {index} unlock_stage", 0, 11,
        )
        check_integer(
            runner.get("loyalty"),
            f"recruitable runner {index} loyalty", 1, 10,
        )
        check_integer(
            runner.get("availability"),
            f"recruitable runner {index} availability", 1, 100,
        )
        check_integer(
            runner.get("fee"),
            f"recruitable runner {index} fee", 0, 999,
        )
        attributes = runner.get("attributes")
        skills = runner.get("skills")
        if not isinstance(attributes, list) or len(attributes) != 6:
            fail(
                f"recruitable runner {index} attributes require six entries"
            )
        if not isinstance(skills, list) or len(skills) != 6:
            fail(
                f"recruitable runner {index} skills require six entries"
            )
        for value_index, value in enumerate(attributes):
            check_integer(
                value,
                f"recruitable runner {index} attribute {value_index}",
                1, 8,
            )
        for value_index, value in enumerate(skills):
            check_integer(
                value,
                f"recruitable runner {index} skill {value_index}",
                0, 8,
            )
            if value > attributes[(2, 0, 3, 5, 2, 4)[value_index]] + 1:
                fail(
                    f"recruitable runner {index} skill {value_index} "
                    "exceeds its linked attribute prerequisite"
                )
        for key, slot in (
                ("weapon", "weapon"),
                ("armor", "armor"),
                ("cyberware", "cyberware")):
            equipment_id = runner.get(key)
            if (not isinstance(equipment_id, str) or
                    equipment_by_id.get(equipment_id, (-1, ""))[1] != slot):
                fail(
                    f"recruitable runner {index} {key} must reference {slot}"
                )
    if player_characters != 1 or not recruitable_runners[0][
            "player_character"]:
        fail("the first recruitable runner must be the sole player character")
    if recruit_route_coverage != recruit_routes:
        fail("recruitable runners must cover every operational route")
    valid_ai = {
        "assault", "ranged", "cover", "hunter", "sentry", "support",
        "breacher", "suppressor", "controller", "saboteur", "adept",
        "matrix-linked",
    }
    valid_enemy_kinds = {
        "human", "security", "creature", "drone", "magic",
        "matrix-linked",
    }
    valid_enemy_tactics = {"pressure", "guard", "opportunist"}
    enemy_role_counts = {role: 0 for role in valid_ai}
    enemy_role_tactics = {role: set() for role in valid_ai}
    enemy_kinds: set[str] = set()
    for index, enemy in enumerate(enemies):
        if not isinstance(enemy, dict) or enemy.get("ai") not in valid_ai:
            fail(f"enemy {index} AI is invalid")
        if enemy.get("kind") not in valid_enemy_kinds:
            fail(f"enemy {index} kind is invalid")
        if enemy.get("tactic") not in valid_enemy_tactics:
            fail(f"enemy {index} tactic is invalid")
        enemy_role_counts[enemy["ai"]] += 1
        enemy_role_tactics[enemy["ai"]].add(enemy["tactic"])
        enemy_kinds.add(enemy["kind"])
        check_text(enemy.get("name"), f"enemy {index} name", 48)
        check_integer(enemy.get("hp"), f"enemy {index} hp", 1, 999)
        check_integer(enemy.get("armor"), f"enemy {index} armor", 0, 99)
        check_integer(enemy.get("damage"), f"enemy {index} damage", 1, 99)
        check_integer(enemy.get("range"), f"enemy {index} range", 1, 20)
        check_integer(
            enemy.get("preferred_range"),
            f"enemy {index} preferred_range",
            1,
            enemy["range"],
        )
        check_integer(
            enemy.get("perception"), f"enemy {index} perception", 1, 30)
        check_integer(enemy.get("morale"), f"enemy {index} morale", 1, 100)
        check_integer(
            enemy.get("visual_row"),
            f"enemy {index} visual_row",
            0,
            3,
        )
    if set(enemy_role_counts.values()) != {3}:
        fail("enemy roles must provide exactly three variants")
    if any(tactics != valid_enemy_tactics
           for tactics in enemy_role_tactics.values()):
        fail("enemy role variants must cover all three tactics")
    if enemy_kinds != valid_enemy_kinds:
        fail("enemies must cover all six setting kinds")
    battle_features = {tile: 0 for tile in "dhot"}
    for index, rows in enumerate(battlefields):
        checked = check_rows(rows, BATTLE_H, BATTLE_W,
                             BATTLE_TILES, f"battlefield {index}")
        for tile in battle_features:
            count = sum(row.count(tile) for row in checked)
            if count != 1:
                fail(
                    f"battlefield {index} requires exactly one {tile} feature"
                )
            battle_features[tile] += count
        for x, y in CREW_SPAWNS + ENEMY_SPAWNS:
            if checked[y][x] == "#":
                fail(f"battlefield {index} blocks a runtime spawn at {x},{y}")
        facility_reachable = reachable(
            checked, CREW_SPAWNS[0], doors_open=True)
        if (not positions(checked, "o").intersection(facility_reachable) or
                not positions(checked, "t").intersection(facility_reachable)):
            fail(
                f"battlefield {index} objective and terminal must be "
                "reachable from crew spawn"
            )
    if any(count != len(battlefields) for count in battle_features.values()):
        fail("site-kit battlefield feature coverage differs")
    matrix = check_rows(root.get("matrix"), MATRIX_H, MATRIX_W, MATRIX_TILES, "matrix")
    if sum(row.count("S") for row in matrix) != 1 or sum(row.count("O") for row in matrix) != 1:
        fail("matrix requires exactly one start and one objective")
    for role in "CDGXUE":
        if not positions(matrix, role):
            fail(f"matrix requires a {role} functional node")
    matrix_start = next(iter(positions(matrix, "S")))
    if not positions(matrix, "O").intersection(
            reachable(matrix, matrix_start, doors_open=True)):
        fail("matrix objective is unreachable from its start")
    return root


def c_string(value: str) -> str:
    return json.dumps(value, ensure_ascii=True)


def emit(root: dict[str, object]) -> str:
    lines = [
        "/* Generated by tools/compile_game_content.py; do not edit. */",
        "#ifndef CHUMRUNNER_CONTENT_GENERATED_H",
        "#define CHUMRUNNER_CONTENT_GENERATED_H",
        "",
    ]
    area_index = {
        area["id"]: index
        for index, area in enumerate(root["areas"])
    }
    area_kind_ids = {
        "exterior": "CHUM_AREA_EXTERIOR",
        "public-interior": "CHUM_AREA_PUBLIC_INTERIOR",
        "restricted-interior": "CHUM_AREA_RESTRICTED_INTERIOR",
        "mission-instance": "CHUM_AREA_MISSION_INSTANCE",
    }
    area_visit_presentation_ids = {
        "baseline": "CHUM_AREA_VISIT_PRESENTATION_BASELINE",
        "active": "CHUM_AREA_VISIT_PRESENTATION_ACTIVE",
        "disrupted": "CHUM_AREA_VISIT_PRESENTATION_DISRUPTED",
        "monitored": "CHUM_AREA_VISIT_PRESENTATION_MONITORED",
        "manual": "CHUM_AREA_VISIT_PRESENTATION_MANUAL",
    }
    area_gate_ids = {
        "open": "CHUM_AREA_GATE_OPEN",
        "mapped": "CHUM_AREA_GATE_MAPPED",
        "mission-stage": "CHUM_AREA_GATE_MISSION_STAGE",
        "active-mission": "CHUM_AREA_GATE_ACTIVE_MISSION",
    }
    area_action_verb_ids = {
        "inspect": "CHUM_AREA_VERB_INSPECT",
        "converse": "CHUM_AREA_VERB_CONVERSE",
        "use": "CHUM_AREA_VERB_USE",
        "enter": "CHUM_AREA_VERB_ENTER",
        "leave": "CHUM_AREA_VERB_LEAVE",
        "context": "CHUM_AREA_VERB_CONTEXT",
    }
    area_action_trigger_ids = {
        "action": "CHUM_AREA_TRIGGER_ACTION",
        "step": "CHUM_AREA_TRIGGER_STEP",
    }
    area_action_effect_ids = {
        "message": "CHUM_AREA_EFFECT_MESSAGE",
        "dialogue": "CHUM_AREA_EFFECT_DIALOGUE",
        "safehouse": "CHUM_AREA_EFFECT_SAFEHOUSE",
        "transit": "CHUM_AREA_EFFECT_TRANSIT",
        "matrix": "CHUM_AREA_EFFECT_MATRIX",
        "travel": "CHUM_AREA_EFFECT_TRAVEL",
        "objective": "CHUM_AREA_EFFECT_OBJECTIVE",
        "extraction": "CHUM_AREA_EFFECT_EXTRACTION",
        "service": "CHUM_AREA_EFFECT_SERVICE",
        "vendor": "CHUM_AREA_EFFECT_VENDOR",
        "contact": "CHUM_AREA_EFFECT_CONTACT",
    }
    area_service_ids = {
        "stash": 0,
        "rest": 1,
        "clinic": 2,
        "deck-repair": 3,
        "transit-forward": 4,
        "transit-back": 5,
        "runner-contract": 6,
        "cyberware-install": 7,
        "spell-training": 8,
        "program-loadout": 9,
        "deck-upgrade": 10,
    }
    dialogue_index = {
        dialogue["id"]: index
        for index, dialogue in enumerate(root["dialogues"])
    }
    contact_index = {
        contact["id"]: index
        for index, contact in enumerate(root["contacts"])
    }
    vendor_index = {
        vendor["id"]: index
        for index, vendor in enumerate(root["vendors"])
    }
    mission_index = {
        mission["id"]: index
        for index, mission in enumerate(root["missions"])
    }
    for index, area in enumerate(root["areas"]):
        lines.append(
            "static const chum_area_action "
            f"CHUM_GENERATED_AREA_ACTIONS_{index}[] = {{"
        )
        for action in area["actions"]:
            target_id = -1
            if action["effect"] == "dialogue":
                target_id = dialogue_index[action["target"]]
            elif action["effect"] == "travel":
                target_id = area_index[action["target"]]
            lines.append(
                "    {"
                f"{c_string(action['id'])}, "
                f"{area_action_verb_ids[action['verb']]}, "
                f"{area_action_trigger_ids[action['trigger']]}, "
                f"{area_action_effect_ids[action['effect']]}, "
                f"{action['at'][0]}, {action['at'][1]}, "
                f"{action['range']}, {target_id}, "
                f"{c_string(action['message'])}, "
                f"{str(action.get('contract_opportunity', False)).lower()}"
                "},"
            )
        lines.extend(["};", ""])
    for index, area in enumerate(root["areas"]):
        lines.append(
            "static const chum_area_link "
            f"CHUM_GENERATED_AREA_LINKS_{index}[] = {{"
        )
        for link in area["links"]:
            lines.append(
                "    {"
                f"{link['at'][0]}, {link['at'][1]}, "
                f"{area_index[link['destination']]}, "
                f"{link['arrival'][0]}, {link['arrival'][1]}, "
                f"{area_gate_ids[link['gate']]}, {link['gate_value']}"
                "},"
            )
        lines.extend(["};", ""])
    for area_index_value, area in enumerate(root["areas"]):
        visits = area.get("visits", [])
        if not visits:
            continue
        action_indices = {
            action["id"]: action_index
            for action_index, action in enumerate(area["actions"])
        }
        for visit_index, visit in enumerate(visits):
            action_messages = visit["action_messages"]
            if not action_messages:
                continue
            lines.append(
                "static const chum_area_visit_action_message "
                f"CHUM_GENERATED_AREA_VISIT_ACTION_MESSAGES_"
                f"{area_index_value}_{visit_index}[] = {{"
            )
            for action_message in action_messages:
                lines.append(
                    "    {"
                    f"{action_indices[action_message['action']]}, "
                    f"{c_string(action_message['message'])}"
                    "},"
                )
            lines.extend(["};", ""])
        lines.append(
            "static const chum_area_visit "
            f"CHUM_GENERATED_AREA_VISITS_{area_index_value}[] = {{"
        )
        for visit_index, visit in enumerate(visits):
            required_dialogue = (
                dialogue_index[visit["required_dialogue"]]
                if "required_dialogue" in visit else -1
            )
            required_choice = visit.get("required_choice", -1)
            action_messages = visit["action_messages"]
            if action_messages:
                action_message_pointer = (
                    "CHUM_GENERATED_AREA_VISIT_ACTION_MESSAGES_"
                    f"{area_index_value}_{visit_index}"
                )
                action_message_count = (
                    f"sizeof {action_message_pointer} / "
                    f"sizeof {action_message_pointer}[0]"
                )
            else:
                action_message_pointer = "NULL"
                action_message_count = "0u"
            lines.append(
                "    {"
                f"{c_string(visit['id'])}, "
                f"{visit['minimum_stage']}, {visit['maximum_stage']}, "
                f"{required_dialogue}, {required_choice}, "
                f"{area_visit_presentation_ids[visit['presentation']]}, "
                f"UINT32_C(0x{visit['population_mask']:08x}), "
                f"{action_message_pointer}, {action_message_count}"
                "},"
            )
        lines.extend(["};", ""])
    lines.append("static const chum_area CHUM_GENERATED_AREAS[CHUM_AREA_COUNT] = {")
    for index, area in enumerate(root["areas"]):
        rows = ", ".join(c_string(row) for row in area["map"])
        service_mask = sum(
            1 << area_service_ids[service]
            for service in area.get("services", [])
        )
        vendor_id = (
            vendor_index[area["vendor"]]
            if area.get("vendor") is not None else -1
        )
        host_contact_id = (
            contact_index[area["host_contact"]]
            if area.get("host_contact") is not None else -1
        )
        visits = area.get("visits", [])
        if visits:
            visit_pointer = f"CHUM_GENERATED_AREA_VISITS_{index}"
            visit_count = (
                f"sizeof {visit_pointer} / sizeof {visit_pointer}[0]"
            )
        else:
            visit_pointer = "NULL"
            visit_count = "0u"
        lines.append(
            f"    {{{c_string(area['id'])}, {c_string(area['name'])}, "
            f"{{{rows}}}, {area['entry'][0]}, {area['entry'][1]}, "
            f"{area_kind_ids[area['kind']]}, "
            f"{area_index[area['district']]}, "
            f"UINT32_C(0x{service_mask:08x}), "
            f"{vendor_id}, {host_contact_id}, "
            f"CHUM_GENERATED_AREA_ACTIONS_{index}, "
            f"sizeof CHUM_GENERATED_AREA_ACTIONS_{index} / "
            f"sizeof CHUM_GENERATED_AREA_ACTIONS_{index}[0], "
            f"CHUM_GENERATED_AREA_LINKS_{index}, "
            f"sizeof CHUM_GENERATED_AREA_LINKS_{index} / "
            f"sizeof CHUM_GENERATED_AREA_LINKS_{index}[0], "
            f"{visit_pointer}, {visit_count}"
            "},"
        )
    lines.extend(["};", ""])
    faction_index = {
        faction["id"]: index
        for index, faction in enumerate(root["factions"])
    }
    family_index = {
        family["id"]: index
        for index, family in enumerate(root["run_families"])
    }
    contact_index = {
        contact["id"]: index
        for index, contact in enumerate(root["contacts"])
    }
    runner_ai_profile_index = {
        profile["id"]: index
        for index, profile in enumerate(root["runner_ai_profiles"])
    }
    equipment_index = {
        equipment["id"]: index
        for index, equipment in enumerate(root["equipment"])
    }
    matrix_system_index = {
        system["id"]: index
        for index, system in enumerate(root["matrix_systems"])
    }
    clue_index = {
        clue["id"]: index
        for index, clue in enumerate(root["clues"])
    }
    key_item_index = {
        key_item["id"]: index
        for index, key_item in enumerate(root["key_items"])
    }
    lines.append(
        "static const chum_faction "
        "CHUM_GENERATED_FACTIONS[CHUM_FACTION_COUNT] = {"
    )
    for faction in root["factions"]:
        lines.append(
            f"    {{{c_string(faction['id'])}, {c_string(faction['name'])}, "
            f"{faction['base_pay']}, {faction['hostile_below']}, "
            f"{faction['allied_at']}}},"
        )
    lines.extend(["};", ""])
    objective_ids = {
        "arrive": "CHUM_OBJECTIVE_ARRIVE",
        "combat": "CHUM_OBJECTIVE_COMBAT",
        "matrix": "CHUM_OBJECTIVE_MATRIX",
        "package": "CHUM_OBJECTIVE_PACKAGE",
        "protect": "CHUM_OBJECTIVE_PROTECT",
        "extract": "CHUM_OBJECTIVE_EXTRACT",
        "opportunity": "CHUM_OBJECTIVE_OPPORTUNITY",
    }
    goal_trigger_ids = {
        "briefing": "CHUM_GOAL_TRIGGER_BRIEFING",
        "arrive": "CHUM_GOAL_TRIGGER_ARRIVE",
        "combat": "CHUM_GOAL_TRIGGER_COMBAT",
        "matrix": "CHUM_GOAL_TRIGGER_MATRIX",
        "package": "CHUM_GOAL_TRIGGER_PACKAGE",
        "protect": "CHUM_GOAL_TRIGGER_PROTECT",
        "extract": "CHUM_GOAL_TRIGGER_EXTRACT",
        "opportunity": "CHUM_GOAL_TRIGGER_OPPORTUNITY",
    }
    lines.append(
        "static const chum_run_family "
        "CHUM_GENERATED_RUN_FAMILIES[CHUM_RUN_FAMILY_COUNT] = {"
    )
    for family in root["run_families"]:
        objective_mask = " | ".join(
            objective_ids[value] for value in family["objectives"]
        )
        optional_objective_mask = " | ".join(
            objective_ids[value]
            for value in family["optional_objectives"]
        )
        goal_texts = ["NULL"]
        for trigger in (
                "arrive", "combat", "matrix", "package",
                "protect", "extract", "opportunity"):
            text = family["goal_texts"].get(trigger)
            goal_texts.append(c_string(text) if text is not None else "NULL")
        lines.append(
            f"    {{{c_string(family['id'])}, {c_string(family['name'])}, "
            f"{c_string(family['objective'])}, "
            f"{c_string(family['optional_objective'])}, "
            f"{family['base_reward']}, "
            f"{family['base_risk']}, {objective_mask}, "
            f"{optional_objective_mask}, "
            f"{str(family['quiet_outcome']).lower()}, "
            f"{str(family['alternate_outcome']).lower()}, "
            f"{{{', '.join(goal_texts)}}}}},"
        )
    lines.extend(["};", ""])
    approach_ids = {
        "discreet": "CHUM_RUN_APPROACH_DISCREET",
        "standard": "CHUM_RUN_APPROACH_STANDARD",
        "contested": "CHUM_RUN_APPROACH_CONTESTED",
    }
    lines.append(
        "static const chum_run_template "
        "CHUM_GENERATED_RUN_TEMPLATES[CHUM_RUN_TEMPLATE_COUNT] = {"
    )
    for template in root["run_templates"]:
        lines.append(
            f"    {{{c_string(template['id'])}, "
            f"{c_string(template['name'])}, "
            f"{c_string(template['objective'])}, "
            f"{c_string(template['optional_objective'])}, "
            f"{family_index[template['family']]}, "
            f"{approach_ids[template['approach']]}, "
            f"{template['reward_delta']}, "
            f"{template['risk_delta']}, "
            f"{template['opposition_delta']}, "
            f"{template['deadline_delta']}, "
            f"{template['quiet_bonus_percent']}, "
            f"{template['collateral_pay_percent']}, "
            f"{template['optional_bonus_percent']}}},"
        )
    lines.extend(["};", ""])
    posture_ids = {
        "hold": "CHUM_POSTURE_HOLD",
        "follow": "CHUM_POSTURE_FOLLOW",
        "aggressive": "CHUM_POSTURE_AGGRESSIVE",
    }
    retreat_rule_ids = {
        "health": "CHUM_RETREAT_HEALTH",
        "pressure": "CHUM_RETREAT_PRESSURE",
        "isolation": "CHUM_RETREAT_ISOLATION",
    }
    lines.append(
        "static const chum_runner_ai_profile "
        "CHUM_GENERATED_RUNNER_AI_PROFILES"
        "[CHUM_RUNNER_AI_PROFILE_COUNT] = {"
    )
    for profile in root["runner_ai_profiles"]:
        lines.append(
            f"    {{{c_string(profile['id'])}, "
            f"{c_string(profile['specialty'])}, "
            f"{posture_ids[profile['posture']]}, "
            f"{profile['risk_tolerance']}, "
            f"{profile['preferred_range']}, "
            f"{retreat_rule_ids[profile['retreat_rule']]}, "
            f"{profile['retreat_hp_percent']}}},"
        )
    lines.extend(["};", ""])
    recruit_route_ids = {
        "physical": "CHUM_RECRUIT_ROUTE_PHYSICAL",
        "social": "CHUM_RECRUIT_ROUTE_SOCIAL",
        "technical": "CHUM_RECRUIT_ROUTE_TECHNICAL",
        "magic": "CHUM_RECRUIT_ROUTE_MAGIC",
    }
    lines.append(
        "static const chum_recruitable_runner "
        "CHUM_GENERATED_RECRUITABLE_RUNNERS"
        "[CHUM_RECRUITABLE_RUNNER_COUNT] = {"
    )
    for runner in root["recruitable_runners"]:
        attributes = ", ".join(str(value) for value in runner["attributes"])
        skills = ", ".join(str(value) for value in runner["skills"])
        lines.append(
            f"    {{{c_string(runner['id'])}, "
            f"{c_string(runner['name'])}, "
            f"{c_string(runner['specialty'])}, "
            f"{c_string(runner['summary'])}, "
            f"{c_string(runner['preferred_tactics'])}, "
            f"{c_string(runner['low_tide_callback'])}, "
            f"{str(runner['player_character']).lower()}, "
            f"{recruit_route_ids[runner['route']]}, "
            f"{contact_index[runner['contact']]}, "
            f"{runner_ai_profile_index[runner['ai_profile']]}, "
            f"{runner['unlock_stage']}, "
            f"{{{attributes}}}, {{{skills}}}, "
            f"{equipment_index[runner['weapon']]}, "
            f"{equipment_index[runner['armor']]}, "
            f"{equipment_index[runner['cyberware']]}, "
            f"{runner['loyalty']}, {runner['availability']}, "
            f"{runner['fee']}}},"
        )
    lines.extend(["};", ""])
    contact_kind_ids = {
        "broker": "CHUM_CONTACT_BROKER",
        "employer": "CHUM_CONTACT_EMPLOYER",
        "runner": "CHUM_CONTACT_RUNNER",
        "service": "CHUM_CONTACT_SERVICE",
        "lead": "CHUM_CONTACT_LEAD",
    }
    contact_role_ids = {
        "broker": "CHUM_CONTACT_ROLE_BROKER",
        "employer": "CHUM_CONTACT_ROLE_EMPLOYER",
        "runner": "CHUM_CONTACT_ROLE_RUNNER",
        "transport": "CHUM_CONTACT_ROLE_TRANSPORT",
        "medicine": "CHUM_CONTACT_ROLE_MEDICINE",
        "gear": "CHUM_CONTACT_ROLE_GEAR",
        "information": "CHUM_CONTACT_ROLE_INFORMATION",
    }
    lines.append(
        "static const chum_contact "
        "CHUM_GENERATED_CONTACTS[CHUM_CONTACT_COUNT] = {"
    )
    for contact in root["contacts"]:
        family_mask = sum(
            1 << family_index[value] for value in contact["run_families"]
        )
        ai_profile_id = (
            runner_ai_profile_index[contact["ai_profile"]]
            if contact["ai_profile"] is not None else -1
        )
        lines.append(
            f"    {{{c_string(contact['id'])}, {c_string(contact['name'])}, "
            f"{contact_kind_ids[contact['kind']]}, "
            f"{contact_role_ids[contact['role']]}, "
            f"{str(contact['discover_on_visit']).lower()}, "
            f"{faction_index[contact['faction']]}, {contact['area']}, "
            f"{contact['minimum_reputation']}, "
            f"UINT32_C(0x{family_mask:08x}), {ai_profile_id}}},"
        )
    lines.extend(["};", ""])
    lines.append(
        "static const chum_clue CHUM_GENERATED_CLUES[CHUM_CLUE_COUNT] = {"
    )
    for clue in root["clues"]:
        lines.append(
            f"    {{{c_string(clue['id'])}, {c_string(clue['title'])}, "
            f"{c_string(clue['summary'])}, "
            f"{c_string(clue['use'])}, "
            f"{contact_index[clue['source_contact']]}, "
            f"{contact_index[clue['contact']]}, {clue['unlock_area']}}},"
        )
    lines.extend(["};", ""])
    lines.append(
        "static const chum_key_item "
        "CHUM_GENERATED_KEY_ITEMS[CHUM_KEY_ITEM_COUNT] = {"
    )
    for key_item in root["key_items"]:
        lines.append(
            f"    {{{c_string(key_item['id'])}, "
            f"{c_string(key_item['name'])}, "
            f"{c_string(key_item['summary'])}}},"
        )
    lines.extend(["};", ""])
    for mission_id, mission in enumerate(root["missions"]):
        goal_ids = {
            goal["id"]: goal_index
            for goal_index, goal in enumerate(mission["goals"])
        }
        lines.append(
            "static const chum_mission_goal "
            f"CHUM_GENERATED_MISSION_GOALS_{mission_id}[] = {{"
        )
        for goal in mission["goals"]:
            reveal_after = (
                goal_ids[goal["reveal_after"]]
                if goal["reveal_after"] is not None else -1
            )
            lines.append(
                f"    {{{c_string(goal['id'])}, {c_string(goal['text'])}, "
                f"{goal_trigger_ids[goal['trigger']]}, {reveal_after}}},"
            )
        lines.extend(["};", ""])
    lines.append("static const chum_mission CHUM_GENERATED_MISSIONS[CHUM_MISSION_COUNT] = {")
    trigger_ids = {
        "completion": "CHUM_STORY_TRIGGER_COMPLETION",
        "encounter": "CHUM_STORY_TRIGGER_ENCOUNTER",
        "matrix": "CHUM_STORY_TRIGGER_MATRIX",
    }
    for mission in root["missions"]:
        requires_supportive = (
            "true" if mission["cinematic_requires_supportive"] else "false"
        )
        lines.append(
            f"    {{{c_string(mission['id'])}, {c_string(mission['name'])}, "
            f"{c_string(mission['brief'])}, {c_string(mission['objective'])}, "
            f"{c_string(mission['matrix_success'])}, {mission['target_area']}, "
            f"{mission['reward']}, {mission['cinematic_id']}, "
            f"{trigger_ids[mission['cinematic_trigger']]}, "
            f"{requires_supportive}, {family_index[mission['family']]}, "
            f"{contact_index[mission['employer_contact']]}, "
            f"{faction_index[mission['faction']]}, "
            f"{matrix_system_index[mission['matrix_system']]}, "
            f"{mission['risk']}, "
            f"{mission['deadline_hours']}, "
            f"CHUM_GENERATED_MISSION_GOALS_{mission_index[mission['id']]}, "
            f"sizeof CHUM_GENERATED_MISSION_GOALS_{mission_index[mission['id']]} / "
            f"sizeof CHUM_GENERATED_MISSION_GOALS_{mission_index[mission['id']]}[0]"
            "},"
        )
    lines.extend(["};", ""])
    route_bits = {
        "quiet": 0,
        "loud": 1,
        "technical": 2,
        "magical": 3,
        "matrix": 4,
    }
    lines.append(
        "static const chum_site_kit "
        "CHUM_GENERATED_SITE_KITS[CHUM_SITE_KIT_COUNT] = {"
    )
    for site_kit in root["site_kits"]:
        route_mask = sum(
            1 << route_bits[route]
            for route in site_kit["routes"]
        )
        lines.append(
            f"    {{{c_string(site_kit['id'])}, "
            f"{c_string(site_kit['name'])}, "
            f"{mission_index[site_kit['mission']]}, "
            f"{site_kit['battlefield']}, "
            f"{site_kit['security_tier']}, "
            f"UINT32_C(0x{route_mask:08x})}},"
        )
    lines.extend(["};", ""])
    skill_ids = {
        None: -1,
        "firearms": 0,
        "close-combat": 1,
        "matrix": 2,
        "social": 3,
        "security": 4,
        "magic": 5,
    }
    attribute_ids = {
        None: -1,
        "power": "CHUM_ATTRIBUTE_POWER",
        "grit": "CHUM_ATTRIBUTE_GRIT",
        "reflex": "CHUM_ATTRIBUTE_REFLEX",
        "logic": "CHUM_ATTRIBUTE_LOGIC",
        "will": "CHUM_ATTRIBUTE_WILL",
        "presence": "CHUM_ATTRIBUTE_PRESENCE",
    }
    runner_requirement_ids = {
        None: "CHUM_RUNNER_REQUIRE_NONE",
        "active": "CHUM_RUNNER_REQUIRE_ACTIVE",
        "surviving": "CHUM_RUNNER_REQUIRE_SURVIVING",
    }
    mission_requirement_ids = {
        None: "CHUM_MISSION_REQUIRE_NONE",
        "completed": "CHUM_MISSION_REQUIRE_COMPLETED",
        "matrix": "CHUM_MISSION_REQUIRE_MATRIX",
    }
    route_requirement_ids = {
        None: "CHUM_ROUTE_REQUIRE_NONE",
        "quiet": "CHUM_ROUTE_REQUIRE_QUIET",
        "loud": "CHUM_ROUTE_REQUIRE_LOUD",
        "technical": "CHUM_ROUTE_REQUIRE_TECHNICAL",
        "magical": "CHUM_ROUTE_REQUIRE_MAGICAL",
        "matrix": "CHUM_ROUTE_REQUIRE_MATRIX",
        "escaped": "CHUM_ROUTE_REQUIRE_ESCAPED",
    }
    recruitable_runner_index = {
        runner["id"]: index
        for index, runner in enumerate(root["recruitable_runners"])
    }
    outcome_ids = {
        "quiet": "CHUM_OUTCOME_QUIET",
        "loud": "CHUM_OUTCOME_LOUD",
        "alternate": "CHUM_OUTCOME_ALTERNATE",
    }
    for dialogue_id, dialogue in enumerate(root["dialogues"]):
        lines.append(
            "static const chum_dialogue_choice "
            f"CHUM_GENERATED_DIALOGUE_{dialogue_id}_CHOICES[] = {{"
        )
        for choice in dialogue["choices"]:
            required_clue = (
                clue_index[choice["required_clue"]]
                if choice.get("required_clue") is not None else -1
            )
            required_key_item = (
                key_item_index[choice["required_key_item"]]
                if choice.get("required_key_item") is not None else -1
            )
            grant_key_item = (
                key_item_index[choice["grant_key_item"]]
                if choice.get("grant_key_item") is not None else -1
            )
            grant_clue = (
                clue_index[choice["grant_clue"]]
                if choice.get("grant_clue") is not None else -1
            )
            grant_contact = (
                contact_index[choice["grant_contact"]]
                if choice.get("grant_contact") is not None else -1
            )
            required_dialogue = (
                dialogue_index[choice["requires_dialogue"]]
                if choice.get("requires_dialogue") is not None else -1
            )
            required_runner = (
                recruitable_runner_index[choice["requires_runner"]]
                if choice.get("requires_runner") is not None else -1
            )
            required_mission = (
                mission_index[choice["requires_mission"]]
                if choice.get("requires_mission") is not None else -1
            )
            minimum_faction = (
                faction_index[choice["minimum_faction"]]
                if choice.get("minimum_faction") is not None else -1
            )
            faction_id = (
                faction_index[choice["faction"]]
                if choice.get("faction") is not None else -1
            )
            contact_id = (
                contact_index[choice["contact"]]
                if choice.get("contact") is not None else -1
            )
            lines.append(
                f"    {{{c_string(choice['label'])}, "
                f"{c_string(choice['result'])}, "
                f"{skill_ids[choice.get('skill')]}, "
                f"{choice.get('difficulty', 0)}, "
                f"{choice.get('credit_delta', 0)}, {required_clue}, "
                f"{required_key_item}, "
                f"{'true' if choice.get('consume_key_item', False) else 'false'}, "
                f"{grant_key_item}, {grant_clue}, {grant_contact}, "
                f"{required_dialogue}, {choice.get('requires_choice', -1)}, "
                f"{attribute_ids[choice.get('attribute')]}, "
                f"{choice.get('attribute_difficulty', 0)}, "
                f"{required_runner}, "
                f"{runner_requirement_ids[choice.get('runner_state')]}, "
                f"{required_mission}, "
                f"{mission_requirement_ids[choice.get('mission_outcome')]}, "
                f"{route_requirement_ids[choice.get('requires_route')]}, "
                f"{minimum_faction}, "
                f"{choice.get('minimum_faction_reputation', 0)}, "
                f"{'true' if choice.get('requires_optional_objective', False) else 'false'}, "
                f"{'true' if choice.get('requires_alarm_history', False) else 'false'}, "
                f"{'true' if choice.get('hide_when_unavailable', False) else 'false'}, "
                f"{faction_id}, {choice.get('faction_reputation', 0)}, "
                f"{contact_id}, {choice.get('contact_reputation', 0)}, "
                f"{choice.get('loyalty_crew', -1)}, "
                f"{choice.get('loyalty_delta', 0)}, "
                f"{outcome_ids[choice['outcome']]}, "
                f"{'true' if choice['starts_contract'] else 'false'}}},"
            )
        lines.extend(["};", ""])
    lines.append("static const chum_dialogue CHUM_GENERATED_DIALOGUES[CHUM_DIALOGUE_COUNT] = {")
    for dialogue_id, dialogue in enumerate(root["dialogues"]):
        lines.append(
            f"    {{{c_string(dialogue['id'])}, "
            f"{c_string(dialogue['speaker'])}, "
            f"{c_string(dialogue['prompt'])}, "
            f"{dialogue['area']}, "
            f"CHUM_GENERATED_DIALOGUE_{dialogue_id}_CHOICES, "
            f"{len(dialogue['choices'])}u}},"
        )
    lines.extend(["};", ""])
    for index, interlude in enumerate(root["interludes"]):
        lines.append(
            f"static const chum_cinematic_caption CHUM_GENERATED_INTERLUDE_{index}_PAGES[] = {{"
        )
        for page in interlude["pages"]:
            encoded_lines = ", ".join(c_string(line) for line in page["lines"])
            lines.append(
                f"    {{{c_string(page['speaker'])}, {{{encoded_lines}}}, {len(page['lines'])}u}},"
            )
        lines.extend(["};", ""])
    lines.append(
        "static const chum_interlude CHUM_GENERATED_INTERLUDES[CHUM_INTERLUDE_COUNT] = {"
    )
    for index, interlude in enumerate(root["interludes"]):
        lines.append(
            f"    {{{c_string(interlude['id'])}, {c_string(interlude['title'])}, "
            f"{interlude['trigger_after_mission']}, {interlude['next_cinematic']}, "
            f"CHUM_GENERATED_INTERLUDE_{index}_PAGES, {len(interlude['pages'])}u}},"
        )
    lines.extend(["};", ""])
    lines.append("static const chum_item CHUM_GENERATED_ITEMS[CHUM_ITEM_COUNT] = {")
    for item in root["items"]:
        lines.append(
            f"    {{{c_string(item['id'])}, {c_string(item['name'])}, "
            f"{item['power']}, {item['price']}}},"
        )
    lines.extend(["};", ""])
    lines.append("static const chum_ammo CHUM_GENERATED_AMMO[CHUM_AMMO_COUNT] = {")
    for ammo in root["ammunition"]:
        lines.append(
            f"    {{{c_string(ammo['id'])}, {c_string(ammo['name'])}, "
            f"{ammo['price']}, {ammo['bundle']}}},"
        )
    lines.extend(["};", ""])
    slot_ids = {"weapon": "CHUM_SLOT_WEAPON", "armor": "CHUM_SLOT_ARMOR", "cyberware": "CHUM_SLOT_CYBERWARE"}
    weapon_role_ids = {
        "none": "CHUM_WEAPON_NONE",
        "melee": "CHUM_WEAPON_MELEE",
        "sidearm": "CHUM_WEAPON_SIDEARM",
        "automatic": "CHUM_WEAPON_AUTOMATIC",
        "long-range": "CHUM_WEAPON_LONG_RANGE",
        "area": "CHUM_WEAPON_AREA",
        "nonlethal": "CHUM_WEAPON_NONLETHAL",
    }
    cyberware_effect_ids = {
        "none": "CHUM_CYBERWARE_NONE",
        "reflex": "CHUM_CYBERWARE_REFLEX",
        "matrix": "CHUM_CYBERWARE_MATRIX",
        "control": "CHUM_CYBERWARE_CONTROL",
        "armor": "CHUM_CYBERWARE_ARMOR",
        "resilience": "CHUM_CYBERWARE_RESILIENCE",
        "sensor": "CHUM_CYBERWARE_SENSOR",
    }
    ammo_index = {
        ammo["id"]: index
        for index, ammo in enumerate(root["ammunition"])
    }
    lines.append("static const chum_equipment CHUM_GENERATED_EQUIPMENT[CHUM_EQUIPMENT_COUNT] = {")
    for item in root["equipment"]:
        linked_ammo = (
            ammo_index[item["ammo"]] if item["slot"] == "weapon" else -1
        )
        lines.append(
            f"    {{{c_string(item['id'])}, {c_string(item['name'])}, "
            f"{slot_ids[item['slot']]}, "
            f"{weapon_role_ids[item['weapon_role']]}, "
            f"{item['power']}, {item['range']}, "
            f"{item['optimal_range']}, {item['action_cost']}, {item['price']}, "
            f"{item['accuracy']}, {item['magazine']}, {item['noise']}, "
            f"{linked_ammo}, {item['carry_bonus']}, "
            f"{item['stealth_modifier']}, {item['capacity_cost']}, "
            f"{cyberware_effect_ids[item['cyberware_effect']]}}},"
        )
    lines.extend(["};", ""])
    spell_role_ids = {
        "offensive": "CHUM_SPELL_OFFENSIVE",
        "defensive": "CHUM_SPELL_DEFENSIVE",
        "healing": "CHUM_SPELL_HEALING",
        "detection": "CHUM_SPELL_DETECTION",
        "concealment": "CHUM_SPELL_CONCEALMENT",
        "manipulation": "CHUM_SPELL_MANIPULATION",
    }
    lines.append(
        "static const chum_spell CHUM_GENERATED_SPELLS[CHUM_SPELL_COUNT] = {"
    )
    for spell in root["spells"]:
        sustained = "true" if spell["sustained"] else "false"
        lines.append(
            f"    {{{c_string(spell['id'])}, {c_string(spell['name'])}, "
            f"{spell_role_ids[spell['role']]}, {spell['potency']}, "
            f"{spell['drain']}, {spell['range']}, {sustained}, "
            f"{spell['price']}}},"
        )
    lines.extend(["};", ""])
    lines.append(
        "static const chum_cyberdeck "
        "CHUM_GENERATED_CYBERDECKS[CHUM_CYBERDECK_COUNT] = {"
    )
    for deck in root["cyberdecks"]:
        lines.append(
            f"    {{{c_string(deck['id'])}, {c_string(deck['name'])}, "
            f"{deck['tier']}, {deck['processing']}, {deck['attack']}, "
            f"{deck['memory']}, {deck['storage']}, {deck['load_speed']}, "
            f"{deck['max_condition']}, {deck['upgrade_slots']}, "
            f"{deck['price']}}},"
        )
    lines.extend(["};", ""])
    program_role_ids = {
        "attack": "CHUM_PROGRAM_ATTACK",
        "defense": "CHUM_PROGRAM_DEFENSE",
        "masking": "CHUM_PROGRAM_MASKING",
        "sensing": "CHUM_PROGRAM_SENSING",
        "utility": "CHUM_PROGRAM_UTILITY",
    }
    program_effect_ids = {
        "spoof": "CHUM_EFFECT_SPOOF",
        "sleaze": "CHUM_EFFECT_SLEAZE",
        "spike": "CHUM_EFFECT_SPIKE",
        "shred": "CHUM_EFFECT_SHRED",
        "aegis": "CHUM_EFFECT_AEGIS",
        "mirror": "CHUM_EFFECT_MIRROR",
        "hush": "CHUM_EFFECT_HUSH",
        "probe": "CHUM_EFFECT_PROBE",
        "atlas": "CHUM_EFFECT_ATLAS",
        "siphon": "CHUM_EFFECT_SIPHON",
        "forge": "CHUM_EFFECT_FORGE",
        "purge": "CHUM_EFFECT_PURGE",
    }
    lines.append(
        "static const chum_program_record "
        "CHUM_GENERATED_PROGRAMS[CHUM_PROGRAM_COUNT] = {"
    )
    for program in root["programs"]:
        lines.append(
            f"    {{{c_string(program['id'])}, "
            f"{c_string(program['name'])}, "
            f"{program_role_ids[program['role']]}, "
            f"{program_effect_ids[program['effect']]}, "
            f"{program['rating']}, {program['size']}, "
            f"{program['load_cost']}, {program['refresh_cost']}, "
            f"{program['minimum_tier']}, {program['price']}}},"
        )
    lines.extend(["};", ""])
    matrix_file_index = {
        record["id"]: index
        for index, record in enumerate(root["matrix_files"])
    }
    lines.append(
        "static const chum_matrix_file "
        "CHUM_GENERATED_MATRIX_FILES[CHUM_MATRIX_FILE_COUNT] = {"
    )
    for record in root["matrix_files"]:
        lines.append(
            f"    {{{c_string(record['id'])}, {c_string(record['name'])}, "
            f"{record['size']}, {record['value']}, "
            f"{str(record['mission_bound']).lower()}}},"
        )
    lines.extend(["};", ""])
    ice_family_ids = {
        "probe": "CHUM_ICE_PROBE",
        "blocker": "CHUM_ICE_BLOCKER",
        "attack": "CHUM_ICE_ATTACK",
        "suppressor": "CHUM_ICE_SUPPRESSOR",
        "black": "CHUM_ICE_BLACK",
    }
    lines.append(
        "static const chum_matrix_ice "
        "CHUM_GENERATED_MATRIX_ICE[CHUM_MATRIX_ICE_COUNT] = {"
    )
    for record in root["matrix_ice"]:
        lines.append(
            f"    {{{c_string(record['id'])}, {c_string(record['name'])}, "
            f"{ice_family_ids[record['family']]}, {record['integrity']}, "
            f"{record['trace']}, {record['deck_damage']}, "
            f"{record['stun_damage']}, {record['persona_damage']}, "
            f"{str(record['blocking']).lower()}}},"
        )
    lines.extend(["};", ""])
    objective_kind_ids = {
        "retrieve": "CHUM_MATRIX_RETRIEVE",
        "upload": "CHUM_MATRIX_UPLOAD",
        "alter": "CHUM_MATRIX_ALTER",
        "unlock": "CHUM_MATRIX_UNLOCK",
        "operate": "CHUM_MATRIX_OPERATE",
        "disable": "CHUM_MATRIX_DISABLE",
        "map": "CHUM_MATRIX_MAP",
        "evade": "CHUM_MATRIX_EVADE",
    }
    matrix_objective_index = {
        record["id"]: index
        for index, record in enumerate(root["matrix_objectives"])
    }
    lines.append(
        "static const chum_matrix_objective "
        "CHUM_GENERATED_MATRIX_OBJECTIVES[CHUM_MATRIX_OBJECTIVE_COUNT] = {"
    )
    for record in root["matrix_objectives"]:
        linked_file = (
            matrix_file_index[record["file"]]
            if record["file"] is not None else -1
        )
        lines.append(
            f"    {{{c_string(record['id'])}, {c_string(record['name'])}, "
            f"{objective_kind_ids[record['kind']]}, "
            f"{program_effect_ids[record['required_effect']]}, "
            f"{linked_file}, {str(record['quiet']).lower()}}},"
        )
    lines.extend(["};", ""])
    alert_ids = {
        "unaware": "CHUM_ALERT_UNAWARE",
        "suspicious": "CHUM_ALERT_SUSPICIOUS",
        "alarmed": "CHUM_ALERT_ALARMED",
        "lockdown": "CHUM_ALERT_LOCKDOWN",
    }
    lines.append(
        "static const chum_matrix_system "
        "CHUM_GENERATED_MATRIX_SYSTEMS[CHUM_MATRIX_SYSTEM_COUNT] = {"
    )
    for system in root["matrix_systems"]:
        rows = ", ".join(c_string(row) for row in system["rows"])
        lines.append(
            f"    {{{c_string(system['id'])}, {c_string(system['name'])}, "
            f"{faction_index[system['owner']]}, {system['tier']}, "
            f"{matrix_objective_index[system['objective']]}, "
            f"{alert_ids[system['alert']]}, {{{{{rows}}}}}}},"
        )
    lines.extend(["};", ""])
    equipment_index = {
        item["id"]: index
        for index, item in enumerate(root["equipment"])
    }
    item_index = {
        item["id"]: index
        for index, item in enumerate(root["items"])
    }
    vendor_policy_ids = {
        "general": "CHUM_VENDOR_GENERAL",
        "weapons": "CHUM_VENDOR_WEAPONS",
        "technical": "CHUM_VENDOR_TECHNICAL",
        "magical": "CHUM_VENDOR_MAGICAL",
        "restricted": "CHUM_VENDOR_RESTRICTED",
    }
    lines.append(
        "static const chum_vendor CHUM_GENERATED_VENDORS[CHUM_VENDOR_COUNT] = {"
    )
    for vendor in root["vendors"]:
        item_mask = sum(1 << item_index[value] for value in vendor["items"])
        ammo_mask = sum(1 << ammo_index[value] for value in vendor["ammunition"])
        equipment_mask = sum(
            1 << equipment_index[value] for value in vendor["equipment"]
        )
        required_contact = (
            contact_index[vendor["required_contact"]]
            if vendor["required_contact"] is not None else -1
        )
        lines.append(
            f"    {{{c_string(vendor['id'])}, {c_string(vendor['name'])}, "
            f"{vendor_policy_ids[vendor['policy']]}, {vendor['area']}, "
            f"{vendor['unlock_stage']}, {faction_index[vendor['faction']]}, "
            f"{required_contact}, {vendor['minimum_faction_reputation']}, "
            f"{vendor['minimum_global_reputation']}, {vendor['markup']}, "
            f"{vendor['fulfillment_hours']}, "
            f"{vendor['faction_favor_cost']}, "
            f"{vendor['open_hour']}, {vendor['close_hour']}, "
            f"UINT32_C(0x{item_mask:08x}), UINT32_C(0x{ammo_mask:08x}), "
            f"UINT64_C(0x{equipment_mask:016x})}},"
        )
    lines.extend(["};", ""])
    lines.append(
        "static const chum_starter_archetype "
        "CHUM_GENERATED_STARTER_ARCHETYPES[CHUM_STARTER_ARCHETYPE_COUNT] = {"
    )
    for archetype in root["starter_archetypes"]:
        attributes = ", ".join(str(value) for value in archetype["attributes"])
        skills = ", ".join(str(value) for value in archetype["skills"])
        lines.append(
            f"    {{{c_string(archetype['id'])}, "
            f"{c_string(archetype['name'])}, "
            f"{c_string(archetype['specialty'])}, "
            f"{c_string(archetype['summary'])}, "
            f"{{{attributes}}}, {{{skills}}}, "
            f"{equipment_index[archetype['weapon']]}, "
            f"{equipment_index[archetype['armor']]}, "
            f"{equipment_index[archetype['cyberware']]}, "
            f"{runner_ai_profile_index[archetype['ai_profile']]}}},"
        )
    lines.extend(["};", ""])
    ai_ids = {
        "assault": "CHUM_AI_ASSAULT",
        "ranged": "CHUM_AI_RANGED",
        "cover": "CHUM_AI_COVER",
        "hunter": "CHUM_AI_HUNTER",
        "sentry": "CHUM_AI_SENTRY",
        "support": "CHUM_AI_SUPPORT",
        "breacher": "CHUM_AI_BREACHER",
        "suppressor": "CHUM_AI_SUPPRESSOR",
        "controller": "CHUM_AI_CONTROLLER",
        "saboteur": "CHUM_AI_SABOTEUR",
        "adept": "CHUM_AI_ADEPT",
        "matrix-linked": "CHUM_AI_MATRIX_LINKED",
    }
    enemy_kind_ids = {
        "human": "CHUM_ENEMY_HUMAN",
        "security": "CHUM_ENEMY_SECURITY",
        "creature": "CHUM_ENEMY_CREATURE",
        "drone": "CHUM_ENEMY_DRONE",
        "magic": "CHUM_ENEMY_MAGIC",
        "matrix-linked": "CHUM_ENEMY_MATRIX_LINKED",
    }
    enemy_tactic_ids = {
        "pressure": "CHUM_ENEMY_PRESSURE",
        "guard": "CHUM_ENEMY_GUARD",
        "opportunist": "CHUM_ENEMY_OPPORTUNIST",
    }
    lines.append("static const chum_enemy_archetype CHUM_GENERATED_ENEMIES[CHUM_ENEMY_ARCHETYPE_COUNT] = {")
    for enemy in root["enemies"]:
        lines.append(
            f"    {{{c_string(enemy['id'])}, {c_string(enemy['name'])}, "
            f"{enemy['hp']}, {enemy['armor']}, {enemy['damage']}, "
            f"{enemy['range']}, {enemy['preferred_range']}, "
            f"{enemy['perception']}, {enemy['morale']}, "
            f"{enemy['visual_row']}, {ai_ids[enemy['ai']]}, "
            f"{enemy_kind_ids[enemy['kind']]}, "
            f"{enemy_tactic_ids[enemy['tactic']]}}},"
        )
    lines.extend(["};", ""])
    lines.append("static const chum_battlefield CHUM_GENERATED_BATTLEFIELDS[CHUM_BATTLEFIELD_COUNT] = {")
    for rows in root["battlefields"]:
        encoded = ", ".join(c_string(row) for row in rows)
        lines.append(f"    {{{{{encoded}}}}},")
    lines.extend(["};", ""])
    encoded = ", ".join(c_string(row) for row in root["matrix"])
    lines.append(f"static const chum_matrix_map CHUM_GENERATED_MATRIX = {{{{{encoded}}}}};")
    lines.extend(["", "#endif", ""])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    try:
        root = validate(json.loads(args.source.read_text(encoding="utf-8")))
        generated = emit(root)
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"content error: {error}", file=sys.stderr)
        return 1
    if args.output is None:
        print(
            "PASS game-content schema=1 "
            f"areas={len(root['areas'])} missions={len(root['missions'])} "
            f"runners={len(root['recruitable_runners'])} "
            f"archetypes={len(root['starter_archetypes'])} "
            f"spells={len(root['spells'])}"
        )
        return 0
    if args.check:
        try:
            current = args.output.read_text(encoding="utf-8")
        except OSError as error:
            print(f"content error: {error}", file=sys.stderr)
            return 1
        if current != generated:
            print(f"content error: stale generated header: {args.output}", file=sys.stderr)
            return 1
        print(f"PASS generated-content fresh={args.output}")
        return 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temporary = args.output.with_suffix(args.output.suffix + ".tmp")
    temporary.write_text(generated, encoding="utf-8")
    temporary.replace(args.output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
