#!/usr/bin/env python3
"""Build the authoritative English localization catalog.

The catalog combines stable authored-content paths with the user-facing source
strings in the game presentation layer.  It is committed so translators have a
reviewable template and so CI can detect uncatalogued source changes.
"""

from __future__ import annotations

import argparse
import ast
import hashlib
import json
import re
import sys
from pathlib import Path
from typing import Any, Iterable

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import unit_files  # noqa: E402


HUMAN_FIELDS = {
    "alt_text",
    "alternate_outcome",
    "brief",
    "chapter",
    "label",
    "lines",
    "low_tide_callback",
    "message",
    "name",
    "objective",
    "optional_objective",
    "outcome",
    "prompt",
    "quiet_outcome",
    "result",
    "speaker",
    "story_beat",
    "summary",
    "text",
    "title",
}

SOURCE_FILES = tuple(
    path
    for unit in (
        "src/render.c",
        "src/game.c",
        "src/input.c",
        "src/profile.c",
        "src/accessibility.c",
        "src/shell.c",
        "src/render_shell.c",
        "src/settings.c",
        "src/records.c",
    )
    for path in unit_files(unit)
)

REQUIRED_CONTROLS = {
    "A/B/D-PAD CONTINUE // SERVICES REMAIN OPEN": (
        "ui.safehouse-callback.controller-controls",
        48,
    ),
    "BUILD YOUR RUNNER": ("ui.new-game.title", 28),
    "CINEMATIC JOURNAL": ("ui.cinematic.journal-title", 26),
    "ILLUSTRATION UNAVAILABLE": ("ui.cinematic.missing-art", 34),
    "ENTER/ESC/ARROWS CONTINUE // SERVICES REMAIN OPEN": (
        "ui.safehouse-callback.keyboard-controls",
        54,
    ),
    "UP/DOWN SELECT   ENTER REPLAY   ESC CLOSE": (
        "ui.journal.keyboard-controls",
        58,
    ),
    "D-PAD CATEGORY/RECORD A ACT B CLOSE": (
        "ui.terminal.controller-controls",
        50,
    ),
    "T/ESC CLOSE // > MARKS SELECTION // ALL STATUS HAS TEXT": (
        "ui.terminal.keyboard-footer",
        72,
    ),
    "WASD MOVE Z/X GEAR C SPELL U RELEASE F STEALTH H/G/L ROUTES": (
        "ui.world.keyboard-controls",
        59,
    ),
    "POCKET TERMINAL // D%d %02d:00 %s // REP %d": (
        "ui.terminal.header",
        68,
    ),
}

PRINTF_TOKEN = re.compile(
    r"%(?:\d+\$)?[-+ #0']*(?:\d+|\*)?(?:\.(?:\d+|\*))?"
    r"(?:hh|h|ll|l|j|z|t|L)?[diouxXfFeEgGaAcspn%]"
)
STRING_TOKEN = re.compile(
    r"(?:u8|u|U|L)?\"(?:\\.|[^\"\\])*\"",
    re.DOTALL,
)
INCLUDE_DIRECTIVE = re.compile(
    r"^[ \t]*#[ \t]*include\b[^\n]*", re.MULTILINE
)
ONLY_JOINING_TEXT = re.compile(r"(?:\s|/\*.*?\*/|//[^\n]*\n)*\Z", re.DOTALL)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument(
        "--output", type=Path, default=Path("locales/en-US.json")
    )
    parser.add_argument("--check", action="store_true")
    return parser.parse_args()


def printable_human_text(value: str) -> bool:
    return (
        bool(value)
        and any(character.isalpha() for character in value)
        and all(32 <= ord(character) <= 126 for character in value)
    )


def identifier_segment(value: object, fallback: str) -> str:
    if isinstance(value, str) and value:
        raw = value
    else:
        raw = fallback
    segment = re.sub(r"[^a-z0-9]+", "-", raw.lower()).strip("-")
    return segment or fallback


def content_entries(
    value: Any, path: tuple[str, ...], field: str | None = None
) -> Iterable[dict[str, object]]:
    if isinstance(value, dict):
        if field == "goal_texts":
            for key, child in value.items():
                yield from content_entries(
                    child, path + ("goal-texts", key), "text"
                )
            return
        for key, child in value.items():
            if key in {"schema_version", "canvas", "display"}:
                child_path = path if key == "display" else path + (key,)
            elif isinstance(child, list):
                child_path = path + (key,)
            else:
                child_path = path
            yield from content_entries(child, child_path, key)
        return
    if isinstance(value, list):
        for index, child in enumerate(value):
            if isinstance(child, dict):
                segment = identifier_segment(child.get("id"), str(index + 1))
            else:
                segment = str(index + 1)
            yield from content_entries(child, path + (segment,), field)
        return
    if (
        isinstance(value, str)
        and field in HUMAN_FIELDS
        and printable_human_text(value)
    ):
        entry_id = ".".join(path + (field,))
        entry: dict[str, object] = {
            "id": entry_id,
            "kind": "format" if PRINTF_TOKEN.search(value) else "text",
            "source": value,
            "context": "authored-content",
        }
        if field == "prompt":
            entry["max_columns"] = 62
        elif field == "lines":
            entry["max_columns"] = 46
        elif field == "low_tide_callback":
            entry["max_columns"] = 105
        elif field == "label":
            entry["max_columns"] = 28
        yield entry


