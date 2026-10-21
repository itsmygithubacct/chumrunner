#!/usr/bin/env python3
"""Validate conversation presentation, input, and packaged replay."""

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
    "layout_contract",
    "identity_contract",
    "advance_contract",
    "history_contract",
    "input_contract",
    "render_contract",
    "native_test",
}
LAYOUT = {
    "logical_size": [320, 240],
    "full_screen": True,
    "world_backdrop_visible": False,
    "portrait_size": [80, 80],
    "prompt_lines": 2,
    "choice_rows": 4,
    "footer_height": 20,
}
IDENTITY = {
    "dialogues": 12,
    "speaker_labels": 12,
    "portrait_atlas": "assets/graphics/atlases/portraits-native.png",
    "portrait_grid": {
        "columns": 20,
        "rows": 2,
        "cell_width": 80,
        "cell_height": 80,
    },
    "portrait_dialogues": [
        {"id": "mara-velle", "column": 10, "row": 0},
        {"id": "uncle-static", "column": 17, "row": 1},
        {"id": "doctor-pale", "column": 13, "row": 1},
        {"id": "nix-bell", "column": 18, "row": 1},
        {"id": "edda-moss", "column": 14, "row": 1},
        {"id": "finch-hunt", "column": 10, "row": 1},
        {"id": "darrow-senn", "column": 16, "row": 1},
        {"id": "static-passenger-loop", "column": 17, "row": 1},
        {"id": "patch-swarm-plan", "column": 2, "row": 1},
        {"id": "choir-nine-locks", "column": 19, "row": 1},
        {"id": "cipher-release-graph", "column": 1, "row": 1},
        {"id": "voss-core-settlement", "column": 11, "row": 1},
    ],
    "speaker_label_fallbacks": 0,
}
ADVANCE = {
    "text_speeds": ["slow", "normal", "fast", "instant"],
    "progressive_modes": 3,
    "choice_paths": [
        "confirm",
        "direct-number",
        "supportive-pragmatic",
        "controller-command",
    ],
    "unfinished_choice_reveals_first": True,
    "shortcut_projection": "visible-choice-order",
    "visible_states": ["REVEAL", "PICK"],
    "interrupt_devices": [
        "keyboard-escape",
        "controller-cancel",
    ],
    "interrupt_records_choice": False,
    "conversation_can_reopen": True,
}
HISTORY = {
    "slots": 12,
    "encoding": "stable-two-bit-choice-history",
    "saved": True,
    "later_callbacks": True,
    "visible_counter": "Hn/12",
}
INPUT = {
    "keyboard_actions": [
        "direct-choice-reveal",
        "escape-interrupt",
        "confirm-reveal",
        "choice-select",
        "confirm-pick",
        "supportive-reveal",
        "supportive-pick",
    ],
    "controller_actions": [
        "command-reveal",
        "command-pick",
        "cancel-interrupt",
        "confirm-reveal",
        "confirm-pick",
    ],
    "keyboard_presses": 7,
    "controller_presses": 5,
    "reveal_gates": 8,
    "interrupts": 2,
    "device_specific_prompts": True,
}
RENDERS = [
    {
        "id": "conversation-reveal-keyboard",
        "state": "progressive-reveal",
        "width": 640,
        "height": 400,
        "device": "keyboard",
        "crc32": "7635a297",
    },
    {
        "id": "conversation-ready-controller",
        "state": "ready-with-history",
        "width": 960,
        "height": 540,
        "device": "controller",
        "crc32": "0490ac54",
    },
    {
        "id": "conversation-principal-keyboard",
        "state": "principal-portrait",
        "width": 640,
        "height": 400,
        "device": "keyboard",
        "crc32": "8b4e41ee",
    },
]
NATIVE = {
    "function": "conversation_ui_test",
    "command": "--conversation-ui-test",
    "make_target": "test-conversation-ui",
    "full_screen": True,
    "dialogues": 12,
    "portraits": 12,
    "fallbacks": 0,
    "history_slots": 12,
    "text_speeds": 4,
    "reveal_gates": 8,
    "interrupts": 2,
    "keyboard_presses": 7,
    "controller_presses": 5,
    "unique_viewports": 2,
    "render_fixtures": 3,
}
EXPECTED_OUTPUT = (
    "PASS conversation-ui layout=full dialogues=12 portraits=12 fallbacks=0 "
    "history=12 text-speeds=4 reveal-gates=8 interrupts=2 "
    "keyboard=7 controller=5 viewports=2 renders=3 "
    "hashes="
    + "/".join(render["crc32"] for render in RENDERS)
    + "\n"
)
# Each lock is recorded once, in RENDERS; the header macros and
# the native output must both agree with that record.
HASH_MACROS = dict(
    zip(
        (
            "GAME_EXPECTED_CONVERSATION_REVEAL_CRC",
            "GAME_EXPECTED_CONVERSATION_READY_CRC",
            "GAME_EXPECTED_CONVERSATION_PRINCIPAL_CRC",
        ),
        (render["crc32"] for render in RENDERS),
        strict=True,
    )
)
SUPPORT_PATHS = (
    "docs/conversation-ui.md",
    "packaging/conversation-ui-policy.json",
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


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    def data(path: str) -> Any:
        return json.loads(text(path))

    return {
        "game_header": text("src/game.h"),
        "game_source": text("src/game.c"),
        "main_source": text("src/main.c"),
        "render_source": text("src/render.c"),
        "input_source": text("src/input.c"),
        "content": data("content/campaign.json"),
        "manifest": data("assets/graphics/manifest.json"),
        "makefile": text("Makefile"),
        "readme": text("README.md"),
        "document": text("docs/conversation-ui.md"),
        "packager": text("tools/package_release.py"),
        "provenance": data("packaging/release-provenance.json"),
    }


def validate(
    policy: object,
    *,
    game_header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    input_source: str,
    content: object,
    manifest: object,
    makefile: str,
    readme: str,
    document: str,
    packager: str,
    provenance: object,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "conversation UI policy")
    if root["schema_version"] != 1:
        fail("schema version must be 1")
    if root["requirement_id"] != "CR-DIALOG-005":
        fail("requirement id must be CR-DIALOG-005")
    if root["layout_contract"] != LAYOUT:
        fail("layout contract differs")
    if root["identity_contract"] != IDENTITY:
        fail("identity contract differs")
    if root["advance_contract"] != ADVANCE:
        fail("advance contract differs")
    if root["history_contract"] != HISTORY:
        fail("history contract differs")
    if root["input_contract"] != INPUT:
        fail("input contract differs")
    render = root["render_contract"]
    if render != {"unique_viewports": 2, "renders": RENDERS}:
        fail("render contract differs")
    if root["native_test"] != NATIVE:
        fail("native test contract differs")

    if not isinstance(content, dict):
        fail("campaign content must be an object")
    dialogues = content.get("dialogues")
    if not isinstance(dialogues, list) or len(dialogues) != 12:
        fail("campaign dialogue catalog differs")
    by_id = {
        item.get("id"): item
        for item in dialogues
        if isinstance(item, dict)
    }
    if len(by_id) != 12 or any(
        item["id"] not in by_id
        for item in IDENTITY["portrait_dialogues"]
    ):
        fail("portrait dialogue ids differ")
    if any(
        not isinstance(item.get("speaker"), str) or
        not item["speaker"]
        for item in dialogues
    ):
        fail("speaker identity is incomplete")

    if not isinstance(manifest, dict):
        fail("graphics manifest must be an object")
    atlases = manifest.get("atlases")
    if not isinstance(atlases, list):
        fail("graphics atlas list is missing")
    portrait_atlas = next(
        (
            atlas for atlas in atlases
            if isinstance(atlas, dict) and
            atlas.get("id") == "portraits-native"
        ),
        None,
    )
    if not isinstance(portrait_atlas, dict):
        fail("portrait atlas is missing")
    grid = portrait_atlas.get("grid")
    expected_grid = IDENTITY["portrait_grid"]
    if (
        portrait_atlas.get("path") != IDENTITY["portrait_atlas"] or
        not isinstance(grid, dict) or
        any(grid.get(key) != value for key, value in expected_grid.items())
    ):
        fail("portrait atlas contract differs")

    history_body = function_body(
        game_source, "int game_dialogue_history_count(")
    require_tokens(
        history_body,
        (
            "dialogue_id < CHUM_DIALOGUE_COUNT",
            "game_dialogue_recorded_choice(game, dialogue_id)",
            "count++",
        ),
        "dialogue history counter",
    )
    speaker_portrait_body = function_body(
        game_source, "bool game_speaker_portrait_cell(")
    require_tokens(
        speaker_portrait_body,
        (
            '"ROOK"',
            '"CIPHER"',
            '"PATCH"',
            '"MARA VELLE"',
            '"SERA VOSS"',
            '"DOCTOR PALE"',
            '"EDDA MOSS"',
            '"DARROW SENN"',
            '"UNCLE STATIC"',
            '"NIX BELL"',
            '"CHOIR NINE"',
            "*row = high_stakes ? 1 : 0;",
        ),
        "speaker portrait mapping",
    )
    portrait_body = function_body(
        game_source, "bool game_dialogue_portrait_cell(")
    require_tokens(
        portrait_body,
        (
            "game_content_dialogue(dialogue_id)",
            "game_speaker_portrait_cell(",
            "dialogue->speaker, dialogue_id != 0, column, row",
        ),
        "dialogue portrait mapping",
    )
    choose_body = function_body(
        game_source, "game_event game_dialogue_choose(")
    require_tokens(
        choose_body,
        (
            "game_accessibility_current_text_complete(game)",
            "game_accessibility_complete_current_text(game);",
            "return GAME_EVENT_CONFIRM;",
        ),
        "accessible dialogue choice",
    )
    if choose_body.find(
        "game_accessibility_current_text_complete(game)"
    ) > choose_body.find(
        "choice = &dialogue->choices[choice_index];"
    ):
        fail("accessible dialogue reveal occurs after choice activation")
    shortcut_body = function_body(
        game_source, "game_event game_dialogue_choice("
    )
    require_tokens(
        shortcut_body,
        ("game_dialogue_choose_visible(", "supportive ? 0 : 1"),
        "supportive-pragmatic visible projection",
    )
    back_body = function_body(game_source, "game_event game_back(")
    require_tokens(
        back_body,
        (
            "if (game->mode == GAME_MODE_DIALOGUE)",
            "game->dialogue_id = -1;",
            "game->mode = GAME_MODE_WORLD;",
            '"Conversation deferred; no choice was recorded."',
        ),
        "dialogue interruption",
    )
    require_tokens(
        game_source,
        (
            "write_u32(payload, &offset, game->dialogue_choice_history);",
            "&restored.dialogue_choice_history",
            "record_dialogue_choice(game, dialogue_id, choice_index);",
        ),
        "durable dialogue history",
    )
    require_tokens(
        game_header,
        (
            "int game_dialogue_history_count(const game_state *game);",
            "bool game_dialogue_portrait_cell(",
        ),
        "dialogue public contract",
    )
    for macro, expected in HASH_MACROS.items():
        match = re.search(
            rf"#define {re.escape(macro)} "
            rf"UINT32_C\(0x([0-9a-f]{{8}})\)",
            game_header,
        )
        if not match or match.group(1) != expected:
            fail(f"render hash macro differs: {macro}")

    require_tokens(
        render_source,
        (
            "static const kilix_asset_image *game_portraits;",
            "static kilix_asset_atlas game_portrait_atlas;",
            '"portraits-native"',
            "portrait_cell(",
            "game_dialogue_portrait_cell(",
            "draw_dialogue_identity_card(",
            "selected_portrait, localized_speaker",
            "game_dialogue_history_count(game)",
            '"CONVERSATION"',
            '"DECISION %02d/%02d"',
            '"PORTRAIT VERIFIED"',
            '"CHOOSE A RESPONSE"',
            "draw_dialogue_summary_wrapped(",
            '"A %s  B BACK  %s  H%d/%d"',
            '"ENTER %s  ESC BACK  %s  H%d/%d"',
            "portrait, 80, 80, 1.0f",
            "0.0f, 220.0f, 320.0f, 20.0f",
        ),
        "conversation renderer",
    )
    render_body = function_body(render_source, "bool game_render(")
    dialogue_branch = render_body.find(
        "if (game->mode == GAME_MODE_DIALOGUE) {"
    )
    legacy_backdrop = render_body.find("draw_backdrop(renderer")
    if (
        dialogue_branch < 0 or
        legacy_backdrop < 0 or
        dialogue_branch > legacy_backdrop
    ):
        fail("full-screen conversation must bypass the world backdrop")
    test_body = function_body(
        main_source, "int conversation_ui_test(")
    require_tokens(
        test_body,
        (
            "conversation_metadata_selftest(",
            "conversation_text_speed_selftest(",
            "conversation_interrupt_selftest(",
            "conversation_hidden_projection_selftest(",
            '"conversation-reveal-keyboard"',
            '"conversation-ready-controller"',
            '"conversation-principal-keyboard"',
            "matrix_ui_keyboard_press(",
            "matrix_ui_controller_button(",
            "game_dialogue_history_count(",
            "keyboard_presses != 7",
            "controller_presses != 5",
            '"PASS conversation-ui layout=full dialogues=12 portraits=12 fallbacks=0 "',
        ),
        "conversation native replay",
    )
    hidden_projection = function_body(
        main_source, "static bool conversation_hidden_projection_selftest("
    )
    require_tokens(
        hidden_projection,
        (
            "matrix_ui_keyboard_press(&input, &keyboard, '2', NULL)",
            "equipment_preview_controller_down(&input, &controller, NULL)",
            "controller.dialogue_cursor != 2",
            "game_dialogue_choice(&yes_no, false)",
            "game_dialogue_recorded_choice(",
            "game_save_decode(&restored, payload, sizeof payload)",
        ),
        "middle-hidden dialogue projection",
    )
    require_tokens(
        main_source,
        (
            "--conversation-ui-test FILE",
            'strcmp(argv[1], "--conversation-ui-test") == 0',
        ),
        "conversation command",
    )
    require_tokens(
        input_source,
        (
            "static const game_input_command DIALOGUE_COMMANDS[]",
            "{'1', 0u, \"CHOICE 1\"}",
            "{'4', 0u, \"CHOICE 4\"}",
            "{'y', 0u, \"SUPPORTIVE\"}",
            "{'n', 0u, \"PRAGMATIC\"}",
        ),
        "dialogue input commands",
    )

    require_tokens(
        makefile,
        (
            "CONVERSATION_UI_POLICY := packaging/conversation-ui-policy.json",
            "CONVERSATION_UI_CHECKER := tools/check_conversation_ui_policy.py",
            "test-conversation-ui: $(BIN) | build",
            "./$(BIN) --conversation-ui-test build/conversation-ui",
            "conversation-ui-policy:",
            "chumrunner-0.65.0.tar.gz",
        ),
        "conversation release wiring",
    )
    if makefile.count(
        "$(CONVERSATION_UI_CHECKER)"
    ) < 3:
        fail("conversation checker is not used by source and archive gates")
    require_tokens(
        readme,
        (
            "### Conversation presentation",
            "make test-conversation-ui",
            "docs/conversation-ui.md",
            "full-screen",
            "reveal",
            "portrait",
            "Hn/12",
        ),
        "README conversation contract",
    )
    require_tokens(
        document,
        (
            "# Conversation UI contract",
            "CR-DIALOG-005",
            "320×240 full-screen",
            "80×80",
            "world backdrop is not rendered",
            "Escape",
            "controller cancel",
            "stable two-bit choice record",
            "0490ac54",
            "0490ac54",
            "8b4e41ee",
        ),
        "conversation documentation",
    )
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in packager:
            fail(f"packager omits conversation support: {path}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict) else None
    )
    if not isinstance(required, list) or any(
        path not in required for path in SUPPORT_PATHS
    ):
        fail("provenance omits conversation UI support")

    return {
        "full_screen": 1,
        "dialogues": 12,
        "portraits": 12,
        "fallbacks": 0,
        "history": 12,
        "text_speeds": 4,
        "reveal_gates": 8,
        "interrupts": 2,
        "keyboard": 7,
        "controller": 5,
        "viewports": 2,
        "renders": 3,
        "archive_support": 2,
    }


def run_replay(binary: Path, marker: str) -> None:
    binary = binary.resolve()
    environment = os.environ.copy()
    for candidate in (binary.parent, binary.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate)
            break
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-conversation-ui-{marker}-"
    ) as directory:
        prefix = Path(directory) / "capture"
        completed = subprocess.run(
            [
                str(binary),
                "--conversation-ui-test",
                str(prefix),
            ],
            cwd=binary.parent,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=30,
        )
        if completed.returncode != 0:
            fail(
                "conversation UI replay failed: "
                f"exit={completed.returncode} "
                f"stderr={completed.stderr.strip()}"
            )
        if completed.stderr or completed.stdout != EXPECTED_OUTPUT:
            fail("replay output differs")
        expected = {
            Path(
                f"{prefix}.conversation-reveal-keyboard.ppm"
            ),
            Path(
                f"{prefix}.conversation-ready-controller.ppm"
            ),
            Path(
                f"{prefix}.conversation-principal-keyboard.ppm"
            ),
        }
        if any(not path.is_file() or path.stat().st_size == 0
               for path in expected):
            fail("conversation UI replay captures are incomplete")


