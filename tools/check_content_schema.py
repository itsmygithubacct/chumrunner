#!/usr/bin/env python3
"""Audit all authored content record schemas and cross-reference families."""

from __future__ import annotations

import argparse
import copy
import importlib.util
import json
from pathlib import Path
import sys
from types import ModuleType
from typing import Any


PathPart = str | int
Mutation = tuple[tuple[PathPart, ...], object]
RelationCase = tuple[str, str, tuple[Mutation, ...], str]


RELATION_CASES: tuple[RelationCase, ...] = (
    (
        "contact-area",
        "campaign",
        ((("contacts", 0, "area"), 99),),
        "contact 0 area must be an integer",
    ),
    (
        "contact-faction",
        "campaign",
        ((("contacts", 0, "faction"), "missing-faction"),),
        "contact 0 faction is unknown",
    ),
    (
        "contact-run-family",
        "campaign",
        ((("contacts", 0, "run_families"), ["missing-family"]),),
        "contact 0 run_families are invalid",
    ),
    (
        "contact-runner-ai-profile",
        "campaign",
        ((("contacts", 8, "ai_profile"), "missing-runner-ai"),),
        "contact 8 runner ai_profile is invalid",
    ),
    (
        "run-family-optional-objective",
        "campaign",
        ((("run_families", 0, "optional_objectives"), ["extract"]),),
        "run family 0 optional objectives are invalid",
    ),
    (
        "run-family-goal-text",
        "campaign",
        ((('run_families', 0, 'goal_texts', 'protect'), None),),
        "run family 0 protect goal text must be",
    ),
    (
        "run-template-family",
        "campaign",
        ((("run_templates", 0, "family"), "missing-family"),),
        "run template 0 family is unknown",
    ),
    (
        "clue-contact",
        "campaign",
        ((("clues", 0, "contact"), "missing-contact"),),
        "clue 0 contact is unknown",
    ),
    (
        "clue-source-contact",
        "campaign",
        ((("clues", 0, "source_contact"), "missing-contact"),),
        "clue 0 source_contact is unknown",
    ),
    (
        "clue-unlock-area",
        "campaign",
        ((("clues", 0, "unlock_area"), 99),),
        "clue 0 unlock_area must be an integer",
    ),
    (
        "mission-target-area",
        "campaign",
        ((("missions", 0, "target_area"), 99),),
        "mission 0 target_area is invalid",
    ),
    (
        "mission-family",
        "campaign",
        ((("missions", 0, "family"), "missing-family"),),
        "mission 0 family is unknown",
    ),
    (
        "mission-goal-trigger",
        "campaign",
        ((('missions', 0, 'goals', 1, 'trigger'), 'matrix'),),
        "mission 0 goal 1 trigger is invalid",
    ),
    (
        "mission-goal-reveal",
        "campaign",
        ((('missions', 0, 'goals', 2, 'reveal_after'), None),),
        "mission 0 goal 2 reveal_after must reference the preceding goal",
    ),
    (
        "mission-goal-id",
        "campaign",
        ((
            ('missions', 1, 'goals', 0, 'id'),
            'glass-ledger-briefing',
        ),),
        "duplicate content id",
    ),
    (
        "mission-employer-contact",
        "campaign",
        ((("missions", 0, "employer_contact"), "missing-contact"),),
        "mission 0 employer_contact is unknown",
    ),
    (
        "mission-employer-family",
        "campaign",
        ((("missions", 0, "employer_contact"), "doctor-pale-contact"),),
        "mission 0 employer cannot source its run family",
    ),
    (
        "mission-faction",
        "campaign",
        ((("missions", 0, "faction"), "missing-faction"),),
        "mission 0 faction is unknown",
    ),
    (
        "mission-matrix-system",
        "campaign",
        ((("missions", 0, "matrix_system"), "missing-system"),),
        "mission 0 matrix_system is unknown",
    ),
    (
        "mission-cinematic",
        "campaign",
        ((("missions", 0, "cinematic_id"), 31),),
        "mission 0 cinematic_id does not reference a scene",
    ),
    (
        "dialogue-area",
        "campaign",
        ((("dialogues", 0, "area"), 99),),
        "dialogue 0 area must be an integer",
    ),
    (
        "area-action-dialogue-target",
        "campaign",
        ((("areas", 0, "actions", 1, "target"), "missing-dialogue"),),
        "area 0 action 1 dialogue target is unknown",
    ),
    (
        "area-action-dialogue-area",
        "campaign",
        ((("areas", 0, "actions", 1, "target"), "uncle-static"),),
        "area 0 action 1 dialogue target belongs to another area",
    ),
    (
        "area-action-travel-link",
        "campaign",
        ((("areas", 0, "actions", 4, "target"), "kestrel-lab"),),
        "area 0 action 4 travel target has no matching link",
    ),
    (
        "area-contract-opportunity",
        "campaign",
        ((("areas", 0, "actions", 0, "contract_opportunity"), "yes"),),
        "contract_opportunity must be a boolean",
    ),
    (
        "dialogue-required-key-item",
        "campaign",
        ((("dialogues", 0, "choices", 0, "required_key_item"),
          "missing-key"),),
        "required_key_item is unknown",
    ),
    (
        "dialogue-required-clue",
        "campaign",
        ((("dialogues", 6, "choices", 1, "required_clue"),
          "missing-clue"),),
        "required_clue is unknown",
    ),
    (
        "dialogue-granted-key-item",
        "campaign",
        ((("dialogues", 0, "choices", 0, "grant_key_item"),
          "missing-key"),),
        "grant_key_item is unknown",
    ),
    (
        "dialogue-granted-clue",
        "campaign",
        ((("dialogues", 0, "choices", 0, "grant_clue"),
          "missing-clue"),),
        "grant_clue is unknown",
    ),
    (
        "dialogue-granted-contact",
        "campaign",
        ((("dialogues", 0, "choices", 0, "grant_contact"),
          "missing-contact"),),
        "grant_contact is unknown",
    ),
    (
        "dialogue-prior-dialogue",
        "campaign",
        (
            (("dialogues", 0, "choices", 0, "requires_dialogue"),
             "missing-dialogue"),
            (("dialogues", 0, "choices", 0, "requires_choice"), 0),
        ),
        "requires_dialogue must reference an earlier dialogue",
    ),
    (
        "dialogue-prior-choice",
        "campaign",
        ((("dialogues", 8, "choices", 2, "requires_choice"), 3),),
        "requires_choice is invalid",
    ),
    (
        "dialogue-faction",
        "campaign",
        ((("dialogues", 0, "choices", 0, "faction"),
          "missing-faction"),),
        "faction is unknown",
    ),
    (
        "dialogue-contact",
        "campaign",
        ((("dialogues", 0, "choices", 0, "contact"),
          "missing-contact"),),
        "contact is unknown",
    ),
    (
        "dialogue-outcome-family",
        "campaign",
        ((("dialogues", 5, "choices", 0, "outcome"), "quiet"),),
        "quiet outcome is unsupported by its mission family",
    ),
    (
        "interlude-mission",
        "campaign",
        ((("interludes", 0, "trigger_after_mission"), 99),),
        "trigger_after_mission is invalid",
    ),
    (
        "interlude-cinematic",
        "campaign",
        ((("interludes", 0, "next_cinematic"), 31),),
        "interlude 0 next_cinematic does not reference a scene",
    ),
    (
        "weapon-ammunition",
        "campaign",
        ((("equipment", 0, "ammo"), "missing-ammunition"),),
        "weapon ammo reference is invalid",
    ),
    (
        "matrix-objective-program-effect",
        "campaign",
        ((("matrix_objectives", 0, "required_effect"),
          "missing-effect"),),
        "required_effect is invalid",
    ),
    (
        "matrix-objective-file",
        "campaign",
        ((("matrix_objectives", 0, "file"), "missing-file"),),
        "file is unknown",
    ),
    (
        "matrix-objective-file-kind",
        "campaign",
        ((("matrix_objectives", 0, "file"), None),),
        "only retrieve objectives require a linked matrix file",
    ),
    (
        "matrix-system-owner",
        "campaign",
        ((("matrix_systems", 0, "owner"), "missing-faction"),),
        "matrix system 0 owner is unknown",
    ),
    (
        "matrix-system-objective",
        "campaign",
        ((("matrix_systems", 0, "objective"), "missing-objective"),),
        "matrix system 0 objective is unknown",
    ),
    (
        "vendor-area",
        "campaign",
        ((("vendors", 0, "area"), 99),),
        "vendor 0 area must be an integer",
    ),
    (
        "vendor-item-stock",
        "campaign",
        ((("vendors", 0, "items"), ["missing-item"]),),
        "vendor 0 items stock has an invalid reference",
    ),
    (
        "vendor-ammunition-stock",
        "campaign",
        ((("vendors", 0, "ammunition"), ["missing-ammunition"]),),
        "vendor 0 ammunition stock has an invalid reference",
    ),
    (
        "vendor-equipment-stock",
        "campaign",
        ((("vendors", 0, "equipment"), ["missing-equipment"]),),
        "vendor 0 equipment stock has an invalid reference",
    ),
    (
        "archetype-weapon",
        "campaign",
        ((("starter_archetypes", 0, "weapon"), "mesh-coat"),),
        "weapon must reference weapon",
    ),
    (
        "archetype-armor",
        "campaign",
        ((("starter_archetypes", 0, "armor"), "predator"),),
        "armor must reference armor",
    ),
    (
        "archetype-cyberware",
        "campaign",
        ((("starter_archetypes", 0, "cyberware"), "predator"),),
        "cyberware must reference cyberware",
    ),
    (
        "archetype-runner-ai-profile",
        "campaign",
        ((("starter_archetypes", 0, "ai_profile"),
          "missing-runner-ai"),),
        "starter archetype 0 ai_profile is invalid",
    ),
    (
        "cinematic-image",
        "cinematics",
        ((("scenes", 0, "image"), "cinematics/missing-scene.png"),),
        "image is missing or escapes the graphics asset root",
    ),
    (
        "cinematic-image-checksum",
        "cinematics",
        ((("scenes", 0, "sha256"), "0" * 64),),
        "sha256 does not match its image",
    ),
    (
        "cinematic-order",
        "cinematics",
        ((("scenes", 0, "order"), 2),),
        "scene order must be consecutive",
    ),
    (
        "cinematic-canvas",
        "cinematics",
        ((("canvas", "width"), 1279),),
        "canvas must be exactly 1280x720",
    ),
    (
        "cinematic-scene-dimensions",
        "cinematics",
        ((("scenes", 0, "width"), 1279),),
        "dimensions must match the index canvas",
    ),
)


