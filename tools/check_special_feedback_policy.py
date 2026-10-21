#!/usr/bin/env python3
"""Validate special actions, reactions, audio, and reduced-effects feedback."""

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
    "spell_feedback",
    "cyberware_feedback",
    "cooldown_feedback",
    "action_feedback",
    "visual_contract",
    "audio_contract",
    "transient_contract",
    "native_test",
}
SPELL = {
    "states": ["applied", "resisted", "reduced-effects"],
    "values": ["force", "resistance", "drain"],
    "spell_states": 3,
    "force_checks": 3,
    "resistance_checks": 2,
    "drain_checks": 3,
}
CYBERWARE = {
    "source": "installed-primary-cyberware",
    "trigger": "augmented-role-action",
    "shows": ["equipment-name", "power", "active-state"],
    "activations": 3,
}
COOLDOWN = {
    "source": "program-refresh-cost",
    "states": ["armed", "blocked"],
    "shows": ["program-name", "turns-remaining", "availability-state"],
    "checks": 2,
}
ACTION = {
    "states": [
        "impact-reaction",
        "reload",
        "hostile-support",
        "enemy-defeated",
    ],
    "shows": [
        "actor-local-marker",
        "authored-action-pose",
        "authored-reaction-pose",
        "authored-defeated-pose",
        "source-target-relationship",
    ],
    "checks": 4,
}
MARKERS = [
    {
        "kind": "spell",
        "marker": "*",
        "labels": ["F", "R", "D", "APPLY", "RESIST"],
    },
    {"kind": "cyberware", "marker": "#", "labels": ["ACTIVE"]},
    {
        "kind": "cooldown",
        "marker": "@",
        "labels": ["CD", "ARMED", "WAIT"],
    },
    {"kind": "impact", "marker": "!", "labels": ["IMPACT", "VS"]},
    {"kind": "reload", "marker": "=", "labels": ["RELOAD", "READY"]},
    {
        "kind": "support",
        "marker": "+",
        "labels": ["SUPPORT", "RESTORE"],
    },
]
REDUCED = {
    "suppresses": ["animated-pulse", "spell-beam", "screen-shake"],
    "retains": [
        "semantic-marker",
        "numeric-banner",
        "outcome-label",
        "audio-route",
    ],
    "modes": 2,
}
RENDERS = [
    {"id": "spell", "width": 960, "height": 540, "crc32": "3f70286c"},
    {
        "id": "spell-resisted",
        "width": 960,
        "height": 540,
        "crc32": "56d3dd56",
    },
    {
        "id": "spell-reduced",
        "width": 960,
        "height": 540,
        "crc32": "18428560",
    },
    {
        "id": "cyberware",
        "width": 960,
        "height": 540,
        "crc32": "73b1dedb",
    },
    {
        "id": "cooldown",
        "width": 960,
        "height": 540,
        "crc32": "9a52d702",
    },
    {
        "id": "impact-reaction",
        "width": 960,
        "height": 540,
        "crc32": "9d5ee131",
    },
    {
        "id": "reload",
        "width": 960,
        "height": 540,
        "crc32": "0e285047",
    },
    {
        "id": "support",
        "width": 960,
        "height": 540,
        "crc32": "0b9d26c0",
    },
    {
        "id": "enemy-defeated",
        "width": 960,
        "height": 540,
        "crc32": "4975ed6b",
    },
]
AUDIO_CUES = [
    {
        "enum": "GAME_AUDIO_MAGIC_CAST",
        "index": 17,
        "path": "assets/audio/core/noir/magic/magic_cast.wav",
    },
    {
        "enum": "GAME_AUDIO_MAGIC_IMPACT",
        "index": 18,
        "path": "assets/audio/core/noir/magic/magic_impact.wav",
    },
    {
        "enum": "GAME_AUDIO_MAGIC_RESIST",
        "index": 19,
        "path": "assets/audio/core/noir/security/hack_failure.wav",
    },
    {
        "enum": "GAME_AUDIO_MAGIC_DRAIN",
        "index": 20,
        "path": "assets/audio/core/noir/magic/magic_drain.wav",
    },
    {
        "enum": "GAME_AUDIO_CYBERWARE_ACTIVATE",
        "index": 21,
        "path": "assets/audio/core/noir/cyberware/overclock.wav",
    },
    {
        "enum": "GAME_AUDIO_COOLDOWN",
        "index": 22,
        "path": "assets/audio/core/noir/cyberware/implant_boot.wav",
    },
]
TRANSIENT = {
    "ticks": 18,
    "save_version": 17,
    "save_bytes": 4096,
    "new_wire_fields": 0,
    "save_boundary_transients": 33,
}
NATIVE = {
    "function": "game_special_feedback_selftest",
    "command": "--special-feedback-test",
    "make_target": "test-special-feedback",
    "spell_states": 3,
    "force_checks": 3,
    "resistance_checks": 2,
    "drain_checks": 3,
    "cyberware_activations": 3,
    "cooldown_states": 2,
    "action_states": 4,
    "audio_routes": 6,
    "semantic_markers": 6,
    "reduced_modes": 2,
    "render_fixtures": 9,
}
EXPECTED_OUTPUT = (
    "PASS special-feedback spell-states=3 force=3 resistance=2 "
    "drain=3 cyberware=3 cooldown=2 actions=4 audio=6 semantics=6 "
    "reduced=2 renders=9\n"
)
SUPPORT_PATHS = (
    "docs/special-feedback.md",
    "packaging/special-feedback-policy.json",
)
# Each lock is recorded once, in RENDERS; the header macros and
# the native output must both agree with that record.
HASH_MACROS = dict(
    zip(
        (
            "GAME_EXPECTED_SPELL_RENDER_CRC",
            "GAME_EXPECTED_SPELL_RESIST_RENDER_CRC",
            "GAME_EXPECTED_SPELL_REDUCED_RENDER_CRC",
            "GAME_EXPECTED_CYBERWARE_RENDER_CRC",
            "GAME_EXPECTED_COOLDOWN_RENDER_CRC",
            "GAME_EXPECTED_IMPACT_REACTION_RENDER_CRC",
            "GAME_EXPECTED_RELOAD_RENDER_CRC",
            "GAME_EXPECTED_SUPPORT_RENDER_CRC",
            "GAME_EXPECTED_ENEMY_DEFEATED_RENDER_CRC",
        ),
        (render["crc32"] for render in RENDERS),
        strict=True,
    )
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


def run_replay(binary: Path, marker: str) -> None:
    environment = os.environ.copy()
    environment["CHUMRUNNER_FEEDBACK_REPLAY_MARKER"] = marker
    completed = subprocess.run(
        [str(binary.resolve()), "--special-feedback-test"],
        cwd=binary.resolve().parent,
        env=environment,
        check=False,
        capture_output=True,
        text=True,
        timeout=30,
    )
    if completed.returncode != 0:
        fail(
            "special feedback replay failed: "
            f"exit={completed.returncode} stderr={completed.stderr.strip()}"
        )
    if completed.stderr or completed.stdout != EXPECTED_OUTPUT:
        fail("special feedback replay output differs")


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    profile_source: str,
    audio_manifest: object,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
    ci_source: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "special feedback policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-SPECIAL-006":
        fail("requirement_id differs")
    if exact_object(
        checked["spell_feedback"], set(SPELL), "spell feedback"
    ) != SPELL:
        fail("spell feedback contract differs")
    if exact_object(
        checked["cyberware_feedback"],
        set(CYBERWARE),
        "cyberware feedback",
    ) != CYBERWARE:
        fail("cyberware feedback contract differs")
    if exact_object(
        checked["cooldown_feedback"],
        set(COOLDOWN),
        "cooldown feedback",
    ) != COOLDOWN:
        fail("cooldown feedback contract differs")
    if exact_object(
        checked["action_feedback"],
        set(ACTION),
        "action feedback",
    ) != ACTION:
        fail("action feedback contract differs")

    visual = exact_object(
        checked["visual_contract"],
        {
            "target_anchored_banner",
            "semantic_markers",
            "color_independent",
            "reduced_effects",
            "renders",
        },
        "visual contract",
    )
    if visual["semantic_markers"] != MARKERS:
        fail("semantic marker contract differs")
    if visual["target_anchored_banner"] is not True:
        fail("special feedback banner must be target anchored")
    if visual["color_independent"] is not True:
        fail("visual contract must be color independent")
    if exact_object(
        visual["reduced_effects"], set(REDUCED), "reduced effects"
    ) != REDUCED:
        fail("reduced-effects contract differs")
    if visual["renders"] != RENDERS:
        fail("special feedback render contract differs")

    audio = exact_object(
        checked["audio_contract"],
        {"source", "cues", "procedural_cues"},
        "audio contract",
    )
    if (
        audio["source"] != "procedural-core-bank"
        or audio["cues"] != AUDIO_CUES
        or audio["procedural_cues"] != 6
    ):
        fail("special feedback audio contract differs")
    if exact_object(
        checked["transient_contract"],
        set(TRANSIENT),
        "transient contract",
    ) != TRANSIENT:
        fail("special feedback transient contract differs")
    if exact_object(
        checked["native_test"], set(NATIVE), "native test"
    ) != NATIVE:
        fail("special feedback native-test contract differs")

    require_tokens(
        header,
        (
            "#define GAME_AUDIO_CUE_COUNT 40u",
            "#define CHUM_SPECIAL_FEEDBACK_TICKS 18",
            "CHUM_SPECIAL_FEEDBACK_SPELL = 1",
            "CHUM_SPECIAL_FEEDBACK_CYBERWARE = 2",
            "CHUM_SPECIAL_FEEDBACK_COOLDOWN = 3",
            "CHUM_SPECIAL_FEEDBACK_IMPACT = 4",
            "CHUM_SPECIAL_FEEDBACK_RELOAD = 5",
            "CHUM_SPECIAL_FEEDBACK_SUPPORT = 6",
            "CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL = 7",
            "CHUM_SPECIAL_FEEDBACK_MATRIX_ICE = 8",
            "CHUM_SPECIAL_RESISTED = 1",
            "CHUM_SPECIAL_BLOCKED = 2",
            "typedef struct chum_special_feedback",
            "typedef struct chum_special_feedback_report",
            "game_audio_mask_for_event(",
            "game_special_feedback_selftest(",
        ),
        "public special feedback contract",
    )
    for cue in AUDIO_CUES:
        token = f"{cue['enum']} = {cue['index']}"
        if token not in header:
            fail(f"public audio cue contract is missing: {token}")
    for macro, digest in HASH_MACROS.items():
        token = f"#define {macro} UINT32_C(0x{digest})"
        if token not in header:
            fail(f"render hash macro differs: {macro}")

    spell_body = function_body(game_source, "game_event game_spell_cast(")
    require_tokens(
        spell_body,
        (
            "attack = rating + spell->potency;",
            "start_spell_feedback(",
            "attack, resistance, drain, resisted",
            "incapacitated = add_stun(",
        ),
        "spell numeric feedback",
    )
    if spell_body.find("start_spell_feedback(") > spell_body.find(
        "incapacitated = add_stun("
    ):
        fail("spell drain feedback must be captured before drain is applied")
    cyber_body = function_body(
        game_source, "static void start_cyberware_feedback("
    )
    require_tokens(
        cyber_body,
        (
            "installed_cyberware_mask",
            "CHUM_SPECIAL_FEEDBACK_CYBERWARE",
            "equipment->power",
            "CHUM_SPECIAL_FEEDBACK_TICKS",
        ),
        "cyberware activation feedback",
    )
    if game_source.count("start_cyberware_feedback(") < 5:
        fail("all augmented role-action branches must activate feedback")
    matrix_body = function_body(
        game_source, "game_event game_matrix_action("
    )
    require_tokens(
        matrix_body,
        (
            "CHUM_SPECIAL_FEEDBACK_COOLDOWN",
            "CHUM_SPECIAL_BLOCKED",
            "program->refresh_cost",
            "operator->program_cooldown[(int)program_id]",
        ),
        "cooldown feedback",
    )
    reload_body = function_body(game_source, "game_event game_reload(")
    require_tokens(
        reload_body,
        ("start_reload_feedback(", "member->weapon_id", "loaded"),
        "crew reload feedback",
    )
    enemy_body = function_body(
        game_source, "bool physical_combat_phase("
    )
    require_tokens(
        enemy_body,
        (
            "start_reload_feedback(",
            "special_feedback_enemy_actor(index)",
            "support_heal(game, index)",
        ),
        "hostile action feedback",
    )
    support_body = function_body(
        game_source, "bool support_heal("
    )
    require_tokens(
        support_body,
        ("start_support_feedback(", "healer_index", "best", "restored"),
        "hostile support feedback",
    )
    tactical_body = function_body(
        game_source, "game_event game_tactical_action("
    )
    require_tokens(
        tactical_body,
        (
            "start_impact_feedback(",
            "game->active_crew",
            "aimed_target",
        ),
        "weapon impact feedback",
    )
    audio_body = function_body(
        game_source, "uint32_t game_audio_mask_for_event("
    )
    for cue in AUDIO_CUES:
        if str(cue["enum"]) not in audio_body:
            fail(f"audio routing omits {cue['enum']}")
    require_tokens(
        game_source,
        (
            "game->special_feedback.ticks - presentation_step",
            "special_feedback_valid(game)",
            "result.transient_fields = 33;",
            "result.action_states++;",
            "result.semantic_markers = 6;",
            "result.render_fixtures = 9;",
        ),
        "special feedback lifecycle",
    )

    render_body = function_body(
        render_source, "void draw_special_feedback("
    )
    require_tokens(
        render_body,
        (
            '"* F%d %s R%d D%d %s"',
            '"* F%d R-- D%d %s"',
            '"# %.12s +%d ACTIVE"',
            '"@ %.10s CD%d %s"',
            '"! IMPACT %d VS A%d"',
            '"= RELOAD +%d READY"',
            '"+ SUPPORT %d RESTORE"',
            '"RESIST"',
            '"APPLY"',
            '"WAIT"',
            '"ARMED"',
            "grid_icon(renderer, world_view, source_x, source_y,\n"
            "                      '*', GAME_PROFILE.text);",
            "grid_icon(renderer, world_view, source_x, source_y,\n"
            "                      '#', GAME_PROFILE.text);",
            "grid_icon(renderer, world_view, source_x, source_y,\n"
            "                      '@', GAME_PROFILE.text);",
            "                      '!', GAME_PROFILE.text);",
            "                      '=', GAME_PROFILE.text);",
            "                      '+', GAME_PROFILE.text);",
            "if (!reduced && have_source)",
            "if (!reduced)",
            "draw_target_anchored_tag(",
            "have_target ? target_x : source_x",
            "have_target ? target_y : source_y",
        ),
        "color-independent reduced-effects renderer",
    )
    tag_body = function_body(
        render_source, "static void draw_target_anchored_tag("
    )
    require_tokens(
        tag_body,
        (
            "scrolling_world_camera(game, &camera);",
            "anchor_x -= camera.origin_x;",
            "anchor_y -= camera.origin_y;",
            "WORLD_VIEW_WIDTH",
            "WORLD_VIEW_HEIGHT",
        ),
        "target-anchored clamped feedback banner",
    )
    if render_body.count("if (!reduced && have_source)") != 2:
        fail("color-independent reduced-effects renderer guards differ")
    crew_state_body = function_body(
        render_source,
        "static physical_actor_state encounter_crew_state(",
    )
    require_tokens(
        crew_state_body,
        (
            "PHYSICAL_ACTOR_ACTION",
            "PHYSICAL_ACTOR_SUPPORT",
            "PHYSICAL_ACTOR_HIT",
            "PHYSICAL_ACTOR_RELOAD",
            "PHYSICAL_ACTOR_DOWN",
        ),
        "authored crew action and reaction poses",
    )
    enemy_state_body = function_body(
        render_source,
        "static physical_actor_state encounter_enemy_state(",
    )
    require_tokens(
        enemy_state_body,
        (
            "feedback_enemy_is_acting(game, enemy_index)",
            "feedback_enemy_is_reacting(game, enemy_index)",
            "PHYSICAL_ACTOR_ACTION",
            "PHYSICAL_ACTOR_SUPPORT",
            "PHYSICAL_ACTOR_HIT",
            "PHYSICAL_ACTOR_RELOAD",
            "PHYSICAL_ACTOR_DOWN",
        ),
        "authored action and reaction poses",
    )
    if render_source.count("draw_special_feedback(") < 3:
        fail("special feedback must render in tactical and Matrix modes")

    for cue in AUDIO_CUES:
        if f'"{cue["path"]}"' not in profile_source:
            fail(f"runtime audio profile omits {cue['path']}")
    manifest = exact_object(
        audio_manifest,
        set(audio_manifest) if isinstance(audio_manifest, dict) else set(),
        "audio manifest",
    )
    artifacts = manifest.get("artifacts")
    if not isinstance(artifacts, list):
        fail("audio manifest has no artifact inventory")
    by_path = {
        artifact.get("file"): artifact
        for artifact in artifacts
        if isinstance(artifact, dict)
    }
    for cue in AUDIO_CUES:
        relative = str(cue["path"]).removeprefix(
            "assets/audio/core/noir/"
        )
        artifact = by_path.get(relative)
        if not artifact:
            fail(f"procedural audio artifact is missing: {relative}")
        if artifact.get("sources") != []:
            fail(f"special feedback cue is not fully procedural: {relative}")

    branch = (
        '    if (argc == 2 && '
        'strcmp(argv[1], "--special-feedback-test") == 0)\n'
        "        return special_feedback_test();\n"
    )
    if branch not in main_source:
        fail("special feedback replay branch is missing")
    if main_source.find(branch) > main_source.find("game_graphics_init()"):
        fail("special feedback replay must run before graphics initialization")
    require_tokens(
        main_source,
        (
            "PASS special-feedback spell-states=%d force=%d resistance=%d ",
            "drain=%d cyberware=%d cooldown=%d actions=%d ",
            "audio=%d semantics=%d ",
            "reduced=%d renders=%d\\n",
            '"spell"',
            '"spell-resisted"',
            '"spell-reduced"',
            '"cyberware"',
            '"cooldown"',
            '"impact-reaction"',
            '"reload"',
            '"support"',
            '"enemy-defeated"',
        ),
        "native output and render fixtures",
    )
    require_tokens(
        makefile,
        (
            "SPECIAL_FEEDBACK_POLICY := "
            "packaging/special-feedback-policy.json",
            "SPECIAL_FEEDBACK_CHECKER := "
            "tools/check_special_feedback_policy.py",
            "test-special-feedback: $(BIN)",
            "./$(BIN) --special-feedback-test",
            "--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)",
            "chumrunner-0.66.0.tar.gz",
        ),
        "build and archive integration",
    )
    require_tokens(
        readme,
        (
            "Spell and cyberware feedback",
            "make test-special-feedback",
            "force, resistance, and drain",
            "cooldown",
            "impact, reload, support, and defeated",
        ),
        "public special feedback documentation",
    )
    require_tokens(
        document,
        (
            "The `*` marker",
            "The `#` marker",
            "The `@` marker",
            "The `!` marker",
            "The `=` marker",
            "The `+` marker",
            "Reduced-motion mode",
            "Reduced-flash mode",
            "make test-special-feedback",
        ),
        "special feedback checklist",
    )
    for support in SUPPORT_PATHS:
        if f'"{support}"' not in package_source:
            fail(f"release package omits special feedback support: {support}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict)
        else None
    )
    if not isinstance(required, list):
        fail("release provenance has no required_archive_paths")
    for support in SUPPORT_PATHS:
        if support not in required:
            fail(f"release provenance omits special feedback: {support}")
    require_tokens(
        ci_source,
        (
            "dist/chumrunner-0.66.0.tar.gz",
            "dist/chumrunner-0.66.0.tar.gz.sha256",
        ),
        "CI release artifact",
    )

    return {
        "spell_states": int(SPELL["spell_states"]),
        "values": int(SPELL["force_checks"])
        + int(SPELL["resistance_checks"])
        + int(SPELL["drain_checks"]),
        "cyberware": int(CYBERWARE["activations"]),
        "cooldown": int(COOLDOWN["checks"]),
        "actions": int(ACTION["checks"]),
        "audio": int(audio["procedural_cues"]),
        "semantics": len(MARKERS),
        "reduced": int(REDUCED["modes"]),
        "renders": len(RENDERS),
        "archive_support": len(SUPPORT_PATHS),
    }


def archive_replay(archive_path: Path) -> None:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        members = archive.getmembers()
        roots = {
            PurePosixPath(member.name).parts[0]
            for member in members
            if PurePosixPath(member.name).parts
        }
        if len(roots) != 1:
            fail("release archive must have one root")
        root = next(iter(roots))
        names = {member.name for member in members}
        for support in SUPPORT_PATHS:
            if f"{root}/{support}" not in names:
                fail(f"archive omits special feedback support: {support}")
        binary_name = f"{root}/chumrunner"
        if binary_name not in names:
            fail("archive omits executable")
        binary_member = archive.getmember(binary_name)
        stream = archive.extractfile(binary_member)
        if stream is None:
            fail("archive executable cannot be read")
        with tempfile.TemporaryDirectory(prefix="chumrunner-feedback-") as tmp:
            binary = Path(tmp) / "chumrunner"
            binary.write_bytes(stream.read())
            binary.chmod(0o755)
            run_replay(binary, "archive")


def load_inputs(root: Path) -> dict[str, object]:
    return {
        "header": (root / "src/game.h").read_text(encoding="utf-8"),
        "game_source": read_source(root, "src/game.c"),
        "main_source": read_source(root, "src/main.c"),
        "render_source": read_source(root, "src/render.c"),
        "profile_source": (root / "src/profile.c").read_text(encoding="utf-8"),
        "audio_manifest": json.loads(
            (root / "assets/audio/core/noir/manifest.json").read_text(
                encoding="utf-8"
            )
        ),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "document": (
            root / "docs/special-feedback.md"
        ).read_text(encoding="utf-8"),
        "package_source": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
        "provenance": json.loads(
            (root / "packaging/release-provenance.json").read_text(
                encoding="utf-8"
            )
        ),
        "ci_source": (
            root / ".github/workflows/ci.yml"
        ).read_text(encoding="utf-8"),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    try:
        result = validate(
            json.loads(args.policy.read_text(encoding="utf-8")),
            **load_inputs(args.project_root.resolve()),
        )
        if args.binary:
            run_replay(args.binary, "source")
        if args.archive:
            archive_replay(args.archive)
    except (
        OSError,
        ValueError,
        json.JSONDecodeError,
        subprocess.SubprocessError,
        tarfile.TarError,
    ) as error:
        print(f"FAIL special-feedback-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS special-feedback-policy "
        f"spell-states={result['spell_states']} "
        f"values={result['values']} "
        f"cyberware={result['cyberware']} "
        f"cooldown={result['cooldown']} "
        f"actions={result['actions']} "
        f"audio={result['audio']} "
        f"semantics={result['semantics']} "
        f"reduced={result['reduced']} "
        f"renders={result['renders']} "
        f"archive-support={result['archive_support']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
