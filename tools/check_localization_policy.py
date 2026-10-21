#!/usr/bin/env python3
"""Validate localization catalog, pseudolocale layout, and release support."""

from __future__ import annotations

import argparse
import importlib.util
import json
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
    "catalog_contract",
    "glyph_contract",
    "formatting_contract",
    "layout_contract",
    "native_test",
}
CATALOG = {
    "source": "locales/en-US.json",
    "generator": "tools/generate_locale_catalog.py",
    "compiler": "tools/compile_localization.py",
    "locales": ["en-US", "qps-ploc"],
    "entries": 3302,
    "kinds": {"text": 3023, "format": 278, "plural": 1},
    "stable_authored_ids": 1083,
    "source_inputs": 33,
}
GLYPHS = {
    "font": "soft-raster-8x16",
    "first": 32,
    "last": 126,
    "glyphs": 95,
    "unsupported": 0,
}
FORMATTING = {
    "variable_id": "ui.localization.variable-sample",
    "plural_id": "ui.terminal.record-count",
    "plural_branches": ["one", "other"],
    "printf_placeholders_preserved": True,
}
REQUIRED_CONTROLS = [
    "ui.cinematic.journal-title",
    "ui.cinematic.missing-art",
    "ui.journal.keyboard-controls",
    "ui.new-game.title",
    "ui.safehouse-callback.controller-controls",
    "ui.safehouse-callback.keyboard-controls",
    "ui.terminal.controller-controls",
    "ui.terminal.header",
    "ui.terminal.keyboard-footer",
    "ui.world.keyboard-controls",
]
CAPTURES = [
    {"id": "world-small", "crc32": "6599ac43"},
    {"id": "dialogue-medium", "crc32": "4d575341"},
    {"id": "terminal-large", "crc32": "4234c721"},
    {"id": "safehouse-callback-medium", "crc32": "63c1e383"},
    {
        "id": "safehouse-callback-controller-medium",
        "crc32": "8c3db05e",
    },
    {
        "id": "safehouse-callback-archive-medium",
        "crc32": "90933157",
    },
    {"id": "glyph-repertoire", "crc32": "5a467744"},
]
LAYOUT = {
    "pseudolocale": "qps-ploc",
    "minimum_expansion_percent": 20,
    "required_controls": REQUIRED_CONTROLS,
    "modes": 13,
    "viewports": [
        {"width": 640, "height": 400},
        {"width": 960, "height": 540},
        {"width": 1280, "height": 800},
    ],
    "renders": 39,
    "captures": CAPTURES,
    "missing_ids": 0,
    "clipped_required_controls": 0,
}
NATIVE = {
    "function": "localization_test",
    "command": "--localization-test",
    "make_target": "test-localization",
    "required_control_draws": 15,
    "dynamic_fallbacks": 385,
}
EXPECTED_OUTPUT = (
    "PASS localization locale=qps-ploc entries=3302 formats=1 "
    "plural-branches=2 glyphs=95 modes=13 viewports=3 renders=39 "
    "required-draws=15 missing=0 clipped=0 unsupported=0 dynamic=385 "
    "hashes=da856b44,4d575341,4234c721,63c1e383,8c3db05e,90933157,"
    "5a467744\n"
)
ARCHIVE_PATHS = {
    "docs/localization.md",
    "locales/en-US.json",
    "packaging/localization-policy.json",
}


def fail(message: str) -> None:
    raise ValueError(message)


