#!/usr/bin/env python3
"""Validate deterministic encounter-awareness combat contracts."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from typing import Any


EXPECTED_TUNING = {
    "ambush_multiplier": {"numerator": 5, "denominator": 2},
    "wake_bubble": {
        "noise_divisor": 4,
        "minimum_radius": 1,
        "no_weapon_noise": 8,
    },
    "panic_fire": {"morale_divisor": 4},
    "killzone": {"defeat_threshold": 2, "radius": 1},
}
EXPECTED_RULES = {
    "crew_damage_only": True,
    "surviving_target_alerts": True,
    "unaware_preview_matches": True,
    "wake_uses_target_cell": True,
    "facility_noise_gate_preserved": True,
    "panic_clamps_morale": True,
    "minimum_damage_preserved": True,
    "defeats_remain_anchored": True,
    "surrenders_excluded": True,
    "retreat_unaffected": True,
    "new_persistent_fields": 0,
    "next_random_calls": 6,
}
EXPECTED_NATIVE = {
    "function": "game_encounter_awareness_selftest",
    "command": "--encounter-awareness-test",
    "make_target": "test-encounter-awareness",
    "ambush_checks": 4,
    "preview_checks": 1,
    "wake_checks": 2,
    "panic_checks": 2,
    "killzone_checks": 2,
    "deterministic_replays": 1,
    "roundtrips": 1,
    "replay_digest": "18ad78bb",
}
EXPECTED_OUTPUT = (
    "PASS encounter-awareness ambush=4 preview=1 wake=2 "
    "panic=2 killzones=2 deterministic=1 roundtrips=1 "
    "hash=18ad78bb\n"
)
SUPPORT_PATHS = (
    "docs/encounter-awareness.md",
    "packaging/encounter-awareness-policy.json",
)


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    if set(value) != keys:
        fail(f"{label} keys differ")
    return value


def function_body(source: str, marker: str) -> str:
    start = source.find(marker)
    if start < 0:
        fail(f"function is missing: {marker}")
    brace = source.find("{", start + len(marker))
    if brace < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    for index in range(brace, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[brace : index + 1]
    fail(f"function body is unterminated: {marker}")


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing[0]}")


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    makefile: str,
    document: str,
    combat_document: str,
    runner_document: str,
    package_source: str,
    provenance: object,
) -> dict[str, int]:
    checked = exact_object(
        policy,
        {
            "schema_version",
            "requirement_id",
            "tuning",
            "rules",
            "native_test",
        },
        "encounter awareness policy",
    )
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-COMBAT-011":
        fail("requirement_id differs")
    if checked["tuning"] != EXPECTED_TUNING:
        fail("encounter awareness tuning differs")
    if checked["rules"] != EXPECTED_RULES:
        fail("encounter awareness rule contract differs")
    if checked["native_test"] != EXPECTED_NATIVE:
        fail("encounter awareness native-test contract differs")

    require_tokens(
        header,
        (
            "#define CHUM_AMBUSH_DAMAGE_NUMERATOR 5",
            "#define CHUM_AMBUSH_DAMAGE_DENOMINATOR 2",
            "#define CHUM_WAKE_NOISE_DIVISOR 4",
            "#define CHUM_ATTACK_NO_WEAPON_NOISE 8",
            "#define CHUM_PANIC_DAMAGE_DIVISOR 4",
            "#define CHUM_KILLZONE_DEFEAT_THRESHOLD 2",
            "#define CHUM_KILLZONE_RADIUS 1",
            "#define GAME_EXPECTED_ENCOUNTER_AWARENESS_CRC "
            "UINT32_C(0x18ad78bb)",
            "typedef struct chum_encounter_awareness_report {",
            "bool game_encounter_awareness_selftest(",
        ),
        "encounter awareness header",
    )

    core_damage = function_body(
        game_source, "static bool damage_enemy(game_state *game"
    )
    if "CHUM_AMBUSH_DAMAGE" in core_damage:
        fail("environmental damage entered the crew ambush resolver")
    require_tokens(
        core_damage,
        (
            "if (!armor_piercing) damage -= enemy->armor;",
            "if (battle_cover_at(game, enemy->x, enemy->y)) damage -= 2;",
            "if (enemy->status == CHUM_STATUS_MARKED) damage += 3;",
            "if (damage < 1) damage = 1;",
        ),
        "shared hostile damage",
    )

    ambush = function_body(
        game_source, "static bool damage_enemy_from_crew("
    )
    require_tokens(
        ambush,
        (
            "unaware = game->enemies[enemy_index].alert == 0;",
            "raw_damage = raw_damage * CHUM_AMBUSH_DAMAGE_NUMERATOR /",
            "CHUM_AMBUSH_DAMAGE_DENOMINATOR;",
            "ended = damage_enemy(",
            "game->enemies[enemy_index].alert = 1;",
        ),
        "crew ambush resolver",
    )

    wake = function_body(
        game_source, "static void wake_hostiles_near("
    )
    require_tokens(
        wake,
        (
            "maximum_int(1, noise / CHUM_WAKE_NOISE_DIVISOR)",
            "battle_distance(",
            "target_x, target_y, enemy->x, enemy->y) <= radius",
            "enemy->alert = 1;",
        ),
        "target-cell wake bubble",
    )
    resolved = function_body(
        game_source, "static bool resolve_crew_attack_damage("
    )
    require_tokens(
        resolved,
        (
            "target_x = game->enemies[enemy_index].x;",
            "damage_enemy_from_crew(",
            "wake_hostiles_near(game, target_x, target_y, noise);",
        ),
        "crew attack wake resolution",
    )

    preview = function_body(
        game_source, "bool game_standard_attack_preview("
    )
    require_tokens(
        preview,
        (
            "if (target->alert == 0)",
            "raw_min = raw_min * CHUM_AMBUSH_DAMAGE_NUMERATOR /",
            "raw_max = raw_max * CHUM_AMBUSH_DAMAGE_NUMERATOR /",
            "preview->damage_min = maximum_int(1, raw_min + modifier);",
            "preview->damage_max = maximum_int(1, raw_max + modifier);",
        ),
        "unaware shot preview",
    )

    panic = function_body(
        game_source, "static int panic_fire_damage("
    )
    require_tokens(
        panic,
        (
            "archetype->morale <= 0",
            "morale = clamp_int(enemy->morale, 0, archetype->morale);",
            "raw_damage * (archetype->morale - morale) /",
            "(CHUM_PANIC_DAMAGE_DIVISOR * archetype->morale)",
        ),
        "panic fire",
    )
    hostile_turn = function_body(
        game_source, "static void enemy_turn(game_state *game)"
    )
    if hostile_turn.count("panic_fire_damage(") != 2:
        fail("both hostile raw-damage paths must use panic fire")
    if hostile_turn.count("damage_enemy(game, index") != 2:
        fail("burning damage paths must remain on the shared resolver")
    require_tokens(
        hostile_turn,
        (
            "if (game->facility_noise < 8",
            "enemy->alert = 1;",
            "damage = panic_fire_damage(",
        ),
        "hostile awareness and panic fire",
    )

    killzone = function_body(
        game_source, "static bool battle_cell_killzone("
    )
    require_tokens(
        killzone,
        (
            "enemy->hp != 0 || enemy->surrendered",
            "CHUM_KILLZONE_RADIUS",
            "CHUM_KILLZONE_DEFEAT_THRESHOLD",
        ),
        "derived killzone cells",
    )
    approach = function_body(
        game_source, "static void move_enemy_toward("
    )
    require_tokens(
        approach,
        (
            "improving_candidates",
            "improving_killzones",
            "improving_candidates == improving_killzones",
            "battle_cell_killzone(game, next_x, next_y)",
        ),
        "killzone approach routing",
    )
    retreat = function_body(
        game_source, "static bool move_enemy_away("
    )
    if "battle_cell_killzone" in retreat:
        fail("retreat movement must remain independent of killzones")

    require_tokens(
        function_body(game_source, "static bool trigger_overwatch("),
        ("resolve_crew_attack_damage(", "weapon->noise"),
        "overwatch awareness",
    )
    require_tokens(
        function_body(game_source, "static bool companion_fire("),
        ("resolve_crew_attack_damage(", "weapon->noise"),
        "companion awareness",
    )
    require_tokens(
        function_body(game_source, "game_event game_spell_cast("),
        (
            "resolve_crew_attack_damage(",
            "CHUM_ATTACK_NO_WEAPON_NOISE",
            "wake_hostiles_near(",
        ),
        "spell awareness",
    )
    require_tokens(
        function_body(game_source, "static game_event use_tactical_item("),
        (
            "damage_enemy_from_crew(",
            "resolve_crew_attack_damage(",
            "CHUM_ATTACK_NO_WEAPON_NOISE",
        ),
        "item awareness",
    )
    tactical = function_body(
        game_source, "game_event game_tactical_action("
    )
    require_tokens(
        tactical,
        (
            "resolve_crew_attack_damage(",
            "damage_enemy_from_crew(",
            "wake_hostiles_near(",
            "preview.noise",
            "CHUM_ATTACK_NO_WEAPON_NOISE",
        ),
        "crew tactical awareness",
    )

    rng_bodies = (
        ("int game_standard_attack_raw_damage(", 1),
        ("static void enemy_turn(game_state *game)", 1),
        ("game_event game_spell_cast(", 2),
        ("game_event game_tactical_action(", 1),
        ("static bool matrix_program_succeeds(", 1),
    )
    if game_source.count("next_random(game)") != 6:
        fail("deterministic RNG call inventory differs")
    for marker, count in rng_bodies:
        if function_body(game_source, marker).count("next_random(game)") != count:
            fail(f"deterministic RNG placement differs: {marker}")
    for helper in (ambush, wake, resolved, panic, killzone, approach):
        if "next_random" in helper:
            fail("encounter awareness helpers must be RNG-free")

    state = function_body(header, "typedef struct game_state {")
    if any(
        token in state
        for token in ("ambush", "killzone", "panic_fire", "wake_radius")
    ):
        fail("encounter awareness added persistent state")

    replay = function_body(
        game_source, "bool game_encounter_awareness_selftest("
    )
    require_tokens(
        replay,
        (
            "result.ambush_checks != 4",
            "result.preview_checks != 1",
            "result.wake_checks != 2",
            "result.panic_checks != 2",
            "result.killzone_checks != 2",
            "memcmp(first_payload, second_payload, GAME_SAVE_BYTES)",
            "game_save_decode(",
            "result.replay_hash = kilixstate_crc32(",
            "result.canonical_roundtrips != 1",
        ),
        "native encounter awareness replay",
    )
    require_tokens(
        main_source,
        (
            "static int encounter_awareness_test(void)",
            'strcmp(argv[1], "--encounter-awareness-test")',
            "GAME_EXPECTED_ENCOUNTER_AWARENESS_CRC",
            "PASS encounter-awareness ambush=%d preview=%d wake=%d",
        ),
        "encounter awareness CLI",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--encounter-awareness-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("encounter awareness replay must run before graphics initialization")

    require_tokens(
        makefile,
        (
            "ENCOUNTER_AWARENESS_POLICY :=",
            "ENCOUNTER_AWARENESS_CHECKER :=",
            "test-encounter-awareness:",
            "./$(BIN) --encounter-awareness-test",
            "tests/test_encounter_awareness_policy.py",
            "encounter-awareness-policy:",
        ),
        "encounter awareness build wiring",
    )
    require_tokens(
        document,
        (
            "# Encounter Awareness",
            "multiplies raw damage by `5 / 2`",
            "weapon noise divided by four",
            "uses noise 8",
            "up to one quarter",
            "at least two",
            "adds no random draws and no persistent fields",
            "make test-encounter-awareness",
            "./chumrunner --encounter-awareness-test",
        ),
        "encounter awareness guide",
    )
    require_tokens(
        combat_document,
        (
            "anchored defeats now shape later approach movement",
            "morale-based panic fire",
            "local wake radius",
        ),
        "combat cadence awareness note",
    )
    require_tokens(
        runner_document,
        (
            "Autonomous companion shots use the same encounter-awareness rules",
            "one-time ambush multiplier",
            "Hostile killzone routing",
        ),
        "runner AI awareness note",
    )
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits encounter awareness support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "encounter awareness release package",
    )
    return {
        "tuning_constants": 8,
        "rules": len(EXPECTED_RULES),
        "replay_checks": sum(
            int(EXPECTED_NATIVE[key])
            for key in (
                "ambush_checks",
                "preview_checks",
                "wake_checks",
                "panic_checks",
                "killzone_checks",
                "deterministic_replays",
                "roundtrips",
            )
        ),
        "rng_calls": game_source.count("next_random(game)"),
        "archive_support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"encounter awareness binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"awareness-{environment_label}",
            "LOGNAME": f"awareness-{environment_label}",
            "HOSTNAME": f"awareness-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-awareness-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--encounter-awareness-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "encounter awareness replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("encounter awareness replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("encounter awareness replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("encounter awareness process replays are not byte-identical")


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
            load_json(args.policy, "encounter awareness policy"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=(root / "src/game.c").read_text(encoding="utf-8"),
            main_source=(root / "src/main.c").read_text(encoding="utf-8"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            document=(root / "docs/encounter-awareness.md").read_text(
                encoding="utf-8"
            ),
            combat_document=(root / "docs/combat-cadence.md").read_text(
                encoding="utf-8"
            ),
            runner_document=(root / "docs/runner-ai.md").read_text(
                encoding="utf-8"
            ),
            package_source=(root / "tools/package_release.py").read_text(
                encoding="utf-8"
            ),
            provenance=load_json(
                root / "packaging/release-provenance.json",
                "release provenance",
            ),
        )
        if args.binary is not None:
            verify_binary_replays(args.binary)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL encounter-awareness-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS encounter-awareness-policy "
        f"tuning={counts['tuning_constants']} "
        f"rules={counts['rules']} replay={counts['replay_checks']} "
        f"rng={counts['rng_calls']} "
        f"archive-support={counts['archive_support']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
