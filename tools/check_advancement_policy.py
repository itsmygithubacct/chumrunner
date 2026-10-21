#!/usr/bin/env python3
"""Validate the earned-advancement and migration acceptance contract."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "currency",
    "upgrade_paths",
    "refund_policy",
    "save_migration",
    "native_test",
}
CURRENCY_KEYS = {"id", "xp_threshold", "award", "cap"}
PATH_KEYS = {"id", "kind", "cost", "cap", "prerequisite", "effect"}
REFUND_KEYS = {"id", "allowed", "scope"}
MIGRATION_KEYS = {
    "persisted_since",
    "predecessor",
    "current_version",
    "legacy_xp_rule",
    "fixtures",
}
NATIVE_KEYS = {
    "function",
    "command",
    "make_target",
    "earnings",
    "upgrade_paths",
    "purchases",
    "prerequisite_checks",
    "cap_checks",
    "refund_checks",
    "migrations",
    "roundtrips",
}
EXPECTED_CURRENCY = {
    "id": "advancement",
    "xp_threshold": 40,
    "award": 4,
    "cap": 99,
}
EXPECTED_PATHS = (
    {
        "id": "attributes",
        "kind": "attribute",
        "cost": "current-rank-plus-2",
        "cap": 8,
        "prerequisite": "rank-below-cap",
        "effect": "derived-stat-package",
    },
    {
        "id": "focused-skills",
        "kind": "skill",
        "cost": "next-rank",
        "cap": 8,
        "prerequisite": "linked-attribute-plus-1",
        "effect": "focused-score-plus-2",
    },
    {
        "id": "matrix-expertise",
        "kind": "skill-specialization",
        "cost": "matrix-skill-next-rank",
        "cap": 8,
        "prerequisite": "logic-plus-1",
        "effect": "matrix-score-plus-2",
    },
    {
        "id": "magic-expertise",
        "kind": "skill-specialization",
        "cost": "magic-skill-next-rank",
        "cap": 8,
        "prerequisite": "will-plus-1",
        "effect": "magic-rating-plus-2",
    },
)
EXPECTED_REFUND = {
    "id": "final-no-refunds",
    "allowed": False,
    "scope": "all-advancement-purchases",
}
EXPECTED_MIGRATION = {
    "persisted_since": 6,
    "predecessor": 5,
    "current_version": 17,
    "legacy_xp_rule": "complete-thresholds-convert-remainder-persists",
    "fixtures": [
        "tests/fixtures/save-v5.hex",
        "tests/fixtures/save-v6.hex",
    ],
}
EXPECTED_NATIVE = {
    "function": "game_advancement_selftest",
    "command": "--advancement-test",
    "make_target": "test-advancement",
    "earnings": 1,
    "upgrade_paths": 4,
    "purchases": 4,
    "prerequisite_checks": 3,
    "cap_checks": 2,
    "refund_checks": 1,
    "migrations": 2,
    "roundtrips": 1,
}


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    if set(value) != keys:
        fail(
            f"{label} fields differ: "
            f"missing={sorted(keys - set(value))} "
            f"extra={sorted(set(value) - keys)}"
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
    quote = ""
    escaped = False
    for index in range(start, len(source)):
        char = source[index]
        if quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = ""
        elif char in {'"', "'"}:
            quote = char
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def fixture_size(path: Path) -> int:
    text = path.read_text(encoding="ascii")
    digits = "".join(char for char in text if not char.isspace())
    if not digits or len(digits) % 2 != 0 or re.fullmatch(
        r"[0-9a-fA-F]+", digits
    ) is None:
        fail(f"migration fixture is not canonical hex: {path}")
    return len(digits) // 2


def require_tokens(body: str, tokens: tuple[str, ...], label: str) -> None:
    for token in tokens:
        if token not in body:
            fail(f"{label} evidence is missing: {token}")


def validate(
    policy: object,
    *,
    root: Path,
    header: str,
    game_source: str,
    render_source: str,
    main_source: str,
    makefile: str,
    readme: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "advancement policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-RUNNER-004":
        fail("requirement_id must be CR-RUNNER-004")

    currency = exact_object(
        checked["currency"], CURRENCY_KEYS, "currency"
    )
    if currency != EXPECTED_CURRENCY:
        fail("earned-advancement currency contract differs")

    paths = checked["upgrade_paths"]
    if not isinstance(paths, list) or len(paths) != len(EXPECTED_PATHS):
        fail("upgrade_paths must contain exactly four paths")
    for index, path in enumerate(paths):
        current = exact_object(path, PATH_KEYS, f"upgrade path {index}")
        if current != EXPECTED_PATHS[index]:
            fail(f"upgrade path {index} contract differs")
    if len({path["id"] for path in paths}) != len(paths):
        fail("upgrade path IDs must be unique")

    refund = exact_object(
        checked["refund_policy"], REFUND_KEYS, "refund_policy"
    )
    if refund != EXPECTED_REFUND:
        fail("final-purchase refund policy differs")

    migration = exact_object(
        checked["save_migration"], MIGRATION_KEYS, "save_migration"
    )
    if migration != EXPECTED_MIGRATION:
        fail("advancement save-migration contract differs")
    expected_sizes = (512, 768)
    for index, relative in enumerate(migration["fixtures"]):
        path = root / relative
        if not path.is_file() or fixture_size(path) != expected_sizes[index]:
            fail(
                f"migration fixture has the wrong size: "
                f"{relative} expected={expected_sizes[index]}"
            )

    native = exact_object(
        checked["native_test"], NATIVE_KEYS, "native_test"
    )
    if native != EXPECTED_NATIVE:
        fail("native advancement-test contract differs")

    if "typedef struct chum_advancement_report" not in header or \
            "game_advancement_refunds_allowed(void)" not in header or \
            "game_advancement_selftest(" not in header:
        fail("advancement report or policy API is missing")

    earn = function_body(game_source, "void advance_member(")
    require_tokens(
        earn,
        (
            "while (member->xp >= 40)",
            "member->xp -= 40",
            "member->advancement + 4",
            "CHUM_ADVANCEMENT_MAX",
        ),
        "earned advancement",
    )
    attribute_cost = function_body(
        game_source, "int game_attribute_upgrade_cost("
    )
    require_tokens(
        attribute_cost,
        ("CHUM_ATTRIBUTE_MAX", "attributes[(int)attribute] + 2"),
        "attribute cost",
    )
    skill_cost = function_body(
        game_source, "int game_skill_upgrade_cost("
    )
    require_tokens(
        skill_cost,
        (
            "CHUM_SKILL_MAX",
            "SKILL_ATTRIBUTES[(int)skill]",
            "current + 1",
        ),
        "skill cost",
    )
    refund_body = function_body(
        game_source, "bool game_advancement_refunds_allowed(void)"
    )
    if "return false;" not in refund_body:
        fail("runtime refund policy must reject refunds")

    migration_body = function_body(
        game_source,
        "static void normalize_migrated_member(chum_crew_member *member)\n",
    )
    require_tokens(
        migration_body,
        (
            "(member->xp / 40) * 4",
            "member->xp %= 40",
            "member->advancement + converted_advancement",
        ),
        "legacy advancement migration",
    )

    selftest = function_body(
        game_source, "bool game_advancement_selftest("
    )
    require_tokens(
        selftest,
        (
            "advance_member(",
            "game_buy_attribute(",
            "CHUM_SKILL_FIREARMS",
            "CHUM_SKILL_MATRIX",
            "CHUM_SKILL_MAGIC",
            "game_advancement_refunds_allowed()",
            "CHUM_ATTRIBUTE_MAX",
            "CHUM_SKILL_MAX",
            "GAME_V5_VERSION",
            "GAME_V6_VERSION",
            "game_save_encode(",
            "game_save_decode(",
            "memcmp(",
        ),
        "native advancement selftest",
    )
    for token in (
        "game_attribute_upgrade_cost(",
        "game_skill_upgrade_cost(",
        "game_character_upgrade_preview(",
        "LOCKED BY CAP OR PREREQUISITE",
        "format_character_preview_deltas(",
    ):
        if token not in render_source:
            fail(f"character-sheet transparency is missing: {token}")
    if re.search(
        r"Matrix and Magic ranks are the program and spell expertise\s+paths",
        readme,
    ) is None:
        fail("README does not explain specialization advancement")

    if "int advancement_test(void)" not in main_source or \
            'strcmp(argv[1], "--advancement-test")' not in main_source:
        fail("advancement command is missing")
    if re.search(
        r"^test-advancement:\s*\$\(BIN\)",
        makefile,
        flags=re.MULTILINE,
    ) is None or "./$(BIN) --advancement-test" not in makefile:
        fail("advancement Make target is missing")
    if "$(ADVANCEMENT_POLICY_CHECKER)" not in makefile:
        fail("advancement policy checker is not wired into Make")

    return {
        "upgrade_paths": len(paths),
        "prerequisite_checks": native["prerequisite_checks"],
        "cap_checks": native["cap_checks"],
        "refund_checks": native["refund_checks"],
        "migrations": native["migrations"],
        "roundtrips": native["roundtrips"],
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    args = parser.parse_args()
    root = args.project_root.resolve()
    policy_path = args.policy
    if not policy_path.is_absolute():
        policy_path = root / policy_path
    try:
        policy = json.loads(policy_path.read_text(encoding="utf-8"))
        report = validate(
            policy,
            root=root,
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            render_source=read_source(root, "src/render.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"FAIL advancement-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS advancement-policy "
        f"paths={report['upgrade_paths']} "
        f"prerequisites={report['prerequisite_checks']} "
        f"caps={report['cap_checks']} "
        f"refunds={report['refund_checks']} "
        f"migrations={report['migrations']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
