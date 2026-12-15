#!/usr/bin/env python3
"""Validate keyboard and controller navigation behavior."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "platform",
    "actions",
    "modes",
    "devices",
    "controller_surface",
    "defaults",
    "behaviors",
    "shared_runtime",
    "automated_test",
    "manual_matrix",
}
EXPECTED_PLATFORM = {
    "backend": "linux-joystick",
    "device_paths": [
        "/dev/input/js0",
        "/dev/input/js1",
        "/dev/input/js2",
        "/dev/input/js3",
    ],
    "capacity": 4,
    "hotplug_poll": "every-input-frame",
}
EXPECTED_ACTIONS = [
    "up",
    "down",
    "left",
    "right",
    "confirm",
    "cancel",
    "command-execute",
    "command-previous",
    "command-next",
    "save",
    "load",
    "quit",
    "key-x",
    "key-z",
    "key-c",
    "key-u",
    "key-t",
    "key-r",
    "key-g",
    "key-v",
    "key-p",
    "key-m",
    "key-f",
    "key-h",
    "key-l",
    "key-b",
    "key-j",
    "key-k",
    "key-e",
    "key-y",
    "key-n",
    "key-q",
    "key-i",
    "digit-0",
    "digit-1",
    "digit-2",
    "digit-3",
    "digit-4",
    "digit-5",
    "digit-6",
    "digit-7",
    "digit-8",
    "digit-9",
]
EXPECTED_MODES = [
    {"id": "world", "value": 0},
    {"id": "encounter", "value": 1},
    {"id": "matrix", "value": 2},
    {"id": "dialogue", "value": 3},
    {"id": "cinematic", "value": 4},
    {"id": "journal", "value": 5},
    {"id": "interlude", "value": 6},
    {"id": "new-game", "value": 7},
    {"id": "character", "value": 8},
    {"id": "inventory", "value": 9},
    {"id": "vendor", "value": 10},
    {"id": "services", "value": 11},
    {"id": "terminal", "value": 12},
]
EXPECTED_DEVICES = [
    {"id": "keyboard", "prompt_value": 0},
    {"id": "controller", "prompt_value": 1},
]
EXPECTED_SURFACE = {
    "left": ["A0-", "A6-"],
    "right": ["A0+", "A6+"],
    "up": ["A1-", "A7-"],
    "down": ["A1+", "A7+"],
    "confirm": ["B0"],
    "cancel": ["B1"],
    "command_execute": ["B2", "B3"],
    "command_previous": ["B4"],
    "command_next": ["B5"],
}
EXPECTED_DEFAULTS = {
    "config_path": "controls.cfg",
    "config_version": 1,
    "bindings": 59,
    "repeat_delay_ms": 320,
    "repeat_interval_ms": 85,
    "dead_zone": 12000,
}
EXPECTED_BEHAVIORS = {
    "keyboard_navigation": "semantic-action-map",
    "controller_navigation": "semantic-action-map",
    "hotplug": "connect-disconnect-and-held-release",
    "remapping": "transactional-versioned-config",
    "prompt_switching": "last-active-device",
    "dead_zone": "inclusive-threshold",
    "repeat": "delay-then-fixed-interval",
    "mode_commands": "context-command-strip",
}
EXPECTED_REVISIONS = {
    "game_sdk_revision": "ee81af41e80573ea8669ae443629f6c0b176b070",
    "terminal_session_revision": "cc483bf620c11c63d083efd688e2ebdffb2f75ca",
    "input_revision": "eb7f73e38d20c795740515a97adcf964d29c83f4",
}
EXPECTED_AUTOMATED = {
    "function": "game_input_mapper_selftest",
    "command": "--controller-input-test",
    "controls_command": "--controls-check controls.cfg",
    "make_target": "test-controller-input",
    "actions": 43,
    "modes": 13,
    "devices": 2,
    "walks": 26,
    "prompts": 13,
    "hotplug_checks": 1,
    "remap_checks": 2,
    "dead_zone_checks": 2,
    "repeat_checks": 1,
    "modal_gate_checks": 2,
}
EXPECTED_MANUAL = {
    "document": "docs/controller-device-matrix.md",
    "layouts": [
        "xbox-style-usb",
        "playstation-style-usb",
        "generic-dual-stick",
        "keyboard-only-fallback",
    ],
    "scenarios": [
        "launch-connected",
        "hotplug-connect",
        "hotplug-disconnect",
        "navigation",
        "confirm-cancel",
        "command-strip",
        "analog-dead-zone-repeat",
        "prompt-switch-and-remap",
    ],
}
EXPECTED_KEYBOARD = {
    "up": "UP,W",
    "down": "DOWN,S",
    "left": "LEFT,A",
    "right": "RIGHT,D",
    "confirm": "ENTER,SPACE",
    "cancel": "ESCAPE",
    "save": "F5",
    "load": "F9",
    "quit": "CTRL+Q",
    "key-x": "X",
    "key-z": "Z",
    "key-c": "C",
    "key-u": "U",
    "key-t": "T",
    "key-r": "R",
    "key-g": "G",
    "key-v": "V",
    "key-p": "P",
    "key-m": "M",
    "key-f": "F",
    "key-h": "H",
    "key-l": "L",
    "key-b": "B",
    "key-j": "J",
    "key-k": "K",
    "key-e": "E",
    "key-y": "Y",
    "key-n": "N",
    "key-q": "Q",
    "key-i": "I",
    "digit-0": "0",
    "digit-1": "1",
    "digit-2": "2",
    "digit-3": "3",
    "digit-4": "4",
    "digit-5": "5",
    "digit-6": "6",
    "digit-7": "7",
    "digit-8": "8",
    "digit-9": "9",
}
EXPECTED_CONTROLLER = {
    "up": "A1-,A7-",
    "down": "A1+,A7+",
    "left": "A0-,A6-",
    "right": "A0+,A6+",
    "confirm": "B0",
    "cancel": "B1",
    "command-execute": "B2,B3",
    "command-previous": "B4",
    "command-next": "B5",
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


def parse_controls(source: str) -> dict[str, str]:
    entries: dict[str, str] = {}
    for line_number, raw in enumerate(source.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if "=" not in line:
            fail(f"controls line {line_number} is not key=value")
        key, value = (part.strip() for part in line.split("=", 1))
        if not key or not value or key in entries:
            fail(f"controls line {line_number} is invalid or duplicate")
        entries[key] = value
    return entries


def binding_count(entries: dict[str, str]) -> int:
    return sum(
        len(value.split(","))
        for key, value in entries.items()
        if key.startswith(("keyboard.", "controller."))
        and value.lower() != "none"
    )


def profile_requirement(
    profile: object, requirement_id: str
) -> dict[str, Any]:
    if not isinstance(profile, dict):
        fail("parity profile must be an object")
    requirements = profile.get("requirements")
    if not isinstance(requirements, list):
        fail("parity profile requirements must be a list")
    for record in requirements:
        if isinstance(record, dict) and record.get("id") == requirement_id:
            return record
    fail(f"parity profile is missing {requirement_id}")


def validate(
    policy: object,
    *,
    input_header: str,
    input_source: str,
    game_header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    controls_source: str,
    manual_document: str,
    profile: object,
    provenance: object,
    package_source: str,
    link_script: str,
    gitmodules: str,
    revisions: dict[str, str],
    shared_input_header: str,
    shared_posix_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "controller input policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-PROD-004":
        fail("requirement_id must be CR-PROD-004")
    if root["platform"] != EXPECTED_PLATFORM:
        fail("controller platform contract differs")
    if root["actions"] != EXPECTED_ACTIONS:
        fail("semantic action contract differs")
    if root["modes"] != EXPECTED_MODES:
        fail("mode coverage contract differs")
    if root["devices"] != EXPECTED_DEVICES:
        fail("input device contract differs")
    if root["controller_surface"] != EXPECTED_SURFACE:
        fail("controller surface contract differs")
    if root["defaults"] != EXPECTED_DEFAULTS:
        fail("control default contract differs")
    if root["behaviors"] != EXPECTED_BEHAVIORS:
        fail("input behavior contract differs")
    if root["shared_runtime"] != EXPECTED_REVISIONS:
        fail("shared input revision contract differs")
    if revisions != EXPECTED_REVISIONS:
        fail("checked-out shared input revisions differ")
    if root["automated_test"] != EXPECTED_AUTOMATED:
        fail("automated controller acceptance contract differs")
    if root["manual_matrix"] != EXPECTED_MANUAL:
        fail("manual device matrix contract differs")

    entries = parse_controls(controls_source)
    expected_entries = {
        "version": "1",
        "repeat-delay-ms": "320",
        "repeat-interval-ms": "85",
        "dead-zone": "12000",
    }
    expected_entries.update(
        {f"keyboard.{key}": value for key, value in EXPECTED_KEYBOARD.items()}
    )
    expected_entries.update(
        {
            f"controller.{key}": value
            for key, value in EXPECTED_CONTROLLER.items()
        }
    )
    if entries != expected_entries:
        fail("controls.cfg default map differs")
    if binding_count(entries) != EXPECTED_DEFAULTS["bindings"]:
        fail("controls.cfg binding count differs")

    require_tokens(
        input_header,
        (
            "#define GAME_INPUT_CONFIG_VERSION 1",
            "GAME_INPUT_ACTION_COUNT = 43",
            "typedef struct game_input_mapper_report",
            "game_input_load_config(",
            "game_input_poll(",
            "game_input_resolve(",
            "game_input_mapper_selftest(",
        ),
        "semantic input API",
    )
    require_tokens(
        input_source,
        (
            "kittyin_action_map_bind_key(",
            "kittyin_action_map_bind_gamepad_button(",
            "kittyin_action_map_bind_gamepad_axis(",
            "kittyin_action_map_set_repeat(",
            "kittyin_action_map_set_dead_zone(",
            "kittyin_gamepads_poll(",
            "kittyin_action_map_advance(",
            "KITTYIN_GAMEPAD_DISCONNECTED",
            "config_required_bindings(",
            "candidate = input->actions",
            "input->actions = candidate",
            "game_input_command_count(",
            "GAME_MODE_TERMINAL",
            "result.actions != 43",
            "result.mode_commands != 13",
            "result.hotplug_checks != 1",
            "result.remap_checks != 2",
            "result.dead_zone_checks != 2",
            "result.repeat_checks != 1",
            "result.modal_gate_checks != 2",
            "game_safehouse_callback_pending_runner(game) >= 0",
            "(void)game_action(game);",
            "controller command navigation bypassed callback modal",
        ),
        "semantic input runtime",
    )
    require_tokens(
        game_header,
        (
            "GAME_MODE_WORLD = 0",
            "GAME_MODE_TERMINAL = 12",
            "GAME_PROMPT_KEYBOARD = 0",
            "GAME_PROMPT_CONTROLLER = 1",
            "input_prompt_device",
            "input_command_cursor",
            "game_prepare_input_mode_fixture(",
        ),
        "game input state",
    )
    require_tokens(
        game_source,
        (
            "void game_set_prompt_device(",
            "game->input_prompt_device = GAME_PROMPT_KEYBOARD",
            "game->input_command_cursor = 0",
            "bool game_prepare_input_mode_fixture(",
        ),
        "prompt and fixture runtime",
    )
    require_tokens(
        main_source,
        (
            "int controller_input_test(",
            "input_walk_keyboard_cancel(",
            "input_walk_controller_cancel(",
            "!input_walk_prompts_differ(&keyboard, &controller)",
            "game_input_poll(",
            "game_set_prompt_device(",
            "--controller-input-test",
            "--controls-check",
            "--controls",
            "PASS controller-input actions=%d modes=%d devices=%d",
            "modal-gates=%d",
            "0.66.0",
        ),
        "controller input CLI",
    )
    if render_source.count("controller_prompts(game)") != 17:
        fail("controller prompt branches do not cover all 13 modes")
    require_tokens(
        render_source,
        (
            "D-PAD MOVE/SELECT A ACT B BACK",
            '"A %s  B BACK  %s  H%d/%d"',
            "D-PAD CATEGORY/RECORD A ACT B CLOSE",
            "D-PAD RUNNER/SERVICE A CONFIRM B CLOSE",
            "A/B/D-PAD CONTINUE // SERVICES REMAIN OPEN",
            "ENTER/ESC/ARROWS CONTINUE // SERVICES REMAIN OPEN",
            '"PAD A ACT"',
            '"KEY ENTER"',
            '"PAD X CMD"',
            '"KEY M MAP"',
            "game_input_command_label(game)",
        ),
        "controller prompt rendering",
    )
    require_tokens(
        shared_input_header,
        (
            "kittyin_action_map_gamepad(",
            "kittyin_action_map_advance(",
            "kittyin_action_map_release_all(",
            "kittyin_action_map_active_device(",
        ),
        "shared semantic input API",
    )
    require_tokens(
        shared_posix_source,
        (
            "static void scan_gamepads(",
            '"%s/js%u"',
            "KITTYIN_GAMEPAD_CONNECTED",
            "KITTYIN_GAMEPAD_DISCONNECTED",
        ),
        "shared controller discovery",
    )
    require_tokens(
        makefile,
        (
            "CONTROLLER_INPUT_POLICY :=",
            "CONTROLLER_INPUT_CHECKER :=",
            "test-controller-input:",
            "controller-input-policy:",
            "$(CONTROLLER_INPUT_CHECKER)",
            "./$(BIN) --controller-input-test",
            "./$(BIN) --controls-check controls.cfg",
            "chumrunner-0.66.0.tar.gz",
        ),
        "controller input build wiring",
    )
    require_tokens(
        readme,
        (
            "docs/controller-device-matrix.md",
            "packaging/controller-input-policy.json",
            "make controller-input-policy",
            "make test-controller-input",
            "`controls.cfg`",
            "`./chumrunner --controls FILE`",
            "Ctrl+Q",
            "Ctrl+C",
            "command strip",
            "safehouse modal command-cycle gates",
        ),
        "controller input documentation",
    )
    require_tokens(
        manual_document,
        (
            "# Controller Device Matrix",
            "/dev/input/js0",
            "Xbox-style USB",
            "PlayStation-style USB",
            "Generic dual-stick",
            "Keyboard-only fallback",
            "Launch connected",
            "Hot-plug connect",
            "Hot-plug disconnect",
            "Navigation",
            "Confirm and cancel",
            "Command strip",
            "Analog boundary and repeat",
            "Prompt switch and remap",
            "Physical-device checks remain a release checklist",
            "safehouse response card",
            "command-strip cursor",
        ),
        "manual device matrix",
    )
    require_tokens(
        link_script,
        (
            "check_one kittyin_action_map_gamepad",
            "check_one kittyin_gamepads_poll",
        ),
        "shared-link audit",
    )
    require_tokens(
        gitmodules,
        (
            "third_party/kilix-game-sdk",
            "https://github.com/itsmygithubacct/kilix-game-sdk.git",
        ),
        "shared input submodule",
    )

    requirement = profile_requirement(profile, "CR-PROD-004")
    if requirement.get("status") != "DONE":
        fail("CR-PROD-004 is not sealed DONE in the parity profile")
    evidence = requirement.get("evidence")
    required_evidence = {
        "controls.cfg",
        "src/input.h",
        "src/input.c",
        "src/game.h",
        "src/game.c",
        "src/main.c",
        "src/render.c",
        "docs/controller-device-matrix.md",
        "packaging/controller-input-policy.json",
        "tools/check_controller_input_policy.py",
        "tests/test_controller_input_policy.py",
        "tools/verify_shared_link.sh",
        "Makefile",
    }
    if not isinstance(evidence, list) or not required_evidence.issubset(
        set(evidence)
    ):
        fail("CR-PROD-004 parity evidence is incomplete")

    archive_requirements = {
        "controls.cfg",
        "docs/controller-device-matrix.md",
        "packaging/controller-input-policy.json",
    }
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if not isinstance(archive_paths, list) or not archive_requirements.issubset(
        set(archive_paths)
    ):
        fail("release provenance omits controller input artifacts")
    for path in archive_requirements:
        if f'"{path}"' not in package_source:
            fail(f"release package omits controller input artifact: {path}")

    native = root["automated_test"]
    return {
        "actions": len(EXPECTED_ACTIONS),
        "modes": len(EXPECTED_MODES),
        "devices": len(EXPECTED_DEVICES),
        "walks": int(native["walks"]),
        "prompts": int(native["prompts"]),
        "hotplug": int(native["hotplug_checks"]),
        "remaps": int(native["remap_checks"]),
        "dead_zone": int(native["dead_zone_checks"]),
        "repeats": int(native["repeat_checks"]),
        "modal_gates": int(native["modal_gate_checks"]),
        "bindings": binding_count(entries),
        "layouts": len(EXPECTED_MANUAL["layouts"]),
        "scenarios": len(EXPECTED_MANUAL["scenarios"]),
    }


def load_json(path: Path) -> object:
    return json.loads(path.read_text(encoding="utf-8"))


def git_revision(path: Path) -> str:
    completed = subprocess.run(
        ["git", "-C", str(path), "rev-parse", "HEAD"],
        check=True,
        capture_output=True,
        text=True,
    )
    return completed.stdout.strip()


def checked_out_revisions(project: Path) -> dict[str, str]:
    game_kit = Path(
        os.environ.get(
            "KILIX_GAME_KIT_DIR",
            str(project / "third_party/kilix-game-kit"),
        )
    )
    # kilix-game-kit is a symlink into the SDK checkout, so the SDK is the
    # parent of the RESOLVED path. Taking the parent of the link itself yields
    # third_party/, whose revision is this repository's own HEAD -- which made
    # this check pass only until Chumrunner's next commit.
    game_sdk = game_kit.resolve().parent
    session = game_kit / "third_party/kitty-terminal-session"
    input_root = session / "third_party/kitty-input"
    return {
        "game_sdk_revision": git_revision(game_sdk),
        "terminal_session_revision": git_revision(session),
        "input_revision": git_revision(input_root),
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate Chumrunner's controller input policy"
    )
    parser.add_argument(
        "policy", type=Path, help="path to controller-input-policy.json"
    )
    parser.add_argument(
        "--project-root",
        type=Path,
        default=Path("."),
        help="project root containing source and policies",
    )
    args = parser.parse_args()
    project = args.project_root.resolve()
    game_kit = Path(
        os.environ.get(
            "KILIX_GAME_KIT_DIR",
            str(project / "third_party/kilix-game-kit"),
        )
    )
    shared = (
        game_kit / "third_party/kitty-terminal-session/third_party/kitty-input"
    )
    try:
        result = validate(
            load_json(args.policy.resolve()),
            input_header=(project / "src/input.h").read_text(encoding="utf-8"),
            input_source=(project / "src/input.c").read_text(encoding="utf-8"),
            game_header=(project / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(project, "src/game.c"),
            main_source=read_source(project, "src/main.c"),
            render_source=read_source(project, "src/render.c"),
            makefile=(project / "Makefile").read_text(encoding="utf-8"),
            readme=(project / "README.md").read_text(encoding="utf-8"),
            controls_source=(project / "controls.cfg").read_text(
                encoding="utf-8"
            ),
            manual_document=(
                project / "docs/controller-device-matrix.md"
            ).read_text(encoding="utf-8"),
            profile=load_json(project / "packaging/full-parity-profile.json"),
            provenance=load_json(
                project / "packaging/release-provenance.json"
            ),
            package_source=(project / "tools/package_release.py").read_text(
                encoding="utf-8"
            ),
            link_script=(project / "tools/verify_shared_link.sh").read_text(
                encoding="utf-8"
            ),
            gitmodules=(project / ".gitmodules").read_text(encoding="utf-8"),
            revisions=checked_out_revisions(project),
            shared_input_header=(shared / "include/kitty_input.h").read_text(
                encoding="utf-8"
            ),
            shared_posix_source=(
                shared / "src/kitty_input_posix.c"
            ).read_text(encoding="utf-8"),
        )
    except (
        OSError,
        json.JSONDecodeError,
        subprocess.CalledProcessError,
        ValueError,
    ) as error:
        print(f"controller input policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS controller-input-policy "
        f"actions={result['actions']} modes={result['modes']} "
        f"devices={result['devices']} walks={result['walks']} "
        f"prompts={result['prompts']} hotplug={result['hotplug']} "
        f"remaps={result['remaps']} deadzone={result['dead_zone']} "
        f"repeats={result['repeats']} bindings={result['bindings']} "
        f"modal-gates={result['modal_gates']} "
        f"layouts={result['layouts']} scenarios={result['scenarios']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