def load_module(path: Path, name: str) -> Any:
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        fail(f"cannot load support module: {path}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    if set(value) != keys:
        fail(f"{label} keys differ")
    return value


def load_inputs(root: Path) -> dict[str, Any]:
    generator = load_module(
        root / "tools/generate_locale_catalog.py",
        "chumrunner_locale_generator",
    )
    catalog = json.loads(
        (root / CATALOG["source"]).read_text(encoding="utf-8")
    )
    return {
        "catalog": catalog,
        "expected_catalog": generator.build_catalog(root),
        "localization_header": (
            root / "src/localization.h"
        ).read_text(encoding="utf-8"),
        "localization_source": (
            root / "src/localization.c"
        ).read_text(encoding="utf-8"),
        "main_source": read_source(root, "src/main.c"),
        "render_source": read_source(root, "src/render.c"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "document": (
            root / "docs/localization.md"
        ).read_text(encoding="utf-8"),
        "packager": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
        "provenance": json.loads(
            (root / "packaging/release-provenance.json").read_text(
                encoding="utf-8"
            )
        ),
        "compiler": load_module(
            root / "tools/compile_localization.py",
            "chumrunner_locale_compiler",
        ),
    }


def validate(
    policy: object,
    *,
    catalog: object,
    expected_catalog: object,
    localization_header: str,
    localization_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    document: str,
    packager: str,
    provenance: object,
    compiler: Any,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "localization policy")
    if root["schema_version"] != 1:
        fail("schema version must be 1")
    if root["requirement_id"] != "CR-PROD-010":
        fail("requirement id must be CR-PROD-010")
    if root["catalog_contract"] != CATALOG:
        fail("catalog contract differs")
    if root["glyph_contract"] != GLYPHS:
        fail("glyph contract differs")
    if root["formatting_contract"] != FORMATTING:
        fail("formatting contract differs")
    if root["layout_contract"] != LAYOUT:
        fail("layout contract differs")
    if root["native_test"] != NATIVE:
        fail("native test contract differs")
    if catalog != expected_catalog:
        fail("committed localization catalog is stale")
    if not isinstance(catalog, dict):
        fail("catalog must be an object")
    entries = catalog.get("entries")
    if not isinstance(entries, list) or len(entries) != CATALOG["entries"]:
        fail("catalog entry count differs")
    if len(catalog.get("source_inputs", [])) != CATALOG["source_inputs"]:
        fail("catalog source input count differs")
    errors = compiler.validate(catalog)
    if errors:
        fail(f"catalog compiler validation failed: {errors[0]}")
    kinds = {"text": 0, "format": 0, "plural": 0}
    authored = 0
    by_id: dict[str, dict[str, Any]] = {}
    source_characters = 0
    pseudo_characters = 0
    for raw in entries:
        if not isinstance(raw, dict):
            fail("catalog entry must be an object")
        entry_id = raw.get("id")
        kind = raw.get("kind")
        if not isinstance(entry_id, str) or entry_id in by_id:
            fail("catalog ids must be unique strings")
        by_id[entry_id] = raw
        if kind not in kinds:
            fail(f"unknown catalog kind: {kind}")
        kinds[kind] += 1
        if entry_id.startswith(("content.", "cinematic.")):
            authored += 1
        if raw.get("max_columns") is None:
            fields = ("one", "other") if kind == "plural" else ("source",)
            for field in fields:
                source = raw[field]
                localized = compiler.pseudo(source)
                source_characters += len(source)
                pseudo_characters += len(localized)
    if kinds != CATALOG["kinds"]:
        fail("catalog kind counts differ")
    if authored != CATALOG["stable_authored_ids"]:
        fail("stable authored id count differs")
    if source_characters == 0:
        fail("pseudolocale expansion sample is empty")
    expansion = (
        (pseudo_characters - source_characters) * 100 // source_characters
    )
    if expansion < LAYOUT["minimum_expansion_percent"]:
        fail("pseudolocale expansion is below the contract")
    for entry_id in REQUIRED_CONTROLS:
        entry = by_id.get(entry_id)
        if not entry or not isinstance(entry.get("max_columns"), int):
            fail(f"required control lacks layout budget: {entry_id}")
    variable = by_id.get(FORMATTING["variable_id"])
    plural = by_id.get(FORMATTING["plural_id"])
    if not variable or variable.get("kind") != "format":
        fail("variable formatting entry is missing")
    if not plural or plural.get("kind") != "plural":
        fail("plural formatting entry is missing")
    required_tokens = {
        "localization header": (
            "game_l10n_plural",
            "game_l10n_snprintf_id",
            "game_l10n_note_draw",
        ),
        "localization source": (
            "GAME_LOCALE_QPS_PLOC",
            "game_l10n_catalog_selftest",
            "clipped_required_controls",
        ),
        "native replay": (
            "int localization_test(",
            "--localization-test",
            "localization_glyph_capture",
            "conversation_open(\n            &dialogue, 10",
            "dialogue.dialogue_cursor = 2;",
            "game_safehouse_callback_pending_runner(\n"
            "            &safehouse_callback) != 0",
            '"safehouse-callback-medium"',
            '"safehouse-callback-controller-medium"',
            '"safehouse-callback-archive-medium"',
            "game_set_prompt_device(",
            "game_safehouse_callback_seen(&safehouse_callback_archive, 0)",
            "safehouse_callback_archive.mission_stage = CHUM_MISSION_COUNT;",
            "game_recruit_available(&safehouse_callback_archive, 9)",
            "game_safehouse_callback_seen(&safehouse_callback_archive, 9)",
            "safehouse_callback_archive.service_option = 9;",
        ),
        "renderer": (
            "game_l10n_source",
            "localized_text_at(",
            "future_capacity",
            "maximum_lines >= 3",
            "split + 1u >= minimum_take",
            "runner->low_tide_callback, 35u, 3, 14.0f",
            "runner->low_tide_callback, 35u, 3, 10.0f",
            "game_l10n_plural",
            "draw_dialogue_summary_wrapped(",
            "ui.terminal.header",
            "ui.terminal.record-count",
        ),
        "makefile": (
            "test-localization",
            "localization-policy",
            "LOCALE_GENERATED",
        ),
        "documentation": (
            "qps-ploc",
            "--localization-test",
            "locales/en-US.json",
            "third-line wrapping path",
            "35-by-3",
            "105 columns",
        ),
    }
    sources = {
        "localization header": localization_header,
        "localization source": localization_source,
        "native replay": main_source,
        "renderer": render_source,
        "makefile": makefile,
        "documentation": document,
    }
    for label, tokens in required_tokens.items():
        missing = [token for token in tokens if token not in sources[label]]
        if missing:
            fail(f"{label} localization evidence is missing: {missing}")
    for path in ARCHIVE_PATHS:
        if f'"{path}"' not in packager:
            fail(f"packager omits localization support: {path}")
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if not isinstance(archive_paths, list) or not ARCHIVE_PATHS.issubset(
        archive_paths
    ):
        fail("provenance omits localization support")
    return {
        "entries": len(entries),
        "authored_ids": authored,
        "formats": kinds["format"],
        "plurals": kinds["plural"],
        "glyphs": GLYPHS["glyphs"],
        "required_controls": len(REQUIRED_CONTROLS),
        "modes": LAYOUT["modes"],
        "viewports": len(LAYOUT["viewports"]),
        "renders": LAYOUT["renders"],
        "captures": len(CAPTURES),
        "expansion_percent": expansion,
    }


def run_replay(binary: Path, capture_base: Path) -> None:
    completed = subprocess.run(
        [str(binary.resolve()), "--localization-test", str(capture_base)],
        check=False,
        capture_output=True,
        text=True,
        timeout=60,
    )
    if completed.returncode != 0:
        fail(
            "localization replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stdout != EXPECTED_OUTPUT:
        fail(f"localization replay output differs: {completed.stdout!r}")
    for capture in CAPTURES:
        path = Path(f"{capture_base}.{capture['id']}.ppm")
        if not path.is_file() or path.stat().st_size < 100:
            fail(f"localization replay capture is missing: {path}")


def audit_archive(archive: Path) -> None:
    with tarfile.open(archive, "r:gz") as package:
        names = [PurePosixPath(member.name) for member in package.getmembers()]
    for required in ARCHIVE_PATHS:
        if not any(path.as_posix().endswith("/" + required) for path in names):
            fail(f"release archive omits localization support: {required}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--capture-base", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        policy = json.loads(args.policy.read_text(encoding="utf-8"))
        report = validate(policy, **load_inputs(root))
        if args.binary:
            if args.capture_base:
                args.capture_base.parent.mkdir(parents=True, exist_ok=True)
                run_replay(args.binary, args.capture_base)
            else:
                with tempfile.TemporaryDirectory(
                    prefix="chumrunner-localization-"
                ) as directory:
                    run_replay(
                        args.binary, Path(directory) / "localization"
                    )
        if args.archive:
            audit_archive(args.archive)
    except (
        OSError,
        ValueError,
        json.JSONDecodeError,
        subprocess.SubprocessError,
        tarfile.TarError,
    ) as error:
        print(f"FAIL localization policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS localization policy "
        + " ".join(f"{key}={value}" for key, value in report.items())
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