def decode_c_string(token: str) -> str | None:
    prefix_length = token.index('"')
    literal = token[prefix_length:]
    try:
        value = ast.literal_eval(literal)
    except (SyntaxError, ValueError):
        return None
    return value if isinstance(value, str) else None


def c_strings(path: Path) -> Iterable[str]:
    source = INCLUDE_DIRECTIVE.sub(
        "", path.read_text(encoding="utf-8")
    )
    matches = list(STRING_TOKEN.finditer(source))
    index = 0
    while index < len(matches):
        current = matches[index]
        value = decode_c_string(current.group(0))
        end = current.end()
        index += 1
        if value is None:
            continue
        while index < len(matches):
            following = matches[index]
            gap = source[end : following.start()]
            if not ONLY_JOINING_TEXT.fullmatch(gap):
                break
            fragment = decode_c_string(following.group(0))
            if fragment is None:
                break
            value += fragment
            end = following.end()
            index += 1
        if printable_human_text(value):
            yield value


def source_id(source: str) -> str:
    words = re.findall(r"[a-z0-9]+", source.lower())
    slug = "-".join(words[:8])[:56].strip("-") or "text"
    digest = hashlib.sha256(source.encode("utf-8")).hexdigest()[:10]
    return f"source.{slug}.{digest}"


def build_catalog(root: Path) -> dict[str, object]:
    campaign = json.loads(
        (root / "content/campaign.json").read_text(encoding="utf-8")
    )
    cinematics = json.loads(
        (root / "assets/graphics/cinematics/index.json").read_text(
            encoding="utf-8"
        )
    )
    entries: list[dict[str, object]] = []
    entries.extend(content_entries(campaign, ("content",)))
    entries.extend(content_entries(cinematics, ("cinematic",)))

    represented_sources = {
        entry["source"] for entry in entries if "source" in entry
    }
    required_sources = set(REQUIRED_CONTROLS)
    all_sources: set[str] = set()
    for relative in SOURCE_FILES:
        all_sources.update(c_strings(root / relative))

    for source in sorted(all_sources):
        if source in required_sources:
            entry_id, max_columns = REQUIRED_CONTROLS[source]
            entries.append(
                {
                    "id": entry_id,
                    "kind": "format"
                    if PRINTF_TOKEN.search(source)
                    else "text",
                    "source": source,
                    "context": "required-control",
                    "max_columns": max_columns,
                }
            )
        elif source not in represented_sources:
            entries.append(
                {
                    "id": source_id(source),
                    "kind": "format"
                    if PRINTF_TOKEN.search(source)
                    else "text",
                    "source": source,
                    "context": "runtime-presentation",
                }
            )

    entries.extend(
        (
            {
                "id": "ui.localization.variable-sample",
                "kind": "format",
                "source": "RUN %d // %s",
                "context": "localization-acceptance",
                "max_columns": 28,
            },
            {
                "id": "ui.terminal.record-count",
                "kind": "plural",
                "one": "%d RECORD",
                "other": "%d RECORDS",
                "context": "terminal",
                "max_columns": 18,
            },
        )
    )

    entries.sort(key=lambda entry: str(entry["id"]))
    seen_ids: set[str] = set()
    for entry in entries:
        entry_id = str(entry["id"])
        if entry_id in seen_ids:
            raise ValueError(f"duplicate localization id: {entry_id}")
        seen_ids.add(entry_id)

    return {
        "schema_version": 1,
        "locale": "en-US",
        "fallback_locale": "en-US",
        "font": {
            "family": "soft-raster-8x16",
            "glyph_first": 32,
            "glyph_last": 126,
            "repertoire": "printable ASCII",
        },
        "pseudolocale": {
            "id": "qps-ploc",
            "minimum_expansion_percent": 20,
            "marker_open": "[",
            "marker_close": "]",
        },
        "source_inputs": [
            "content/campaign.json",
            "assets/graphics/cinematics/index.json",
            *SOURCE_FILES,
        ],
        "entries": entries,
    }


def serialized(catalog: dict[str, object]) -> str:
    return json.dumps(catalog, indent=2, ensure_ascii=True) + "\n"


def main() -> int:
    args = parse_args()
    root = args.project_root.resolve()
    output = args.output
    if not output.is_absolute():
        output = root / output
    try:
        expected = serialized(build_catalog(root))
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"FAIL localization catalog generation: {error}", file=sys.stderr)
        return 1
    if args.check:
        try:
            actual = output.read_text(encoding="utf-8")
        except OSError as error:
            print(f"FAIL localization catalog missing: {error}", file=sys.stderr)
            return 1
        if actual != expected:
            print(
                "FAIL localization catalog is stale; run "
                "tools/generate_locale_catalog.py --project-root .",
                file=sys.stderr,
            )
            return 1
        print(
            "PASS localization catalog "
            f"entries={len(json.loads(actual)['entries'])}"
        )
        return 0
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(expected, encoding="utf-8")
    print(
        f"WROTE {output} entries={len(json.loads(expected)['entries'])}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
