#!/usr/bin/env python3
"""Validate deterministic live physical-combat cadence and release evidence."""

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

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "command",
    "document",
    "clock",
    "rules",
    "presentation",
    "restore",
    "replay",
    "acceptance",
}
CLOCK_KEYS = {
    "update_hz",
    "phase_ticks",
    "phase_milliseconds",
    "default_mode",
}
RULE_KEYS = {
    "idle_hostile_phase",
    "autonomous_companion_phase",
    "action_point_budget",
    "live_ap_exhaustion_advances",
    "tactical_pause_key",
    "pause_preserves_partial_window",
    "paused_ap_exhaustion_resumes",
    "battle_speed_is_presentation_only",
    "shared_damage_model",
    "combat_linked_matrix_cycle_advances_physical_phase",
    "matrix_operator_is_immobile_and_unavailable",
    "matrix_companions_defend_the_host",
    "matrix_tactical_pause_cannot_hold_host_phase",
    "matrix_host_down_forces_dumpshock",
    "matrix_spoof_suppresses_linked_hostiles",
    "matrix_operator_target_is_dynamic",
    "matrix_host_cover_is_local",
    "matrix_operator_cannot_overwatch",
    "matrix_dumpshock_event_propagates",
    "matrix_host_trace_synchronizes",
    "matrix_final_ap_objective_survives_physical_victory",
}
PRESENTATION_KEYS = {
    "location",
    "semantic_mode_label",
    "phase_progress_meter",
    "round_and_action_points",
    "facility_noise",
    "target_vitals_anchored",
}
RESTORE_KEYS = {
    "cadence_ticks",
    "tactical_pause",
    "fresh_window_after_restore",
}
REPLAY_KEYS = {
    "idle_phases",
    "deterministic_pairs",
    "pause_checks",
    "resume_checks",
    "action_point_bridges",
    "speed_profiles",
    "canonical_roundtrips",
    "matrix_host_phases",
    "matrix_pause_checks",
    "matrix_operator_checks",
    "overwatch_checks",
    "matrix_spoof_checks",
    "matrix_dumpshocks",
    "matrix_completion_checks",
    "matrix_roundtrips",
}
ACCEPTANCE_KEYS = {
    "make_target",
    "headless_before_graphics",
    "deterministic_process_pairs",
    "archive_replay",
    "archive_support_files",
}
EXPECTED_CLOCK = {
    "update_hz": 30,
    "phase_ticks": 24,
    "phase_milliseconds": 800,
    "default_mode": "live",
}
EXPECTED_RULES = {
    "idle_hostile_phase": True,
    "autonomous_companion_phase": True,
    "action_point_budget": 3,
    "live_ap_exhaustion_advances": True,
    "tactical_pause_key": "T",
    "pause_preserves_partial_window": True,
    "paused_ap_exhaustion_resumes": True,
    "battle_speed_is_presentation_only": True,
    "shared_damage_model": True,
    "combat_linked_matrix_cycle_advances_physical_phase": True,
    "matrix_operator_is_immobile_and_unavailable": True,
    "matrix_companions_defend_the_host": True,
    "matrix_tactical_pause_cannot_hold_host_phase": True,
    "matrix_host_down_forces_dumpshock": True,
    "matrix_spoof_suppresses_linked_hostiles": True,
    "matrix_operator_target_is_dynamic": True,
    "matrix_host_cover_is_local": True,
    "matrix_operator_cannot_overwatch": True,
    "matrix_dumpshock_event_propagates": True,
    "matrix_host_trace_synchronizes": True,
    "matrix_final_ap_objective_survives_physical_victory": True,
}
EXPECTED_PRESENTATION = {
    "location": "off-playfield-party-rail",
    "semantic_mode_label": True,
    "phase_progress_meter": True,
    "round_and_action_points": True,
    "facility_noise": True,
    "target_vitals_anchored": True,
}
EXPECTED_RESTORE = {
    "cadence_ticks": "transient-reset-zero",
    "tactical_pause": "transient-reset-live",
    "fresh_window_after_restore": True,
}
EXPECTED_REPLAY = {
    "idle_phases": 1,
    "deterministic_pairs": 1,
    "pause_checks": 1,
    "resume_checks": 1,
    "action_point_bridges": 2,
    "speed_profiles": 3,
    "canonical_roundtrips": 1,
    "matrix_host_phases": 1,
    "matrix_pause_checks": 1,
    "matrix_operator_checks": 1,
    "overwatch_checks": 2,
    "matrix_spoof_checks": 1,
    "matrix_dumpshocks": 7,
    "matrix_completion_checks": 2,
    "matrix_roundtrips": 1,
}
EXPECTED_ACCEPTANCE = {
    "make_target": "test-combat-cadence",
    "headless_before_graphics": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "archive_support_files": 2,
}
EXPECTED_OUTPUT = (
    "PASS combat-cadence hz=30 phase-ticks=24 idle=1 "
    "deterministic=1 pauses=1 resumes=1 ap-bridge=2 "
    "speeds=3 roundtrips=1 matrix-host=1 matrix-pause=1 "
    "matrix-operator=1 overwatch=2 matrix-spoof=1 dumpshock=7 "
    "matrix-completion=2 matrix-roundtrips=1\n"
)
SUPPORT_PATHS = (
    "docs/combat-cadence.md",
    "packaging/combat-cadence-policy.json",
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


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing}")


