#!/usr/bin/env python3
"""Validate deterministic held world movement and release evidence."""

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
    "command",
    "document",
    "clock",
    "footprint",
    "rules",
    "restore",
    "replay",
    "acceptance",
}
CLOCK_KEYS = {
    "update_hz",
    "position_scale",
    "cardinal_speed",
    "diagonal_speed",
}
FOOTPRINT_KEYS = {
    "half_width",
    "height",
    "actor_foot_offset_y",
    "contact_foot_offset_y",
    "collision_basis",
}
RULE_KEYS = {
    "held_press_release",
    "immediate_facing",
    "opposite_directions_cancel",
    "diagonal_speed_normalized",
    "axis_separated_collision",
    "feet_based_footprint",
    "proposed_position_collision",
    "full_half_corner_fallbacks",
    "solid_world_contacts",
    "cell_entry_semantics_preserved",
    "input_intent_transient",
    "subcell_position_persistent",
    "camera_and_party_use_subcell_position",
}
RESTORE_KEYS = {
    "current_save_version",
    "previous_save_version",
    "previous_position",
    "held_input",
}
REPLAY_KEYS = {
    "held_input_checks",
    "opposite_input_checks",
    "facing_checks",
    "footprint_checks",
    "cell_entry_checks",
    "deterministic_pairs",
    "canonical_roundtrips",
    "keyboard_routes",
    "controller_routes",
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
    "position_scale": 4096,
    "cardinal_speed": 512,
    "diagonal_speed": 362,
}
EXPECTED_FOOTPRINT = {
    "half_width": 1344,
    "height": 1024,
    "actor_foot_offset_y": 1408,
    "contact_foot_offset_y": 1792,
    "collision_basis": "authored-walkability-and-solid-contacts",
}
EXPECTED_RULES = {key: True for key in RULE_KEYS}
EXPECTED_RESTORE = {
    "current_save_version": 17,
    "previous_save_version": 16,
    "previous_position": "continuous-position-preserved",
    "held_input": "transient-reset-zero",
}
EXPECTED_REPLAY = {
    "held_input_checks": 5,
    "opposite_input_checks": 2,
    "facing_checks": 3,
    "footprint_checks": 5,
    "cell_entry_checks": 1,
    "deterministic_pairs": 1,
    "canonical_roundtrips": 2,
    "keyboard_routes": 1,
    "controller_routes": 2,
}
EXPECTED_ACCEPTANCE = {
    "make_target": "test-physical-movement",
    "headless_before_graphics": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "archive_support_files": 2,
}
EXPECTED_OUTPUT = (
    "PASS physical-movement hz=30 cardinal=512 diagonal=362 "
    "held=5 opposite=2 facing=3 footprint=5 entries=1 "
    "deterministic=1 roundtrips=2 keyboard=1 controller=2\n"
)
SUPPORT_PATHS = (
    "docs/physical-movement.md",
    "packaging/physical-movement-policy.json",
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
    makefile: str,
    readme: str,
    document: str,
    save_policy: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "physical movement policy")
    if root["schema_version"] != 1:
        fail("physical movement policy schema must be 1")
    if root["requirement_id"] != "CR-FEEL-001":
        fail("physical movement requirement ID differs")
    if root["command"] != "--physical-movement-test":
        fail("physical movement command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("physical movement document differs")

    clock = exact_object(root["clock"], CLOCK_KEYS, "movement clock")
    footprint = exact_object(
        root["footprint"], FOOTPRINT_KEYS, "movement footprint"
    )
    rules = exact_object(root["rules"], RULE_KEYS, "movement rules")
    restore = exact_object(
        root["restore"], RESTORE_KEYS, "movement restore"
    )
    replay = exact_object(root["replay"], REPLAY_KEYS, "movement replay")
    acceptance = exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "movement acceptance"
    )
    if clock != EXPECTED_CLOCK:
        fail("movement clock contract differs")
    if footprint != EXPECTED_FOOTPRINT:
        fail("movement footprint contract differs")
    if rules != EXPECTED_RULES:
        fail("movement rule contract differs")
    if restore != EXPECTED_RESTORE:
        fail("movement restore contract differs")
    if replay != EXPECTED_REPLAY:
        fail("movement replay contract differs")
    if acceptance != EXPECTED_ACCEPTANCE:
        fail("movement acceptance contract differs")

    require_tokens(
        header,
        (
            "#define CHUM_WORLD_POSITION_SCALE 4096",
            "#define CHUM_WORLD_MOVE_SPEED 512",
            "#define CHUM_WORLD_DIAGONAL_SPEED 362",
            "#define CHUM_WORLD_FOOTPRINT_HALF_WIDTH 1344",
            "#define CHUM_WORLD_FOOTPRINT_HEIGHT 1024",
            "#define CHUM_WORLD_ACTOR_FOOT_OFFSET_Y 1408",
            "#define CHUM_WORLD_CONTACT_FOOT_OFFSET_Y 1792",
            "int player_offset_x;",
            "int player_offset_y;",
            "int movement_held;",
            "game_set_movement_input(",
            "game_player_world_position_x(",
            "typedef struct chum_physical_movement_report",
            "game_physical_movement_selftest(",
        ),
        "physical movement API",
    )
    collision_box_body = function_body(
        game_source, "static chum_collision_box collision_box_at_foot("
    )
    require_tokens(
        collision_box_body,
        (
            "position_x - CHUM_WORLD_FOOTPRINT_HALF_WIDTH",
            "foot_y - CHUM_WORLD_FOOTPRINT_HEIGHT",
            "position_x + CHUM_WORLD_FOOTPRINT_HALF_WIDTH",
            "foot_y",
        ),
        "feet-based collision box",
    )
    actor_box_body = function_body(
        game_source, "static chum_collision_box actor_collision_box("
    )
    require_tokens(
        actor_box_body,
        ("position_y + CHUM_WORLD_ACTOR_FOOT_OFFSET_Y",),
        "actor foot anchor",
    )
    world_box_body = function_body(
        game_source, "static bool world_box_open("
    )
    require_tokens(
        world_box_body,
        (
            "box.right - 1",
            "box.bottom - 1",
            "tile_walkable(game, x, y)",
            "world_tile(game, x, y) != 'N'",
            "CHUM_WORLD_CONTACT_FOOT_OFFSET_Y",
            "collision_boxes_intersect(box, contact)",
        ),
        "proposed world solidity",
    )
    input_body = function_body(
        game_source, "bool game_set_movement_input("
    )
    require_tokens(
        input_body,
        (
            "game->movement_held |= bit;",
            "game->movement_held &= ~bit;",
            "face_movement(game, dx, dy);",
            "movement_intent(game, &intent_x, &intent_y);",
        ),
        "held movement intent",
    )
    update_body = function_body(
        game_source, "static void update_world_movement(game_state *game)\n{"
    )
    require_tokens(
        update_body,
        (
            "CHUM_WORLD_DIAGONAL_SPEED : CHUM_WORLD_MOVE_SPEED",
            "resolve_movement_axis(",
            "world_movement_box_open",
            "enter_world_cell(",
            "game->player_offset_x = offset_x;",
            "game->player_offset_y = offset_y;",
        ),
        "fixed-step movement update",
    )
    if (
        update_body.count("resolve_movement_axis(") != 2
    ):
        fail("fixed-step movement update must resolve both axes")
    fallback_body = function_body(
        game_source, "static bool resolve_movement_axis("
    )
    require_tokens(
        fallback_body,
        (
            "movement_position_open(",
            "half_speed = speed / 2;",
            "movement_corner_nudge(",
        ),
        "full, half-step, and corner movement fallbacks",
    )
    nudge_body = function_body(
        game_source, "static bool movement_corner_nudge("
    )
    require_tokens(
        nudge_body,
        (
            "first_blocked = !box_open(",
            "second_blocked = !box_open(",
            "first_blocked == second_blocked",
            "first_blocked ? speed : -speed",
        ),
        "single-direction corner nudge",
    )
    normalize_body = function_body(
        game_source, "static void normalize_save_boundary_transients("
    )
    require_tokens(
        normalize_body,
        ("game->movement_held = 0;",),
        "movement save boundary",
    )
    replay_body = function_body(
        game_source, "bool game_physical_movement_selftest("
    )
    require_tokens(
        replay_body,
        (
            "CHUM_WORLD_POSITION_SCALE",
            "CHUM_WORLD_MOVE_SPEED",
            "CHUM_WORLD_DIAGONAL_SPEED",
            "CHUM_WORLD_FOOTPRINT_HALF_WIDTH",
            "CHUM_WORLD_CONTACT_FOOT_OFFSET_Y",
            "blocked full step did not use the half-step fallback",
            "single-direction corner probe did not nudge around the wall",
            "world contact did not expose the shared feet-box boundary",
            "memcmp(first_payload, second_payload, GAME_SAVE_BYTES)",
            "GAME_V15_VERSION",
            "result.held_input_checks != 5",
            "result.footprint_checks != 5",
            "result.canonical_roundtrips != 2",
        ),
        "native physical movement replay",
    )
    require_tokens(
        main_source,
        (
            "static bool physical_movement_input_selftest(",
            "game_input_key(",
            "kittyin_action_map_gamepad(",
            "game_input_release_all(",
            "static int physical_movement_test(void)",
            'strcmp(argv[1], "--physical-movement-test")',
            "PASS physical-movement hz=%d cardinal=%d diagonal=%d",
        ),
        "semantic movement input and CLI",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--physical-movement-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("physical movement replay must run before graphics initialization")
    require_tokens(
        render_source,
        (
            "game_player_world_position_x(game)",
            "game_player_world_position_y(game)",
            "static int collect_scrolling_party(",
            "static void configure_scrolling_world_view(",
        ),
        "subcell rendering",
    )
    require_tokens(
        makefile,
        (
            "PHYSICAL_MOVEMENT_POLICY :=",
            "PHYSICAL_MOVEMENT_CHECKER :=",
            "test-physical-movement:",
            "./$(BIN) --physical-movement-test",
            "physical-movement-policy:",
            "--archive $(DIST_ARCHIVE)",
        ),
        "physical movement build wiring",
    )
    require_tokens(
        readme,
        (
            "`docs/physical-movement.md`",
            "`packaging/physical-movement-policy.json`",
            "`make test-physical-movement`",
            "`./chumrunner --physical-movement-test`",
        ),
        "physical movement public documentation",
    )
    require_tokens(
        document,
        (
            "# Physical World Movement",
            "30-update-per-second",
            "4,096 fixed units",
            "one map cell every eight updates",
            "21-by-8 logical-pixel rectangle",
            "proposed position",
            "corner nudge",
            "solid actors",
            "Version-17 and version-16 saves",
            "make test-physical-movement",
            "./chumrunner --physical-movement-test",
            "runs the replay directly",
            "packaged executable",
        ),
        "physical movement guide",
    )

    if not isinstance(save_policy, dict):
        fail("save boundary policy must be an object")
    format_policy = save_policy.get("format")
    categories = save_policy.get("state_categories")
    transient = save_policy.get("transient_state")
    if (
        not isinstance(format_policy, dict)
        or format_policy.get("current_version") != 17
    ):
        fail("save boundary policy omits movement save version")
    persistent_fields: set[object] = set()
    if isinstance(categories, dict):
        for fields in categories.values():
            if isinstance(fields, list):
                persistent_fields.update(fields)
    transient_fields = {
        entry.get("field")
        for entry in transient
        if isinstance(entry, dict)
    } if isinstance(transient, list) else set()
    if not {
        "player_facing",
        "player_offset_x",
        "player_offset_y",
    }.issubset(persistent_fields) or "movement_held" not in transient_fields:
        fail("save boundary policy omits movement state")

    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits physical movement support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "physical movement release package",
    )
    return {
        "update_hz": clock["update_hz"],
        "cardinal_speed": clock["cardinal_speed"],
        "diagonal_speed": clock["diagonal_speed"],
        "rule_checks": len(rules),
        "replay_checks": sum(replay.values()),
        "archive_support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"physical movement binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"movement-{environment_label}",
            "LOGNAME": f"movement-{environment_label}",
            "HOSTNAME": f"movement-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-movement-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--physical-movement-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "physical movement replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("physical movement replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("physical movement replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("physical movement process replays are not byte-identical")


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
            fail("release archive does not have one movement prefix")
        prefix = next(iter(prefixes))
        members = {member.name: member for member in files}
        for relative in SUPPORT_PATHS:
            name = (PurePosixPath(prefix) / relative).as_posix()
            member = members.get(name)
            if member is None:
                fail(f"release archive omits movement support: {relative}")
            stream = archive.extractfile(member)
            if (
                stream is None
                or stream.read() != (root / relative).read_bytes()
            ):
                fail(f"release movement support differs: {relative}")
        binary_name = (PurePosixPath(prefix) / "chumrunner").as_posix()
        packaged = members.get(binary_name)
        if packaged is None or packaged.mode & 0o111 == 0:
            fail("release archive omits executable movement binary")
        stream = archive.extractfile(packaged)
        if stream is None:
            fail("release movement binary cannot be read")
        packaged_bytes = stream.read()
        if (
            binary is not None
            and packaged_bytes != binary.resolve().read_bytes()
        ):
            fail("release movement binary differs from the gated binary")

    with tempfile.TemporaryDirectory(
        prefix="chumrunner-movement-archive-"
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
            load_json(args.policy, "physical movement policy"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=(root / "src/game.c").read_text(encoding="utf-8"),
            main_source=(root / "src/main.c").read_text(encoding="utf-8"),
            render_source=(root / "src/render.c").read_text(
                encoding="utf-8"
            ),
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
        print(f"FAIL physical-movement-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS physical-movement-policy "
        f"hz={counts['update_hz']} "
        f"cardinal={counts['cardinal_speed']} "
        f"diagonal={counts['diagonal_speed']} "
        f"rules={counts['rule_checks']} "
        f"replay={counts['replay_checks']} "
        f"support={counts['archive_support']} archive={archive_support}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
