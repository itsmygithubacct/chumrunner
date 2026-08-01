#!/usr/bin/env python3
"""Audit authored scene-context dialogue gates and their release replay."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys
import tarfile
import tempfile
from typing import Any


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "condition_schema",
    "authored_coverage",
    "callback_contract",
    "presentation_contract",
    "persistence_contract",
    "native_test",
    "release_support",
}
CONTEXT_FIELDS = (
    "attribute",
    "attribute_difficulty",
    "requires_runner",
    "runner_state",
    "requires_mission",
    "mission_outcome",
    "requires_route",
    "minimum_faction",
    "minimum_faction_reputation",
    "requires_optional_objective",
    "requires_alarm_history",
    "hide_when_unavailable",
)
PAIRED_FIELDS = (
    ("attribute", "attribute_difficulty"),
    ("requires_runner", "runner_state"),
    ("requires_mission", "mission_outcome"),
    ("minimum_faction", "minimum_faction_reputation"),
)
ENUM_VALUES = {
    "attribute": ["power", "grit", "reflex", "logic", "will", "presence"],
    "runner_state": ["active", "surviving"],
    "mission_outcome": ["completed", "matrix"],
    "requires_route": [
        "quiet", "loud", "technical", "magical", "matrix", "escaped",
    ],
}
CONDITION_SCHEMA = {
    "fields": list(CONTEXT_FIELDS),
    "paired_fields": [list(pair) for pair in PAIRED_FIELDS],
    "enum_values": ENUM_VALUES,
    "numeric_ranges": {
        "attribute_difficulty": [1, 8],
        "minimum_faction_reputation": [-10, 10],
    },
    "boolean_fields": [
        "requires_optional_objective",
        "requires_alarm_history",
        "hide_when_unavailable",
    ],
    "identifier_sources": {
        "requires_runner": "recruitable_runners.id",
        "requires_mission": "missions.id",
        "minimum_faction": "factions.id",
    },
}
AUTHORED_CATEGORIES = {
    "attribute": ["cipher-release-graph::REDACT PROOF"],
    "runner-presence": ["patch-swarm-plan::BUILD MANUAL CONTROL"],
    "runner-survival": ["voss-core-settlement::REBUILD OPT-IN"],
    "mission-completed": ["static-passenger-loop::PRIVATE EXTRACTION"],
    "matrix-outcome": ["cipher-release-graph::REDACT PROOF"],
    "route-history": [
        "choir-nine-locks::CALL IN THE CHOIR",
        "patch-swarm-plan::BUILD MANUAL CONTROL",
    ],
    "faction": ["choir-nine-locks::CALL IN THE CHOIR"],
    "optional-objective-history": [
        "static-passenger-loop::PRIVATE EXTRACTION",
    ],
    "alarm-history": ["choir-nine-locks::ACCEPT KESTREL ACCESS"],
    "hidden-choice": [
        "static-passenger-loop::RESTORE SELECTIVELY",
        "static-passenger-loop::PRIVATE EXTRACTION",
    ],
    "compound-requirements": [
        "choir-nine-locks::CALL IN THE CHOIR",
        "choir-nine-locks::ACCEPT KESTREL ACCESS",
        "cipher-release-graph::REDACT PROOF",
        "patch-swarm-plan::BUILD MANUAL CONTROL",
        "static-passenger-loop::RESTORE SELECTIVELY",
        "static-passenger-loop::PRIVATE EXTRACTION",
        "voss-core-settlement::REBUILD OPT-IN",
    ],
}
ROUTES = [
    {
        "dialogue": "choir-nine-locks",
        "choice": "CALL IN THE CHOIR",
        "conditions": {
            "requires_route": "quiet",
            "minimum_faction": "signal-union",
            "minimum_faction_reputation": 2,
        },
        "compound_with": ["route-history", "faction"],
    },
    {
        "dialogue": "choir-nine-locks",
        "choice": "ACCEPT KESTREL ACCESS",
        "conditions": {"requires_alarm_history": True},
        "compound_with": ["clue", "key-item", "alarm-history"],
    },
    {
        "dialogue": "cipher-release-graph",
        "choice": "REDACT PROOF",
        "conditions": {
            "attribute": "logic",
            "attribute_difficulty": 7,
            "requires_mission": "choir-of-locks",
            "mission_outcome": "matrix",
        },
        "compound_with": [
            "skill", "attribute", "credits", "clue", "key-item",
            "mission-matrix",
        ],
    },
    {
        "dialogue": "patch-swarm-plan",
        "choice": "BUILD MANUAL CONTROL",
        "conditions": {
            "requires_runner": "patch-recruit",
            "runner_state": "active",
            "requires_route": "technical",
        },
        "compound_with": [
            "skill", "credits", "clue", "prior-choice",
            "runner-active", "route-history",
        ],
    },
    {
        "dialogue": "static-passenger-loop",
        "choice": "RESTORE SELECTIVELY",
        "conditions": {"hide_when_unavailable": True},
        "compound_with": ["skill", "clue", "prior-choice"],
    },
    {
        "dialogue": "static-passenger-loop",
        "choice": "PRIVATE EXTRACTION",
        "conditions": {
            "requires_mission": "ghost-carriage",
            "mission_outcome": "completed",
            "requires_optional_objective": True,
            "hide_when_unavailable": True,
        },
        "compound_with": ["mission-completed", "optional-objective"],
    },
    {
        "dialogue": "voss-core-settlement",
        "choice": "REBUILD OPT-IN",
        "conditions": {
            "requires_runner": "cipher-recruit",
            "runner_state": "surviving",
        },
        "compound_with": [
            "skill", "clue", "key-item", "runner-surviving",
        ],
    },
]
CALLBACK_CATEGORIES = {
    "prior-choice": [
        "darrow-senn::LEVERAGE SENN",
        "patch-swarm-plan::BUILD MANUAL CONTROL",
        "static-passenger-loop::RESTORE SELECTIVELY",
    ],
    "runner-active": ["patch-swarm-plan::BUILD MANUAL CONTROL"],
    "runner-surviving": ["voss-core-settlement::REBUILD OPT-IN"],
    "mission-completed": ["static-passenger-loop::PRIVATE EXTRACTION"],
    "mission-matrix": ["cipher-release-graph::REDACT PROOF"],
    "route-history": [
        "choir-nine-locks::CALL IN THE CHOIR",
        "patch-swarm-plan::BUILD MANUAL CONTROL",
    ],
    "optional-objective": ["static-passenger-loop::PRIVATE EXTRACTION"],
    "alarm-history": ["choir-nine-locks::ACCEPT KESTREL ACCESS"],
}
PRESENTATION = {
    "compound_operator": "all",
    "compound_summary": "reports-every-requirement",
    "hidden_choices": "omit-and-renumber",
    "unavailable_selection": "transactional",
}
PERSISTENCE = {
    "save_version": 17,
    "new_persistent_fields": 0,
    "storage": "consequence_flags",
    "legacy_matrix_migration": "unambiguous-mission-mask-markers",
    "matrix_bits": "12..23",
    "optional_objective_bit": "0x01000000",
    "alarm_history_bit": "0x02000000",
    "route_bits": {
        "quiet": "0x04000000",
        "loud": "0x08000000",
        "technical": "0x10000000",
        "magical": "0x20000000",
        "matrix": "mission-matrix-bits",
        "escaped": "0x40000000",
    },
}
NATIVE = {
    "function": "game_dialogue_selftest",
    "command": "--dialogue-test",
    "make_target": "test-story-context",
    "conditions": 13,
    "callbacks": 8,
    "compound": "reported",
    "hidden": "transactional",
    "save_version": 17,
    "process_replays": 2,
}
SUPPORT_PATHS = [
    "docs/story-context-dialogue.md",
    "packaging/story-context-policy.json",
]
EXPECTED_OUTPUT = (
    "PASS dialogue story-routes=12 finale-routes=4 conditions=13 "
    "callbacks=8 compound=reported hidden=transactional save=v17\n"
)
FEATURE_ORDER = (
    "skill",
    "attribute",
    "credits",
    "clue",
    "key-item",
    "prior-choice",
    "runner-active",
    "runner-surviving",
    "mission-completed",
    "mission-matrix",
    "route-history",
    "faction",
    "optional-objective",
    "alarm-history",
)


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    actual = set(value)
    if actual != keys:
        fail(
            f"{label} keys differ: missing={sorted(keys - actual)} "
            f"extra={sorted(actual - keys)}"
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
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing}")


def identifier_catalog(content: dict[str, Any], name: str) -> set[str]:
    records = content.get(name)
    if not isinstance(records, list):
        fail(f"campaign {name} catalog is missing")
    result: set[str] = set()
    for index, record in enumerate(records):
        if not isinstance(record, dict):
            fail(f"campaign {name} record {index} must be an object")
        identifier = record.get("id")
        if not isinstance(identifier, str) or not identifier:
            fail(f"campaign {name} record {index} has no stable ID")
        if identifier in result:
            fail(f"campaign {name} IDs are not unique")
        result.add(identifier)
    return result


def route_reference(dialogue: object, choice: object) -> str:
    return f"{dialogue}::{choice}"


def requirement_features(choice: dict[str, Any]) -> list[str]:
    present: set[str] = set()
    if choice.get("skill") is not None:
        present.add("skill")
    if choice.get("attribute") is not None:
        present.add("attribute")
    credit_delta = choice.get("credit_delta", 0)
    if type(credit_delta) is int and credit_delta < 0:
        present.add("credits")
    if choice.get("required_clue") is not None:
        present.add("clue")
    if choice.get("required_key_item") is not None:
        present.add("key-item")
    if choice.get("requires_dialogue") is not None:
        present.add("prior-choice")
    if choice.get("runner_state") == "active":
        present.add("runner-active")
    if choice.get("runner_state") == "surviving":
        present.add("runner-surviving")
    if choice.get("mission_outcome") == "completed":
        present.add("mission-completed")
    if choice.get("mission_outcome") == "matrix":
        present.add("mission-matrix")
    if choice.get("requires_route") is not None:
        present.add("route-history")
    if choice.get("minimum_faction") is not None:
        present.add("faction")
    if choice.get("requires_optional_objective") is True:
        present.add("optional-objective")
    if choice.get("requires_alarm_history") is True:
        present.add("alarm-history")
    return [feature for feature in FEATURE_ORDER if feature in present]


def validate_context_choice(
    choice: dict[str, Any], *, runner_ids: set[str],
    mission_ids: set[str], faction_ids: set[str], label: str,
) -> dict[str, Any]:
    context_fragments = (
        "attribute", "runner", "mission", "route", "faction",
        "optional", "alarm", "unavailable", "minimum_", "requires_",
    )
    recognized_related = set(CONTEXT_FIELDS) | {
        "requires_dialogue", "requires_choice", "faction",
        "faction_reputation",
    }
    unknown = sorted(
        key for key in choice
        if key not in recognized_related
        and any(fragment in key for fragment in context_fragments)
    )
    if unknown:
        fail(f"{label} has unknown story-context fields: {unknown}")
    for left, right in PAIRED_FIELDS:
        if (left in choice) != (right in choice):
            fail(f"{label} has unpaired story-context fields: {left}/{right}")
    for field, allowed in ENUM_VALUES.items():
        if field in choice and choice[field] not in allowed:
            fail(f"{label} has invalid {field}: {choice[field]!r}")
    for field, (minimum, maximum) in CONDITION_SCHEMA[
        "numeric_ranges"
    ].items():
        if field in choice and (
            type(choice[field]) is not int
            or choice[field] < minimum
            or choice[field] > maximum
        ):
            fail(f"{label} has invalid {field}: {choice[field]!r}")
    for field in CONDITION_SCHEMA["boolean_fields"]:
        if field in choice and choice[field] is not True:
            fail(f"{label} {field} must be true when authored")
    references = (
        ("requires_runner", runner_ids),
        ("requires_mission", mission_ids),
        ("minimum_faction", faction_ids),
    )
    for field, identifiers in references:
        if field in choice and (
            not isinstance(choice[field], str)
            or choice[field] not in identifiers
        ):
            fail(f"{label} references unknown {field}: {choice[field]!r}")
    conditions = {
        field: choice[field] for field in CONTEXT_FIELDS if field in choice
    }
    if conditions and not requirement_features(choice):
        fail(f"{label} declares context without a requirement")
    if choice.get("hide_when_unavailable") is True and len(
        requirement_features(choice)
    ) == 0:
        fail(f"{label} hides a choice without a gate")
    return conditions


def normalized_categories(
    categories: dict[str, list[str]], expected_keys: set[str], label: str
) -> dict[str, list[str]]:
    if not isinstance(categories, dict):
        fail(f"{label} categories must be an object")
    if set(categories) != expected_keys:
        fail(f"{label} category set differs")
    normalized: dict[str, list[str]] = {}
    for name, routes in categories.items():
        if not isinstance(routes, list) or not routes or not all(
            isinstance(route, str) and route for route in routes
        ):
            fail(f"{label} category {name} must name authored routes")
        if len(routes) != len(set(routes)):
            fail(f"{label} category {name} repeats a route")
        normalized[name] = sorted(routes)
    return normalized


def validate_campaign(
    content: object,
) -> tuple[list[dict[str, Any]], dict[str, list[str]], dict[str, list[str]]]:
    if not isinstance(content, dict):
        fail("campaign content must be an object")
    runner_ids = identifier_catalog(content, "recruitable_runners")
    mission_ids = identifier_catalog(content, "missions")
    faction_ids = identifier_catalog(content, "factions")
    dialogues = content.get("dialogues")
    if not isinstance(dialogues, list):
        fail("campaign dialogue catalog is missing")
    seen_dialogues: set[str] = set()
    routes: list[dict[str, Any]] = []
    categories = {name: [] for name in AUTHORED_CATEGORIES}
    callbacks = {name: [] for name in CALLBACK_CATEGORIES}
    for dialogue_index, dialogue in enumerate(dialogues):
        if not isinstance(dialogue, dict):
            fail(f"dialogue {dialogue_index} must be an object")
        dialogue_id = dialogue.get("id")
        choices = dialogue.get("choices")
        if not isinstance(dialogue_id, str) or not dialogue_id:
            fail(f"dialogue {dialogue_index} has no stable ID")
        if dialogue_id in seen_dialogues:
            fail("dialogue IDs are not unique")
        seen_dialogues.add(dialogue_id)
        if not isinstance(choices, list) or not choices:
            fail(f"dialogue {dialogue_id} has no choices")
        choice_labels: set[str] = set()
        for choice_index, choice in enumerate(choices):
            if not isinstance(choice, dict):
                fail(f"dialogue {dialogue_id} choice {choice_index} is invalid")
            choice_label = choice.get("label")
            if not isinstance(choice_label, str) or not choice_label:
                fail(f"dialogue {dialogue_id} choice {choice_index} has no label")
            if choice_label in choice_labels:
                fail(f"dialogue {dialogue_id} choice labels are not unique")
            choice_labels.add(choice_label)
            label = route_reference(dialogue_id, choice_label)
            conditions = validate_context_choice(
                choice,
                runner_ids=runner_ids,
                mission_ids=mission_ids,
                faction_ids=faction_ids,
                label=label,
            )
            features = requirement_features(choice)
            if conditions:
                routes.append(
                    {
                        "dialogue": dialogue_id,
                        "choice": choice_label,
                        "conditions": conditions,
                        "compound_with": features,
                    }
                )
            authored_matches = {
                "attribute": "attribute" in choice,
                "runner-presence": choice.get("runner_state") == "active",
                "runner-survival": choice.get("runner_state") == "surviving",
                "mission-completed": choice.get("mission_outcome") == "completed",
                "matrix-outcome": choice.get("mission_outcome") == "matrix",
                "route-history": "requires_route" in choice,
                "faction": "minimum_faction" in choice,
                "optional-objective-history": (
                    choice.get("requires_optional_objective") is True
                ),
                "alarm-history": choice.get("requires_alarm_history") is True,
                "hidden-choice": choice.get("hide_when_unavailable") is True,
                "compound-requirements": len(features) >= 2 and bool(conditions),
            }
            for category, matched in authored_matches.items():
                if matched:
                    categories[category].append(label)
            callback_matches = {
                "prior-choice": choice.get("requires_dialogue") is not None,
                "runner-active": choice.get("runner_state") == "active",
                "runner-surviving": choice.get("runner_state") == "surviving",
                "mission-completed": choice.get("mission_outcome") == "completed",
                "mission-matrix": choice.get("mission_outcome") == "matrix",
                "route-history": "requires_route" in choice,
                "optional-objective": (
                    choice.get("requires_optional_objective") is True
                ),
                "alarm-history": choice.get("requires_alarm_history") is True,
            }
            for category, matched in callback_matches.items():
                if matched:
                    callbacks[category].append(label)
    return routes, categories, callbacks


def route_map(routes: object, label: str) -> dict[str, dict[str, Any]]:
    if not isinstance(routes, list):
        fail(f"{label} must be a list")
    result: dict[str, dict[str, Any]] = {}
    route_keys = {"dialogue", "choice", "conditions", "compound_with"}
    for index, route in enumerate(routes):
        item = exact_object(route, route_keys, f"{label} route {index}")
        if not isinstance(item["dialogue"], str) or not isinstance(
            item["choice"], str
        ):
            fail(f"{label} route {index} identity is invalid")
        reference = route_reference(item["dialogue"], item["choice"])
        if reference in result:
            fail(f"{label} repeats route {reference}")
        if not isinstance(item["conditions"], dict) or set(
            item["conditions"]
        ) - set(CONTEXT_FIELDS):
            fail(f"{label} route {reference} conditions are invalid")
        compound = item["compound_with"]
        if not isinstance(compound, list) or not all(
            feature in FEATURE_ORDER for feature in compound
        ) or len(compound) != len(set(compound)):
            fail(f"{label} route {reference} compound list is invalid")
        result[reference] = item
    return result


def validate(
    policy: object,
    *,
    content: object,
    header: str,
    game_source: str,
    contract_source: str,
    render_source: str,
    main_source: str,
    compiler_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "story-context policy")
    if root["schema_version"] != 1:
        fail("schema version must be 1")
    if root["requirement_id"] != "CR-DIALOG-006":
        fail("requirement id must be CR-DIALOG-006")
    if root["condition_schema"] != CONDITION_SCHEMA:
        fail("condition schema differs")
    authored = exact_object(
        root["authored_coverage"], {"categories", "routes"},
        "authored coverage",
    )
    expected_authored = normalized_categories(
        AUTHORED_CATEGORIES, set(AUTHORED_CATEGORIES), "expected authored",
    )
    policy_authored = normalized_categories(
        authored["categories"], set(AUTHORED_CATEGORIES), "authored coverage",
    )
    if policy_authored != expected_authored:
        fail("authored coverage categories differ")
    expected_routes = route_map(ROUTES, "expected authored routes")
    policy_routes = route_map(authored["routes"], "authored routes")
    if policy_routes != expected_routes:
        fail("authored route policy differs")
    callback = exact_object(
        root["callback_contract"], {"categories"}, "callback contract",
    )
    expected_callbacks = normalized_categories(
        CALLBACK_CATEGORIES, set(CALLBACK_CATEGORIES), "expected callbacks",
    )
    policy_callbacks = normalized_categories(
        callback["categories"], set(CALLBACK_CATEGORIES), "callback contract",
    )
    if policy_callbacks != expected_callbacks:
        fail("callback categories differ")
    if root["presentation_contract"] != PRESENTATION:
        fail("presentation contract differs")
    if root["persistence_contract"] != PERSISTENCE:
        fail("persistence contract differs")
    if root["native_test"] != NATIVE:
        fail("native-test contract differs")
    if root["release_support"] != SUPPORT_PATHS:
        fail("release-support contract differs")

    actual_routes, actual_categories, actual_callbacks = validate_campaign(
        content
    )
    actual_route_map = route_map(actual_routes, "campaign story-context routes")
    if actual_route_map != expected_routes:
        fail("campaign story-context route inventory differs")
    if normalized_categories(
        actual_categories, set(AUTHORED_CATEGORIES), "campaign authored coverage",
    ) != expected_authored:
        fail("campaign authored coverage categories differ")
    if normalized_categories(
        actual_callbacks, set(CALLBACK_CATEGORIES), "campaign callbacks",
    ) != expected_callbacks:
        fail("campaign callback categories differ")

    choice_struct = function_body(header, "typedef struct chum_dialogue_choice {")
    require_tokens(
        choice_struct,
        (
            "int attribute;", "int attribute_difficulty;",
            "int required_runner;", "runner_requirement;",
            "int required_mission;", "mission_requirement;",
            "route_requirement;", "int minimum_faction;",
            "int minimum_faction_reputation;",
            "bool requires_optional_objective;",
            "bool requires_alarm_history;", "bool hide_when_unavailable;",
        ),
        "compiled story-context choice schema",
    )
    require_tokens(
        header,
        (
            "CHUM_RUNNER_REQUIRE_ACTIVE", "CHUM_RUNNER_REQUIRE_SURVIVING",
            "CHUM_MISSION_REQUIRE_COMPLETED", "CHUM_MISSION_REQUIRE_MATRIX",
            "CHUM_DIALOGUE_REQUIRE_ATTRIBUTE", "CHUM_DIALOGUE_REQUIRE_RUNNER",
            "CHUM_DIALOGUE_REQUIRE_MISSION", "CHUM_DIALOGUE_REQUIRE_ROUTE",
            "CHUM_DIALOGUE_REQUIRE_FACTION",
            "CHUM_DIALOGUE_REQUIRE_OPTIONAL_OBJECTIVE",
            "CHUM_DIALOGUE_REQUIRE_ALARM_HISTORY",
            "CHUM_CONSEQUENCE_MATRIX_SHIFT 12u",
            "CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE UINT32_C(0x01000000)",
            "CHUM_CONSEQUENCE_ALARM_HISTORY UINT32_C(0x02000000)",
            "CHUM_CONSEQUENCE_ROUTE_QUIET UINT32_C(0x04000000)",
            "CHUM_CONSEQUENCE_ROUTE_LOUD UINT32_C(0x08000000)",
            "CHUM_CONSEQUENCE_ROUTE_TECHNICAL UINT32_C(0x10000000)",
            "CHUM_CONSEQUENCE_ROUTE_MAGICAL UINT32_C(0x20000000)",
            "CHUM_CONSEQUENCE_ROUTE_ESCAPED UINT32_C(0x40000000)",
        ),
        "story-context public contract",
    )
    state_struct = function_body(header, "typedef struct game_state {")
    require_tokens(
        state_struct,
        ("uint32_t consequence_flags;", "uint32_t mission_flags;"),
        "version-17 context storage",
    )
    forbidden_state_fields = (
        "story_context", "route_history", "mission_matrix_history",
        "optional_objective_history", "alarm_history",
    )
    if any(field in state_struct for field in forbidden_state_fields):
        fail("story context added a persistent state field")
    requirements = function_body(
        game_source, "bool game_dialogue_choice_requirements("
    )
    require_tokens(
        requirements,
        (
            "choice->attribute", "choice->required_runner",
            "dialogue_runner_requirement_met(game, choice)",
            "choice->required_mission",
            "dialogue_mission_requirement_met(game, choice)",
            "choice->route_requirement",
            "dialogue_route_requirement_met(game, choice)",
            "choice->minimum_faction",
            "choice->requires_optional_objective",
            "choice->requires_alarm_history", "choice->required_dialogue",
            "dialogue_requirement_record(",
            "if (report) *report = result;",
        ),
        "story-context requirement evaluator",
    )
    runner_callback = function_body(
        game_source, "static bool dialogue_runner_requirement_met("
    )
    require_tokens(
        runner_callback,
        (
            "game_roster_member(game, choice->required_runner)",
            "choice->runner_requirement == CHUM_RUNNER_REQUIRE_SURVIVING",
            "member->runner_state != CHUM_RUNNER_LOST",
            "game->crew[slot].runner_state == CHUM_RUNNER_ACTIVE",
        ),
        "runner callback categories",
    )
    mission_callback = function_body(
        game_source, "static bool dialogue_mission_requirement_met("
    )
    require_tokens(
        mission_callback,
        (
            "choice->mission_requirement == CHUM_MISSION_REQUIRE_COMPLETED",
            "game->mission_stage <= choice->required_mission",
            "game->mission_flags", "CHUM_MISSION_REQUIRE_MATRIX",
            "CHUM_CONSEQUENCE_MATRIX_SHIFT", "game->consequence_flags",
        ),
        "mission callback categories",
    )
    if "game->mission_id + 8" in game_source:
        fail("legacy Matrix markers overlap mission completion history")
    legacy_matrix_migration = function_body(
        game_source, "static void migrate_legacy_matrix_history("
    )
    require_tokens(
        legacy_matrix_migration,
        (
            "legacy_shift >= CHUM_MISSION_COUNT",
            "game->mission_stage <= (int)legacy_shift",
            "game->mission_flags & legacy_bit",
            "CHUM_CONSEQUENCE_MATRIX_SHIFT",
        ),
        "legacy Matrix history migration",
    )
    route_callback = function_body(
        game_source, "static bool dialogue_route_requirement_met("
    )
    require_tokens(
        route_callback,
        (
            "choice->route_requirement == CHUM_ROUTE_REQUIRE_NONE",
            "choice->route_requirement == CHUM_ROUTE_REQUIRE_MATRIX",
            "dialogue_matrix_history_mask()",
            "dialogue_route_history_bit(choice->route_requirement)",
        ),
        "route-history callback category",
    )
    alert_recorder = function_body(
        game_source, "static void remember_facility_alert("
    )
    require_tokens(
        alert_recorder,
        ("CHUM_CONSEQUENCE_ALARM_HISTORY", "game->facility_alert"),
        "alarm-history recorder",
    )
    route_recorder = function_body(
        game_source, "static void remember_facility_route("
    )
    require_tokens(
        route_recorder,
        (
            "CHUM_CONSEQUENCE_ROUTE_QUIET",
            "CHUM_CONSEQUENCE_ROUTE_LOUD",
            "CHUM_CONSEQUENCE_ROUTE_TECHNICAL",
            "CHUM_CONSEQUENCE_ROUTE_MAGICAL",
            "CHUM_CONSEQUENCE_ROUTE_ESCAPED",
        ),
        "route-history recorder",
    )
    matrix_recorder = function_body(
        game_source, "static game_event matrix_complete_objective("
    )
    require_tokens(
        matrix_recorder,
        ("CHUM_CONSEQUENCE_MATRIX_SHIFT", "game->consequence_flags"),
        "mission-Matrix recorder",
    )
    require_tokens(
        contract_source,
        (
            "game_contract_optional_complete(contract)",
            "CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE",
        ),
        "optional-objective recorder",
    )
    require_tokens(
        game_source,
        (
            "write_u32(payload, &offset, game->consequence_flags);",
            "&restored.consequence_flags",
        ),
        "story-context save persistence",
    )
    summary = function_body(
        game_source, "bool game_dialogue_choice_requirement_summary("
    )
    require_tokens(
        summary,
        (
            "game_dialogue_choice_requirements(", "required_mask",
            "met_mask", "CHUM_DIALOGUE_REQUIRE_ATTRIBUTE",
            "CHUM_DIALOGUE_REQUIRE_RUNNER", "CHUM_DIALOGUE_REQUIRE_MISSION",
            "CHUM_DIALOGUE_REQUIRE_ROUTE", "CHUM_DIALOGUE_REQUIRE_FACTION",
            "CHUM_DIALOGUE_REQUIRE_OPTIONAL_OBJECTIVE",
            "CHUM_DIALOGUE_REQUIRE_ALARM_HISTORY",
        ),
        "compound requirement summary",
    )
    visible = function_body(
        game_source, "bool game_dialogue_choice_visible("
    )
    require_tokens(
        visible,
        ("choice->hide_when_unavailable", "game_dialogue_choice_available("),
        "hidden-choice evaluator",
    )
    choose_visible = function_body(
        game_source, "game_event game_dialogue_choose_visible("
    )
    require_tokens(
        choose_visible,
        ("dialogue_raw_choice_for_visible(", "game_dialogue_choose("),
        "visible-choice transaction",
    )
    visible_projection = function_body(
        game_source,
        "static int dialogue_raw_choice_for_visible(\n"
        "    const game_state *game, const chum_dialogue *dialogue,\n"
        "    int visible_choice_index)\n{",
    )
    require_tokens(
        visible_projection,
        ("game_dialogue_choice_visible(", "visible_choice_index"),
        "visible-choice projection",
    )
    require_tokens(
        render_source,
        (
            "game_dialogue_choice_visible(",
            "game_dialogue_choice_requirement_summary(",
            "CHUM_DIALOGUE_REQUIREMENT_SUMMARY_BYTES",
            'available ? "READY" : "MET"',
            "draw_dialogue_summary_wrapped(",
        ),
        "dialogue context presentation",
    )
    compiler_tokens = tuple(f'"{field}"' for field in CONTEXT_FIELDS) + (
        '"active"', '"surviving"', '"completed"', '"matrix"',
        '"quiet"', '"technical"',
    )
    require_tokens(compiler_source, compiler_tokens, "content compiler schema")
    replay = function_body(game_source, "bool game_dialogue_selftest(")
    require_tokens(
        replay,
        (
            "game_dialogue_choice_requirements(",
            "game_dialogue_choice_requirement_summary(",
            "game_dialogue_choice_visible(",
            "game_dialogue_choose_visible(",
            "exhaustive_summary",
            "required_count != 12",
            "CHUM_CONSEQUENCE_OPTIONAL_OBJECTIVE",
            "CHUM_CONSEQUENCE_ALARM_HISTORY",
            "unambiguous v17 Matrix history was not migrated",
            "ambiguous legacy mission bit invented Matrix history",
        ),
        "story-context native replay",
    )
    require_tokens(
        main_source,
        (
            "static int dialogue_test(void)",
            'strcmp(argv[1], "--dialogue-test")',
            '"callbacks=8 compound=reported hidden=transactional save=v17\\n"',
        ),
        "story-context replay CLI",
    )
    require_tokens(
        makefile,
        (
            "STORY_CONTEXT_POLICY := packaging/story-context-policy.json",
            "STORY_CONTEXT_CHECKER := tools/check_story_context_policy.py",
            "test-story-context: $(BIN)",
            "tests/test_story_context_policy.py",
            "story-context-policy:",
            "$(STORY_CONTEXT_POLICY) --project-root . \\\n"
            "\t\t--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)",
        ),
        "story-context build wiring",
    )
    if makefile.count("$(STORY_CONTEXT_CHECKER)") < 3:
        fail("story-context checker is not used by test, authoring, and package gates")
    if not any(
        line.startswith("test:") and "test-story-context" in line
        for line in makefile.splitlines()
    ):
        fail("normal test gate omits test-story-context")
    authoring_start = makefile.find("authoring-gate:")
    authoring_end = makefile.find("\n\n", authoring_start)
    if authoring_start < 0 or "story-context-policy" not in makefile[
        authoring_start:authoring_end
    ]:
        fail("authoring gate omits story-context-policy")
    require_tokens(
        document,
        (
            "# Scene-context dialogue contract", "CR-DIALOG-006",
            "`attribute`", "`requires_runner`", "`runner_state`",
            "`requires_mission`", "`mission_outcome`", "`requires_route`",
            "`minimum_faction`", "`requires_optional_objective`",
            "`requires_alarm_history`", "`hide_when_unavailable`",
            "AND", "consequence_flags", "legacy Matrix markers",
            "make test-story-context",
        ),
        "story-context guide",
    )
    require_tokens(
        readme,
        (
            "scene-context dialogue", "compound requirements",
            "hidden choices", "make test-story-context",
            "docs/story-context-dialogue.md",
        ),
        "README story-context summary",
    )
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if not isinstance(archive_paths, list) or any(
        path not in archive_paths for path in SUPPORT_PATHS
    ):
        fail("release provenance omits story-context support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "story-context release package",
    )
    expected_structural_conditions = {
        "skill", "credits", "clue", "key-item", "prior-choice",
        "attribute", "runner", "mission", "route-history", "faction",
        "optional-objective", "alarm-history", "hidden-choice",
    }
    structural_conditions: set[str] = set()
    for route in actual_routes:
        for feature in route["compound_with"]:
            if feature in {"runner-active", "runner-surviving"}:
                structural_conditions.add("runner")
            elif feature in {"mission-completed", "mission-matrix"}:
                structural_conditions.add("mission")
            else:
                structural_conditions.add(feature)
        if route["conditions"].get("hide_when_unavailable") is True:
            structural_conditions.add("hidden-choice")
    if structural_conditions != expected_structural_conditions:
        fail("campaign condition-kind coverage differs")
    return {
        "fields": len(CONTEXT_FIELDS),
        "routes": len(actual_routes),
        "categories": len(AUTHORED_CATEGORIES),
        "callbacks": len(CALLBACK_CATEGORIES),
        "conditions": len(structural_conditions),
        "compound": len(actual_categories["compound-requirements"]),
        "hidden": len(actual_categories["hidden-choice"]),
        "archive_support": len(SUPPORT_PATHS),
    }


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return (root / path).read_text(encoding="utf-8")

    def data(path: str) -> object:
        return json.loads(text(path))

    return {
        "content": data("content/campaign.json"),
        "header": text("src/game.h"),
        "game_source": text("src/game.c"),
        "contract_source": text("src/contracts.c"),
        "render_source": text("src/render.c"),
        "main_source": text("src/main.c"),
        "compiler_source": text("tools/compile_game_content.py"),
        "makefile": text("Makefile"),
        "readme": text("README.md"),
        "document": text("docs/story-context-dialogue.md"),
        "package_source": text("tools/package_release.py"),
        "provenance": data("packaging/release-provenance.json"),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"story-context binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"story-context-{environment_label}",
            "LOGNAME": f"story-context-{environment_label}",
            "HOSTNAME": f"story-context-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-story-context-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--dialogue-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "story-context replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("story-context replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("story-context replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("story-context process replays are not byte-identical")


def verify_archive(archive_path: Path) -> None:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        roots: set[str] = set()
        names: set[str] = set()
        for member in archive.getmembers():
            path = PurePosixPath(member.name)
            if path.is_absolute() or ".." in path.parts or len(path.parts) < 2:
                fail(f"unsafe archive member: {member.name}")
            roots.add(path.parts[0])
            names.add(member.name)
        if len(roots) != 1:
            fail("archive must have one release root")
        release_root = next(iter(roots))
        required = {
            f"{release_root}/chumrunner",
            *(f"{release_root}/{path}" for path in SUPPORT_PATHS),
        }
        if not required.issubset(names):
            fail("archive omits story-context runtime/support files")


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        fail(f"cannot read {label}: {error}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        counts = validate(
            load_json(args.policy, "story-context policy"),
            **load_inputs(root),
        )
        if args.binary is not None:
            verify_binary_replays(args.binary)
        if args.archive is not None:
            verify_archive(args.archive)
    except (
        OSError, ValueError, subprocess.SubprocessError, tarfile.TarError,
    ) as error:
        print(f"FAIL story-context-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS story-context-policy "
        + " ".join(
            f"{key.replace('_', '-')}={value}" for key, value in counts.items()
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