def fail(message: str) -> None:
    raise ValueError(message)


def load_module(name: str, path: Path) -> ModuleType:
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        fail(f"could not load validator: {path}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ValueError(f"{label} is not readable JSON: {path}") from error


def set_value(document: object, path: tuple[PathPart, ...], value: object) -> None:
    target: Any = document
    for part in path[:-1]:
        target = target[part]
    target[path[-1]] = value


def cross_validate(campaign: object, cinematics: object) -> None:
    if not isinstance(campaign, dict) or not isinstance(cinematics, dict):
        fail("content documents must be objects")
    scenes = cinematics.get("scenes")
    if not isinstance(scenes, list):
        fail("cinematic scenes are unavailable for cross-validation")
    scene_count = len(scenes)
    for index, mission in enumerate(campaign["missions"]):
        cinematic_id = mission["cinematic_id"]
        if type(cinematic_id) is not int or cinematic_id not in range(scene_count):
            fail(f"mission {index} cinematic_id does not reference a scene")
    for index, interlude in enumerate(campaign["interludes"]):
        cinematic_id = interlude["next_cinematic"]
        if (
            type(cinematic_id) is not int
            or cinematic_id < -1
            or cinematic_id >= scene_count
        ):
            fail(
                f"interlude {index} next_cinematic does not reference a scene"
            )


def expect_rejected(
    identifier: str,
    campaign: dict[str, object],
    cinematics: dict[str, object],
    cinematic_source: Path,
    campaign_validator: ModuleType,
    cinematic_validator: ModuleType,
    expected: str,
    target: str,
) -> None:
    try:
        if target == "campaign":
            campaign_validator.validate(campaign)
        elif target == "cinematics":
            cinematic_validator.validate(cinematics, cinematic_source)
        else:
            fail(f"negative case {identifier} has invalid target: {target}")
        cross_validate(campaign, cinematics)
    except ValueError as error:
        if expected not in str(error):
            fail(
                f"negative case {identifier} returned {error!s}; "
                f"expected text {expected!r}"
            )
        return
    fail(f"negative case {identifier} was accepted")


def check_record_negative_corpus(
    campaign: dict[str, object],
    cinematics: dict[str, object],
    cinematic_source: Path,
    campaign_validator: ModuleType,
    cinematic_validator: ModuleType,
) -> int:
    count = 0

    mutated = copy.deepcopy(campaign)
    mutated["unexpected_field"] = True
    expect_rejected(
        "campaign-root",
        mutated,
        cinematics,
        cinematic_source,
        campaign_validator,
        cinematic_validator,
        "campaign fields are invalid",
        "campaign",
    )
    count += 1

    for group in campaign_validator.RECORD_SCHEMAS:
        mutated = copy.deepcopy(campaign)
        mutated[group][0]["unexpected_field"] = True
        expect_rejected(
            group,
            mutated,
            cinematics,
            cinematic_source,
            campaign_validator,
            cinematic_validator,
            "unexpected=['unexpected_field']",
            "campaign",
        )
        count += 1

    for identifier, path in (
        ("area-link", ("areas", 0, "links", 0)),
        ("area-action", ("areas", 0, "actions", 0)),
        ("dialogue-choice", ("dialogues", 0, "choices", 0)),
        ("interlude-page", ("interludes", 0, "pages", 0)),
        ("mission-goal", ("missions", 0, "goals", 0)),
    ):
        mutated = copy.deepcopy(campaign)
        target: Any = mutated
        for part in path:
            target = target[part]
        target["unexpected_field"] = True
        expect_rejected(
            identifier,
            mutated,
            cinematics,
            cinematic_source,
            campaign_validator,
            cinematic_validator,
            "unexpected=['unexpected_field']",
            "campaign",
        )
        count += 1

    for identifier, path, expected in (
        (
            "battlefield-layout",
            ("battlefields", 0),
            "battlefield 0 must contain exactly",
        ),
        ("matrix-layout", ("matrix",), "matrix must contain exactly"),
    ):
        mutated = copy.deepcopy(campaign)
        set_value(mutated, path, None)
        expect_rejected(
            identifier,
            mutated,
            cinematics,
            cinematic_source,
            campaign_validator,
            cinematic_validator,
            expected,
            "campaign",
        )
        count += 1

    mutated_cinematics = copy.deepcopy(cinematics)
    mutated_cinematics["unexpected_field"] = True
    expect_rejected(
        "cinematic-root",
        campaign,
        mutated_cinematics,
        cinematic_source,
        campaign_validator,
        cinematic_validator,
        "cinematic index fields are invalid",
        "cinematics",
    )
    count += 1

    for identifier, path in (
        ("cinematic-canvas", ("canvas",)),
        ("cinematic-scene", ("scenes", 0)),
        ("cinematic-display", ("scenes", 0, "display")),
        (
            "cinematic-caption",
            ("scenes", 0, "display", "captions", 0),
        ),
    ):
        mutated_cinematics = copy.deepcopy(cinematics)
        target = mutated_cinematics
        for part in path:
            target = target[part]
        target["unexpected_field"] = True
        expect_rejected(
            identifier,
            campaign,
            mutated_cinematics,
            cinematic_source,
            campaign_validator,
            cinematic_validator,
            "unexpected=['unexpected_field']",
            "cinematics",
        )
        count += 1
    return count


def check_relation_negative_corpus(
    campaign: dict[str, object],
    cinematics: dict[str, object],
    cinematic_source: Path,
    campaign_validator: ModuleType,
    cinematic_validator: ModuleType,
) -> int:
    seen: set[str] = set()
    for identifier, target, mutations, expected in RELATION_CASES:
        if identifier in seen:
            fail(f"duplicate relation case: {identifier}")
        seen.add(identifier)
        mutated_campaign = copy.deepcopy(campaign)
        mutated_cinematics = copy.deepcopy(cinematics)
        document = (
            mutated_campaign if target == "campaign" else mutated_cinematics
        )
        for path, value in mutations:
            set_value(document, path, value)
        expect_rejected(
            identifier,
            mutated_campaign,
            mutated_cinematics,
            cinematic_source,
            campaign_validator,
            cinematic_validator,
            expected,
            target,
        )
    return len(seen)


def check(
    campaign_source: Path,
    cinematic_source: Path,
    project_root: Path,
) -> dict[str, int]:
    campaign_validator = load_module(
        "chumrunner_campaign_validator",
        project_root / "tools/compile_game_content.py",
    )
    cinematic_validator = load_module(
        "chumrunner_cinematic_validator",
        project_root / "tools/compile_cinematic_index.py",
    )
    campaign = load_json(campaign_source, "campaign")
    cinematics = load_json(cinematic_source, "cinematic index")
    validated_campaign = campaign_validator.validate(campaign)
    validated_cinematics = cinematic_validator.validate(
        cinematics,
        cinematic_source,
    )
    cross_validate(validated_campaign, validated_cinematics)
    record_cases = check_record_negative_corpus(
        validated_campaign,
        validated_cinematics,
        cinematic_source,
        campaign_validator,
        cinematic_validator,
    )
    relation_cases = check_relation_negative_corpus(
        validated_campaign,
        validated_cinematics,
        cinematic_source,
        campaign_validator,
        cinematic_validator,
    )
    return {
        "campaign_records": len(campaign_validator.RECORD_SCHEMAS) + 7,
        "cinematic_records": 5,
        "record_cases": record_cases,
        "relation_cases": relation_cases,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("campaign", type=Path)
    parser.add_argument("cinematics", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    args = parser.parse_args()
    try:
        report = check(
            args.campaign.resolve(),
            args.cinematics.resolve(),
            args.project_root.resolve(),
        )
    except (OSError, ValueError) as error:
        print(f"content schema error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS content-schema "
        f"records={report['record_cases']} "
        f"campaign={report['campaign_records']} "
        f"cinematics={report['cinematic_records']} "
        f"relations={report['relation_cases']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
