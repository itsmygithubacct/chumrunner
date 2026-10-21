#!/usr/bin/env python3
"""Validate category-optimal physical-combat acceptance coverage."""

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
    "baseline",
    "categories",
    "scenarios",
    "acceptance",
    "native_test",
}
BASELINE = {
    "enemy": "street-enforcer",
    "armor_model": "ordinary",
    "immunity_overrides": 0,
    "tactical_api": "game_tactical_action",
    "firearm_preview_api": "game_standard_attack_preview",
    "area_item": "frag-charge",
}
CATEGORY_KEYS = {"id", "action", "position", "resource", "outcome"}
CATEGORIES = (
    {
        "id": "close-combat",
        "action": "CHUM_ACTION_MELEE",
        "position": "adjacent",
        "resource": "one-action-point",
        "outcome": "single-target-damage",
    },
    {
        "id": "firearms",
        "action": "CHUM_ACTION_FIRE",
        "position": "line-of-sight-range",
        "resource": "loaded-round-and-weapon-action-points",
        "outcome": "single-target-damage",
    },
    {
        "id": "area-effects",
        "action": "CHUM_ACTION_ITEM",
        "position": "target-radius-one",
        "resource": "one-frag-charge-and-noise",
        "outcome": "total-hostile-damage",
    },
    {
        "id": "nonlethal",
        "action": "CHUM_ACTION_NONLETHAL",
        "position": "adjacent",
        "resource": "two-action-points",
        "outcome": "capture",
    },
)
SCENARIO_KEYS = {
    "id",
    "winner",
    "objective",
    "distance",
    "hostiles",
    "loaded_rounds",
    "frag_charges",
    "action_points",
    "line_of_sight",
    "ordinary_armor",
}
SCENARIOS = (
    {
        "id": "empty-magazine-clinch",
        "winner": "close-combat",
        "objective": "single-target-damage",
        "distance": 1,
        "hostiles": 3,
        "loaded_rounds": 0,
        "frag_charges": 0,
        "action_points": 3,
        "line_of_sight": True,
        "ordinary_armor": True,
    },
    {
        "id": "clear-firing-lane",
        "winner": "firearms",
        "objective": "single-target-damage",
        "distance": 4,
        "hostiles": 3,
        "loaded_rounds": 1,
        "frag_charges": 0,
        "action_points": 3,
        "line_of_sight": True,
        "ordinary_armor": True,
    },
    {
        "id": "clear-hostile-cluster",
        "winner": "area-effects",
        "objective": "total-hostile-damage",
        "distance": 4,
        "hostiles": 3,
        "loaded_rounds": 3,
        "frag_charges": 1,
        "action_points": 3,
        "line_of_sight": True,
        "ordinary_armor": True,
    },
    {
        "id": "capture-window",
        "winner": "nonlethal",
        "objective": "capture",
        "distance": 1,
        "hostiles": 3,
        "loaded_rounds": 3,
        "frag_charges": 1,
        "action_points": 3,
        "line_of_sight": True,
        "ordinary_armor": True,
    },
)
ACCEPTANCE = {
    "comparisons": 12,
    "optimal_winners": 4,
    "positioning_checks": 4,
    "resource_checks": 4,
    "collateral_checks": 2,
    "capture_checks": 4,
    "ordinary_armor_checks": 4,
    "immunity_overrides": 0,
}
NATIVE_TEST = {
    "function": "game_combat_choice_selftest",
    "command": "--combat-choice-test",
    "make_target": "test-combat-choices",
    "categories": 4,
    "scenarios": 4,
    "comparisons": 12,
    "optimal_winners": 4,
    "positioning_checks": 4,
    "resource_checks": 4,
    "collateral_checks": 2,
    "capture_checks": 4,
    "ordinary_armor_checks": 4,
}
PROFILE_EVIDENCE = {
    "content/campaign.json",
    "src/game.h",
    "src/game.c",
    "src/main.c",
    "src/render.c",
    "packaging/combat-choice-policy.json",
    "tools/check_combat_choice_policy.py",
    "tests/test_combat_choice_policy.py",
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
    for index in range(brace, len(source)):
        char = source[index]
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def record_by_id(
    content: object, collection: str, record_id: str
) -> dict[str, object]:
    if not isinstance(content, dict):
        fail("campaign content must be an object")
    records = content.get(collection)
    if not isinstance(records, list):
        fail(f"campaign content has no {collection} list")
    matches = [
        record
        for record in records
        if isinstance(record, dict) and record.get("id") == record_id
    ]
    if len(matches) != 1:
        fail(f"{collection} must contain exactly one {record_id}")
    return matches[0]


def validate(
    policy: object,
    *,
    content: object,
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
    root = exact_object(policy, ROOT_KEYS, "combat choice policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-COMBAT-004":
        fail("requirement_id must be CR-COMBAT-004")

    baseline = exact_object(
        root["baseline"], set(BASELINE), "combat baseline"
    )
    if baseline != BASELINE:
        fail("combat baseline differs from the locked ordinary-armored fixture")

    categories = root["categories"]
    if not isinstance(categories, list) or len(categories) != len(CATEGORIES):
        fail(f"categories must contain exactly {len(CATEGORIES)} entries")
    for index, (actual_value, expected) in enumerate(
        zip(categories, CATEGORIES, strict=True)
    ):
        actual = exact_object(
            actual_value, CATEGORY_KEYS, f"combat category {index}"
        )
        if actual != expected:
            fail(f"combat category differs: {actual.get('id')}")

    scenarios = root["scenarios"]
    if not isinstance(scenarios, list) or len(scenarios) != len(SCENARIOS):
        fail(f"scenarios must contain exactly {len(SCENARIOS)} entries")
    for index, (actual_value, expected) in enumerate(
        zip(scenarios, SCENARIOS, strict=True)
    ):
        actual = exact_object(
            actual_value, SCENARIO_KEYS, f"combat scenario {index}"
        )
        if actual != expected:
            fail(f"combat scenario differs: {actual.get('id')}")

    acceptance = exact_object(
        root["acceptance"], set(ACCEPTANCE), "acceptance"
    )
    if acceptance != ACCEPTANCE:
        fail("acceptance differs from the locked category comparison")
    native = exact_object(
        root["native_test"], set(NATIVE_TEST), "native_test"
    )
    if native != NATIVE_TEST:
        fail("native_test differs from the locked combat-choice replay")

    enemy = record_by_id(content, "enemies", str(baseline["enemy"]))
    if not isinstance(enemy.get("armor"), int) or enemy["armor"] <= 0:
        fail("combat baseline enemy must use positive ordinary armor")
    if any("immun" in str(key).lower() for key in enemy):
        fail("combat baseline enemy may not define an immunity override")
    area_item = record_by_id(content, "items", str(baseline["area_item"]))
    if (
        area_item.get("kind") != "consumable"
        or not isinstance(area_item.get("power"), int)
        or area_item["power"] <= 0
    ):
        fail("area item must be a damaging consumable")

    for token in (
        "CHUM_ACTION_MELEE = 9",
        "CHUM_ACTION_NONLETHAL = 10",
        "typedef struct chum_combat_choice_report",
        "game_combat_choice_selftest(",
    ):
        if token not in header:
            fail(f"public combat-choice contract is missing: {token}")
    report_match = re.search(
        r"typedef\s+struct\s+chum_combat_choice_report\s*\{"
        r"(.*?)\}\s*chum_combat_choice_report\s*;",
        header,
        flags=re.DOTALL,
    )
    if report_match is None:
        fail("chum_combat_choice_report declaration is missing")
    for field in (
        "categories",
        "scenarios",
        "comparisons",
        "optimal_winners",
        "positioning_checks",
        "resource_checks",
        "collateral_checks",
        "capture_checks",
        "ordinary_armor_checks",
    ):
        if re.search(rf"\bint\s+{field}\s*;", report_match.group(1)) is None:
            fail(f"combat-choice report field is missing: {field}")

    tactical = function_body(
        game_source, "game_event game_tactical_action("
    )
    for token in (
        "CHUM_ACTION_MELEE",
        "CHUM_ACTION_FIRE",
        "CHUM_ACTION_ITEM",
        "CHUM_ACTION_NONLETHAL",
        "battle_distance(",
        "game_standard_attack_preview(",
        "weapon_ammo",
        "game->action_points < 2",
        "target->morale",
        "surrender_enemy(",
    ):
        if token not in tactical:
            fail(f"combat category runtime is missing: {token}")
    area_runtime = function_body(
        game_source, "static game_event use_tactical_item("
    )
    for token in (
        "actor->inventory[1]--",
        "facility_add_noise(game, 12)",
        "battle_distance(",
        "friendly_damage",
        "CHUM_LOYALTY_FRIENDLY_HARM",
        "damage_enemy_from_crew(",
        "game_content_item(1)->power",
    ):
        if token not in area_runtime:
            fail(f"area-effect tradeoff is missing: {token}")
    firearm_preview = function_body(
        game_source, "bool game_standard_attack_preview("
    )
    for token in (
        "preview->distance",
        "preview->line_of_sight",
        "preview->in_range",
        "weapon_ammo",
        "game->action_points >= preview->action_cost",
    ):
        if token not in firearm_preview:
            fail(f"firearm positioning/resource guard is missing: {token}")
    damage = function_body(game_source, "bool damage_enemy(")
    if "if (!armor_piercing) damage -= enemy->armor;" not in damage:
        fail("ordinary armor resolution is missing")
    if re.search(r"\bimmun", tactical + area_runtime + damage, re.IGNORECASE):
        fail("combat runtime contains a category immunity override")

    replay = function_body(
        game_source, "bool game_combat_choice_selftest("
    )
    for token in (
        "result.categories != 4",
        "result.scenarios != 4",
        "result.comparisons != 12",
        "result.optimal_winners != 4",
        "result.positioning_checks != 4",
        "result.resource_checks != 4",
        "result.collateral_checks != 2",
        "result.capture_checks != 4",
        "result.ordinary_armor_checks != 4",
        "execute_combat_choice_set(",
        "COMBAT_CHOICE_CLOSE",
        "COMBAT_CHOICE_FIREARM",
        "COMBAT_CHOICE_AREA",
        "COMBAT_CHOICE_NONLETHAL",
        "empty-magazine scenario did not favor close combat",
        "loaded-magazine scenario did not favor firearms",
        "clustered-hostile scenario did not favor a clear area charge",
        "capture-objective scenario did not favor nonlethal restraint",
        "friendly_damage <= 0",
        "loyalty_lost <= 0",
        "captures != 1",
    ):
        if token not in replay:
            fail(f"native combat-choice coverage is missing: {token}")
    comparator_patterns = (
        r"choices\[COMBAT_CHOICE_CLOSE\]\.enemy_damage\s*<=\s*"
        r"choices\[COMBAT_CHOICE_NONLETHAL\]\.enemy_damage",
        r"choices\[COMBAT_CHOICE_AREA\]\.enemy_damage\s*<=\s*"
        r"choices\[COMBAT_CHOICE_FIREARM\]\.enemy_damage",
        r"choices\[COMBAT_CHOICE_NONLETHAL\]\.captures\s*!=\s*1",
    )
    for pattern in comparator_patterns:
        if re.search(pattern, replay) is None:
            fail(f"category-optimal comparator is missing: {pattern}")

    if NATIVE_TEST["command"] not in main_source:
        fail("combat-choice CLI command is missing")
    if "PASS combat-choices" not in main_source:
        fail("combat-choice CLI report is missing")
    handle = function_body(main_source, "void handle_key(")
    for token in (
        "game_tactical_action(game, CHUM_ACTION_FIRE)",
        "game_tactical_action(game, CHUM_ACTION_ITEM)",
        "game_tactical_action(game, CHUM_ACTION_MELEE)",
        "game_tactical_action(game, CHUM_ACTION_NONLETHAL)",
    ):
        if token not in handle:
            fail(f"combat category input route is missing: {token}")
    for token in ("ENTER/Z FIRE", "7ITEM", "Z/9 BUTT", "0TAKE"):
        if token not in render_source:
            fail(f"rendered combat category prompt is missing: {token}")
    for token in (
        "test-combat-choices:",
        "./$(BIN) --combat-choice-test",
        "combat-choice-policy:",
    ):
        if token not in makefile:
            fail(f"combat-choice Make wiring is missing: {token}")
    for token in (
        "ordinary armor",
        "make combat-choice-policy",
        "make test-combat-choices",
    ):
        if token.lower() not in readme.lower():
            fail(f"README combat-choice documentation is missing: {token}")

    if not isinstance(profile, dict) or not isinstance(
        profile.get("requirements"), list
    ):
        fail("full parity profile has no requirements list")
    profile_row = next(
        (
            row
            for row in profile["requirements"]
            if isinstance(row, dict) and row.get("id") == "CR-COMBAT-004"
        ),
        None,
    )
    if profile_row is None or profile_row.get("status") != "DONE":
        fail("CR-COMBAT-004 is not DONE in the parity profile")
    evidence = profile_row.get("evidence")
    if not isinstance(evidence, list) or not PROFILE_EVIDENCE.issubset(
        set(evidence)
    ):
        fail("CR-COMBAT-004 evidence is incomplete")
    policy_path = "packaging/combat-choice-policy.json"
    if not isinstance(provenance, dict) or (
        policy_path not in provenance.get("required_archive_paths", [])
    ):
        fail("release provenance does not require the combat-choice policy")
    if f'"{policy_path}"' not in package_source:
        fail("release package omits the combat-choice policy")

    return {
        "categories": len(categories),
        "scenarios": len(scenarios),
        "comparisons": int(acceptance["comparisons"]),
        "optimal": int(acceptance["optimal_winners"]),
        "positioning": int(acceptance["positioning_checks"]),
        "resources": int(acceptance["resource_checks"]),
        "collateral": int(acceptance["collateral_checks"]),
        "capture": int(acceptance["capture_checks"]),
        "ordinary_armor": int(acceptance["ordinary_armor_checks"]),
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
            content=json.loads(
                (root / "content/campaign.json").read_text(encoding="utf-8")
            ),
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
        print(f"combat choice policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS combat-choice-policy "
        f"categories={report['categories']} scenarios={report['scenarios']} "
        f"comparisons={report['comparisons']} optimal={report['optimal']} "
        f"positioning={report['positioning']} resources={report['resources']} "
        f"collateral={report['collateral']} capture={report['capture']} "
        f"ordinary-armor={report['ordinary_armor']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
