#!/usr/bin/env python3
"""Validate the instrumented action-feedback latency budget."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path, PurePosixPath
import re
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
    "budget",
    "matrix",
    "negative_control",
    "input_boundary",
    "visible_observation",
    "audible_observation",
    "quiet_baseline",
    "native_test",
    "acceptance",
}
BUDGET_KEYS = {
    "ticks",
    "sample_window_extra_ticks",
    "tick_hz",
    "macro",
    "header",
    "visible_worst",
    "audible_worst",
}
MATRIX_KEYS = {
    "cases",
    "devices",
    "battle_speeds",
    "battle_speed_enums",
    "tactical_assist",
    "measured_action",
}
CONTROL_KEYS = {
    "controls",
    "function",
    "tactical_assist",
    "device",
    "expects_visible",
    "expects_audible",
}
BOUNDARY_KEYS = {
    "function",
    "semantic_action_events",
    "raw_key_handling",
    "keyboard_source",
    "controller_source",
    "keyboard_key",
    "controller_control",
    "prompt_device_checked",
}
VISIBLE_KEYS = {
    "function",
    "fields",
    "renderer_consumers",
}
CONSUMER_KEYS = {
    "function",
    "field",
}
AUDIBLE_KEYS = {
    "function",
    "counter",
    "bus_count_macro",
    "enqueue",
    "counted_before_mixer_call",
    "zero_initialised_runtime",
    "wav_bank_required",
}
BASELINE_KEYS = {
    "function",
    "maximum_updates",
    "hostile_phase_macro",
    "hostile_phase_ticks",
}
NATIVE_KEYS = {
    "function",
    "entry",
    "report",
    "runs_before_graphics_init",
    "deterministic_process_pairs",
    "asset_root_independent",
}
ACCEPTANCE_KEYS = {
    "make_target",
    "policy_target",
    "archive_replay",
    "support_files",
}

REQUIREMENT_ID = "CR-FEEL-004"
COMMAND = "--feedback-latency-test"
LATENCY_MACRO = "CHUM_FEEDBACK_LATENCY_TICKS"
CADENCE_MACRO = "CHUM_COMBAT_CADENCE_TICKS"
VISIBLE_FIELDS = [
    "standard_attack_ticks",
    "flash_ticks",
    "special_feedback.ticks",
]
RENDERER_CONSUMERS = [
    {
        "function": "standard_attack_recoil_offset",
        "field": "standard_attack_ticks",
    },
    {
        "function": "encounter_crew_state",
        "field": "standard_attack_ticks",
    },
    {
        "function": "draw_special_feedback",
        "field": "special_feedback.ticks",
    },
    {
        "function": "game_render",
        "field": "flash_ticks",
    },
]
RENDERER_MARKERS = {
    "standard_attack_recoil_offset": (
        "void standard_attack_recoil_offset("
    ),
    "encounter_crew_state": (
        "static physical_actor_state encounter_crew_state("
    ),
    "draw_special_feedback": "void draw_special_feedback(",
    "game_render": "bool game_render(",
}
EXPECTED_BUDGET = {
    "ticks": 2,
    "sample_window_extra_ticks": 4,
    "tick_hz": 30,
    "macro": LATENCY_MACRO,
    "header": "src/game.h",
    "visible_worst": 0,
    "audible_worst": 0,
}
EXPECTED_MATRIX = {
    "cases": 6,
    "devices": ["keyboard", "controller"],
    "battle_speeds": ["deliberate", "normal", "fast"],
    "battle_speed_enums": [
        "GAME_BATTLE_SPEED_DELIBERATE",
        "GAME_BATTLE_SPEED_NORMAL",
        "GAME_BATTLE_SPEED_FAST",
    ],
    "tactical_assist": "GAME_TACTICAL_ASSIST_QUICK",
    "measured_action": "committed-tactical-attack",
}
EXPECTED_CONTROL = {
    "controls": 1,
    "function": "feedback_latency_absent_case",
    "tactical_assist": "GAME_TACTICAL_ASSIST_PREVIEW",
    "device": "keyboard",
    "expects_visible": False,
    "expects_audible": False,
}
EXPECTED_BOUNDARY = {
    "function": "handle_input_actions",
    "semantic_action_events": True,
    "raw_key_handling": False,
    "keyboard_source": "game_input_key",
    "controller_source": "kittyin_action_map_gamepad",
    "keyboard_key": "KITTYKB_KEY_ENTER",
    "controller_control": 0,
    "prompt_device_checked": True,
}
EXPECTED_VISIBLE = {
    "function": "feedback_latency_visible",
    "fields": VISIBLE_FIELDS,
    "renderer_consumers": RENDERER_CONSUMERS,
}
EXPECTED_AUDIBLE = {
    "function": "feedback_latency_audio_events",
    "counter": "trace.bus_events",
    "bus_count_macro": "KILIX_GAME_AUDIO_BUS_COUNT",
    "enqueue": "game_audio_play",
    "counted_before_mixer_call": True,
    "zero_initialised_runtime": True,
    "wav_bank_required": False,
}
EXPECTED_BASELINE = {
    "function": "feedback_latency_drain",
    "maximum_updates": 23,
    "hostile_phase_macro": CADENCE_MACRO,
    "hostile_phase_ticks": 24,
}
EXPECTED_NATIVE = {
    "function": "feedback_latency_selftest",
    "entry": "feedback_latency_test",
    "report": "feedback_latency_report",
    "runs_before_graphics_init": True,
    "deterministic_process_pairs": 2,
    "asset_root_independent": True,
}
SUPPORT_PATHS = (
    "docs/feedback-latency.md",
    "packaging/feedback-latency-policy.json",
)
EXPECTED_ACCEPTANCE = {
    "make_target": "test-feedback-latency",
    "policy_target": "feedback-latency-policy",
    "archive_replay": True,
    "support_files": list(SUPPORT_PATHS),
}
EXPECTED_OUTPUT = (
    "PASS feedback-latency budget=2 cases=6 devices=2 speeds=3 "
    "visible-worst=0 audible-worst=0 controls=1\n"
)
BOGUS_ASSET_DIRECTORY = "no-such-asset-root"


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


def integer_macro(source: str, macro: str, pattern: str) -> int:
    match = re.search(
        rf"#define {re.escape(macro)} {pattern}", source
    )
    if not match:
        fail(f"macro is missing: {macro}")
    return int(match.group(1))


def validate(
    policy: object,
    *,
    game_header: str,
    main_source: str,
    render_source: str,
    audio_header: str,
    audio_source: str,
    makefile: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "feedback latency policy")
    if root["schema_version"] != 1:
        fail("feedback latency schema must be 1")
    if root["requirement_id"] != REQUIREMENT_ID:
        fail("feedback latency requirement ID differs")
    if root["command"] != COMMAND:
        fail("feedback latency command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("feedback latency document differs")
    if exact_object(
        root["budget"], BUDGET_KEYS, "feedback latency budget"
    ) != EXPECTED_BUDGET:
        fail("feedback latency budget contract differs")
    if exact_object(
        root["matrix"], MATRIX_KEYS, "feedback latency matrix"
    ) != EXPECTED_MATRIX:
        fail("feedback latency matrix contract differs")
    if exact_object(
        root["negative_control"],
        CONTROL_KEYS,
        "feedback latency negative control",
    ) != EXPECTED_CONTROL:
        fail("feedback latency negative control contract differs")
    if exact_object(
        root["input_boundary"],
        BOUNDARY_KEYS,
        "feedback latency input boundary",
    ) != EXPECTED_BOUNDARY:
        fail("feedback latency input boundary contract differs")
    visible = exact_object(
        root["visible_observation"],
        VISIBLE_KEYS,
        "feedback latency visible observation",
    )
    consumers = visible["renderer_consumers"]
    if (
        not isinstance(consumers, list)
        or len(consumers) != len(RENDERER_CONSUMERS)
        or any(
            exact_object(
                consumer,
                CONSUMER_KEYS,
                f"feedback latency renderer consumer {index}",
            ) != RENDERER_CONSUMERS[index]
            for index, consumer in enumerate(consumers)
        )
    ):
        fail("feedback latency renderer consumer contract differs")
    if visible != EXPECTED_VISIBLE:
        fail("feedback latency visible observation contract differs")
    if exact_object(
        root["audible_observation"],
        AUDIBLE_KEYS,
        "feedback latency audible observation",
    ) != EXPECTED_AUDIBLE:
        fail("feedback latency audible observation contract differs")
    if exact_object(
        root["quiet_baseline"],
        BASELINE_KEYS,
        "feedback latency quiet baseline",
    ) != EXPECTED_BASELINE:
        fail("feedback latency quiet baseline contract differs")
    if exact_object(
        root["native_test"], NATIVE_KEYS, "feedback latency native test"
    ) != EXPECTED_NATIVE:
        fail("feedback latency native-test contract differs")
    if exact_object(
        root["acceptance"],
        ACCEPTANCE_KEYS,
        "feedback latency acceptance",
    ) != EXPECTED_ACCEPTANCE:
        fail("feedback latency acceptance contract differs")

    budget = integer_macro(game_header, LATENCY_MACRO, r"(\d+)")
    if budget != EXPECTED_BUDGET["ticks"]:
        fail(
            f"{LATENCY_MACRO} differs: "
            f"header={budget} policy={EXPECTED_BUDGET['ticks']}"
        )
    cadence = integer_macro(
        game_header, CADENCE_MACRO, r"UINT32_C\((\d+)\)"
    )
    if cadence != EXPECTED_BASELINE["hostile_phase_ticks"]:
        fail(f"{CADENCE_MACRO} differs: header={cadence}")
    if int(EXPECTED_BASELINE["maximum_updates"]) >= cadence:
        fail("quiet baseline must stay inside one hostile phase")
    require_tokens(
        game_header,
        (
            "#define CHUM_STANDARD_ATTACK_TICKS 12",
            "int flash_ticks;",
            "int standard_attack_ticks;",
            "chum_special_feedback special_feedback;",
            "GAME_BATTLE_SPEED_DELIBERATE = 0,",
            "GAME_BATTLE_SPEED_NORMAL = 1,",
            "GAME_BATTLE_SPEED_FAST = 2",
        ),
        "observed state contract",
    )

    require_tokens(
        main_source,
        (
            "typedef struct feedback_latency_report {",
            "int visible_worst;",
            "int audible_worst;",
            "int controls;",
            "} feedback_latency_report;",
        ),
        "feedback latency report",
    )
    visible_body = function_body(
        main_source, "static bool feedback_latency_visible(")
    require_tokens(
        visible_body,
        tuple(f"game->{field} > 0" for field in VISIBLE_FIELDS),
        "feedback latency visible observation",
    )
    drain_body = function_body(
        main_source, "static bool feedback_latency_drain(")
    require_tokens(
        drain_body,
        (
            "for (tick = 0; tick < "
            f"{EXPECTED_BASELINE['maximum_updates']}; ++tick)",
            "if (!feedback_latency_visible(game)) return true;",
            "game_update(game);",
            "return !feedback_latency_visible(game);",
        ),
        "feedback latency quiet baseline",
    )
    audio_events_body = function_body(
        main_source, "static int feedback_latency_audio_events(")
    require_tokens(
        audio_events_body,
        (
            "for (bus = 0; bus < KILIX_GAME_AUDIO_BUS_COUNT; ++bus)",
            "total += audio->trace.bus_events[bus];",
        ),
        "feedback latency audible observation",
    )
    case_body = function_body(
        main_source, "static bool feedback_latency_case(")
    require_tokens(
        case_body,
        (
            "memset(&audio, 0, sizeof audio);",
            "if (!setup_input_encounter(&game)) goto failure;",
            "GAME_TACTICAL_ASSIST_QUICK",
            "game.accessibility_battle_speed = speed;",
            "if (!feedback_latency_drain(&game)) goto failure;",
            "baseline = feedback_latency_audio_events(&audio);",
            "kittyin_action_map_gamepad(",
            "KITTYKB_KEY_ENTER",
            "count = game_input_key(",
            "if (count != 1u) goto failure;",
            "handle_input_actions(",
            "&input, actions, count, &game, &audio, NULL, false);",
            "game.input_prompt_device !=",
            "GAME_PROMPT_CONTROLLER : GAME_PROMPT_KEYBOARD",
            f"tick <= {LATENCY_MACRO} + "
            f"{EXPECTED_BUDGET['sample_window_extra_ticks']}; ++tick)",
            "feedback_latency_visible(&game)",
            "feedback_latency_audio_events(&audio) > baseline",
            "game_update(&game);",
        ),
        "feedback latency measured case",
    )
    if "handle_key(" in case_body:
        fail("measured case must enter through the semantic boundary")
    if case_body.find("baseline = feedback_latency_audio_events") > (
        case_body.find("handle_input_actions(")
    ):
        fail("audio baseline must be sampled before the action")
    absent_body = function_body(
        main_source, "static bool feedback_latency_absent_case(")
    require_tokens(
        absent_body,
        (
            "memset(&audio, 0, sizeof audio);",
            "GAME_TACTICAL_ASSIST_PREVIEW",
            "feedback_latency_drain(&game)",
            "KITTYKB_KEY_ENTER",
            "handle_input_actions(",
            "feedback_latency_visible(&game) ||",
            "feedback_latency_audio_events(&audio) != 0",
            "quiet = false;",
            "return quiet;",
        ),
        "feedback latency negative control",
    )
    if "handle_key(" in absent_body:
        fail("negative control must enter through the semantic boundary")
    selftest_body = function_body(
        main_source, "static bool feedback_latency_selftest(")
    require_tokens(
        selftest_body,
        tuple(EXPECTED_MATRIX["battle_speed_enums"]) + (
            f"report->budget = {LATENCY_MACRO};",
            f"report->devices = {len(EXPECTED_MATRIX['devices'])};",
            "report->battle_speeds = "
            f"{len(EXPECTED_MATRIX['battle_speeds'])};",
            "for (device = 0; device < "
            f"{len(EXPECTED_MATRIX['devices'])}; ++device)",
            "for (speed = 0; speed < "
            f"{len(EXPECTED_MATRIX['battle_speeds'])}; ++speed)",
            "if (!feedback_latency_case(",
            f"if (visible > {LATENCY_MACRO} ||",
            f"audible > {LATENCY_MACRO})",
            f"if (report->cases != {EXPECTED_MATRIX['cases']})",
            "if (!feedback_latency_absent_case())",
            "report->controls = 1;",
        ),
        "feedback latency selftest",
    )
    entry_body = function_body(
        main_source, "int feedback_latency_test(")
    require_tokens(
        entry_body,
        (
            "feedback_latency_report report = {0};",
            'FAIL feedback-latency: %s\\n"',
            '"PASS feedback-latency budget=%d cases=%d devices=%d "',
            '"speeds=%d visible-worst=%d audible-worst=%d controls=%d\\n"',
            "report.visible_worst",
            "report.audible_worst",
            "report.controls",
            "return EXIT_FAILURE;",
            "return EXIT_SUCCESS;",
        ),
        "feedback latency native output",
    )
    require_tokens(
        main_source,
        (
            "void handle_input_actions(\n"
            "    game_input *input, const kittyin_action_event *actions,",
        ),
        "semantic input boundary signature",
    )
    boundary_body = function_body(
        main_source, "void handle_input_actions(")
    require_tokens(
        boundary_body,
        (
            "for (index = 0u; index < count; ++index)",
            "handle_input_action(",
        ),
        "semantic input boundary",
    )
    action_body = function_body(
        main_source,
        "static void handle_input_action(\n"
        "    game_input *input, const kittyin_action_event *action,",
    )
    require_tokens(
        action_body,
        (
            "game_input_resolve(input, game, action, &key)",
            "handle_key(&key, game, audio, store, store_ready);",
        ),
        "semantic action dispatch",
    )
    branch = (
        '    if (argc == 2 && '
        f'strcmp(argv[1], "{COMMAND}") == 0)\n'
        "        return feedback_latency_test();\n"
    )
    if branch not in main_source:
        fail("feedback latency replay branch is missing")
    if main_source.find(branch) > main_source.find("game_graphics_init()"):
        fail("feedback latency replay must run before graphics init")
    usage_body = function_body(main_source, "static void usage(")
    if COMMAND not in usage_body:
        fail("feedback latency command is not published in usage")

    for consumer in RENDERER_CONSUMERS:
        name = str(consumer["function"])
        body = function_body(render_source, RENDERER_MARKERS[name])
        require_tokens(
            body,
            (f"game->{consumer['field']}",),
            f"renderer consumption of {consumer['field']} in {name}",
        )
    for field in VISIBLE_FIELDS:
        if f"game->{field}" not in render_source:
            fail(f"renderer stopped reading observed state: {field}")
    # A definition that reads the field proves nothing if nothing calls it,
    # so every consumer except the render entry point must have a live call
    # site outside its own body.
    for consumer in RENDERER_CONSUMERS:
        name = str(consumer["function"])
        if name == "game_render":
            continue
        body = function_body(render_source, RENDERER_MARKERS[name])
        outside = render_source.replace(body, "", 1)
        live = [
            match for match in
            re.finditer(rf"(?<![A-Za-z0-9_]){name}\s*\(", outside)
            if "static" not in outside[
                max(0, match.start() - 40):match.start()
            ]
        ]
        if not live:
            fail(f"renderer consumer is never called: {name}")
        if f"if (0) {name}" in render_source:
            fail(f"renderer consumer call is disabled: {name}")

    require_tokens(
        audio_header,
        ("int bus_events[KILIX_GAME_AUDIO_BUS_COUNT];",),
        "audio trace contract",
    )
    play_body = function_body(audio_source, "void game_audio_play(")
    require_tokens(
        play_body,
        (
            "audio->trace.bus_events[bus]++;",
            "kilix_game_audio_play(",
        ),
        "audio enqueue trace",
    )
    if play_body.find("audio->trace.bus_events[bus]++;") > play_body.find(
        "kilix_game_audio_play("
    ):
        fail("audio bus event must be counted before the mixer call")

    require_tokens(
        makefile,
        (
            "FEEDBACK_LATENCY_POLICY := "
            "packaging/feedback-latency-policy.json",
            "FEEDBACK_LATENCY_CHECKER := "
            "tools/check_feedback_latency_policy.py",
            "test-feedback-latency: $(BIN)",
            f"./$(BIN) {COMMAND}",
            "feedback-latency-policy:",
            "--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)",
        ),
        "feedback latency Makefile wiring",
    )
    if makefile.count("$(FEEDBACK_LATENCY_CHECKER)") < 3:
        fail(
            "feedback latency checker is not used by source and "
            "archive gates"
        )
    # The shared "--binary ... --archive ..." token appears once per sibling
    # checker, so it must be matched on this checker's own invocation rather
    # than anywhere in the file.
    invocations = [
        segment for segment in makefile.split("$(PYTHON) ")
        if segment.startswith("$(FEEDBACK_LATENCY_CHECKER)")
    ]
    if not any(
        "--binary ./$(RELEASE_BIN)" in segment
        and "--archive $(DIST_ARCHIVE)" in segment
        for segment in invocations
    ):
        fail(
            "feedback latency archive gate does not pass --binary and "
            "--archive to this checker"
        )
    if makefile.count("test-feedback-latency") < 3:
        fail("feedback latency target is not aggregated and declared phony")

    require_tokens(
        document,
        (
            "# Feedback latency",
            REQUIREMENT_ID,
            f"`{LATENCY_MACRO}`",
            "make test-feedback-latency",
            "standard_attack_ticks",
            "flash_ticks",
            "special_feedback",
            "negative control",
            "two 30 Hz simulation ticks",
            "0 ticks",
        ),
        "feedback latency documentation",
    )
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in package_source:
            fail(f"release package omits feedback latency support: {path}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict) else None
    )
    if not isinstance(required, list) or any(
        path not in required for path in SUPPORT_PATHS
    ):
        fail("release provenance omits feedback latency support")

    return {
        "budget": budget,
        "cases": int(EXPECTED_MATRIX["cases"]),
        "devices": len(EXPECTED_MATRIX["devices"]),
        "speeds": len(EXPECTED_MATRIX["battle_speeds"]),
        "controls": int(EXPECTED_CONTROL["controls"]),
        "visible_fields": len(VISIBLE_FIELDS),
        "renderer_consumers": len(RENDERER_CONSUMERS),
        "support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, marker: str) -> str:
    binary = binary.resolve()
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-feedback-latency-{marker}-"
    ) as directory:
        environment = os.environ.copy()
        environment["CHUMRUNNER_ASSET_ROOT"] = str(
            Path(directory) / BOGUS_ASSET_DIRECTORY
        )
        completed = subprocess.run(
            [str(binary), COMMAND],
            cwd=directory,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "feedback latency replay failed: "
            f"exit={completed.returncode} "
            f"stderr={completed.stderr.strip()}"
        )
    if completed.stderr:
        fail("feedback latency replay wrote diagnostics")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("feedback latency replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "first")
    second = run_replay(binary, "second")
    if first != second:
        fail("feedback latency process replays differ")


def run_archive_replay(archive_path: Path) -> None:
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-feedback-latency-archive-"
    ) as directory:
        destination = Path(directory)
        with tarfile.open(archive_path, mode="r:gz") as archive:
            members = archive.getmembers()
            roots: set[str] = set()
            names: set[str] = set()
            for member in members:
                path = PurePosixPath(member.name)
                if (
                    path.is_absolute()
                    or ".." in path.parts
                    or len(path.parts) < 2
                    or not member.isfile()
                ):
                    fail(f"unsafe archive member: {member.name}")
                roots.add(path.parts[0])
                names.add(member.name)
            if len(roots) != 1:
                fail("archive must have one release root")
            root_name = next(iter(roots))
            required = {
                f"{root_name}/chumrunner",
                *(f"{root_name}/{path}" for path in SUPPORT_PATHS),
            }
            if not required.issubset(names):
                fail("archive omits feedback latency runtime or support")
            for member in members:
                output = destination / member.name
                output.parent.mkdir(parents=True, exist_ok=True)
                stream = archive.extractfile(member)
                if stream is None:
                    fail(f"archive member cannot be read: {member.name}")
                output.write_bytes(stream.read())
                output.chmod(member.mode & 0o777)
        verify_binary_replays(destination / root_name / "chumrunner")


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    return {
        "game_header": text("src/game.h"),
        "main_source": text("src/main.c"),
        "render_source": text("src/render.c"),
        "audio_header": text("src/audio.h"),
        "audio_source": text("src/audio.c"),
        "makefile": text("Makefile"),
        "document": text("docs/feedback-latency.md"),
        "package_source": text("tools/package_release.py"),
        "provenance": json.loads(
            text("packaging/release-provenance.json")
        ),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        policy = json.loads(args.policy.read_text(encoding="utf-8"))
        counts = validate(policy, **load_inputs(root))
        if args.binary:
            verify_binary_replays(args.binary)
        if args.archive:
            run_archive_replay(args.archive)
    except (
        json.JSONDecodeError,
        OSError,
        subprocess.SubprocessError,
        tarfile.TarError,
        ValueError,
    ) as error:
        print(f"FAIL feedback-latency-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS feedback-latency-policy "
        + " ".join(
            f"{key.replace('_', '-')}={value}"
            for key, value in counts.items()
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
