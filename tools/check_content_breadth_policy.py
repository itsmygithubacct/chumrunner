#!/usr/bin/env python3
"""Validate the locked spell and hostile production-breadth contract."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys
import tarfile
import tempfile


SPELL_ROLES = (
    "offensive",
    "defensive",
    "healing",
    "detection",
    "concealment",
    "manipulation",
)
HOSTILE_ROLES = (
    "assault",
    "ranged",
    "cover",
    "hunter",
    "sentry",
    "support",
    "breacher",
    "suppressor",
    "controller",
    "saboteur",
    "adept",
    "matrix-linked",
)
HOSTILE_KINDS = (
    "human",
    "security",
    "creature",
    "drone",
    "magic",
    "matrix-linked",
)
HOSTILE_TACTICS = ("pressure", "guard", "opportunist")
EXPECTED_HASH = "6dfae325"
EXPECTED_OUTPUT = (
    "PASS content-breadth spells=18 spell-roles=6 spell-variants=3 "
    "hostiles=36 hostile-roles=12 kinds=6 tactics=3 "
    "hostile-variants=3 turns=1000 hash=6dfae325"
)
SUPPORT_PATHS = (
    "docs/content-breadth.md",
    "packaging/content-breadth-policy.json",
)


def fail(message: str) -> None:
    raise ValueError(message)


def load_json(path: Path) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        fail(f"cannot load {path}: {error}")


def exact_object(value: object, keys: set[str], label: str) -> dict[str, object]:
    if not isinstance(value, dict) or set(value) != keys:
        fail(f"{label} fields differ")
    return value


def exact_strings(value: object, expected: tuple[str, ...], label: str) -> None:
    if not isinstance(value, list) or value != list(expected):
        fail(f"{label} differs")


def require_tokens(source: str, tokens: tuple[str, ...], label: str) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} is missing {missing[0]!r}")


def load_inputs(root: Path) -> dict[str, object]:
    return {
        "campaign": load_json(root / "content/campaign.json"),
        "game_header": (root / "src/game.h").read_text(encoding="utf-8"),
        "game_source": (root / "src/game.c").read_text(encoding="utf-8"),
        "content_source": (root / "src/content.c").read_text(encoding="utf-8"),
        "compiler_source": (
            root / "tools/compile_game_content.py"
        ).read_text(encoding="utf-8"),
        "main_source": (root / "src/main.c").read_text(encoding="utf-8"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "document": (
            root / "docs/content-breadth.md"
        ).read_text(encoding="utf-8"),
        "provenance": load_json(root / "packaging/release-provenance.json"),
        "package_source": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
    }


def validate(
    policy: object,
    *,
    campaign: object,
    game_header: str,
    game_source: str,
    content_source: str,
    compiler_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    document: str,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(
        policy,
        {
            "schema_version",
            "contract",
            "release",
            "spells",
            "hostiles",
            "runtime",
            "release_support",
        },
        "content breadth policy",
    )
    if (
        root["schema_version"] != 1
        or root["contract"] != "chumrunner-content-breadth-v1"
        or root["release"] != "0.55.0"
    ):
        fail("content breadth policy identity differs")

    spells_policy = exact_object(
        root["spells"],
        {"records", "roles", "variants_per_role"},
        "spell policy",
    )
    exact_strings(spells_policy["roles"], SPELL_ROLES, "spell roles")
    if (
        spells_policy["records"] != 18
        or spells_policy["variants_per_role"] != 3
    ):
        fail("spell breadth targets differ")

    hostiles_policy = exact_object(
        root["hostiles"],
        {
            "records",
            "roles",
            "setting_kinds",
            "tactics",
            "variants_per_role",
            "tactics_per_role",
        },
        "hostile policy",
    )
    exact_strings(hostiles_policy["roles"], HOSTILE_ROLES, "hostile roles")
    exact_strings(
        hostiles_policy["setting_kinds"],
        HOSTILE_KINDS,
        "hostile setting kinds",
    )
    exact_strings(
        hostiles_policy["tactics"],
        HOSTILE_TACTICS,
        "hostile tactics",
    )
    if (
        hostiles_policy["records"] != 36
        or hostiles_policy["variants_per_role"] != 3
        or hostiles_policy["tactics_per_role"] != 3
    ):
        fail("hostile breadth targets differ")

    runtime = exact_object(
        root["runtime"],
        {
            "function",
            "command",
            "make_target",
            "seeded_enemy_turns",
            "hash",
            "expected_output",
        },
        "content breadth runtime",
    )
    if runtime != {
        "function": "game_content_breadth_selftest",
        "command": "--content-breadth-test",
        "make_target": "test-content-breadth",
        "seeded_enemy_turns": 1000,
        "hash": EXPECTED_HASH,
        "expected_output": EXPECTED_OUTPUT,
    }:
        fail("content breadth runtime contract differs")
    exact_strings(root["release_support"], SUPPORT_PATHS, "release support")

    campaign_root = exact_object(
        campaign,
        set(campaign) if isinstance(campaign, dict) else set(),
        "campaign",
    )
    spells = campaign_root.get("spells")
    enemies = campaign_root.get("enemies")
    if not isinstance(spells, list) or len(spells) != 18:
        fail("campaign spell record count differs")
    if not isinstance(enemies, list) or len(enemies) != 36:
        fail("campaign hostile record count differs")

    spell_counts = {role: 0 for role in SPELL_ROLES}
    spell_ids: set[str] = set()
    for record in spells:
        if not isinstance(record, dict):
            fail("campaign spell record is not an object")
        identifier = record.get("id")
        role = record.get("role")
        if not isinstance(identifier, str) or identifier in spell_ids:
            fail("campaign spell IDs are invalid or duplicated")
        if role not in spell_counts:
            fail("campaign spell role is invalid")
        spell_ids.add(identifier)
        spell_counts[str(role)] += 1
    if set(spell_counts.values()) != {3}:
        fail("campaign does not provide three spells per role")

    enemy_counts = {role: 0 for role in HOSTILE_ROLES}
    enemy_tactics = {role: set() for role in HOSTILE_ROLES}
    enemy_ids: set[str] = set()
    kinds: set[str] = set()
    tactics: set[str] = set()
    for record in enemies:
        if not isinstance(record, dict):
            fail("campaign hostile record is not an object")
        identifier = record.get("id")
        role = record.get("ai")
        kind = record.get("kind")
        tactic = record.get("tactic")
        if not isinstance(identifier, str) or identifier in enemy_ids:
            fail("campaign hostile IDs are invalid or duplicated")
        if role not in enemy_counts:
            fail("campaign hostile role is invalid")
        if kind not in HOSTILE_KINDS:
            fail("campaign hostile kind is invalid")
        if tactic not in HOSTILE_TACTICS:
            fail("campaign hostile tactic is invalid")
        enemy_ids.add(identifier)
        enemy_counts[str(role)] += 1
        enemy_tactics[str(role)].add(str(tactic))
        kinds.add(str(kind))
        tactics.add(str(tactic))
    if set(enemy_counts.values()) != {3}:
        fail("campaign does not provide three hostiles per role")
    if any(values != set(HOSTILE_TACTICS) for values in enemy_tactics.values()):
        fail("campaign hostile role lacks the full tactic matrix")
    if kinds != set(HOSTILE_KINDS) or tactics != set(HOSTILE_TACTICS):
        fail("campaign hostile coverage is incomplete")

    require_tokens(
        compiler_source,
        (
            'spells = require_list(root, "spells", 18)',
            'enemies = require_list(root, "enemies", 36)',
            '"kind", "tactic",',
            '"breacher", "suppressor", "controller", "saboteur", "adept",',
            '"enemy roles must provide exactly three variants"',
            '"enemy role variants must cover all three tactics"',
            '"spells must provide three records for every functional role"',
        ),
        "content compiler breadth contract",
    )
    require_tokens(
        game_header,
        (
            "#define CHUM_SPELL_COUNT 18",
            "#define CHUM_ENEMY_ARCHETYPE_COUNT 36",
            "#define CHUM_ENEMY_ROLE_COUNT 12",
            "#define CHUM_ENEMY_KIND_COUNT 6",
            "#define CHUM_ENEMY_TACTIC_COUNT 3",
            "CHUM_AI_BREACHER = 6",
            "CHUM_AI_MATRIX_LINKED = 11",
            "CHUM_ENEMY_OPPORTUNIST = 2",
            "chum_enemy_kind kind;",
            "chum_enemy_tactic tactic;",
        ),
        "runtime breadth types",
    )
    require_tokens(
        content_source,
        (
            "spell_role_counts[index] != 3",
            "enemy_role_counts[index] != 3",
            "compiled enemy role variants are incomplete",
            "compiled enemy setting-kind coverage is incomplete",
        ),
        "compiled-content breadth validation",
    )
    require_tokens(
        game_source,
        (
            "most_vulnerable_living_crew(",
            "archetype->tactic == CHUM_ENEMY_GUARD",
            "archetype->ai == CHUM_AI_BREACHER",
            "archetype->ai == CHUM_AI_SUPPRESSOR",
            "if (archetype->ai == CHUM_AI_CONTROLLER) {",
            "archetype->ai == CHUM_AI_SABOTEUR",
            "archetype->ai == CHUM_AI_ADEPT",
            "archetype->ai == CHUM_AI_MATRIX_LINKED",
            "game_content_breadth_selftest(",
            "seeded AI replay did not cover every hostile variant",
        ),
        "hostile behavior breadth",
    )
    require_tokens(
        main_source,
        (
            'strcmp(argv[1], "--content-breadth-test") == 0',
            "return content_breadth_test();",
            "PASS content-breadth spells=%d",
        ),
        "content breadth command",
    )
    command = (
        '    if (argc == 2 && strcmp(argv[1], "--content-breadth-test") == 0)\n'
        "        return content_breadth_test();\n"
    )
    graphics = "    graphics_ready = game_graphics_init();\n"
    if (
        command not in main_source
        or graphics not in main_source
        or main_source.index(command) > main_source.index(graphics)
    ):
        fail("content breadth replay must run before graphics initialization")
    require_tokens(
        makefile,
        (
            "test-content-breadth:",
            "./$(BIN) --content-breadth-test",
            "content-breadth-policy:",
            "$(CONTENT_BREADTH_CHECKER)",
        ),
        "content breadth Make wiring",
    )
    for text, label in (
        (readme, "README"),
        (document, "content breadth document"),
    ):
        require_tokens(
            text,
            ("18", "36", "12 tactical roles", "pressure", "opportunist"),
            label,
        )

    provenance_root = exact_object(
        provenance,
        set(provenance) if isinstance(provenance, dict) else set(),
        "release provenance",
    )
    archive_paths = provenance_root.get("required_archive_paths")
    if not isinstance(archive_paths, list) or any(
        path not in archive_paths for path in SUPPORT_PATHS
    ):
        fail("provenance omits content breadth support")
    if any(f'"{path}"' not in package_source for path in SUPPORT_PATHS):
        fail("release package omits content breadth support")

    return {
        "spells": len(spells),
        "spell_roles": len(spell_counts),
        "hostiles": len(enemies),
        "hostile_roles": len(enemy_counts),
        "kinds": len(kinds),
        "tactics": len(tactics),
        "support": len(SUPPORT_PATHS),
    }


def replay(binary: Path) -> str:
    environment = {
        "HOME": "/nonexistent",
        "LANG": "C",
        "LC_ALL": "C",
        "PATH": os.environ.get("PATH", "/usr/bin:/bin"),
    }
    completed = subprocess.run(
        [str(binary.resolve()), "--content-breadth-test"],
        check=False,
        capture_output=True,
        text=True,
        env=environment,
        timeout=60,
    )
    output = completed.stdout.strip()
    if completed.returncode != 0:
        fail(
            "content breadth replay failed: "
            f"{completed.stderr.strip() or output}"
        )
    if output != EXPECTED_OUTPUT or completed.stderr:
        fail("content breadth replay output differs")
    return output


def replay_archive(archive: Path) -> str:
    if not archive.is_file():
        fail(f"release archive is missing: {archive}")
    expected_prefix = archive.name.removesuffix(".tar.gz")
    executable_name = (
        PurePosixPath(expected_prefix) / "chumrunner"
    ).as_posix()
    try:
        with tarfile.open(archive, "r:gz") as bundle:
            member = bundle.getmember(executable_name)
            if not member.isfile():
                fail("packaged content breadth executable is not a file")
            source = bundle.extractfile(member)
            if source is None:
                fail("packaged content breadth executable cannot be read")
            payload = source.read()
    except (OSError, KeyError, tarfile.TarError) as error:
        fail(f"cannot inspect release archive: {error}")
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-content-breadth-"
    ) as directory:
        executable = Path(directory) / "chumrunner"
        executable.write_bytes(payload)
        executable.chmod(0o755)
        return replay(executable)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument(
        "--project-root",
        type=Path,
        default=Path(__file__).resolve().parents[1],
    )
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    try:
        policy = load_json(args.policy)
        result = validate(policy, **load_inputs(args.project_root))
        native = 0
        packaged = 0
        if args.binary is not None:
            replay(args.binary)
            native = 1
        if args.archive is not None:
            replay_archive(args.archive)
            packaged = 1
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"content breadth policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS content-breadth-policy "
        f"spells={result['spells']} roles={result['spell_roles']} "
        f"hostiles={result['hostiles']} "
        f"hostile-roles={result['hostile_roles']} "
        f"kinds={result['kinds']} tactics={result['tactics']} "
        f"native={native} archive={packaged} hash={EXPECTED_HASH}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
