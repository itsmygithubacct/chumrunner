#!/usr/bin/env python3
"""Validate authored-world encounter behavior and release evidence."""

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
    "space",
    "rules",
    "restore",
    "replay",
    "acceptance",
}
SPACE_KEYS = {
    "columns",
    "rows",
    "tile_pixels",
    "position_scale",
    "update_hz",
}
RULE_KEYS = {
    "authored_world_is_spatial_authority",
    "origin_position_continuous",
    "live_held_movement",
    "action_point_cell_crossings",
    "feet_based_collision",
    "proposed_position_collision",
    "full_half_corner_fallbacks",
    "authored_tile_semantics",
    "actor_scale_interpolation",
    "camera_uses_active_actor_position",
    "foreground_occlusion_preserved",
    "ground_y_sorted_depth",
    "stable_depth_ties",
    "target_anchored_tactical_prompts",
    "bespoke_landmarks_preserved",
    "ambient_residents_preserved",
    "retreat_requires_authored_exit",
    "resolution_position_continuous",
}
RESTORE_KEYS = {
    "current_save_version",
    "previous_save_version",
    "current_positions",
    "previous_positions",
    "active_subcell",
    "other_interpolation",
}
REPLAY_KEYS = {
    "origin_checks",
    "held_input_checks",
    "footprint_checks",
    "world_semantic_checks",
    "interpolation_checks",
    "retreat_checks",
    "continuity_checks",
    "migration_checks",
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
EXPECTED_SPACE = {
    "columns": 20,
    "rows": 16,
    "tile_pixels": 32,
    "position_scale": 4096,
    "update_hz": 30,
}
EXPECTED_RESTORE = {
    "current_save_version": 17,
    "previous_save_version": 16,
    "current_positions": "absolute-authored-world-cells",
    "previous_positions": "local-tactical-cells",
    "active_subcell": "durable-derived-interpolation",
    "other_interpolation": "transient-settle",
}
EXPECTED_REPLAY = {
    "origin_checks": 2,
    "held_input_checks": 2,
    "footprint_checks": 2,
    "world_semantic_checks": 8,
    "interpolation_checks": 2,
    "retreat_checks": 2,
    "continuity_checks": 2,
    "migration_checks": 1,
    "deterministic_pairs": 1,
    "canonical_roundtrips": 2,
    "keyboard_routes": 1,
    "controller_routes": 2,
}
EXPECTED_ACCEPTANCE = {
    "make_target": "test-same-world-encounters",
    "headless_before_graphics": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "archive_support_files": 2,
}
EXPECTED_OUTPUT = (
    "PASS same-world-encounter hz=30 grid=20x16 "
    "origin=2 held=2 footprint=2 semantics=8 "
    "interpolation=2 retreats=2 continuity=2 migrations=1 "
    "deterministic=1 roundtrips=2 keyboard=1 controller=2\n"
)
SUPPORT_PATHS = (
    "docs/same-world-encounters.md",
    "packaging/same-world-encounter-policy.json",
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
    root = exact_object(policy, ROOT_KEYS, "same-world encounter policy")
    if root["schema_version"] != 1:
        fail("same-world encounter policy schema must be 1")
    if root["requirement_id"] != "CR-FEEL-002":
        fail("same-world encounter requirement ID differs")
    if root["command"] != "--same-world-encounter-test":
        fail("same-world encounter command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("same-world encounter document differs")

    space = exact_object(root["space"], SPACE_KEYS, "encounter space")
    rules = exact_object(root["rules"], RULE_KEYS, "encounter rules")
    restore = exact_object(root["restore"], RESTORE_KEYS, "encounter restore")
    replay = exact_object(root["replay"], REPLAY_KEYS, "encounter replay")
    acceptance = exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "encounter acceptance"
    )
    if space != EXPECTED_SPACE:
        fail("encounter space contract differs")
    if rules != {key: True for key in RULE_KEYS}:
        fail("encounter rule contract differs")
    if restore != EXPECTED_RESTORE:
        fail("encounter restore contract differs")
    if replay != EXPECTED_REPLAY:
        fail("encounter replay contract differs")
    if acceptance != EXPECTED_ACCEPTANCE:
        fail("encounter acceptance contract differs")

    require_tokens(
        header,
        (
            "#define CHUM_ENCOUNTER_COLUMNS GAME_WORLD_COLUMNS",
            "#define CHUM_ENCOUNTER_ROWS GAME_WORLD_ROWS",
            "int encounter_crew_offset_x[CHUM_CREW_COUNT];",
            "int encounter_enemy_offset_x[CHUM_ENEMY_MAX];",
            "game_crew_encounter_position_x(",
            "game_enemy_encounter_position_x(",
            "typedef struct chum_same_world_encounter_report",
            "game_same_world_encounter_selftest(",
        ),
        "same-world encounter API",
    )
    tile_body = function_body(game_source, "char battle_tile(")
    require_tokens(
        tile_body,
        (
            "world_tile(game, x, y)",
            "tile == '~'",
            "tile == 'D'",
            "tile == 'c'",
            "tile == 'J'",
            "tile == 'T' || tile == 'I'",
        ),
        "authored encounter semantics",
    )
    begin_body = function_body(
        game_source, "game_event game_begin_encounter("
    )
    require_tokens(
        begin_body,
        (
            "game->player_x",
            "game->player_y",
            "find_encounter_spawn(",
            "sync_player_to_active_encounter(game);",
            "clear_encounter_offsets(game);",
        ),
        "same-world encounter deployment",
    )
    movement_body = function_body(
        game_source,
        "void update_encounter_movement(game_state *game)\n{",
    )
    require_tokens(
        movement_body,
        (
            "CHUM_WORLD_DIAGONAL_SPEED : CHUM_WORLD_MOVE_SPEED",
            "resolve_movement_axis(",
            "encounter_movement_box_open",
            "sync_player_to_active_encounter(game);",
            "encounter_retreat_cell(game, next_x, next_y)",
            "spend_action_points(game, 1);",
        ),
        "actor-scale encounter movement",
    )
    if movement_body.count("resolve_movement_axis(") != 2:
        fail("encounter movement must resolve both collision axes")
    back_body = function_body(game_source, "game_event game_back(")
    require_tokens(
        back_body,
        (
            "encounter_retreat_cell(",
            "Retreat is physical:",
            "return GAME_EVENT_CONFIRM;",
        ),
        "physical retreat",
    )
    replay_body = function_body(
        game_source, "bool game_same_world_encounter_selftest("
    )
    require_tokens(
        replay_body,
        (
            "result.columns = CHUM_ENCOUNTER_COLUMNS;",
            "result.world_semantic_checks += 6;",
            "result.interpolation_checks++;",
            "encounter corner-nudge fixture did not start",
            "encounter movement did not share the corner nudge fallback",
            "result.footprint_checks != 2",
            "game_back(&first)",
            "GAME_V16_VERSION",
            "memcmp(first_payload, second_payload, GAME_SAVE_BYTES)",
            "result.canonical_roundtrips != 2",
        ),
        "native same-world encounter replay",
    )
    require_tokens(
        main_source,
        (
            "bool same_world_encounter_input_selftest(",
            "int same_world_encounter_test(void)",
            'strcmp(argv[1], "--same-world-encounter-test")',
            "PASS same-world-encounter hz=%d grid=%dx%d",
            "game_input_key(",
            "kittyin_action_map_gamepad(",
            "game_input_release_all(",
            '"null-market-landmarks"',
            '"null-market-landmarks-encounter"',
        ),
        "same-world input and CLI",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--same-world-encounter-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("same-world replay must run before graphics initialization")
    require_tokens(
        render_source,
        (
            "draw_scrolling_world_environment(renderer, world_view, game);",
            "draw_encounter_retreat_routes(",
            "crew_encounter_center_x(",
            "enemy_encounter_center_x(",
            "collect_null_market_depth_items(",
            "draw_null_market_resident(",
            "draw_tactical_world_depth_layer(",
            "world_depth_item_before(",
            "stable_key",
            "draw_target_anchored_tag(",
            '"HIT %d%% D%d-%d AP%d"',
            "configure_scrolling_world_view(",
        ),
        "same-world encounter rendering",
    )
    require_tokens(
        makefile,
        (
            "SAME_WORLD_ENCOUNTER_POLICY :=",
            "SAME_WORLD_ENCOUNTER_CHECKER :=",
            "test-same-world-encounters:",
            "./$(BIN) --same-world-encounter-test",
            "same-world-encounter-policy:",
            "--archive $(DIST_ARCHIVE)",
        ),
        "same-world encounter build wiring",
    )
    require_tokens(
        readme,
        (
            "`docs/same-world-encounters.md`",
            "`packaging/same-world-encounter-policy.json`",
            "`make test-same-world-encounters`",
            "`./chumrunner --same-world-encounter-test`",
        ),
        "same-world encounter public documentation",
    )
    require_tokens(
        document,
        (
            "# Same-World Encounters",
            "full 20-by-12 authored area",
            "30-update-per-second",
            "Pressing Escape",
            "Version-17 saves",
            "Version-16 encounter saves",
            "safehouse canopy",
            "courier spine",
            "ferry arcade",
            "ground-contact-Y depth queue",
            "single-direction corner nudge",
            "target-anchored tag",
            "off-playfield message strip",
            "make test-same-world-encounters",
            "./chumrunner --same-world-encounter-test",
            "packaged executable",
        ),
        "same-world encounter guide",
    )

    if not isinstance(save_policy, dict):
        fail("save boundary policy must be an object")
    format_policy = save_policy.get("format")
    transient = save_policy.get("transient_state")
    if (
        not isinstance(format_policy, dict)
        or format_policy.get("current_version") != 17
    ):
        fail("save boundary policy omits encounter save version")
    transient_fields = {
        entry.get("field")
        for entry in transient
        if isinstance(entry, dict)
    } if isinstance(transient, list) else set()
    if not {
        "encounter_crew_offset_x",
        "encounter_crew_offset_y",
        "encounter_enemy_offset_x",
        "encounter_enemy_offset_y",
    }.issubset(transient_fields):
        fail("save boundary policy omits encounter interpolation state")

    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits same-world support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "same-world encounter release package",
    )
    return {
        "rules": len(rules),
        "replay": sum(replay.values()),
        "support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"same-world encounter binary does not exist: {binary}")
    if executable.read_bytes()[:4] != b"\x7fELF":
        fail("same-world encounter replay binary is not a native ELF image")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"encounter-{label}",
            "LOGNAME": f"encounter-{label}",
            "HOSTNAME": f"encounter-{label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-encounter-{label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--same-world-encounter-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "same-world encounter replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("same-world encounter replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("same-world encounter replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("same-world encounter process replays are not byte-identical")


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
            fail("release archive does not have one encounter prefix")
        prefix = next(iter(prefixes))
        members = {member.name: member for member in files}
        for relative in SUPPORT_PATHS:
            name = (PurePosixPath(prefix) / relative).as_posix()
            member = members.get(name)
            if member is None:
                fail(f"release archive omits encounter support: {relative}")
            stream = archive.extractfile(member)
            if stream is None or stream.read() != (root / relative).read_bytes():
                fail(f"release encounter support differs: {relative}")
        binary_name = (PurePosixPath(prefix) / "chumrunner").as_posix()
        packaged = members.get(binary_name)
        if packaged is None or packaged.mode & 0o111 == 0:
            fail("release archive omits executable encounter binary")
        stream = archive.extractfile(packaged)
        if stream is None:
            fail("release encounter binary cannot be read")
        packaged_bytes = stream.read()
        if (
            binary is not None
            and packaged_bytes != binary.resolve().read_bytes()
        ):
            fail("release encounter binary differs from the gated binary")

    with tempfile.TemporaryDirectory(
        prefix="chumrunner-encounter-archive-"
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
            load_json(args.policy, "same-world encounter policy"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            render_source=read_source(root, "src/render.c"),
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
            archive_support = verify_archive(args.archive, root, args.binary)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL same-world-encounter-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS same-world-encounter-policy "
        f"rules={counts['rules']} replay={counts['replay']} "
        f"support={counts['support']} archive={archive_support}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