def run_archive_replay(archive_path: Path) -> None:
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-conversation-ui-archive-"
    ) as directory:
        destination = Path(directory)
        with tarfile.open(archive_path, mode="r:gz") as archive:
            members = archive.getmembers()
            roots: set[str] = set()
            names: set[str] = set()
            for member in members:
                path = PurePosixPath(member.name)
                if (
                    path.is_absolute() or
                    ".." in path.parts or
                    len(path.parts) < 2 or
                    not member.isfile()
                ):
                    fail(f"unsafe archive member: {member.name}")
                roots.add(path.parts[0])
                names.add(member.name)
            if len(roots) != 1:
                fail("archive must have one release root")
            root_name = next(iter(roots))
            required = {
                f"{root_name}/chumrunner",
                f"{root_name}/docs/conversation-ui.md",
                f"{root_name}/packaging/conversation-ui-policy.json",
                f"{root_name}/assets/graphics/atlases/portraits-native.png",
                f"{root_name}/assets/graphics/manifest.json",
            }
            if not required.issubset(names):
                fail("archive omits conversation UI runtime/support files")
            for member in members:
                output = destination / member.name
                output.parent.mkdir(parents=True, exist_ok=True)
                stream = archive.extractfile(member)
                if stream is None:
                    fail(f"archive member cannot be read: {member.name}")
                output.write_bytes(stream.read())
                output.chmod(member.mode & 0o777)
        run_replay(destination / root_name / "chumrunner", "archive")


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
            run_replay(args.binary, "source")
        if args.archive:
            run_archive_replay(args.archive)
    except (
        json.JSONDecodeError,
        OSError,
        subprocess.SubprocessError,
        tarfile.TarError,
        ValueError,
    ) as error:
        print(f"FAIL conversation-ui-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS conversation-ui-policy layout=full "
        + " ".join(
            f"{key.replace('_', '-')}={value}"
            for key, value in counts.items()
            if key != "full_screen"
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
