#!/usr/bin/env python3
"""Enforce Chumrunner's stable content-ID and save-migration policy."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


EXPECTED_GROUPS = (
    "areas",
    "missions",
    "site_kits",
    "dialogues",
    "interludes",
    "items",
    "ammunition",
    "equipment",
    "spells",
    "cyberdecks",
    "programs",
    "matrix_files",
    "matrix_ice",
    "matrix_objectives",
    "matrix_systems",
    "vendors",
    "runner_ai_profiles",
    "recruitable_runners",
    "starter_archetypes",
    "enemies",
    "factions",
    "contacts",
    "clues",
    "run_families",
    "run_templates",
    "key_items",
    "cinematics",
)
EXPECTED_POLICY_FINGERPRINT = (
    "da19409dc885dd2f145e030da4614811befe8e12c8a1d32bac776aabe9788ac7"
)
CONTENT_ID = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*\Z")


def fail(message: str) -> None:
    raise ValueError(message)


def uint_define(source: str, name: str) -> int:
    match = re.search(
        rf"(?m)^#define[ \t]+{re.escape(name)}[ \t]+"
        r"UINT32_C\((0x[0-9a-fA-F]+|[0-9]+)\)[ \t]*$",
        source,
    )
    if match is None:
        fail(f"missing integer definition: {name}")
    return int(match.group(1), 0)


def size_define(source: str, name: str) -> int:
    match = re.search(
        rf"(?m)^#define[ \t]+{re.escape(name)}[ \t]+([0-9]+)u[ \t]*$",
        source,
    )
    if match is None:
        fail(f"missing size definition: {name}")
    return int(match.group(1))


def require_int(mapping: dict[str, object], key: str) -> int:
    value = mapping.get(key)
    if type(value) is not int:
        fail(f"{key} must be an integer")
    return value


def validate(
    policy: object,
    campaign: object,
    cinematics: object,
    game_source: str,
    header_source: str,
    fixture_dir: Path,
) -> dict[str, object]:
    if not isinstance(policy, dict) or type(policy.get("schema_version")) is not int:
        fail("policy schema_version must be an integer")
    if policy["schema_version"] != 1:
        fail("policy schema_version must be 1")
    if policy.get("policy_id") != "chumrunner-compatibility-v1":
        fail("policy_id is invalid")
    if not isinstance(policy.get("content_id_policy"), str):
        fail("content_id_policy must be text")
    content_schema = require_int(policy, "content_schema_version")
    frozen = policy.get("content_ids")
    if not isinstance(frozen, dict) or set(frozen) != set(EXPECTED_GROUPS):
        fail("content_ids must contain the exact stable groups")
    if not isinstance(campaign, dict) or campaign.get("schema_version") != content_schema:
        fail("campaign schema version drifted from policy")
    if not isinstance(cinematics, dict) or cinematics.get("schema_version") != 1:
        fail("cinematic schema version is invalid")

    actual: dict[str, list[str]] = {}
    for group in EXPECTED_GROUPS:
        records = (
            cinematics.get("scenes")
            if group == "cinematics"
            else campaign.get(group)
        )
        if not isinstance(records, list) or not all(
                isinstance(record, dict) and isinstance(record.get("id"), str)
                for record in records):
            fail(f"{group} cannot supply stable IDs")
        actual[group] = [record["id"] for record in records]
        expected = frozen.get(group)
        if not isinstance(expected, list) or not all(
                isinstance(identifier, str) and
                CONTENT_ID.fullmatch(identifier) is not None
                for identifier in expected):
            fail(f"{group} policy IDs are invalid")
        if expected != actual[group]:
            fail(f"{group} content IDs drifted from compatibility policy")
        if len(actual[group]) != len(set(actual[group])):
            fail(f"{group} stable IDs contain duplicates")

    all_ids = [identifier for group in EXPECTED_GROUPS for identifier in actual[group]]
    campaign_ids = [
        identifier
        for group in EXPECTED_GROUPS
        if group != "cinematics"
        for identifier in actual[group]
    ]
    if len(campaign_ids) != len(set(campaign_ids)):
        fail("stable campaign content IDs are not globally unique")

    save = policy.get("save_policy")
    if not isinstance(save, dict):
        fail("save_policy must be an object")
    current = require_int(save, "current_version")
    payload_bytes = require_int(save, "payload_bytes")
    supported = save.get("supported_versions")
    fixtures = save.get("fixture_versions")
    wire_bytes = save.get("wire_bytes")
    state_bytes = save.get("state_bytes")
    rules = save.get("rules")
    if supported != list(range(1, current + 1)):
        fail("supported save versions must be consecutive")
    if fixtures != supported[:-1]:
        fail("every prior save version requires a fixture")
    if not isinstance(wire_bytes, dict) or set(wire_bytes) != {
            str(version) for version in supported}:
        fail("wire_bytes must cover every supported save version")
    if not isinstance(state_bytes, dict) or set(state_bytes) != {
            str(version) for version in supported if version >= 3}:
        fail("state_bytes must cover production save versions")
    if not isinstance(rules, list) or len(rules) < 4 or not all(
            isinstance(rule, str) and rule for rule in rules):
        fail("save migration rules are incomplete")

    if uint_define(game_source, "GAME_SAVE_VERSION") != current:
        fail("current save version drifted from compatibility policy")
    if size_define(header_source, "GAME_SAVE_BYTES") != payload_bytes:
        fail("current save payload size drifted from compatibility policy")
    if wire_bytes[str(current)] != payload_bytes:
        fail("current wire size must equal payload_bytes")
    if size_define(game_source, "GAME_LEGACY_BYTES") != wire_bytes["1"]:
        fail("version-1 wire size drifted from compatibility policy")
    if size_define(game_source, "GAME_V2_BYTES") != wire_bytes["2"]:
        fail("version-2 wire size drifted from compatibility policy")
    for version in supported:
        if version >= 3:
            actual_state_bytes = size_define(
                game_source, f"GAME_V{version}_STATE_BYTES"
            )
            if actual_state_bytes != state_bytes[str(version)]:
                fail(f"version-{version} state size drifted from policy")
        if f"migrate_v{version}" not in game_source:
            fail(f"version-{version} migration dispatcher is missing")

    for version in fixtures:
        fixture = fixture_dir / f"save-v{version}.hex"
        try:
            payload = bytes.fromhex(fixture.read_text(encoding="ascii"))
        except (OSError, UnicodeError, ValueError) as error:
            raise ValueError(
                f"version-{version} fixture is missing or invalid"
            ) from error
        if len(payload) != wire_bytes[str(version)]:
            fail(f"version-{version} fixture size drifted from policy")
        if len(payload) < 8 or int.from_bytes(payload[4:8], "little") != version:
            fail(f"version-{version} fixture header is invalid")

    identity = {
        "content_schema_version": content_schema,
        "content_ids": frozen,
        "save_policy": {
            key: save[key]
            for key in (
                "current_version",
                "payload_bytes",
                "supported_versions",
                "fixture_versions",
                "wire_bytes",
                "state_bytes",
            )
        },
    }
    fingerprint = hashlib.sha256(
        json.dumps(
            identity, sort_keys=True, separators=(",", ":")
        ).encode("ascii")
    ).hexdigest()
    if fingerprint != EXPECTED_POLICY_FINGERPRINT:
        fail("compatibility identity does not match the locked policy")
    return {
        "policy_id": policy["policy_id"],
        "groups": len(EXPECTED_GROUPS),
        "content_ids": len(all_ids),
        "save_versions": supported,
        "payload_bytes": payload_bytes,
        "fingerprint": fingerprint,
    }


def load_json(path: Path) -> object:
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--source-root", type=Path)
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    root = (
        args.source_root.resolve()
        if args.source_root is not None
        else args.policy.resolve().parent.parent
    )
    try:
        report = validate(
            load_json(args.policy),
            load_json(root / "content/campaign.json"),
            load_json(root / "assets/graphics/cinematics/index.json"),
            read_source(root, "src/game.c"),
            (root / "src/game.h").read_text(encoding="utf-8"),
            root / "tests/fixtures",
        )
    except (OSError, UnicodeError, json.JSONDecodeError, ValueError) as error:
        print(f"compatibility policy error: {error}", file=sys.stderr)
        return 1
    if args.json:
        print(json.dumps(report, sort_keys=True))
    else:
        versions = report["save_versions"]
        print(
            "PASS compatibility-policy "
            f"groups={report['groups']} ids={report['content_ids']} "
            f"saves={versions[0]}-{versions[-1]} "
            f"bytes={report['payload_bytes']} "
            f"fingerprint={report['fingerprint']}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
