#!/usr/bin/env python3
"""Enforce exhaustive save-field classification and boundary coverage."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


POLICY_KEYS = {
    "schema_version",
    "format",
    "state_categories",
    "transient_state",
    "nested_structs",
    "boundaries",
    "native_test",
}
FORMAT_KEYS = {"current_version", "payload_bytes", "state_bytes"}
BOUNDARY_KEYS = {
    "game_mode",
    "mission_phase",
    "contract_state",
    "alert_level",
    "matrix_trace_stage",
}
NESTED_STRUCTS = (
    "chum_crew_member",
    "chum_enemy",
    "chum_contract",
)
TRANSIENT_STRUCTS = {
    "special_feedback": "chum_special_feedback",
}
NATIVE_TEST_KEYS = {"function", "command", "make_target"}
IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*\Z")


def fail(message: str) -> None:
    raise ValueError(message)


def require_exact_keys(value: object, expected: set[str], label: str) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    keys = set(value)
    if keys != expected:
        fail(
            f"{label} fields differ: "
            f"missing={sorted(expected - keys)} extra={sorted(keys - expected)}"
        )
    return value


def require_int(value: object, label: str) -> int:
    if type(value) is not int:
        fail(f"{label} must be an integer")
    return value


def require_string_list(value: object, label: str) -> list[str]:
    if not isinstance(value, list) or not value:
        fail(f"{label} must be a non-empty list")
    if not all(isinstance(item, str) and IDENTIFIER.fullmatch(item) for item in value):
        fail(f"{label} must contain C identifiers")
    if len(value) != len(set(value)):
        fail(f"{label} contains duplicate fields")
    return value


def strip_comments(source: str) -> str:
    return re.sub(r"/\*.*?\*/|//[^\n]*", "", source, flags=re.DOTALL)


def struct_fields(header: str, name: str) -> list[str]:
    match = re.search(
        rf"typedef\s+struct\s+{re.escape(name)}\s*\{{(.*?)\}}\s*"
        rf"{re.escape(name)}\s*;",
        header,
        flags=re.DOTALL,
    )
    if match is None:
        fail(f"struct declaration is missing: {name}")
    fields: list[str] = []
    for declaration in strip_comments(match.group(1)).split(";"):
        declaration = declaration.strip()
        if not declaration:
            continue
        field = re.search(
            r"([A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]+\])?\s*\Z",
            declaration,
        )
        if field is None:
            fail(f"unsupported declaration in {name}: {declaration}")
        fields.append(field.group(1))
    if not fields or len(fields) != len(set(fields)):
        fail(f"{name} has missing or duplicate field declarations")
    return fields


def enum_symbols(header: str, name: str) -> list[str]:
    match = re.search(
        rf"typedef\s+enum\s+{re.escape(name)}\s*\{{(.*?)\}}\s*"
        rf"{re.escape(name)}\s*;",
        header,
        flags=re.DOTALL,
    )
    if match is None:
        fail(f"enum declaration is missing: {name}")
    symbols: list[str] = []
    for declaration in strip_comments(match.group(1)).split(","):
        declaration = declaration.strip()
        if not declaration:
            continue
        symbol = declaration.split("=", 1)[0].strip()
        if IDENTIFIER.fullmatch(symbol) is None:
            fail(f"unsupported enum declaration in {name}: {declaration}")
        symbols.append(symbol)
    if not symbols or len(symbols) != len(set(symbols)):
        fail(f"{name} has missing or duplicate enum constants")
    return symbols


def function_body(source: str, marker: str) -> str:
    marker_offset = source.find(marker)
    if marker_offset < 0:
        fail(f"function is missing: {marker}")
    start = source.find("{", marker_offset)
    if start < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    quote = ""
    escaped = False
    line_comment = False
    block_comment = False
    index = start
    while index < len(source):
        char = source[index]
        next_char = source[index + 1] if index + 1 < len(source) else ""
        if line_comment:
            if char == "\n":
                line_comment = False
        elif block_comment:
            if char == "*" and next_char == "/":
                block_comment = False
                index += 1
        elif quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = ""
        elif char == "/" and next_char == "/":
            line_comment = True
            index += 1
        elif char == "/" and next_char == "*":
            block_comment = True
            index += 1
        elif char in {'"', "'"}:
            quote = char
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
        index += 1
    fail(f"function body is unterminated: {marker}")


def uint_define(source: str, name: str) -> int:
    match = re.search(
        rf"^\s*#define\s+{re.escape(name)}\s+"
        r"(?:UINT32_C\()?([0-9]+)(?:\))?[uUlL]*\s*$",
        source,
        flags=re.MULTILINE,
    )
    if match is None:
        fail(f"unsigned integer definition is missing: {name}")
    return int(match.group(1))


def state_reference(body: str, owner: str, field: str, operator: str) -> bool:
    if re.search(
        rf"\b{re.escape(owner)}\s*{re.escape(operator)}\s*"
        rf"{re.escape(field)}\b",
        body,
    ) is not None:
        return True
    macro = (
        "WRITE_STATE_INT"
        if owner == "game" and operator == "->"
        else "READ_STATE_INT"
        if owner == "restored" and operator == "."
        else ""
    )
    return bool(
        macro
        and re.search(
            rf"\b{macro}\s*\(\s*{re.escape(field)}\s*\)",
            body,
        )
    )


def nested_reference(
    body: str,
    struct_name: str,
    field: str,
    *,
    encode: bool,
) -> bool:
    if struct_name == "chum_crew_member":
        return state_reference(body, "member", field, "->")
    if struct_name == "chum_contract":
        return state_reference(body, "contract", field, "->")
    if state_reference(body, "enemy", field, "->"):
        return True
    root = "game" if encode else "restored"
    root_operator = "->" if encode else "."
    return re.search(
        rf"\b{root}\s*{re.escape(root_operator)}\s*enemies\s*"
        rf"\[[^\]]+\]\s*\.\s*{re.escape(field)}\b",
        body,
    ) is not None


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    makefile: str,
) -> dict[str, int]:
    root = require_exact_keys(policy, POLICY_KEYS, "save boundary policy")
    if root.get("schema_version") != 1:
        fail("schema_version must be 1")

    format_policy = require_exact_keys(root["format"], FORMAT_KEYS, "format")
    current_version = require_int(
        format_policy["current_version"], "format current_version"
    )
    payload_bytes = require_int(
        format_policy["payload_bytes"], "format payload_bytes"
    )
    state_bytes = require_int(
        format_policy["state_bytes"], "format state_bytes"
    )
    if current_version < 1 or payload_bytes < 1 or state_bytes < 1:
        fail("format values must be positive")
    if uint_define(game_source, "GAME_SAVE_VERSION") != current_version:
        fail("current save version drifted from the boundary policy")
    if uint_define(header, "GAME_SAVE_BYTES") != payload_bytes:
        fail("save payload size drifted from the boundary policy")
    if uint_define(
        game_source, f"GAME_V{current_version}_STATE_BYTES"
    ) != state_bytes:
        fail("current serialized state size drifted from the boundary policy")

    encoder = function_body(game_source, "size_t game_save_encode(")
    decoder = function_body(game_source, "static bool decode_production(")
    roster_accessor = function_body(
        game_source,
        "const chum_crew_member *game_roster_member(",
    )
    contract_writer = function_body(game_source, "static void write_contract(")
    contract_reader = function_body(game_source, "static bool read_contract(")

    actual_state = struct_fields(header, "game_state")
    categories = root["state_categories"]
    if not isinstance(categories, dict) or not categories:
        fail("state_categories must be a non-empty object")
    persistent: list[str] = []
    for category, fields_value in categories.items():
        if not isinstance(category, str) or IDENTIFIER.fullmatch(category) is None:
            fail("state category names must be identifiers")
        fields = require_string_list(fields_value, f"state category {category}")
        persistent.extend(fields)
    if len(persistent) != len(set(persistent)):
        fail("persisted state fields appear in more than one category")

    transient_value = root["transient_state"]
    if not isinstance(transient_value, list) or not transient_value:
        fail("transient_state must be a non-empty list")
    transient: list[str] = []
    for index, entry_value in enumerate(transient_value):
        entry = require_exact_keys(
            entry_value, {"field", "reason"}, f"transient state {index}"
        )
        field = entry["field"]
        reason = entry["reason"]
        if not isinstance(field, str) or IDENTIFIER.fullmatch(field) is None:
            fail(f"transient state {index} field is invalid")
        if not isinstance(reason, str) or not reason.strip():
            fail(f"transient state {index} reason is empty")
        transient.append(field)
    if len(transient) != len(set(transient)):
        fail("transient state fields contain duplicates")
    if set(persistent) & set(transient):
        fail("state fields cannot be both persisted and transient")
    classified = set(persistent) | set(transient)
    if classified != set(actual_state):
        fail(
            "game_state classification differs: "
            f"missing={sorted(set(actual_state) - classified)} "
            f"extra={sorted(classified - set(actual_state))}"
        )
    for field in persistent:
        if not state_reference(encoder, "game", field, "->"):
            if not (
                field == "runner_roster"
                and "game_roster_member(game, index)" in encoder
                and state_reference(
                    roster_accessor, "game", "runner_roster", "->"
                )
            ):
                fail(f"persisted game_state field is not encoded: {field}")
        if not state_reference(decoder, "restored", field, "."):
            fail(f"persisted game_state field is not decoded: {field}")
    for field in transient:
        if state_reference(encoder, "game", field, "->"):
            fail(f"transient game_state field is encoded: {field}")
    transient_leaf_count = len(transient)
    for field, struct_name in TRANSIENT_STRUCTS.items():
        if field not in transient:
            fail(f"transient struct is not classified: {field}")
        members = struct_fields(header, struct_name)
        transient_leaf_count += len(members) - 1
    normalizer = function_body(
        game_source, "static void normalize_save_boundary_transients("
    )
    if "clear_special_feedback(game);" not in normalizer:
        fail("special feedback is not reset at the save boundary")
    if "game->matrix_map_visible = 0;" not in normalizer:
        fail("Matrix topology overlay is not reset at the save boundary")
    if "game->combat_cadence_ticks = 0u;" not in normalizer:
        fail("physical combat cadence is not reset at the save boundary")
    if "game->combat_paused = 0;" not in normalizer:
        fail("physical tactical pause is not reset at the save boundary")
    if "game->movement_held = 0;" not in normalizer:
        fail("held physical movement is not reset at the save boundary")

    nested_policy = require_exact_keys(
        root["nested_structs"], set(NESTED_STRUCTS), "nested_structs"
    )
    nested_count = 0
    for struct_name in NESTED_STRUCTS:
        fields = require_string_list(
            nested_policy[struct_name], f"nested struct {struct_name}"
        )
        actual = struct_fields(header, struct_name)
        if fields != actual:
            fail(
                f"{struct_name} field policy differs: "
                f"expected={actual} actual={fields}"
            )
        encode_body = contract_writer if struct_name == "chum_contract" else encoder
        decode_body = contract_reader if struct_name == "chum_contract" else decoder
        for field in fields:
            if not nested_reference(
                encode_body, struct_name, field, encode=True
            ):
                fail(f"{struct_name} field is not encoded: {field}")
            if not nested_reference(
                decode_body, struct_name, field, encode=False
            ):
                fail(f"{struct_name} field is not decoded: {field}")
        nested_count += len(fields)

    boundaries = require_exact_keys(
        root["boundaries"], BOUNDARY_KEYS, "boundaries"
    )
    expected_enums = {
        "game_mode": ("game_mode", "game_mode"),
        "contract_state": ("contract_state", "chum_contract_state"),
        "alert_level": ("alert_level", "chum_alert_level"),
        "matrix_trace_stage": (
            "matrix_trace_stage",
            "chum_matrix_trace_stage",
        ),
    }
    boundary_counts: dict[str, int] = {}
    for policy_name, (label, enum_name) in expected_enums.items():
        symbols = require_string_list(boundaries[policy_name], label)
        actual = enum_symbols(header, enum_name)
        if symbols != actual:
            fail(
                f"{label} boundaries differ: expected={actual} actual={symbols}"
            )
        boundary_counts[policy_name] = len(symbols)
    mission_phases = boundaries["mission_phase"]
    if mission_phases != list(range(5)):
        fail("mission_phase boundaries must be exactly 0 through 4")
    boundary_counts["mission_phase"] = len(mission_phases)

    native = require_exact_keys(
        root["native_test"], NATIVE_TEST_KEYS, "native_test"
    )
    function = native["function"]
    command = native["command"]
    make_target = native["make_target"]
    if not all(isinstance(value, str) and value for value in native.values()):
        fail("native_test values must be non-empty strings")
    if IDENTIFIER.fullmatch(function) is None:
        fail("native test function is invalid")
    if function not in header or f"bool {function}(" not in game_source:
        fail("native save boundary test is not declared and defined")
    if command not in main_source:
        fail("native save boundary command is not wired into the executable")
    if re.search(
        rf"^{re.escape(make_target)}\s*:", makefile, flags=re.MULTILINE
    ) is None:
        fail("native save boundary Make target is missing")

    return {
        "format_version": current_version,
        "state_fields": len(persistent) + transient_leaf_count,
        "persistent_state_fields": len(persistent),
        "transient_state_fields": transient_leaf_count,
        "state_categories": len(categories),
        "nested_fields": nested_count,
        "mode_boundaries": boundary_counts["game_mode"],
        "additional_boundaries": (
            boundary_counts["mission_phase"]
            + boundary_counts["contract_state"]
            + boundary_counts["alert_level"]
            + boundary_counts["matrix_trace_stage"]
        ),
    }


def check(policy_path: Path, project_root: Path) -> dict[str, int]:
    policy = json.loads(policy_path.read_text(encoding="utf-8"))
    return validate(
        policy,
        header=(project_root / "src/game.h").read_text(encoding="utf-8"),
        game_source=read_source(project_root, "src/game.c"),
        main_source=read_source(project_root, "src/main.c"),
        makefile=(project_root / "Makefile").read_text(encoding="utf-8"),
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    try:
        report = check(args.policy, args.project_root.resolve())
    except (OSError, UnicodeDecodeError, json.JSONDecodeError, ValueError) as error:
        print(f"save boundary policy error: {error}", file=sys.stderr)
        return 1
    if args.json:
        print(json.dumps(report, sort_keys=True))
    else:
        print(
            "PASS save-boundary-policy "
            f"version={report['format_version']} "
            f"state={report['persistent_state_fields']}+"
            f"{report['transient_state_fields']} "
            f"nested={report['nested_fields']} "
            f"modes={report['mode_boundaries']} "
            f"additional={report['additional_boundaries']}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
