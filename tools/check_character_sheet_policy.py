#!/usr/bin/env python3
"""Validate transparent character-sheet explanations and upgrade previews."""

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
    "sections",
    "derived_stats",
    "upgrade_preview",
    "save_contract",
    "native_test",
    "render_contract",
}
SECTION_KEYS = {"id", "rows", "action", "display"}
STAT_KEYS = {"id", "label", "abbreviation", "formula", "purpose"}
EXPECTED_SECTIONS = [
    {
        "id": "attributes",
        "rows": 6,
        "action": "purchase",
        "display": "rank-cost-and-derived-preview",
    },
    {
        "id": "skills",
        "rows": 6,
        "action": "purchase",
        "display": "rank-cost-and-derived-preview",
    },
    {
        "id": "derived",
        "rows": 10,
        "action": "explain",
        "display": "live-value-formula-and-purpose",
    },
]
EXPECTED_STATS = [
    {
        "id": "physical-max",
        "label": "PHYSICAL MAX",
        "abbreviation": "PHYS",
        "formula": "40 + GRT*8 + POW*4 + RESILIENCE*3",
        "purpose": "Sets maximum physical condition.",
    },
    {
        "id": "stun-max",
        "label": "STUN MAX",
        "abbreviation": "STUN",
        "formula": "8 + WIL*2 + RESILIENCE",
        "purpose": "Sets maximum Stun condition.",
    },
    {
        "id": "initiative",
        "label": "INITIATIVE",
        "abbreviation": "INIT",
        "formula": "RFX*2 + LOG + REFLEX AUGMENT",
        "purpose": "Shows readiness for turn-order planning.",
    },
    {
        "id": "defense",
        "label": "DEFENSE",
        "abbreviation": "DEF",
        "formula": "RFX + GRT + SECURITY + REFLEX/SENSOR AUG",
        "purpose": "Reduces incoming physical damage.",
    },
    {
        "id": "firearms",
        "label": "FIREARMS",
        "abbreviation": "FIRE",
        "formula": "RFX + FIREARMS*2 + REFLEX AUGMENT",
        "purpose": "Drives firearm accuracy, damage, and route checks.",
    },
    {
        "id": "close-combat",
        "label": "CLOSE COMBAT",
        "abbreviation": "CLOSE",
        "formula": "POW + CLOSE*2 + REFLEX AUGMENT",
        "purpose": "Drives melee damage, restraint, and route checks.",
    },
    {
        "id": "matrix",
        "label": "MATRIX",
        "abbreviation": "MATRIX",
        "formula": "LOG + MATRIX*2 + MATRIX AUGMENT",
        "purpose": "Drives program success, attack, and feedback.",
    },
    {
        "id": "social",
        "label": "SOCIAL",
        "abbreviation": "SOCIAL",
        "formula": "PRE + SOCIAL*2",
        "purpose": "Drives dialogue choices and contract leverage.",
    },
    {
        "id": "security",
        "label": "SECURITY",
        "abbreviation": "SEC",
        "formula": "RFX + SECURITY*2 + CONTROL/SENSOR AUG",
        "purpose": "Drives stealth, sensors, locks, and technical routes.",
    },
    {
        "id": "magic",
        "label": "MAGIC",
        "abbreviation": "MAGIC",
        "formula": "MAX(0,WIL + MAGIC*2 - STRAIN*2 - SUSTAIN*2)",
        "purpose": "Drives spell force and resistance; strain lowers it.",
    },
]
EXPECTED_PREVIEW = {
    "source": "non-mutating-member-copy",
    "covers": ["attributes", "skills"],
    "shows": [
        "rank-transition",
        "cost",
        "affordability",
        "derived-deltas",
    ],
    "attribute_rows": 6,
    "skill_rows": 6,
    "purchase_parity_checks": 12,
    "lock_checks": 2,
}
EXPECTED_SAVE = {
    "version": 17,
    "bytes": 4096,
    "persisted_fields": ["character_section", "character_cursor"],
    "sections": 3,
    "roundtrips": 3,
    "new_wire_fields": 0,
}
EXPECTED_NATIVE = {
    "function": "game_character_sheet_selftest",
    "command": "--character-sheet-test",
    "make_target": "test-character-sheet",
    "stats": 10,
    "explanations": 10,
    "attributes": 6,
    "skills": 6,
    "previews": 12,
    "deltas": 12,
    "locks": 2,
    "sections": 3,
    "roundtrips": 3,
}
EXPECTED_RENDER = {
    "width": 960,
    "height": 540,
    "attribute_crc32": "5ad11818",
    "derived_crc32": "632cb422",
}
EXPECTED_OUTPUT = (
    "PASS character-sheet stats=10 explanations=10 attributes=6 skills=6 "
    "previews=12 deltas=12 locks=2 sections=3 roundtrips=3\n"
)
SUPPORT_PATHS = (
    "docs/character-sheet.md",
    "packaging/character-sheet-policy.json",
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
            f"{label} fields differ: "
            f"missing={sorted(keys - actual)} extra={sorted(actual - keys)}"
        )
    return value


