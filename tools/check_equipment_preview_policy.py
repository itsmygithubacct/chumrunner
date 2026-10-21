#!/usr/bin/env python3
"""Validate exact equipment comparison previews and their release replay."""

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
    "families",
    "availability_contract",
    "semantic_contract",
    "input_contract",
    "render_contract",
    "native_test",
}
FAMILIES = [
    {
        "id": "weapon",
        "fields": [
            "role",
            "power",
            "range",
            "optimal-range",
            "action-cost",
            "accuracy",
            "magazine",
            "noise",
        ],
        "comparison": "equipped-to-candidate",
    },
    {
        "id": "armor",
        "fields": [
            "total-armor",
            "carry-capacity",
            "stealth-exposure",
        ],
        "comparison": "equipped-to-candidate",
    },
    {
        "id": "cyberware",
        "fields": [
            "effect",
            "power",
            "capacity",
            "magic",
            "derived-stats",
            "persistent-strain",
        ],
        "comparison": "installed-set-to-projected-state",
    },
]
AVAILABILITY = {
    "ownership_states": ["new", "owned", "equipped", "installed"],
    "price_fields": ["quoted-price", "affordability"],
    "compatibility_fields": [
        "runner-access",
        "carry-capacity",
        "cyberware-capacity",
        "equipment-slot",
    ],
    "atomic_rejections": [
        "runner-absent",
        "carry-full",
        "cyberware-capacity-full",
    ],
}
SEMANTIC = {
    "catalog_records": 51,
    "stat_fields": 9,
    "capacity_checks": 3,
    "compatibility_checks": 6,
    "tradeoff_checks": 4,
    "nonmutating_checks": 51,
    "preview_matches_purchase_equip_install_remove": True,
}
INPUT = {
    "keyboard_actions": [
        "change-section",
        "select-armor",
        "equip",
    ],
    "controller_actions": [
        "change-section",
        "select-weapon",
        "buy",
        "install-cyberware",
        "close",
    ],
    "keyboard_presses": 6,
    "controller_presses": 7,
    "device_specific_prompts": True,
}
RENDERS = [
    {
        "id": "equipment-weapon-controller",
        "family": "weapon",
        "width": 640,
        "height": 400,
        "device": "controller",
        "crc32": "59e5f6ec",
    },
    {
        "id": "equipment-armor-keyboard",
        "family": "armor",
        "width": 640,
        "height": 400,
        "device": "keyboard",
        "crc32": "21cd9b5a",
    },
    {
        "id": "equipment-cyberware-controller",
        "family": "cyberware",
        "width": 960,
        "height": 540,
        "device": "controller",
        "crc32": "0ca32462",
    },
]
NATIVE = {
    "function": "equipment_preview_test",
    "command": "--equipment-preview-test",
    "make_target": "test-equipment-preview",
    "families": 3,
    "catalog_records": 51,
    "stat_fields": 9,
    "capacity_checks": 3,
    "compatibility_checks": 6,
    "tradeoff_checks": 4,
    "nonmutating_checks": 51,
    "keyboard_presses": 6,
    "controller_presses": 7,
    "unique_viewports": 2,
    "render_fixtures": 3,
}
EXPECTED_OUTPUT = (
    "PASS equipment-preview families=3 records=51 stats=9 "
    "capacity=3 compatibility=6 tradeoffs=4 nonmutating=51 "
    "keyboard=6 controller=7 viewports=2 renders=3 "
    "hashes="
    + "/".join(render["crc32"] for render in RENDERS)
    + "\n"
)
# Each lock is recorded once, in RENDERS; the header macros and
# the native output must both agree with that record.
HASH_MACROS = dict(
    zip(
        (
            "GAME_EXPECTED_EQUIPMENT_PREVIEW_WEAPON_CRC",
            "GAME_EXPECTED_EQUIPMENT_PREVIEW_ARMOR_CRC",
            "GAME_EXPECTED_EQUIPMENT_PREVIEW_CYBERWARE_CRC",
        ),
        (render["crc32"] for render in RENDERS),
        strict=True,
    )
)
SUPPORT_PATHS = (
    "docs/equipment-previews.md",
    "packaging/equipment-preview-policy.json",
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
    binary = binary.resolve()
    environment = os.environ.copy()
    for candidate in (binary.parent, binary.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate)
            break
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-equipment-preview-{marker}-"
    ) as directory:
        prefix = Path(directory) / "capture"
        completed = subprocess.run(
            [
                str(binary),
                "--equipment-preview-test",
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
                "equipment preview replay failed: "
                f"exit={completed.returncode} "
                f"stderr={completed.stderr.strip()}"
            )
        if completed.stderr or completed.stdout != EXPECTED_OUTPUT:
            fail("replay output differs")
        expected_captures = {
            prefix.with_suffix(
                ".equipment-weapon-controller.ppm"
            ),
            prefix.with_suffix(
                ".equipment-armor-keyboard.ppm"
            ),
            prefix.with_suffix(
                ".equipment-cyberware-controller.ppm"
            ),
        }
        if not all(
            path.is_file() and path.stat().st_size > 0
            for path in expected_captures
        ):
            fail("equipment preview replay did not write all captures")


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
    package_source: str,
    provenance: object,
    ci_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "equipment preview policy")
    if root["schema_version"] != 1:
        fail("equipment preview schema version differs")
    if root["requirement_id"] != "CR-ECO-008":
        fail("equipment preview requirement differs")
    if root["families"] != FAMILIES:
        fail("family contract differs")
    if root["availability_contract"] != AVAILABILITY:
        fail("availability contract differs")
    if root["semantic_contract"] != SEMANTIC:
        fail("semantic contract differs")
    if root["input_contract"] != INPUT:
        fail("input contract differs")
    render_contract = exact_object(
        root["render_contract"],
        {"unique_viewports", "renders"},
        "render contract",
    )
    if (
        render_contract["unique_viewports"] != 2
        or render_contract["renders"] != RENDERS
    ):
        fail("render contract differs")
    if root["native_test"] != NATIVE:
        fail("native test contract differs")

    require_tokens(
        header,
        tuple(
            f"#define {name} UINT32_C(0x{value})"
            for name, value in HASH_MACROS.items()
        )
        + (
            "bool carry_fits;",
            "bool capacity_fits;",
            "int current_optimal_range;",
            "int candidate_optimal_range;",
            "int current_action_cost;",
            "int candidate_action_cost;",
            "int carry_capacity_after;",
            "int current_carry_bonus;",
            "int candidate_carry_bonus;",
            "int current_stealth_modifier;",
            "int candidate_stealth_modifier;",
            "int capacity_before;",
            "int capacity_after;",
            "int magic_before;",
            "int magic_after;",
            "int armor_before;",
            "int armor_after;",
            "uint32_t derived_changed_mask;",
            "chum_equipment_preview_report",
        ),
        "equipment preview public contract",
    )
    preview_body = function_body(
        game_source, "bool game_equipment_preview("
    )
    require_tokens(
        preview_body,
        (
            "preview->carry_before = game_inventory_load(",
            "preview->carry_capacity_after = preview->carry_capacity;",
            "preview->carry_fits =",
            "preview->capacity_after += preview->installed ?",
            "preview->capacity_fits =",
            "preview->compatible =",
            "preview->current_optimal_range",
            "preview->candidate_optimal_range",
            "preview->current_action_cost",
            "preview->candidate_action_cost",
            "preview->candidate_carry_bonus",
            "preview->candidate_stealth_modifier",
            "projected.installed_cyberware_mask",
            "projected.integrated_cyberware_mask |= bit;",
            "preview->magic_after = game_magic_rating(&projected);",
            "preview->armor_after = member_armor(&projected);",
            "preview->derived_changed_mask |=",
        ),
        "shared equipment projection",
    )
    selftest_body = function_body(
        game_source,
        "bool game_equipment_preview_selftest(",
    )
    require_tokens(
        selftest_body,
        (
            "memcmp(&game, &unchanged, sizeof game)",
            "game_vendor_buy(",
            "game_equip(",
            "game_cyberware_install(",
            "game_cyberware_remove(",
            "preview.capacity_before != 5",
            "preview.capacity_after != 7",
            "preview.accessible || preview.compatible",
            "preview.carry_fits || preview.compatible",
            "result.records != CHUM_EQUIPMENT_COUNT",
            "result.nonmutating_checks != CHUM_EQUIPMENT_COUNT",
        ),
        "equipment preview semantic replay",
    )

    render_body = function_body(
        render_source, "static void draw_equipment_preview("
    )
    require_tokens(
        render_body,
        (
            '"%s // PWR %d>%d RNG %d>%d OPT %d>%d AP %d>%d"',
            '"ARM %d>%d (%+d) // CARRY %+d>%+d // STEALTH %+d>%+d"',
            '"%s +%d // CAP %d>%d/%d %s // MAGIC %d>%d"',
            '"ACC %+d>%+d MAG %d>%d N %d>%d // LOAD %d>%d/%d %s"',
            '"LOAD %d>%d // CAP %d>%d %s // %s"',
            "equipment_derived_change_line(",
            'ownership = preview.installed ? "INSTALLED" :',
            'preview.affordable ? "AFFORD" : "SHORT"',
            'preview.compatible ? "READY" : "BLOCKED"',
        ),
        "complete equipment comparison renderer",
    )
    require_tokens(
        render_source,
        (
            "D-PAD OWNER/SELECT  A USE/EQUIP  B CLOSE",
            "D-PAD BUYER/SELECT A BUY B CLOSE",
            "A/D OWNER W/S SELECT X TYPE ENTER USE/EQUIP",
            "A/D BUYER W/S SELECT X TYPE ENTER/B BUY Z SELL",
        ),
        "device-specific equipment prompts",
    )
    inventory_body = function_body(
        render_source, "void draw_inventory("
    )
    require_tokens(
        inventory_body,
        (
            '"FIELD LOADOUT"',
            "WORKSTATION_EMBLEM_LOADOUT",
            "draw_workstation_shell(",
            "draw_workstation_tab(",
            "draw_workstation_row(",
            "draw_workstation_footer(",
        ),
        "full-frame loadout presentation",
    )
    vendor_body = function_body(
        render_source, "void draw_vendor("
    )
    require_tokens(
        vendor_body,
        (
            "WORKSTATION_EMBLEM_VENDOR",
            "draw_workstation_shell(",
            "draw_workstation_tab(",
            "draw_workstation_row(",
            "draw_workstation_footer(",
        ),
        "full-frame supplier presentation",
    )
    services_body = function_body(
        render_source, "void draw_services("
    )
    require_tokens(
        services_body,
        (
            "game_equipment_preview(",
            "preview.capacity_before",
            "preview.capacity_after",
            "preview.magic_before",
            "preview.magic_after",
            "equipment_derived_change_line(",
            "WORKSTATION_EMBLEM_SERVICE",
            "draw_workstation_shell(",
            "draw_workstation_row(",
            "draw_workstation_footer(",
        ),
        "clinic equipment comparison renderer",
    )
    test_body = function_body(
        main_source, "int equipment_preview_test("
    )
    require_tokens(
        test_body,
        (
            '"equipment-weapon-controller"',
            '"equipment-armor-keyboard"',
            '"equipment-cyberware-controller"',
            "640, 400",
            "960, 540",
            "matrix_ui_keyboard_press(",
            "matrix_ui_controller_button(",
            "equipment_preview_controller_down(",
            '&clinic, path, "equipment-cyberware-controller"',
            "game_cyberware_capacity_used(&clinic.crew[0])",
            "keyboard_presses != 6",
            "controller_presses != 7",
            "PASS equipment-preview families=%d records=%d stats=%d ",
        ),
        "native equipment preview workflow",
    )
    branch = (
        "    if (argc == 3 &&\n"
        '        strcmp(argv[1], "--equipment-preview-test") == 0)\n'
        "        return equipment_preview_test(argv[2]);\n"
    )
    if branch not in main_source:
        fail("equipment preview replay branch is missing")
    if main_source.find(branch) < main_source.find("game_graphics_init()"):
        fail("equipment preview replay must initialize graphics")
    require_tokens(
        input_source,
        (
            "static const game_input_command INVENTORY_COMMANDS[]",
            "static const game_input_command VENDOR_COMMANDS[]",
            "static const game_input_command SERVICES_COMMANDS[]",
            "bind_button(map, GAME_INPUT_CONFIRM, 0u)",
            "bind_button(map, GAME_INPUT_CANCEL, 1u)",
            "bind_button(map, GAME_INPUT_COMMAND_EXECUTE, 2u)",
            "bind_axis(map, GAME_INPUT_DOWN, 1u, 1)",
        ),
        "equipment controller command coverage",
    )

    require_tokens(
        makefile,
        (
            "EQUIPMENT_PREVIEW_POLICY := "
            "packaging/equipment-preview-policy.json",
            "EQUIPMENT_PREVIEW_CHECKER := "
            "tools/check_equipment_preview_policy.py",
            "test-equipment-preview: $(BIN) | build",
            "./$(BIN) --equipment-preview-test build/equipment-preview",
            "--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)",
            "chumrunner-0.65.0.tar.gz",
        ),
        "equipment preview build and archive integration",
    )
    require_tokens(
        readme,
        (
            "Equipment comparisons",
            "make test-equipment-preview",
            "optimal range",
            "persistent integration strain",
        ),
        "public equipment preview documentation",
    )
    require_tokens(
        document,
        (
            "Weapon",
            "Armor",
            "Cyberware",
            "lasting integration strain",
            "640x400",
            "960x540",
            "make test-equipment-preview",
        ),
        "equipment preview acceptance document",
    )
    for support in SUPPORT_PATHS:
        if f'"{support}"' not in package_source:
            fail(
                f"release package omits equipment preview support: {support}"
            )
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict)
        else None
    )
    if not isinstance(required, list):
        fail("release provenance has no required_archive_paths")
    for support in SUPPORT_PATHS:
        if support not in required:
            fail(
                "release provenance omits equipment preview "
                f"support: {support}"
            )
    require_tokens(
        ci_source,
        (
            "dist/chumrunner-0.65.0.tar.gz",
            "dist/chumrunner-0.65.0.tar.gz.sha256",
        ),
        "CI release artifact",
    )
    return {
        "families": len(FAMILIES),
        "records": int(SEMANTIC["catalog_records"]),
        "stats": int(SEMANTIC["stat_fields"]),
        "capacity": int(SEMANTIC["capacity_checks"]),
        "compatibility": int(
            SEMANTIC["compatibility_checks"]
        ),
        "tradeoffs": int(SEMANTIC["tradeoff_checks"]),
        "nonmutating": int(SEMANTIC["nonmutating_checks"]),
        "keyboard": int(INPUT["keyboard_presses"]),
        "controller": int(INPUT["controller_presses"]),
        "viewports": int(render_contract["unique_viewports"]),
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
                fail(
                    "archive omits equipment preview "
                    f"support: {support}"
                )
        binary_name = f"{root}/chumrunner"
        if binary_name not in names:
            fail("archive omits executable")
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-equipment-preview-"
        ) as directory:
            destination_root = Path(directory)
            for member in members:
                parts = PurePosixPath(member.name).parts
                if (
                    not parts
                    or any(
                        part in {"", ".", ".."}
                        for part in parts
                    )
                    or member.issym()
                    or member.islnk()
                ):
                    fail(
                        "archive has an unsafe equipment "
                        "preview replay member"
                    )
                destination = destination_root.joinpath(*parts)
                if member.isdir():
                    destination.mkdir(
                        parents=True, exist_ok=True
                    )
                    continue
                if not member.isfile():
                    fail("archive has an unsupported member type")
                stream = archive.extractfile(member)
                if stream is None:
                    fail("archive member cannot be read")
                destination.parent.mkdir(
                    parents=True, exist_ok=True
                )
                destination.write_bytes(stream.read())
                destination.chmod(member.mode & 0o777)
            run_replay(
                destination_root / binary_name, "archive"
            )


