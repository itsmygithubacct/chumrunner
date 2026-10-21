#!/usr/bin/env python3
"""Validate authored and generated story-goal lifecycle evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "catalog_contract",
    "lifecycle_contract",
    "authored_chains",
    "family_views",
    "persistence_contract",
    "presentation_contract",
    "native_test",
}
CATALOG = {
    "missions": 12,
    "authored_goals": 52,
    "run_families": 7,
    "family_goal_texts": 28,
    "generated_goal_views": 28,
    "maximum_goals_per_contract": 7,
    "stable_global_ids": True,
    "authored_text_sha256": (
        "776dd054b35e19e50f90167a07b26a095ff615d7efb7c4b05a3acc900602aeec"
    ),
    "ordered_chain_sha256": (
        "e6c25436ae1a311ef346f77ce16c933f3a697302ecd4c5983bcda286b979654e"
    ),
    "family_views_sha256": (
        "bcc69d6bb314f91eb269abf3365c6f3cd5cc54fbfd87ef9ed431f7cbb851c523"
    ),
}
LIFECYCLE = {
    "states": [
        {"runtime": "hidden", "ui": "HIDDEN"},
        {"runtime": "started", "ui": "ACTIVE"},
        {"runtime": "success", "ui": "DONE"},
        {"runtime": "failure", "ui": "FAILED"},
    ],
    "authored_order": "briefing-family-objectives-story-extraction",
    "reveal_after": "exact-preceding-goal",
    "briefing_update": "dialogue-contract-acceptance",
    "arrival_recording": "activation-or-district-link-or-transit",
    "durable_ordering": "arrival-before-dependent-extraction-last",
    "out_of_order_projection": "hidden-until-predecessor-success",
    "legacy_invalid_mask": "normalized-on-next-accepted-objective",
    "partial_ordering": "order-valid-progress-only",
    "story_route_milestones": "physical-route-plus-required-matrix",
    "story_extraction": "required-before-settlement",
    "skipped_optional": "failure",
    "partial_unresolved": "failure",
    "completed_goals_regress": False,
}
PERSISTENCE = {
    "save_version": 17,
    "new_persistent_fields": 0,
    "derived_from": [
        "dialogue_flags",
        "mission_flags",
        "story_contract.completed_mask",
        "generated_contract.completed_mask",
    ],
    "parallel_goal_state": False,
    "canonical_roundtrips": 21,
}
PRESENTATION = {
    "terminal_hidden_text": "omitted",
    "terminal_status_labels": ["HIDDEN", "ACTIVE", "DONE", "FAILED"],
    "color_independent_status": True,
    "terminal_goal_text": "full-wrapped",
    "world_hud": "live-world-and-encounter-active-goal-text",
    "world_hud_masks": "forbidden",
    "resolved_prompt": "return-to-terminal-for-settlement",
}
EXPECTED_OUTPUT = (
    "PASS goal-lifecycle authored=52 generated=28 hidden=33 started=71 "
    "success=73 failure=10 dialogue=12 roundtrips=21 save=v17 "
    "hash=ebf5cf93\n"
)
NATIVE = {
    "function": "game_goal_lifecycle_selftest",
    "command": "--goal-lifecycle-test",
    "authored": 52,
    "generated": 28,
    "hidden": 33,
    "started": 71,
    "success": 73,
    "failure": 10,
    "dialogue": 12,
    "roundtrips": 21,
    "save_version": 17,
    "hash": "ebf5cf93",
    "process_replays": 2,
    "expected_output": EXPECTED_OUTPUT,
}
GOAL_FIELDS = {"id", "text", "trigger", "reveal_after"}
GOAL_ID = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*\Z")
TRIGGER_ORDER = (
    "arrive", "combat", "matrix", "package",
    "protect", "extract", "opportunity",
)
FORBIDDEN_STATE_FIELDS = (
    "goal_mask",
    "goal_state",
    "goal_status",
    "goal_progress",
    "mission_goal",
    "story_goal",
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
            f"{label} keys differ: "
            f"missing={sorted(keys - actual)} extra={sorted(actual - keys)}"
        )
    return value


def canonical_sha256(value: object) -> str:
    encoded = json.dumps(
        value, sort_keys=True, separators=(",", ":"), ensure_ascii=True
    ).encode("utf-8")
    return hashlib.sha256(encoded).hexdigest()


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


def content_chains(
    missions: list[object], families: dict[str, dict[str, Any]]
) -> tuple[list[dict[str, Any]], list[str]]:
    chains: list[dict[str, Any]] = []
    goal_ids: list[str] = []
    for mission_index, value in enumerate(missions):
        if not isinstance(value, dict):
            fail(f"mission {mission_index} must be an object")
        mission_id = value.get("id")
        family_id = value.get("family")
        goals = value.get("goals")
        if not isinstance(mission_id, str) or family_id not in families:
            fail(f"mission {mission_index} goal owner is invalid")
        if not isinstance(goals, list) or not goals:
            fail(f"mission {mission_index} goals are missing")
        if len(goals) > CATALOG["maximum_goals_per_contract"]:
            fail(f"mission {mission_index} has too many goals")
        family = families[family_id]
        objectives = family.get("objectives")
        if not isinstance(objectives, list):
            fail(f"mission {mission_index} family objectives are invalid")
        expected_triggers = ["briefing", *objectives]
        if "extract" not in objectives:
            expected_triggers.append("extract")
        if len(goals) != len(expected_triggers):
            fail(f"mission {mission_index} goal coverage differs")
        previous: str | None = None
        chain_goals: list[dict[str, object]] = []
        for goal_index, (goal, expected_trigger) in enumerate(
            zip(goals, expected_triggers, strict=True)
        ):
            goal = exact_object(
                goal, GOAL_FIELDS,
                f"mission {mission_index} goal {goal_index}",
            )
            goal_id = goal.get("id")
            text = goal.get("text")
            if (
                not isinstance(goal_id, str)
                or GOAL_ID.fullmatch(goal_id) is None
                or len(goal_id) > 48
            ):
                fail(f"mission {mission_index} goal ID is invalid")
            if not isinstance(text, str) or not text or len(text) > 72:
                fail(f"mission {mission_index} goal text is invalid")
            if goal.get("trigger") != expected_trigger:
                fail(f"mission {mission_index} trigger order differs")
            if goal.get("reveal_after") != previous:
                fail(f"mission {mission_index} reveal_after chain differs")
            goal_ids.append(goal_id)
            chain_goals.append(
                {
                    "id": goal_id,
                    "trigger": expected_trigger,
                    "reveal_after": previous,
                }
            )
            previous = goal_id
        chains.append(
            {"mission": mission_id, "family": family_id, "goals": chain_goals}
        )
    return chains, goal_ids


def content_family_views(
    families: list[object],
) -> list[dict[str, Any]]:
    views: list[dict[str, Any]] = []
    for family_index, value in enumerate(families):
        if not isinstance(value, dict):
            fail(f"run family {family_index} must be an object")
        family_id = value.get("id")
        objectives = value.get("objectives")
        optional = value.get("optional_objectives")
        texts = value.get("goal_texts")
        if (
            not isinstance(family_id, str)
            or not isinstance(objectives, list)
            or not isinstance(optional, list)
            or not isinstance(texts, dict)
        ):
            fail(f"run family {family_index} goal data is invalid")
        expected = set(objectives) | set(optional)
        if set(texts) != expected:
            fail(f"run family {family_index} goal-text coverage differs")
        goals: list[dict[str, object]] = []
        for trigger in TRIGGER_ORDER:
            if trigger not in texts:
                continue
            text = texts[trigger]
            if not isinstance(text, str) or not text or len(text) > 72:
                fail(f"run family {family_index} goal text is invalid")
            goals.append(
                {
                    "trigger": trigger,
                    "text": text,
                    "optional": trigger in optional,
                }
            )
        views.append({"family": family_id, "goals": goals})
    return views


def validate(
    policy: object,
    *,
    content: object,
    header: str,
    content_source: str,
    contract_source: str,
    game_source: str,
    render_source: str,
    main_source: str,
    compiler_source: str,
    save_policy: object,
    document: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "story-goal policy")
    if root["schema_version"] != 1:
        fail("schema version must be 1")
    if root["requirement_id"] != "CR-STORY-001":
        fail("requirement id must be CR-STORY-001")
    if root["catalog_contract"] != CATALOG:
        fail("catalog contract differs")
    if root["lifecycle_contract"] != LIFECYCLE:
        fail("lifecycle contract differs")
    if root["persistence_contract"] != PERSISTENCE:
        fail("persistence contract differs")
    if root["presentation_contract"] != PRESENTATION:
        fail("presentation contract differs")
    if root["native_test"] != NATIVE:
        fail("native-test contract differs")
    if canonical_sha256(root["authored_chains"]) != CATALOG[
        "ordered_chain_sha256"
    ]:
        fail("authored chain lock differs")
    if canonical_sha256(root["family_views"]) != CATALOG[
        "family_views_sha256"
    ]:
        fail("family-view lock differs")

    if not isinstance(content, dict):
        fail("campaign content must be an object")
    missions = content.get("missions")
    family_values = content.get("run_families")
    if not isinstance(missions, list) or not isinstance(family_values, list):
        fail("story-goal catalogs are missing")
    if len(missions) != CATALOG["missions"]:
        fail("mission count differs")
    if len(family_values) != CATALOG["run_families"]:
        fail("run-family count differs")
    families = {
        value.get("id"): value
        for value in family_values
        if isinstance(value, dict) and isinstance(value.get("id"), str)
    }
    if len(families) != len(family_values):
        fail("run-family IDs are not unique")
    chains, goal_ids = content_chains(missions, families)
    if len(goal_ids) != CATALOG["authored_goals"]:
        fail("authored goal count differs")
    if len(set(goal_ids)) != len(goal_ids):
        fail("authored goal IDs are not globally unique")
    other_ids: set[str] = set()
    for records in content.values():
        if not isinstance(records, list):
            continue
        for record in records:
            if not isinstance(record, dict):
                continue
            identifier = record.get("id")
            if isinstance(identifier, str):
                other_ids.add(identifier)
    collision = sorted(set(goal_ids) & other_ids)
    if collision:
        fail(f"authored goal IDs collide with content IDs: {collision}")
    if chains != root["authored_chains"]:
        fail("authored goal chain inventory differs")
    authored_texts = [
        {
            "mission": mission["id"],
            "goals": [
                {"id": goal["id"], "text": goal["text"]}
                for goal in mission["goals"]
            ],
        }
        for mission in missions
    ]
    if canonical_sha256(authored_texts) != CATALOG[
        "authored_text_sha256"
    ]:
        fail("authored goal text lock differs")

    views = content_family_views(family_values)
    view_count = sum(len(family["goals"]) for family in views)
    if view_count != CATALOG["family_goal_texts"]:
        fail("family goal-text count differs")
    if views != root["family_views"]:
        fail("generated family-view inventory differs")

    goal_enum = function_body(header, "typedef enum chum_goal_trigger {")
    require_tokens(
        goal_enum,
        (
            "CHUM_GOAL_TRIGGER_BRIEFING = 0",
            "CHUM_GOAL_TRIGGER_ARRIVE = 1",
            "CHUM_GOAL_TRIGGER_COMBAT = 2",
            "CHUM_GOAL_TRIGGER_MATRIX = 3",
            "CHUM_GOAL_TRIGGER_PACKAGE = 4",
            "CHUM_GOAL_TRIGGER_PROTECT = 5",
            "CHUM_GOAL_TRIGGER_EXTRACT = 6",
            "CHUM_GOAL_TRIGGER_OPPORTUNITY = 7",
            "CHUM_GOAL_TRIGGER_COUNT = 8",
        ),
        "goal trigger enum",
    )
    status_enum = function_body(header, "typedef enum chum_goal_status {")
    require_tokens(
        status_enum,
        (
            "CHUM_GOAL_HIDDEN = 0",
            "CHUM_GOAL_STARTED = 1",
            "CHUM_GOAL_SUCCESS = 2",
            "CHUM_GOAL_FAILURE = 3",
        ),
        "goal lifecycle enum",
    )
    mission_goal = function_body(header, "typedef struct chum_mission_goal {")
    require_tokens(
        mission_goal,
        (
            "const char *id;", "const char *text;",
            "chum_goal_trigger trigger;", "int reveal_after;",
        ),
        "authored goal record",
    )
    run_family = function_body(header, "typedef struct chum_run_family {")
    require_tokens(
        run_family,
        ("const char *goal_texts[CHUM_GOAL_TRIGGER_COUNT];",),
        "generated goal text record",
    )
    state_struct = function_body(header, "typedef struct game_state {")
    parallel_fields = [
        token for token in FORBIDDEN_STATE_FIELDS if token in state_struct
    ]
    if parallel_fields:
        fail(f"parallel goal state was added: {parallel_fields}")

    require_tokens(
        compiler_source,
        (
            "CONTRACT_GOAL_MAX = 7",
            "MISSION_GOAL_COUNT = 52",
            '"goal_texts"',
            '"goals"',
            "MISSION_GOAL_FIELDS",
            'expected_triggers = ["briefing", *family["objectives"]]',
            'if "extract" not in family["objectives"]:',
            'expected_triggers.append("extract")',
            "reveal_after must reference the preceding goal",
            "missions must provide exactly 52 authored goals",
            "if goal_id in ids:",
        ),
        "content compiler goal schema",
    )
    require_tokens(
        content_source,
        (
            "compiled run-family goal coverage invalid",
            "compiled mission goal metadata invalid",
            "compiled mission goal ids are not unique",
            "compiled mission goal total invalid",
            "family->objective_mask | CHUM_OBJECTIVE_EXTRACT",
        ),
        "compiled-content goal validation",
    )

    objective_order = function_body(
        contract_source, "static bool contract_objective_order_valid("
    )
    require_tokens(
        objective_order,
        (
            "CHUM_OBJECTIVE_ARRIVE", "CHUM_OBJECTIVE_EXTRACT",
            "required_before_extraction",
        ),
        "durable objective ordering",
    )
    objective_writer = function_body(
        contract_source, "static bool contract_record_objective("
    )
    require_tokens(
        objective_writer,
        (
            "contract_normalized_completed_mask(contract)",
            "contract_objective_order_valid(contract, candidate)",
            "contract->completed_mask = candidate",
        ),
        "ordered objective writer",
    )
    activation = function_body(
        contract_source, "game_event game_contract_activate("
    )
    require_tokens(
        activation,
        (
            "game_content_area(game->area_id)",
            "contract->target_area == area->district_id",
            "CHUM_OBJECTIVE_ARRIVE",
        ),
        "target-district activation",
    )
    partial_resolution = function_body(
        contract_source, "game_event game_contract_resolve("
    )
    require_tokens(
        partial_resolution,
        (
            "resolution == CHUM_CONTRACT_PARTIAL",
            "contract_objective_order_valid(",
        ),
        "partial objective ordering",
    )
    story_writer = function_body(
        contract_source, "void game_contract_story_objective("
    )
    require_tokens(
        story_writer,
        (
            "masked = objective & game->story_contract.objective_mask",
            "outcome != CHUM_OUTCOME_NONE",
            "CHUM_OUTCOME_NONE",
        ),
        "story route outcome normalization",
    )
    story_settlement = function_body(
        contract_source, "int game_contract_complete_story("
    )
    require_tokens(
        story_settlement,
        (
            "contract_record_objective(",
            "CHUM_OBJECTIVE_EXTRACT",
            "game_contract_required_complete(contract)",
        ),
        "ordered story settlement",
    )
    if "contract->completed_mask = contract->objective_mask" in (
        story_settlement
    ):
        fail("story settlement synthesizes missing objectives")
    secured_story = function_body(
        game_source,
        "void secure_facility_objective(\n"
        "    game_state *game, chum_facility_route route,\n"
        "    chum_contract_outcome outcome)\n{",
    )
    require_tokens(
        secured_story,
        (
            "(objectives | CHUM_OBJECTIVE_COMBAT) &",
            "game->story_contract.objective_mask",
            "game_contract_story_objective(",
            "game->mission_phase = 4",
            "game->extraction_ready = 1",
        ),
        "authored route milestone recording",
    )
    site_route_replay = function_body(
        game_source, "static bool replay_site_kit_route("
    )
    require_tokens(
        site_route_replay,
        (
            "CHUM_OBJECTIVE_MATRIX",
            "content-breadth route did not complete its Matrix objective",
            "content-breadth route did not complete pre-extraction goals",
            "area_extraction_action(&restored)",
            "content-breadth site route did not settle at extraction",
        ),
        "authored route extraction replay",
    )
    complete_mission = function_body(
        game_source, "bool complete_mission("
    )
    require_tokens(
        complete_mission,
        (
            "reward = game_contract_complete_story(game, outcome)",
            "if (reward < 0)",
            "return false;",
        ),
        "story settlement rejection",
    )
    if "game->credits += reward" in complete_mission:
        fail("rejected story settlement awards fallback credits")
    generated_arrival = function_body(
        game_source, "void record_generated_arrival("
    )
    require_tokens(
        generated_arrival,
        (
            "contract->target_area == destination_district",
            "CHUM_OBJECTIVE_ARRIVE",
            "game_contract_record_objective(",
        ),
        "generated arrival recording",
    )
    require_tokens(
        function_body(game_source, "static game_event transition_area_link("),
        ("record_generated_arrival(game, destination_district);",),
        "district-link arrival recording",
    )
    require_tokens(
        function_body(game_source, "static game_event transit_service("),
        ("record_generated_arrival(game, destination_id);",),
        "transit arrival recording",
    )

    status_name = function_body(
        contract_source, "const char *game_goal_status_name("
    )
    require_tokens(
        status_name,
        ('"HIDDEN", "ACTIVE", "DONE", "FAILED"',),
        "goal UI labels",
    )
    story_status = function_body(
        contract_source, "chum_goal_status game_story_goal_status("
    )
    require_tokens(
        story_status,
        (
            "game->dialogue_flags", "game->mission_flags",
            "game->story_contract.completed_mask",
            "goal->reveal_after", "CHUM_GOAL_FAILURE",
            "CHUM_GOAL_STARTED", "CHUM_GOAL_HIDDEN",
        ),
        "authored goal derivation",
    )
    if story_status.find("goal->reveal_after") > story_status.find(
        "game->story_contract.completed_mask"
    ):
        fail("authored completion bypasses reveal dependency")
    generated_status = function_body(
        contract_source, "static chum_goal_status generated_goal_status("
    )
    require_tokens(
        generated_status,
        (
            "contract->completed_mask", "contract_has_failed_goals",
            "contract->state == CHUM_CONTRACT_SUCCESS",
            "CHUM_GOAL_FAILURE", "CHUM_GOAL_STARTED", "CHUM_GOAL_HIDDEN",
        ),
        "generated goal derivation",
    )
    if generated_status.find("trigger != CHUM_GOAL_TRIGGER_ARRIVE") > (
        generated_status.find("(contract->completed_mask & objective)")
    ):
        fail("generated completion bypasses arrival dependency")
    goal_view = function_body(
        contract_source, "bool game_contract_goal_view("
    )
    require_tokens(
        goal_view,
        (
            "game_story_goal_status(", "generated_goal_status(",
            "family->goal_texts[trigger]", "view->optional = optional",
        ),
        "shared goal projection",
    )
    replay = function_body(
        contract_source, "bool game_goal_lifecycle_selftest("
    )
    require_tokens(
        replay,
        (
            "game_dialogue_choose(&game, choice_index)",
            "dialogue did not update the authored goal chain",
            "authored goal did not reveal after its dependency",
            "goal_lifecycle_roundtrip(&game)",
            "generated dependent goal leaked early",
            "out-of-order generated extraction was accepted",
            "legacy generated extraction was not normalized",
            "legacy generated extraction bypassed resolution ordering",
            "authored completed goal bypassed its dependency",
            "authored settlement bypassed an unresolved predecessor",
            "authored extraction did not settle the completed chain",
            "target-district interior did not record arrival",
            "contract_hash_text(hash, goal->id)",
            "contract_hash_text(hash, goal->text)",
            "contract_hash_text(hash, view.text)",
            "ordered generated goals did not survive save v17",
            "authored dependency state did not survive save v17",
            "skipped optional goal did not fail explicitly",
            "unresolved partial goal did not fail explicitly",
            "completed goal regressed after partial result",
            "result.authored_goals != CHUM_MISSION_GOAL_COUNT",
            "result.generated_goals != 28",
        ),
        "goal lifecycle native replay",
    )

    terminal = function_body(render_source, "void draw_terminal(")
    if terminal.count("goal.status == CHUM_GOAL_HIDDEN") != 2:
        fail("terminal hidden-goal omission differs")
    require_tokens(
        terminal,
        (
            "game_contract_goal_view(",
            "game_goal_status_name(goal.status)",
            '"%s %-7s"',
            "goal.optional ? \"SIDE\" : \"GOAL\"",
            "goal.text, 56u, 2, 8.0f, color",
            "active_goal_rows = true",
        ),
        "terminal goal presentation",
    )
    if "%.27s" in terminal:
        fail("terminal goal text is truncated")
    world = function_body(
        render_source, "static void draw_active_goal_bar("
    )
    require_tokens(
        world,
        (
            "contract_needs_goal_hud(&game->story_contract)",
            "contract_needs_goal_hud(contract)",
            "CHUM_GOAL_STARTED", "active_text = goal.text",
            '"Return to the terminal for settlement."',
            'kind = story ? "JOB" : "RUN"',
            'state = contract->state == CHUM_CONTRACT_ACTIVE ?',
            "active_text,",
            "60u, 2, 9.0f, GAME_PROFILE.text",
        ),
        "world active-goal presentation",
    )
    if "%02x" in world or "REQ " in world:
        fail("world HUD exposes objective masks")
    if "%.43s" in render_source:
        fail("world goal text is truncated")
    party_rail = function_body(
        render_source, "void draw_world_party_rail("
    )
    require_tokens(
        party_rail,
        ("draw_active_goal_bar(renderer, view, game);",),
        "live world goal-HUD call",
    )
    game_render = function_body(render_source, "bool game_render(")
    if game_render.count("draw_world_party_rail(renderer,") != 2:
        fail("goal HUD is not live in both world and encounter modes")

    if "#define GAME_SAVE_VERSION UINT32_C(17)" not in game_source:
        fail("version-17 persistence evidence is missing")
    encode = function_body(game_source, "size_t game_save_encode(")
    require_tokens(
        encode,
        (
            "game->mission_flags", "game->dialogue_flags",
            "&game->story_contract", "&game->generated_contract",
            "offset == GAME_V17_STATE_BYTES",
        ),
        "version-17 goal source persistence",
    )
    write_contract = function_body(
        game_source, "static void write_contract("
    )
    require_tokens(
        write_contract,
        ("contract->completed_mask",),
        "contract completion persistence",
    )
    if not isinstance(save_policy, dict):
        fail("save-boundary policy must be an object")
    save_format = save_policy.get("format")
    categories = save_policy.get("state_categories")
    nested = save_policy.get("nested_structs")
    if not isinstance(save_format, dict) or save_format.get(
        "current_version"
    ) != 17:
        fail("save-boundary policy is not version 17")
    if not isinstance(categories, dict) or not isinstance(nested, dict):
        fail("save-boundary goal sources are missing")
    knowledge = categories.get("missions_and_knowledge", [])
    contracts = categories.get("contracts_and_reputation", [])
    contract_fields = nested.get("chum_contract", [])
    if not {"mission_flags", "dialogue_flags"}.issubset(set(knowledge)):
        fail("save-boundary knowledge sources differ")
    if not {"story_contract", "generated_contract"}.issubset(set(contracts)):
        fail("save-boundary contract sources differ")
    if "completed_mask" not in contract_fields:
        fail("save-boundary completion source differs")
    serialized_policy = json.dumps(save_policy, sort_keys=True).lower()
    if any(token in serialized_policy for token in FORBIDDEN_STATE_FIELDS):
        fail("save-boundary policy contains parallel goal state")

    require_tokens(
        main_source,
        (
            "int goal_lifecycle_test(void)",
            'strcmp(argv[1], "--goal-lifecycle-test")',
            '"PASS goal-lifecycle authored=%d generated=%d hidden=%d "',
            '"roundtrips=%d save=v17 hash=%08x\\n"',
        ),
        "goal lifecycle command",
    )
    require_tokens(
        document,
        (
            "# Story goal lifecycle",
            "twelve story missions",
            "52 globally unique goal IDs",
            "ends with an extraction goal",
            "seven repeatable-run families",
            "28 goal texts",
            "`HIDDEN`", "`ACTIVE`", "`DONE`", "`FAILED`",
            "Hidden goal text",
            "color or clipping",
            "out-of-order",
            "normalizes the",
            "objective masks or hexadecimal progress",
            "No goal-state field",
            "version-17",
            "twenty-one canonical",
            "check_story_goal_policy.py",
        ),
        "story-goal guide",
    )

    return {
        "missions": len(missions),
        "authored": len(goal_ids),
        "families": len(family_values),
        "generated": view_count,
        "states": len(LIFECYCLE["states"]),
        "persistent_fields": 0,
    }


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    def data(path: str) -> object:
        return json.loads(text(path))

    return {
        "content": data("content/campaign.json"),
        "header": text("src/game.h"),
        "content_source": text("src/content.c"),
        "contract_source": text("src/contracts.c"),
        "game_source": text("src/game.c"),
        "render_source": text("src/render.c"),
        "main_source": text("src/main.c"),
        "compiler_source": text("tools/compile_game_content.py"),
        "save_policy": data("packaging/save-boundary-policy.json"),
        "document": text("docs/story-goals.md"),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"story-goal binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"story-goals-{environment_label}",
            "LOGNAME": f"story-goals-{environment_label}",
            "HOSTNAME": f"story-goals-{environment_label}",
            "CHUMRUNNER_GOAL_REPLAY_MARKER": environment_label,
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-story-goals-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--goal-lifecycle-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "story-goal replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("story-goal replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("story-goal replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("story-goal process replays are not byte-identical")


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        fail(f"cannot read {label}: {error}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument("--binary", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        counts = validate(
            load_json(args.policy, "story-goal policy"),
            **load_inputs(root),
        )
        if args.binary is not None:
            verify_binary_replays(args.binary)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL story-goal-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS story-goal-policy "
        f"missions={counts['missions']} authored={counts['authored']} "
        f"families={counts['families']} generated={counts['generated']} "
        f"states={counts['states']} persistent={counts['persistent_fields']} "
        "save=v17"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