def function_body(source: str, marker: str) -> str:
    start = source.find(marker)
    if start < 0:
        fail(f"function is missing: {marker}")
    brace = source.find("{", start)
    if brace < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    quote = ""
    escaped = False
    for index in range(brace, len(source)):
        character = source[index]
        if quote:
            if escaped:
                escaped = False
            elif character == "\\":
                escaped = True
            elif character == quote:
                quote = ""
        elif character in {'"', "'"}:
            quote = character
        elif character == "{":
            depth += 1
        elif character == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    input_source: str,
    makefile: str,
    readme: str,
    document: str,
    save_policy: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "combat cadence policy")
    if root["schema_version"] != 1:
        fail("combat cadence policy schema must be 1")
    if root["requirement_id"] != "CR-COMBAT-008":
        fail("combat cadence requirement ID differs")
    if root["command"] != "--combat-cadence-test":
        fail("combat cadence command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("combat cadence document differs")

    clock = exact_object(root["clock"], CLOCK_KEYS, "combat clock")
    rules = exact_object(root["rules"], RULE_KEYS, "combat cadence rules")
    presentation = exact_object(
        root["presentation"], PRESENTATION_KEYS,
        "combat cadence presentation",
    )
    restore = exact_object(
        root["restore"], RESTORE_KEYS, "combat cadence restore"
    )
    replay = exact_object(
        root["replay"], REPLAY_KEYS, "combat cadence replay"
    )
    acceptance = exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "combat cadence acceptance"
    )
    if clock != EXPECTED_CLOCK:
        fail("combat clock contract differs")
    if rules != EXPECTED_RULES:
        fail("combat cadence rule contract differs")
    if presentation != EXPECTED_PRESENTATION:
        fail("combat cadence presentation contract differs")
    if restore != EXPECTED_RESTORE:
        fail("combat cadence restore contract differs")
    if replay != EXPECTED_REPLAY:
        fail("combat cadence replay contract differs")
    if acceptance != EXPECTED_ACCEPTANCE:
        fail("combat cadence acceptance contract differs")

    require_tokens(
        header,
        (
            "#define CHUM_FIXED_UPDATE_HZ UINT32_C(30)",
            "#define CHUM_COMBAT_CADENCE_TICKS UINT32_C(24)",
            "uint32_t combat_cadence_ticks;",
            "int combat_paused;",
            "typedef struct chum_combat_cadence_report",
            "int overwatch_checks;",
            "game_toggle_tactical_pause(",
            "game_combat_cadence_selftest(",
        ),
        "combat cadence API",
    )
    update_body = function_body(game_source, "void game_update(")
    require_tokens(
        update_body,
        (
            "game->mode == GAME_MODE_ENCOUNTER",
            "!game->combat_paused",
            "enemies_alive(game)",
            "game->combat_cadence_ticks++",
            "CHUM_COMBAT_CADENCE_TICKS",
            "enemy_turn(game);",
        ),
        "live combat update",
    )
    phase_body = function_body(
        game_source, "bool physical_combat_phase("
    )
    require_tokens(
        phase_body,
        (
            "game->combat_cadence_ticks = 0u;",
            "companion_posture_phase(game, unavailable_crew, follow_leader);",
            "physical_phase_crew_ready(",
            "game, matrix_host_phase, phase_event",
            "matrix_host_phase ?",
            "game->matrix_operator : CHUM_ROLE_DECKER",
            "int overwatch_unavailable = matrix_host_phase ?",
            "unavailable_crew : -1;",
            "game, index, target, overwatch_unavailable",
            "target = matrix_target;",
            "game->action_points = CHUM_MAX_ACTION_POINTS;",
            "game->combat_round++;",
        ),
        "shared hostile and companion phase",
    )
    require_tokens(
        function_body(game_source, "void enemy_turn("),
        (
            "physical_combat_phase(",
            "game->active_crew, game->active_crew, false, NULL",
        ),
        "ordinary physical phase bridge",
    )
    spend_body = function_body(
        game_source, "void spend_action_points("
    )
    require_tokens(
        spend_body,
        (
            "game->action_points -= cost;",
            "if (game->combat_paused)",
            "game->action_points = 0;",
            "game->combat_paused = 0;",
            "enemy_turn(game);",
        ),
        "action-point cadence bridge",
    )
    pause_body = function_body(
        game_source, "game_event game_toggle_tactical_pause("
    )
    require_tokens(
        pause_body,
        (
            "game->combat_paused = !game->combat_paused;",
            "Tactical command pause:",
            "Live cadence resumed;",
        ),
        "tactical pause",
    )
    companion_body = function_body(
        game_source, "void companion_posture_phase("
    )
    require_tokens(
        companion_body,
        (
            "index == unavailable_crew",
            "game, index, leader_index, profile",
        ),
        "Matrix operator companion exclusion",
    )
    require_tokens(
        function_body(game_source, "static bool trigger_overwatch("),
        (
            "int unavailable_crew",
            "index == unavailable_crew",
        ),
        "Matrix operator overwatch exclusion",
    )
    host_body = function_body(
        game_source, "static game_event matrix_host_pressure("
    )
    require_tokens(
        host_body,
        (
            "game->matrix_return_mode != GAME_MODE_ENCOUNTER",
            "game->combat_paused = 0;",
            "game->movement_held = 0;\n    game->cover = 0;",
            "game, operator_id, operator_id, true, &phase_event",
            "phase_event : GAME_EVENT_TRACE",
            "matrix_update_trace_stage(game);",
            "phase_mode == GAME_MODE_CINEMATIC",
            "reset_matrix_session(game);",
            "clear_encounter_offsets(game);",
            "game->mode = GAME_MODE_MATRIX;",
            '"HOST PHASE // %.80s"',
        ),
        "combat-linked Matrix host phase",
    )
    host_ready_body = function_body(
        game_source, "static bool physical_phase_crew_ready("
    )
    require_tokens(
        host_ready_body,
        (
            "matrix_host_phase",
            "game->crew[game->matrix_operator]",
            "game->mode = GAME_MODE_MATRIX;",
            "game_matrix_disconnect(game, true);",
        ),
        "Matrix host dumpshock boundary",
    )
    require_tokens(
        function_body(game_source, "game_event matrix_turn("),
        (
            "host_event = matrix_host_pressure(game);",
            "if (host_event != GAME_EVENT_NONE) return host_event;",
            "return game_matrix_disconnect(game, true);",
        ),
        "Matrix AP-cycle physical bridge",
    )
    require_tokens(
        function_body(game_source, "game_event game_matrix_action("),
        (
            "game->matrix_ap <= 0",
            "game->matrix_return_mode == GAME_MODE_ENCOUNTER",
            "host_event = matrix_host_pressure(game);",
            "host_event != GAME_EVENT_CINEMATIC",
            "return matrix_complete_objective(game);",
        ),
        "final-AP Matrix objective bridge",
    )
    require_tokens(
        function_body(game_source, "static game_event matrix_complete_objective("),
        (
            "physical_cinematic = game->mode == GAME_MODE_CINEMATIC",
            "game->trace >= 75",
            "game->matrix_trace_consequence != 0",
            "if (physical_cinematic)",
            "reset_matrix_session(game);",
            "if (traced) matrix_apply_physical_trace(game, false);",
            "return GAME_EVENT_MATRIX_SUCCESS;",
        ),
        "physical-victory Matrix objective commit",
    )
    require_tokens(
        function_body(
            game_source,
            "game_event move_matrix(game_state *game, int dx, int dy)\n{",
        ),
        (
            "cycle_event = matrix_turn(game);",
            "return cycle_event;",
        ),
        "Matrix movement dumpshock propagation",
    )
    require_tokens(
        function_body(game_source, "game_event game_matrix_load_program("),
        (
            "game_event cycle_event = matrix_turn(game);",
            "return cycle_event;",
        ),
        "Matrix load dumpshock propagation",
    )
    require_tokens(
        function_body(game_source, "game_event game_enter_matrix("),
        (
            "game->matrix_return_mode = game->mode;",
            "game->combat_paused = 0;",
            "game->movement_held = 0;",
            "game->cover = 0;",
            "operator->overwatch = 0;",
        ),
        "combat-linked Matrix entry",
    )
    normalize_body = function_body(
        game_source, "static void normalize_save_boundary_transients("
    )
    require_tokens(
        normalize_body,
        (
            "game->combat_cadence_ticks = 0u;",
            "game->combat_paused = 0;",
        ),
        "combat cadence save boundary",
    )
    require_tokens(
        function_body(
            game_source, "static bool setup_matrix_host_pressure_fixture("
        ),
        (
            "CHUM_ARCHETYPE_GHOST_WIRE",
            "game->matrix_operator != 0",
            "game->cover != 0",
        ),
        "non-default Matrix operator fixture",
    )
    replay_body = function_body(
        game_source, "bool game_combat_cadence_selftest("
    )
    require_tokens(
        replay_body,
        (
            "CHUM_COMBAT_CADENCE_TICKS - UINT32_C(1)",
            "game_toggle_tactical_pause(&first)",
            "CHUM_ACTION_SWITCH",
            "GAME_BATTLE_SPEED_DELIBERATE",
            "GAME_BATTLE_SPEED_NORMAL",
            "GAME_BATTLE_SPEED_FAST",
            "memcmp(first_payload, second_payload, GAME_SAVE_BYTES)",
            "result.action_point_bridges != 2",
            "result.speed_profiles != 3",
            "setup_matrix_host_pressure_fixture(&first)",
            "CHUM_PROGRAM_SLEAZE",
            "CHUM_PROGRAM_SPOOF",
            "CHUM_PROGRAM_SIPHON",
            "CHUM_PROGRAM_HUSH",
            "move_matrix(",
            "setup_matrix_host_completion_fixture(",
            "GAME_EVENT_MATRIX_SUCCESS",
            '"HOST PHASE //"',
            '"Matrix operator fired physical overwatch while jacked in"',
            '"ordinary active-runner overwatch did not fire"',
            "enemy_turn(&second);",
            '"final-AP host trace did not lock physical consequences"',
            "result.matrix_host_phases != 1",
            "result.matrix_pause_checks != 1",
            "result.matrix_operator_checks != 1",
            "result.overwatch_checks != 2",
            "result.matrix_spoof_checks != 1",
            "result.matrix_dumpshocks != 7",
            "result.matrix_completion_checks != 2",
            "result.matrix_roundtrips != 1",
        ),
        "native combat cadence replay",
    )

    run_body = function_body(main_source, "static int run_interactive(")
    require_tokens(
        run_body,
        (
            "kilix_game_clock_options clock_options;",
            "kilix_game_clock_options_init(&clock_options);",
            "KILIX_GAME_NANOSECONDS_PER_SECOND /",
            "(int64_t)CHUM_FIXED_UPDATE_HZ",
            "kilix_game_clock_init(&clock, &clock_options)",
        ),
        "30 Hz interactive runtime",
    )
    require_tokens(
        main_source,
        (
            "int combat_cadence_test(void)",
            'strcmp(argv[1], "--combat-cadence-test")',
            "game_combat_cadence_selftest(",
            "PASS combat-cadence hz=%d phase-ticks=%d",
        ),
        "combat cadence CLI",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--combat-cadence-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("combat cadence replay must run before graphics initialization")

    require_tokens(
        input_source,
        ("{'t', 0u, \"TACTICAL PAUSE\"}",),
        "combat cadence semantic input",
    )
    require_tokens(
        render_source,
        (
            'game->combat_paused ? "PAUSE" : "LIVE"',
            '"%s R%02d A%d N%d"',
            "draw_actor_vital_bar(",
            "(int)game->combat_cadence_ticks",
            "CHUM_COMBAT_CADENCE_TICKS",
            "game->matrix_return_mode == GAME_MODE_ENCOUNTER",
            '"HOST EXPOSED %.8s %d/%d TRACE %d%%"',
        ),
        "combat cadence presentation",
    )
    require_tokens(
        makefile,
        (
            "COMBAT_CADENCE_POLICY :=",
            "COMBAT_CADENCE_CHECKER :=",
            "test-combat-cadence:",
            "./$(BIN) --combat-cadence-test",
            "combat-cadence-policy:",
            "--archive $(DIST_ARCHIVE)",
        ),
        "combat cadence build wiring",
    )
    require_tokens(
        readme,
        (
            "`T` or the controller command",
            "`docs/combat-cadence.md`",
            "`packaging/combat-cadence-policy.json`",
            "`make test-combat-cadence`",
            "`./chumrunner --combat-cadence-test`",
            "exhausted Matrix AP budget",
            "`HOST EXPOSED`",
            "actual-operator targeting",
            "local physical cover",
            "ordinary overwatch preservation",
            "final-AP trace-stage synchronization",
            "final-AP objective commitment",
        ),
        "combat cadence public documentation",
    )
    require_tokens(
        document,
        (
            "# Physical Combat Cadence",
            "30 updates per second",
            "24 updates",
            "800 milliseconds",
            "Press `T`",
            "presentation only",
            "Combat-linked Matrix pressure",
            "HOST EXPOSED",
            "HOST PHASE //",
            "forced dumpshock",
            "actual selected operator",
            "only cover at its own physical cell",
            "ordinary active-runner overwatch remains unchanged",
            "all five program roles",
            "final-AP hit that crosses the locked threshold",
            "commits exactly once",
            "make test-combat-cadence",
            "./chumrunner --combat-cadence-test",
            "runs the replay directly from the",
            "packaged executable",
        ),
        "combat cadence guide",
    )

    if not isinstance(save_policy, dict):
        fail("save boundary policy must be an object")
    transient = save_policy.get("transient_state")
    if not isinstance(transient, list):
        fail("save boundary transient state is missing")
    transient_fields = {
        entry.get("field")
        for entry in transient
        if isinstance(entry, dict)
    }
    if not {"combat_cadence_ticks", "combat_paused"}.issubset(
        transient_fields
    ):
        fail("save boundary policy omits combat cadence transients")

    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits combat cadence support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "combat cadence release package",
    )
    return {
        "update_hz": clock["update_hz"],
        "phase_ticks": clock["phase_ticks"],
        "phase_milliseconds": clock["phase_milliseconds"],
        "rule_checks": len(rules),
        "replay_checks": sum(replay.values()),
        "archive_support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"combat cadence binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"combat-{environment_label}",
            "LOGNAME": f"combat-{environment_label}",
            "HOSTNAME": f"combat-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-combat-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--combat-cadence-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "combat cadence replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("combat cadence replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("combat cadence replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("combat cadence process replays are not byte-identical")


def verify_archive(
    archive_path: Path, root: Path, binary: Path | None
) -> int:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        files = [member for member in archive.getmembers() if member.isfile()]
        prefixes = {
            PurePosixPath(member.name).parts[0]
            for member in files
            if PurePosixPath(member.name).parts
        }
        if len(prefixes) != 1:
            fail("release archive does not have one combat cadence prefix")
        prefix = next(iter(prefixes))
        members = {member.name: member for member in files}
        for relative in SUPPORT_PATHS:
            name = (PurePosixPath(prefix) / relative).as_posix()
            member = members.get(name)
            if member is None:
                fail(
                    f"release archive omits combat cadence support: {relative}"
                )
            stream = archive.extractfile(member)
            if (
                stream is None
                or stream.read() != (root / relative).read_bytes()
            ):
                fail(f"release combat cadence support differs: {relative}")
        binary_name = (PurePosixPath(prefix) / "chumrunner").as_posix()
        packaged = members.get(binary_name)
        if packaged is None or packaged.mode & 0o111 == 0:
            fail("release archive omits an executable combat cadence binary")
        stream = archive.extractfile(packaged)
        if stream is None:
            fail("release combat cadence binary cannot be read")
        packaged_bytes = stream.read()
        if (
            binary is not None
            and packaged_bytes != binary.resolve().read_bytes()
        ):
            fail("release combat cadence binary differs from the gated binary")

    with tempfile.TemporaryDirectory(
        prefix="chumrunner-combat-archive-"
    ) as directory:
        executable = Path(directory) / "chumrunner"
        executable.write_bytes(packaged_bytes)
        executable.chmod(0o755)
        run_replay(executable, "archive")
    return len(SUPPORT_PATHS)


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
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        counts = validate(
            load_json(args.policy, "combat cadence policy"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            render_source=read_source(root, "src/render.c"),
            input_source=(root / "src/input.c").read_text(encoding="utf-8"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            document=(root / SUPPORT_PATHS[0]).read_text(encoding="utf-8"),
            save_policy=load_json(
                root / "packaging/save-boundary-policy.json",
                "save boundary policy",
            ),
            provenance=load_json(
                root / "packaging/release-provenance.json",
                "release provenance",
            ),
            package_source=(root / "tools/package_release.py").read_text(
                encoding="utf-8"
            ),
        )
        if args.binary is not None:
            verify_binary_replays(args.binary)
        archive_support = 0
        if args.archive is not None:
            archive_support = verify_archive(
                args.archive, root, args.binary
            )
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL combat-cadence-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS combat-cadence-policy "
        f"hz={counts['update_hz']} ticks={counts['phase_ticks']} "
        f"milliseconds={counts['phase_milliseconds']} "
        f"rules={counts['rule_checks']} "
        f"replay={counts['replay_checks']} "
        f"support={counts['archive_support']} archive={archive_support}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
