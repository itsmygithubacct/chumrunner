#!/usr/bin/env python3
"""Compile the committed English catalog and deterministic pseudolocale."""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path


PRINTF_TOKEN = re.compile(
    r"%(?:\d+\$)?[-+ #0']*(?:\d+|\*)?(?:\.(?:\d+|\*))?"
    r"(?:hh|h|ll|l|j|z|t|L)?[diouxXfFeEgGaAcspn%]"
)
SUBSTITUTIONS = str.maketrans(
    {
        "A": "@",
        "E": "3",
        "I": "!",
        "O": "0",
        "U": "V",
        "a": "@",
        "e": "3",
        "i": "!",
        "o": "0",
        "u": "v",
    }
)
VOWELS = frozenset("AEIOUaeiou")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("catalog", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--check", action="store_true")
    return parser.parse_args()


def placeholder_tokens(value: str) -> list[str]:
    return [token for token in PRINTF_TOKEN.findall(value) if token != "%%"]


def pseudo(value: str, max_columns: int | None = None) -> str:
    parts: list[str] = []
    position = 0
    expandable_positions: list[int] = []
    for match in PRINTF_TOKEN.finditer(value):
        literal = value[position : match.start()]
        parts.extend(literal.translate(SUBSTITUTIONS))
        parts.append(match.group(0))
        position = match.end()
    parts.extend(value[position:].translate(SUBSTITUTIONS))

    base = "".join(parts)
    target = max(len(value) + 2, (len(value) * 125 + 99) // 100)
    if max_columns is not None:
        target = min(target, max_columns)
    room = max(0, target - len(base) - 2)

    protected = [False] * len(base)
    for match in PRINTF_TOKEN.finditer(base):
        for index in range(match.start(), match.end()):
            protected[index] = True
    for index, character in enumerate(base):
        if not protected[index] and character in VOWELS:
            expandable_positions.append(index)
    for index, character in enumerate(base):
        if (
            not protected[index]
            and character.isalpha()
            and index not in expandable_positions
        ):
            expandable_positions.append(index)

    output: list[str] = []
    additions = 0
    for index, character in enumerate(base):
        output.append(character)
        if additions < room and index in expandable_positions:
            output.append("~")
            additions += 1
    marked = "[" + "".join(output) + "]"
    if max_columns is not None and len(marked) > max_columns:
        return base[:max_columns]
    return marked


def c_string(value: str | None) -> str:
    if value is None:
        return "NULL"
    escaped = (
        value.replace("\\", "\\\\")
        .replace('"', '\\"')
        .replace("\n", "\\n")
        .replace("\r", "\\r")
        .replace("\t", "\\t")
    )
    return f'"{escaped}"'


def validate(catalog: dict[str, object]) -> list[str]:
    errors: list[str] = []
    if catalog.get("schema_version") != 1:
        errors.append("schema_version must be 1")
    if catalog.get("locale") != "en-US":
        errors.append("locale must be en-US")
    entries = catalog.get("entries")
    if not isinstance(entries, list) or not entries:
        return errors + ["entries must be a non-empty array"]
    seen: set[str] = set()
    for index, raw in enumerate(entries):
        if not isinstance(raw, dict):
            errors.append(f"entries[{index}] must be an object")
            continue
        entry_id = raw.get("id")
        kind = raw.get("kind")
        if not isinstance(entry_id, str) or not entry_id:
            errors.append(f"entries[{index}].id is invalid")
            continue
        if entry_id in seen:
            errors.append(f"duplicate id {entry_id}")
        seen.add(entry_id)
        if kind not in {"text", "format", "plural"}:
            errors.append(f"{entry_id}: invalid kind {kind!r}")
            continue
        fields = ("one", "other") if kind == "plural" else ("source",)
        max_columns = raw.get("max_columns")
        if max_columns is not None and (
            not isinstance(max_columns, int) or max_columns < 1
        ):
            errors.append(f"{entry_id}: invalid max_columns")
            max_columns = None
        for field in fields:
            value = raw.get(field)
            if not isinstance(value, str) or not value:
                errors.append(f"{entry_id}: missing {field}")
                continue
            if any(ord(character) < 32 or ord(character) > 126 for character in value):
                errors.append(f"{entry_id}: {field} exceeds glyph repertoire")
            localized = pseudo(value, max_columns)
            if placeholder_tokens(localized) != placeholder_tokens(value):
                errors.append(f"{entry_id}: {field} placeholders changed")
            if max_columns is not None and len(localized) > max_columns:
                errors.append(f"{entry_id}: {field} exceeds max_columns")
    return errors


def compile_header(catalog: dict[str, object]) -> str:
    lines = [
        "/* Generated by tools/compile_localization.py; do not edit. */",
        "#ifndef CHUMRUNNER_LOCALIZATION_GENERATED_H",
        "#define CHUMRUNNER_LOCALIZATION_GENERATED_H",
        "",
        "static const game_l10n_generated_entry game_l10n_generated_entries[] = {",
    ]
    for raw in catalog["entries"]:
        entry = dict(raw)
        kind = str(entry["kind"])
        max_columns = int(entry.get("max_columns", 0))
        if kind == "plural":
            one = str(entry["one"])
            other = str(entry["other"])
            values = (
                c_string(str(entry["id"])),
                "GAME_L10N_ENTRY_PLURAL",
                "NULL",
                "NULL",
                c_string(one),
                c_string(pseudo(one, max_columns or None)),
                c_string(other),
                c_string(pseudo(other, max_columns or None)),
                str(max_columns),
            )
        else:
            source = str(entry["source"])
            values = (
                c_string(str(entry["id"])),
                "GAME_L10N_ENTRY_FORMAT"
                if kind == "format"
                else "GAME_L10N_ENTRY_TEXT",
                c_string(source),
                c_string(pseudo(source, max_columns or None)),
                "NULL",
                "NULL",
                "NULL",
                "NULL",
                str(max_columns),
            )
        lines.append("    {" + ", ".join(values) + "},")
    lines.extend(
        (
            "};",
            "",
            "#define GAME_L10N_GENERATED_ENTRY_COUNT \\",
            "    (sizeof game_l10n_generated_entries / \\",
            "     sizeof game_l10n_generated_entries[0])",
            "",
            "#endif",
            "",
        )
    )
    return "\n".join(lines)


def main() -> int:
    args = parse_args()
    try:
        catalog = json.loads(args.catalog.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        print(f"FAIL localization compile: {error}", file=sys.stderr)
        return 1
    errors = validate(catalog)
    if errors:
        for error in errors:
            print(f"FAIL localization catalog: {error}", file=sys.stderr)
        return 1
    expected = compile_header(catalog)
    if args.check:
        try:
            actual = args.output.read_text(encoding="utf-8")
        except OSError as error:
            print(f"FAIL localization header missing: {error}", file=sys.stderr)
            return 1
        if actual != expected:
            print("FAIL localization header is stale", file=sys.stderr)
            return 1
        print(
            f"PASS localization compile entries={len(catalog['entries'])}"
        )
        return 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(expected, encoding="utf-8")
    print(f"WROTE {args.output} entries={len(catalog['entries'])}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