def exact_records(
    value: object,
    expected: list[dict[str, object]],
    keys: set[str],
    label: str,
) -> list[dict[str, Any]]:
    if not isinstance(value, list) or len(value) != len(expected):
        fail(f"{label} count differs")
    records = [
        exact_object(record, keys, f"{label} {index}")
        for index, record in enumerate(value)
    ]
    if records != expected:
        fail(f"{label} contract differs")
    return records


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
    quote = ""
    escaped = False
    for index in range(start, len(source)):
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
    render_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
    ci_source: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "character-sheet policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-RUNNER-012":
        fail("requirement_id differs")
    sections = exact_records(
        checked["sections"],
        EXPECTED_SECTIONS,
        SECTION_KEYS,
        "character-sheet sections",
    )
    stats = exact_records(
        checked["derived_stats"],
        EXPECTED_STATS,
        STAT_KEYS,
        "derived statistics",
    )
    preview = exact_object(
        checked["upgrade_preview"],
        set(EXPECTED_PREVIEW),
        "upgrade preview",
    )
    if preview != EXPECTED_PREVIEW:
        fail("upgrade-preview contract differs")
    save = exact_object(
        checked["save_contract"], set(EXPECTED_SAVE), "save contract"
    )
    if save != EXPECTED_SAVE:
        fail("character-sheet save contract differs")
    native = exact_object(
        checked["native_test"], set(EXPECTED_NATIVE), "native test"
    )
    if native != EXPECTED_NATIVE:
        fail("character-sheet native-test contract differs")
    render = exact_object(
        checked["render_contract"],
        set(EXPECTED_RENDER),
        "render contract",
    )
    if render != EXPECTED_RENDER:
        fail("character-sheet render contract differs")

    require_tokens(
        header,
        (
            "#define GAME_EXPECTED_CHARACTER_RENDER_CRC "
            f"UINT32_C(0x{EXPECTED_RENDER['attribute_crc32']})",
            "#define GAME_EXPECTED_CHARACTER_DERIVED_RENDER_CRC "
            f"UINT32_C(0x{EXPECTED_RENDER['derived_crc32']})",
            "#define CHUM_DERIVED_STAT_COUNT 10",
            "CHUM_CHARACTER_SECTION_COUNT = 3",
            "typedef enum chum_derived_stat",
            "typedef struct chum_character_upgrade_preview",
            "typedef struct chum_character_sheet_report",
            "game_derived_stat_name(",
            "game_derived_stat_formula(",
            "game_derived_stat_purpose(",
            "game_derived_stat_value(",
            "game_character_upgrade_preview(",
            "game_character_sheet_selftest(",
            "#define GAME_EXPECTED_CHARACTER_RENDER_CRC "
            "UINT32_C(0x5ad11818)",
            "#define GAME_EXPECTED_CHARACTER_DERIVED_RENDER_CRC "
            "UINT32_C(0x632cb422)",
        ),
        "character-sheet API",
    )
    for stat in stats:
        require_tokens(
            game_source,
            (
                f'"{stat["label"]}"',
                f'"{stat["abbreviation"]}"',
                f'"{stat["formula"]}"',
                f'"{stat["purpose"]}"',
            ),
            f'{stat["id"]} metadata',
        )
    value_body = function_body(
        game_source, "int game_derived_stat_value("
    )
    require_tokens(
        value_body,
        (
            "derived->physical_max",
            "derived->stun_max",
            "derived->initiative",
            "derived->defense",
            "derived->firearm_score",
            "derived->close_combat_score",
            "derived->matrix_score",
            "derived->social_score",
            "derived->security_score",
            "derived->magic_score",
        ),
        "derived-value mapping",
    )
    preview_body = function_body(
        game_source, "bool game_character_upgrade_preview("
    )
    require_tokens(
        preview_body,
        (
            "upgraded = *member",
            "game_attribute_upgrade_cost(",
            "game_skill_upgrade_cost(",
            "result.affordable",
            "game_derive_stats(&upgraded, &result.after)",
            "result.changed_mask",
        ),
        "upgrade-preview runtime",
    )
    native_body = function_body(
        game_source, "bool game_character_sheet_selftest("
    )
    require_tokens(
        native_body,
        (
            "game_derived_stat_name(",
            "game_derived_stat_formula(",
            "game_derived_stat_purpose(",
            "game_character_upgrade_preview(",
            "memcmp(&baseline, &unchanged, sizeof baseline)",
            "game_buy_attribute(",
            "game_buy_skill(",
            "preview.changed_mask == 0u",
            "preview.affordable",
            "CHUM_CHARACTER_DERIVED",
            "game_save_encode(",
            "game_save_decode(",
            "result.previews !=\n"
            "            CHUM_ATTRIBUTE_COUNT + CHUM_SKILL_COUNT",
            "result.roundtrips != CHUM_CHARACTER_SECTION_COUNT",
        ),
        "native character-sheet replay",
    )
    require_tokens(
        game_source,
        (
            "WRITE_STATE_INT(character_section)",
            "WRITE_STATE_INT(character_cursor)",
            "READ_STATE_INT(character_section)",
            "READ_STATE_INT(character_cursor)",
        ),
        "character-sheet persistence",
    )

    render_body = function_body(
        render_source, "void draw_character_sheet("
    )
    require_tokens(
        render_body,
        (
            'draw_workstation_shell(\n'
            '        renderer, view, "RUNNER RECORD"',
            "draw_workstation_portrait(",
            "draw_workstation_tab(",
            "draw_workstation_row(",
            "draw_workstation_half_row(",
            "draw_workstation_footer(",
            '"> ATTRIBUTES"',
            '"> SKILLS"',
            '"> DERIVED"',
            "game_character_upgrade_preview(",
            '"INSUFFICIENT ADV"',
            '"PREVIEW RANK %d  LOCKED BY CAP OR PREREQUISITE"',
            "format_character_preview_deltas(",
            "game_derived_stat_value(",
            '"FORMULA %s"',
            "game_derived_stat_formula(",
            '"USE %s"',
            "game_derived_stat_purpose(",
        ),
        "character-sheet rendering",
    )
    require_tokens(
        main_source,
        (
            "int character_sheet_test(void)",
            'strcmp(argv[1], "--character-sheet-test")',
            "game_character_sheet_selftest(",
            '"PASS character-sheet stats=%d explanations=%d "',
            '"character-derived"',
        ),
        "character-sheet CLI and render fixtures",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--character-sheet-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("character-sheet replay must run before graphics initialization")

    require_tokens(
        makefile,
        (
            "CHARACTER_SHEET_POLICY :=",
            "CHARACTER_SHEET_CHECKER :=",
            "test-character-sheet:",
            "./$(BIN) --character-sheet-test",
            "character-sheet-policy:",
            "chumrunner-0.66.0.tar.gz",
        ),
        "character-sheet build wiring",
    )
    require_tokens(
        ci_source,
        (
            "run: make release-gate",
            "dist/chumrunner-0.66.0.tar.gz",
            "dist/chumrunner-0.66.0.tar.gz.sha256",
        ),
        "character-sheet CI wiring",
    )
    require_tokens(
        readme,
        (
            "`./chumrunner --character-sheet-test`",
            "`make test-character-sheet`",
            "`packaging/character-sheet-policy.json`",
            "`docs/character-sheet.md`",
        ),
        "character-sheet public documentation",
    )
    require_tokens(
        document,
        (
            "# Character sheet",
            "## Derived statistics",
            "## Upgrade previews",
            "Physical max",
            "Stun max",
            "Initiative",
            "Defense",
            "Firearms",
            "Close Combat",
            "Matrix",
            "Social",
            "Security",
            "Magic",
            "./chumrunner --character-sheet-test",
            "make test-character-sheet",
        ),
        "character-sheet guide",
    )
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits character-sheet support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "character-sheet release package",
    )
    return {
        "sections": len(sections),
        "stats": len(stats),
        "explanations": native["explanations"],
        "previews": native["previews"],
        "deltas": native["deltas"],
        "locks": native["locks"],
        "roundtrips": save["roundtrips"],
        "renders": 2,
        "archive_support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"character-sheet binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"character-sheet-{environment_label}",
            "LOGNAME": f"character-sheet-{environment_label}",
            "HOSTNAME": f"character-sheet-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-character-sheet-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--character-sheet-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "character-sheet replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("character-sheet replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("character-sheet replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("character-sheet process replays are not byte-identical")


def verify_archive(archive_path: Path, root: Path) -> None:
    archive = archive_path.resolve()
    if not archive.is_file():
        fail(f"character-sheet archive does not exist: {archive_path}")
    prefix = PurePosixPath(archive.name.removesuffix(".tar.gz"))
    with tarfile.open(archive, mode="r:gz") as bundle:
        members = {member.name: member for member in bundle.getmembers()}
        for support in SUPPORT_PATHS:
            name = (prefix / support).as_posix()
            member = members.get(name)
            if not member or not member.isfile():
                fail(f"character-sheet archive omits {support}")
            extracted = bundle.extractfile(member)
            if (
                extracted is None
                or extracted.read() != (root / support).read_bytes()
            ):
                fail(f"character-sheet archive support differs: {support}")
        executable_name = (prefix / "chumrunner").as_posix()
        executable_member = members.get(executable_name)
        if not executable_member or not executable_member.isfile():
            fail("character-sheet archive omits executable")
        executable = bundle.extractfile(executable_member)
        if executable is None:
            fail("character-sheet archive executable is unreadable")
        binary_data = executable.read()
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-character-sheet-archive-"
    ) as directory:
        binary = Path(directory) / "chumrunner"
        binary.write_bytes(binary_data)
        binary.chmod(0o755)
        run_replay(binary, "archive")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    policy_path = args.policy
    if not policy_path.is_absolute():
        policy_path = root / policy_path
    try:
        report = validate(
            json.loads(policy_path.read_text(encoding="utf-8")),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            render_source=read_source(root, "src/render.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            document=(root / "docs/character-sheet.md").read_text(
                encoding="utf-8"
            ),
            package_source=(root / "tools/package_release.py").read_text(
                encoding="utf-8"
            ),
            provenance=json.loads(
                (root / "packaging/release-provenance.json").read_text(
                    encoding="utf-8"
                )
            ),
            ci_source=(root / ".github/workflows/ci.yml").read_text(
                encoding="utf-8"
            ),
        )
        if args.binary:
            verify_binary_replays(args.binary)
        if args.archive:
            verify_archive(args.archive, root)
    except (
        OSError,
        UnicodeError,
        json.JSONDecodeError,
        subprocess.SubprocessError,
        tarfile.TarError,
        ValueError,
    ) as error:
        print(f"character-sheet policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS character-sheet-policy "
        f"sections={report['sections']} stats={report['stats']} "
        f"explanations={report['explanations']} "
        f"previews={report['previews']} deltas={report['deltas']} "
        f"locks={report['locks']} roundtrips={report['roundtrips']} "
        f"renders={report['renders']} "
        f"archive-support={report['archive_support']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
