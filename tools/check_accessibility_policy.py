#!/usr/bin/env python3
"""Validate Chumrunner's accessibility settings and acceptance evidence."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "config",
    "features",
    "automated_test",
    "manual_checklist",
}
CONFIG_KEYS = {
    "path",
    "version",
    "format",
    "transactional",
    "required_keys",
}
FEATURE_KEYS = {
    "text_speed",
    "battle_speed",
    "scalable_ui",
    "color_independent",
    "reduced_effects",
    "hold_toggle",
    "tactical_assist",
}
AUTOMATED_KEYS = {
    "function",
    "command",
    "config_command",
    "make_target",
    "settings",
    "text_speeds",
    "battle_speeds",
    "story_modes",
    "modes",
    "viewports",
    "render_walks",
    "goldens",
}
MANUAL_KEYS = {"document", "scenarios"}

EXPECTED_CONFIG = {
    "path": "accessibility.cfg",
    "version": 1,
    "format": "exact-key-value",
    "transactional": True,
    "required_keys": [
        "version",
        "text-speed",
        "battle-speed",
        "reduced-motion",
        "reduced-flash",
        "hold-actions",
        "tactical-assist",
    ],
}
EXPECTED_FEATURES = {
    "text_speed": {
        "values": ["slow", "normal", "fast", "instant"],
        "default": "instant",
        "characters_per_tick": ["1/2", "2", "4", "all"],
        "story_modes": ["dialogue", "cinematic", "interlude"],
        "first_confirm_reveals_all": True,
    },
    "battle_speed": {
        "values": ["deliberate", "normal", "fast"],
        "default": "normal",
        "presentation_ticks": [24, 12, 4],
        "changes_gameplay_result": False,
    },
    "scalable_ui": {
        "logical_size": [320, 240],
        "viewports": [[640, 400], [960, 540], [1280, 800]],
        "scale_policy": "pixel-art-integer-with-fractional-fit",
        "modes": 13,
        "render_walks": 39,
    },
    "color_independent": {
        "world_prop_cues": [
            "npc-silhouette",
            "transit-kiosk",
            "matrix-jack",
            "exit-arrow",
            "objective-terminal",
            "safehouse-canopy",
            "courier-spine",
            "exchange-ferry-ready-arcade",
            "ambient-resident-activity",
        ],
        "active_party_cue": "chevron-and-border",
        "opportunity_cues": ["open-diamond", "framed-tick"],
        "condition_meter_labels": ["H", "S"],
        "selection_marker": ">",
        "tactical_text": [
            "target",
            "hit",
            "damage",
            "range",
            "armor",
            "noise",
            "action-points",
            "alert",
            "condition",
            "status",
        ],
    },
    "reduced_effects": {
        "reduced_motion": [
            "cinematic-camera",
            "walk-cycle",
            "world-ambient-animation",
            "weapon-recoil",
            "projectiles",
            "hit-pose",
        ],
        "reduced_flash": ["world-shake"],
        "checks": 2,
    },
    "hold_toggle": {
        "action": "cinematic-skip",
        "values": ["hold", "toggle"],
        "default": "hold",
        "keyboard_prompt_switches": True,
        "controller_prompt_switches": True,
    },
    "tactical_assist": {
        "values": ["preview", "quick"],
        "default": "preview",
        "preview": "aim-forecast-confirm",
        "quick": "current-target-forecast-and-fire",
        "turn_based": True,
    },
}
EXPECTED_GOLDENS = [
    {"id": "small", "size": [640, 400], "crc32": "d118a269"},
    {"id": "medium", "size": [960, 540], "crc32": "51d6ef22"},
    {"id": "large", "size": [1280, 800], "crc32": "27f44a30"},
    {
        "id": "tactical-symbols",
        "size": [960, 540],
        "crc32": "a8e42ff9",
    },
    {
        "id": "reduced-effects",
        "size": [960, 540],
        "crc32": "af44ff9f",
    },
]
EXPECTED_AUTOMATED = {
    "function": "accessibility_test",
    "command": "--accessibility-test build/accessibility",
    "config_command": "--accessibility-check accessibility.cfg",
    "make_target": "test-accessibility",
    "settings": 6,
    "text_speeds": 4,
    "battle_speeds": 3,
    "story_modes": 3,
    "modes": 13,
    "viewports": 3,
    "render_walks": 39,
    "goldens": EXPECTED_GOLDENS,
}
EXPECTED_MANUAL = {
    "document": "docs/accessibility-checklist.md",
    "scenarios": [
        "progressive-text-and-reveal",
        "battle-presentation-speed",
        "small-medium-large-layout",
        "prop-and-status-without-color",
        "reduced-motion-and-shake",
        "hold-and-toggle-skip",
        "preview-and-quick-tactical-confirmation",
        "keyboard-and-controller-prompts",
    ],
}
EXPECTED_CFG = {
    "version": "1",
    "text-speed": "instant",
    "battle-speed": "normal",
    "reduced-motion": "false",
    "reduced-flash": "false",
    "hold-actions": "hold",
    "tactical-assist": "preview",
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


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def parse_config(source: str) -> dict[str, str]:
    entries: dict[str, str] = {}
    for line_number, raw in enumerate(source.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.count("=") != 1:
            fail(f"accessibility line {line_number} is not key=value")
        key, value = (part.strip() for part in line.split("=", 1))
        if not key or not value or key in entries:
            fail(f"accessibility line {line_number} is invalid or duplicate")
        entries[key] = value
    return entries


def profile_requirement(profile: object, identifier: str) -> dict[str, Any]:
    if not isinstance(profile, dict):
        fail("parity profile must be an object")
    requirements = profile.get("requirements")
    if not isinstance(requirements, list):
        fail("parity profile requirements must be a list")
    matches = [
        item
        for item in requirements
        if isinstance(item, dict) and item.get("id") == identifier
    ]
    if len(matches) != 1:
        fail(f"parity profile must contain one {identifier} record")
    return matches[0]


def validate(
    policy: object,
    *,
    config_source: str,
    accessibility_header: str,
    accessibility_source: str,
    game_header: str,
    game_source: str,
    input_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    checklist: str,
    profile: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "accessibility policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-PROD-005":
        fail("requirement_id must be CR-PROD-005")
    exact_object(root["config"], CONFIG_KEYS, "accessibility config")
    if root["config"] != EXPECTED_CONFIG:
        fail("accessibility config contract differs")
    exact_object(root["features"], FEATURE_KEYS, "accessibility features")
    if root["features"] != EXPECTED_FEATURES:
        fail("accessibility feature contract differs")
    exact_object(
        root["automated_test"], AUTOMATED_KEYS, "automated acceptance"
    )
    if root["automated_test"] != EXPECTED_AUTOMATED:
        fail("automated accessibility contract differs")
    exact_object(
        root["manual_checklist"], MANUAL_KEYS, "manual checklist"
    )
    if root["manual_checklist"] != EXPECTED_MANUAL:
        fail("manual accessibility checklist contract differs")
    if parse_config(config_source) != EXPECTED_CFG:
        fail("accessibility.cfg defaults differ")

    require_tokens(
        accessibility_header,
        (
            "#define GAME_ACCESSIBILITY_CONFIG_VERSION 1",
            "typedef struct game_accessibility_settings",
            "game_accessibility_load_config(",
            "game_accessibility_apply(",
            "game_accessibility_visible_characters(",
            "game_accessibility_current_text_complete(",
        ),
        "accessibility API",
    )
    require_tokens(
        accessibility_source,
        (
            "game_accessibility_settings candidate",
            "*settings = candidate",
            "ACCESSIBILITY_FIELD_COUNT = 7",
            "GAME_TEXT_SPEED_SLOW",
            "GAME_TEXT_SPEED_INSTANT",
            "GAME_BATTLE_SPEED_DELIBERATE",
            "GAME_BATTLE_SPEED_FAST",
            "GAME_HOLD_ACTIONS_TOGGLE",
            "GAME_TACTICAL_ASSIST_QUICK",
            "ticks / UINT64_C(2)",
            "ticks * UINT64_C(2)",
            "ticks * UINT64_C(4)",
        ),
        "accessibility runtime",
    )
    require_tokens(
        game_header,
        (
            "GAME_TEXT_SPEED_SLOW = 0",
            "GAME_TEXT_SPEED_INSTANT = 3",
            "GAME_BATTLE_SPEED_DELIBERATE = 0",
            "GAME_BATTLE_SPEED_FAST = 2",
            "GAME_HOLD_ACTIONS_HOLD = 0",
            "GAME_HOLD_ACTIONS_TOGGLE = 1",
            "GAME_TACTICAL_ASSIST_PREVIEW = 0",
            "GAME_TACTICAL_ASSIST_QUICK = 1",
            "GAME_EXPECTED_ACCESSIBILITY_SMALL_CRC",
            "GAME_EXPECTED_ACCESSIBILITY_REDUCED_CRC",
            "GAME_EXPECTED_WORLD_AMBIENT_RENDER_CRC",
            "GAME_EXPECTED_WORLD_OCCLUSION_RENDER_CRC",
            "GAME_EXPECTED_CLINIC_RENDER_CRC",
            "GAME_EXPECTED_IDENTITY_RENDER_CRC",
        ),
        "accessibility state",
    )
    require_tokens(
        game_source,
        (
            "presentation_step =",
            "GAME_BATTLE_SPEED_DELIBERATE",
            "GAME_BATTLE_SPEED_FAST",
            "game_accessibility_reset_text(game)",
            "GAME_TACTICAL_ASSIST_QUICK",
            "result.transient_fields = 33",
        ),
        "accessibility game behavior",
    )
    require_tokens(
        input_source,
        (
            '"HOLD SKIP"',
            'return "TOGGLE SKIP"',
        ),
        "hold and toggle command labels",
    )
    require_tokens(
        main_source,
        (
            "int accessibility_test(",
            "accessibility_text_speed_selftest(",
            "accessibility_battle_speed_selftest(",
            "accessibility_story_mode_selftest(",
            "accessibility_hold_toggle_selftest(",
            "accessibility_tactical_assist_selftest(",
            "accessibility_all_mode_render_selftest(",
            "world ambient reduced-motion freeze",
            '"clinic-interior"',
            '"identity-families"',
            '"null-market-landmarks"',
            '"null-market-landmarks-encounter"',
            '"null-market-ferry"',
            "--accessibility-test",
            "--accessibility-check",
            "--accessibility",
            "PASS accessibility settings=6 text-speeds=4 battle-speeds=3",
            "0.66.0",
        ),
        "accessibility CLI acceptance",
    )
    require_tokens(
        render_source,
        (
            "revealed_lines(",
            "game_accessibility_visible_characters(",
            "draw_world_prop(",
            "draw_contact_actor(",
            "draw_area_identity_layer(",
            "environment_cell(",
            '"district-native"',
            "draw_district_environment_tile(",
            "draw_district_ambient_layer(",
            "collect_null_market_depth_items(",
            "draw_null_market_resident(",
            "draw_scrolling_world_depth_layer(",
            "draw_tactical_world_depth_layer(",
            "district_ambient_phase(",
            "physical_actor_cell(",
            "portrait_cell(",
            "draw_runner_identity_overlay(",
            "draw_enemy_role_overlay(",
            "draw_actor_vital_bar(",
            "case 'N':",
            "case 'T':",
            "case 'J':",
            "case 'E':",
            "case 'I':",
            "draw_world_party_rail(",
            '"H"',
            '"S"',
            "!game->accessibility_reduced_flash",
            "!game->cinematic_reduced_motion",
            "KI_TD_SCALE_PIXEL_ART",
            "spec.minimum_scale = 0.5f",
        ),
        "accessible rendering",
    )
    require_tokens(
        makefile,
        (
            "ACCESSIBILITY_POLICY :=",
            "ACCESSIBILITY_CHECKER :=",
            "NATIVE_ENVIRONMENT_GENERATOR :=",
            "test-accessibility:",
            "native-environment:",
            "accessibility-policy:",
            "$(ACCESSIBILITY_CHECKER)",
            "./$(BIN) --accessibility-test build/accessibility",
            "./$(BIN) --accessibility-check accessibility.cfg",
            "chumrunner-0.66.0.tar.gz",
        ),
        "accessibility build wiring",
    )
    require_tokens(
        readme,
        (
            "`accessibility.cfg`",
            "`./chumrunner --accessibility FILE`",
            "docs/accessibility-checklist.md",
            "packaging/accessibility-policy.json",
            "make test-accessibility",
        ),
        "accessibility documentation",
    )
    require_tokens(
        checklist,
        (
            "# Accessibility Checklist",
            "progressive text",
            "640x400",
            "1280x800",
            "no required state is communicated by color alone",
            "reduced motion",
            "hold",
            "toggle",
            "preview",
            "quick",
            "make test-accessibility",
            "Physical-device checks",
        ),
        "manual accessibility checklist",
    )

    requirement = profile_requirement(profile, "CR-PROD-005")
    if requirement.get("status") != "DONE":
        fail("CR-PROD-005 is not sealed DONE in the parity profile")
    evidence = requirement.get("evidence")
    required_evidence = {
        "accessibility.cfg",
        "src/accessibility.h",
        "src/accessibility.c",
        "src/game.h",
        "src/game.c",
        "src/input.c",
        "src/main.c",
        "src/render.c",
        "docs/accessibility-checklist.md",
        "packaging/accessibility-policy.json",
        "tools/check_accessibility_policy.py",
        "tests/test_accessibility_policy.py",
        "Makefile",
    }
    if not isinstance(evidence, list) or not required_evidence.issubset(
        set(evidence)
    ):
        fail("CR-PROD-005 parity evidence is incomplete")

    archive_requirements = {
        "accessibility.cfg",
        "docs/accessibility-checklist.md",
        "packaging/accessibility-policy.json",
    }
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if not isinstance(archive_paths, list) or not archive_requirements.issubset(
        set(archive_paths)
    ):
        fail("release provenance omits accessibility artifacts")
    for path in archive_requirements:
        if f'"{path}"' not in package_source:
            fail(f"release package omits accessibility artifact: {path}")

    return {
        "settings": 6,
        "text_speeds": 4,
        "battle_speeds": 3,
        "story_modes": 3,
        "modes": 13,
        "viewports": 3,
        "renders": 39,
        "goldens": len(EXPECTED_GOLDENS),
        "cues": len(
            EXPECTED_FEATURES["color_independent"]["world_prop_cues"]
        ),
        "reduced_checks": 2,
        "hold_modes": 2,
        "tactical_assists": 2,
        "manual_scenarios": len(EXPECTED_MANUAL["scenarios"]),
    }


def load_json(path: Path) -> object:
    return json.loads(path.read_text(encoding="utf-8"))


def check(policy_path: Path, project_root: Path) -> dict[str, int]:
    project = project_root.resolve()
    return validate(
        load_json(policy_path.resolve()),
        config_source=(project / "accessibility.cfg").read_text(
            encoding="utf-8"
        ),
        accessibility_header=(project / "src/accessibility.h").read_text(
            encoding="utf-8"
        ),
        accessibility_source=(project / "src/accessibility.c").read_text(
            encoding="utf-8"
        ),
        game_header=(project / "src/game.h").read_text(encoding="utf-8"),
        game_source=read_source(project, "src/game.c"),
        input_source=(project / "src/input.c").read_text(encoding="utf-8"),
        main_source=read_source(project, "src/main.c"),
        render_source=read_source(project, "src/render.c"),
        makefile=(project / "Makefile").read_text(encoding="utf-8"),
        readme=(project / "README.md").read_text(encoding="utf-8"),
        checklist=(project / "docs/accessibility-checklist.md").read_text(
            encoding="utf-8"
        ),
        profile=load_json(project / "packaging/full-parity-profile.json"),
        provenance=load_json(project / "packaging/release-provenance.json"),
        package_source=(project / "tools/package_release.py").read_text(
            encoding="utf-8"
        ),
    )


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate Chumrunner's accessibility policy"
    )
    parser.add_argument(
        "policy", type=Path, help="path to accessibility-policy.json"
    )
    parser.add_argument(
        "--project-root",
        type=Path,
        default=Path("."),
        help="project root containing source and policies",
    )
    args = parser.parse_args()
    try:
        result = check(args.policy, args.project_root)
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"FAIL accessibility-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS accessibility-policy "
        f"settings={result['settings']} "
        f"text={result['text_speeds']} battle={result['battle_speeds']} "
        f"modes={result['modes']} viewports={result['viewports']} "
        f"renders={result['renders']} goldens={result['goldens']} "
        f"cues={result['cues']} reduced={result['reduced_checks']} "
        f"hold={result['hold_modes']} tactical={result['tactical_assists']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