def load_inputs(root: Path) -> dict[str, object]:
    return {
        "header": (root / "src/game.h").read_text(
            encoding="utf-8"
        ),
        "game_source": read_source(root, "src/game.c"),
        "main_source": read_source(root, "src/main.c"),
        "render_source": read_source(root, "src/render.c"),
        "input_source": (root / "src/input.c").read_text(
            encoding="utf-8"
        ),
        "makefile": (root / "Makefile").read_text(
            encoding="utf-8"
        ),
        "readme": (root / "README.md").read_text(
            encoding="utf-8"
        ),
        "document": (
            root / "docs/equipment-previews.md"
        ).read_text(encoding="utf-8"),
        "package_source": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
        "provenance": json.loads(
            (
                root / "packaging/release-provenance.json"
            ).read_text(encoding="utf-8")
        ),
        "ci_source": (
            root / ".github/workflows/ci.yml"
        ).read_text(encoding="utf-8"),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument(
        "--project-root", type=Path, required=True
    )
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    try:
        result = validate(
            json.loads(
                args.policy.read_text(encoding="utf-8")
            ),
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
        print(
            f"FAIL equipment-preview-policy: {error}",
            file=sys.stderr,
        )
        return 1
    print(
        "PASS equipment-preview-policy "
        f"families={result['families']} "
        f"records={result['records']} "
        f"stats={result['stats']} "
        f"capacity={result['capacity']} "
        f"compatibility={result['compatibility']} "
        f"tradeoffs={result['tradeoffs']} "
        f"nonmutating={result['nonmutating']} "
        f"keyboard={result['keyboard']} "
        f"controller={result['controller']} "
        f"viewports={result['viewports']} "
        f"renders={result['renders']} "
        f"archive-support={result['archive_support']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
