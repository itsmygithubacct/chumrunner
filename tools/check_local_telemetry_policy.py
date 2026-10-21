#!/usr/bin/env python3
"""Validate Chumrunner's deterministic, privacy-bounded telemetry export."""

from __future__ import annotations

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
import tarfile
import tempfile
from typing import Any, Iterator

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


POLICY_KEYS = {
    "schema_version",
    "requirement_id",
    "export",
    "fixed_seed",
    "sections",
    "privacy",
    "acceptance",
}
EXPORT_KEYS = {
    "command",
    "schema",
    "document",
    "format",
    "encoding",
    "atomic_suffix",
    "deterministic",
}
FIXED_SEED_KEYS = {
    "id",
    "run_first",
    "run_count",
    "economy_base",
    "economy_profiles",
    "economy_per_profile",
    "matrix_first",
    "matrix_count",
}
PRIVACY_KEYS = {
    "local_only",
    "network_access",
    "personal_data",
    "environment_data",
    "timestamps",
    "allowlisted_fields_only",
    "forbidden_source_calls",
    "forbidden_value_patterns",
}
ACCEPTANCE_KEYS = {
    "make_target",
    "schema_valid",
    "byte_replays",
    "expected_sha256",
    "archive_support_files",
}
REPORT_KEYS = {
    "schema",
    "schema_version",
    "game",
    "build_version",
    "seed_profile",
    "privacy",
    "run_generation",
    "economy",
    "combat",
    "matrix",
    "build",
    "failure",
}

EXPECTED_EXPORT = {
    "command": "--telemetry-report FILE",
    "schema": "packaging/local-telemetry-schema.json",
    "document": "docs/local-telemetry.md",
    "format": "canonical-json",
    "encoding": "utf-8",
    "atomic_suffix": ".tmp",
    "deterministic": True,
}
EXPECTED_FIXED_SEED = {
    "id": "fixed-v1",
    "run_first": 1,
    "run_count": 10000,
    "economy_base": "6a09e667",
    "economy_profiles": 3,
    "economy_per_profile": 2048,
    "matrix_first": 1,
    "matrix_count": 10000,
}
EXPECTED_SECTIONS = {
    "run_generation": [
        "generated",
        "families",
        "transitions",
        "reward_min",
        "reward_max",
        "fingerprint",
    ],
    "economy": [
        "simulations",
        "constrained_campaigns",
        "credits_min",
        "credits_max",
        "income_routes",
        "expense_families",
        "payroll_settlements",
        "payroll_paid_runners",
        "payroll_lapses",
        "upgrade_sinks",
        "anti_profit_cycles",
        "bankruptcy_recoveries",
        "fingerprint",
    ],
    "combat": [
        "categories",
        "scenarios",
        "comparisons",
        "optimal_winners",
        "positioning_checks",
        "resource_checks",
        "collateral_checks",
        "capture_checks",
        "ordinary_armor_checks",
    ],
    "matrix": [
        "decks",
        "programs",
        "program_roles",
        "ice_families",
        "objectives",
        "authored_systems",
        "generated_systems",
    ],
    "build": [
        "missions",
        "areas",
        "battlefields",
        "equipment_records",
        "spells",
        "enemy_archetypes",
        "matrix_systems",
        "save_version",
        "save_bytes",
        "campaign_ticks",
        "campaign_fingerprint",
    ],
    "failure": [
        "cases",
        "combat_losses",
        "run_failures",
        "travel_exhaustion",
        "zero_credit_routes",
        "roundtrips",
    ],
}
EXPECTED_PRIVACY = {
    "local_only": True,
    "network_access": False,
    "personal_data": False,
    "environment_data": False,
    "timestamps": False,
    "allowlisted_fields_only": True,
    "forbidden_source_calls": [
        "getenv(",
        "gethostname(",
        "getpwuid(",
        "uname(",
        "time(",
        "clock_gettime(",
        "socket(",
        "connect(",
        "send(",
        "recv(",
    ],
    "forbidden_value_patterns": [
        r"[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+",
        r"/home/[A-Za-z0-9._-]+",
        r"https?://",
        r"\b(?:[0-9]{1,3}\.){3}[0-9]{1,3}\b",
        r"\b[0-9A-Fa-f]{2}(?::[0-9A-Fa-f]{2}){5}\b",
    ],
}
EXPECTED_REPORT_SHA256 = (
    "7de5fc06d106a3e170f0055800389382d50fae9cd2e971aa36d437a9980f0d7d"
)
EXPECTED_ACCEPTANCE = {
    "make_target": "test-local-telemetry",
    "schema_valid": True,
    "byte_replays": 2,
    "expected_sha256": EXPECTED_REPORT_SHA256,
    "archive_support_files": 3,
}
EXPECTED_REPORT = {
    "schema": "chumrunner.local-telemetry",
    "schema_version": 1,
    "game": "chumrunner",
    "build_version": "0.65.0",
    "seed_profile": EXPECTED_FIXED_SEED,
    "privacy": {
        "local_only": True,
        "network_access": False,
        "personal_data": False,
        "environment_data": False,
        "timestamps": False,
    },
    "run_generation": {
        "generated": 10000,
        "families": 7,
        "transitions": 50000,
        "reward_min": 189,
        "reward_max": 444,
        "fingerprint": "1098c00a",
    },
    "economy": {
        "simulations": 6144,
        "constrained_campaigns": 3194,
        "credits_min": 0,
        "credits_max": 2033,
        "income_routes": 2,
        "expense_families": 11,
        "payroll_settlements": 3,
        "payroll_paid_runners": 3,
        "payroll_lapses": 2,
        "upgrade_sinks": 5,
        "anti_profit_cycles": 768,
        "bankruptcy_recoveries": 8340,
        "fingerprint": "0c9af8d4",
    },
    "combat": {
        "categories": 4,
        "scenarios": 4,
        "comparisons": 12,
        "optimal_winners": 4,
        "positioning_checks": 4,
        "resource_checks": 4,
        "collateral_checks": 2,
        "capture_checks": 4,
        "ordinary_armor_checks": 4,
    },
    "matrix": {
        "decks": 3,
        "programs": 12,
        "program_roles": 5,
        "ice_families": 5,
        "objectives": 8,
        "authored_systems": 13,
        "generated_systems": 10000,
    },
    "build": {
        "missions": 12,
        "areas": 30,
        "battlefields": 12,
        "equipment_records": 51,
        "spells": 18,
        "enemy_archetypes": 36,
        "matrix_systems": 13,
        "save_version": 17,
        "save_bytes": 4096,
        "campaign_ticks": 50000,
        "campaign_fingerprint": "eab42569",
    },
    "failure": {
        "cases": 10,
        "combat_losses": 6,
        "run_failures": 3,
        "travel_exhaustion": 1,
        "zero_credit_routes": 7,
        "roundtrips": 16,
    },
}
SUPPORT_PATHS = (
    "docs/local-telemetry.md",
    "packaging/local-telemetry-policy.json",
    "packaging/local-telemetry-schema.json",
)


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


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def profile_requirement(profile: object, identifier: str) -> dict[str, Any]:
    if not isinstance(profile, dict):
        fail("parity profile must be an object")
    requirements = profile.get("requirements")
    if not isinstance(requirements, list):
        fail("parity profile requirements must be a list")
    matches = [
        item
        for item in requirements
        if isinstance(item, dict) and item.get("id") == identifier
    ]
    if len(matches) != 1:
        fail(f"parity profile must contain one {identifier} record")
    return matches[0]


def schema_validate(instance: object, schema: object, label: str = "$") -> None:
    if not isinstance(schema, dict):
        fail(f"{label} schema must be an object")
    if "const" in schema and instance != schema["const"]:
        fail(f"{label} differs from schema constant")
    kind = schema.get("type")
    if kind == "object":
        if not isinstance(instance, dict):
            fail(f"{label} must be an object")
        properties = schema.get("properties")
        required = schema.get("required")
        if not isinstance(properties, dict) or not isinstance(required, list):
            fail(f"{label} object schema is incomplete")
        missing = set(required) - set(instance)
        if missing:
            fail(f"{label} is missing required fields: {sorted(missing)}")
        extra = set(instance) - set(properties)
        if schema.get("additionalProperties") is False and extra:
            fail(f"{label} has unknown fields: {sorted(extra)}")
        for key, value in instance.items():
            child = properties.get(key)
            if child is not None:
                schema_validate(value, child, f"{label}.{key}")
    elif kind == "integer":
        if isinstance(instance, bool) or not isinstance(instance, int):
            fail(f"{label} must be an integer")
        minimum = schema.get("minimum")
        if isinstance(minimum, int) and instance < minimum:
            fail(f"{label} is below its schema minimum")
    elif kind == "string":
        if not isinstance(instance, str):
            fail(f"{label} must be a string")
        pattern = schema.get("pattern")
        if isinstance(pattern, str) and re.fullmatch(pattern, instance) is None:
            fail(f"{label} does not match its schema pattern")
    elif kind == "boolean" and not isinstance(instance, bool):
        fail(f"{label} must be a boolean")
    elif kind not in (None, "object", "integer", "string", "boolean"):
        fail(f"{label} uses unsupported schema type: {kind}")


def validate_schema_contract(schema: object) -> None:
    root = exact_object(
        schema,
        {
            "$schema",
            "$id",
            "title",
            "type",
            "additionalProperties",
            "required",
            "properties",
        },
        "local telemetry schema",
    )
    if (
        root["$schema"] != "https://json-schema.org/draft/2020-12/schema"
        or root["$id"] != "urn:chumrunner:local-telemetry:1"
        or root["title"] != "Chumrunner local telemetry report"
        or root["type"] != "object"
    ):
        fail("local telemetry schema identity differs")
    properties = root["properties"]
    if not isinstance(properties, dict) or set(properties) != REPORT_KEYS:
        fail("local telemetry schema root properties differ")
    if root["additionalProperties"] is not False:
        fail("local telemetry schema must reject unknown root fields")
    if root["required"] != list(properties):
        fail("local telemetry schema must require every root field")

    def require_closed_objects(node: object, label: str) -> None:
        if not isinstance(node, dict):
            fail(f"{label} schema node must be an object")
        if node.get("type") == "object":
            child_properties = node.get("properties")
            if not isinstance(child_properties, dict):
                fail(f"{label} object properties are missing")
            if node.get("additionalProperties") is not False:
                fail(f"{label} must reject unknown fields")
            if node.get("required") != list(child_properties):
                fail(f"{label} must require every declared field")
            for key, child in child_properties.items():
                require_closed_objects(child, f"{label}.{key}")

    require_closed_objects(root, "$")
    if (
        properties["schema"].get("const") !=
            "chumrunner.local-telemetry"
        or properties["schema_version"].get("const") != 1
        or properties["game"].get("const") != "chumrunner"
        or properties["build_version"].get("const") != "0.65.0"
    ):
        fail("local telemetry schema constants differ")
    for section, fields in EXPECTED_SECTIONS.items():
        section_schema = properties.get(section)
        if (
            not isinstance(section_schema, dict)
            or not isinstance(section_schema.get("properties"), dict)
            or list(section_schema["properties"]) != fields
        ):
            fail(f"{section} schema fields differ")
    schema_validate(EXPECTED_REPORT, root)
    extra = copy.deepcopy(EXPECTED_REPORT)
    extra["failure"]["unexpected"] = 1
    try:
        schema_validate(extra, root)
    except ValueError:
        pass
    else:
        fail("local telemetry schema accepted an unknown field")


def iter_strings(value: object) -> Iterator[str]:
    if isinstance(value, str):
        yield value
    elif isinstance(value, dict):
        for child in value.values():
            yield from iter_strings(child)
    elif isinstance(value, list):
        for child in value:
            yield from iter_strings(child)


def scan_report_privacy(report: object, privacy: dict[str, Any]) -> None:
    patterns = privacy.get("forbidden_value_patterns")
    if not isinstance(patterns, list) or not all(
        isinstance(pattern, str) for pattern in patterns
    ):
        fail("privacy value patterns are invalid")
    for value in iter_strings(report):
        for pattern in patterns:
            if re.search(pattern, value, flags=re.IGNORECASE):
                fail("telemetry report contains a prohibited value shape")


def canonical_report_bytes(report: object) -> bytes:
    return (
        json.dumps(report, indent=2, ensure_ascii=True) + "\n"
    ).encode("utf-8")


def verify_report_bytes(
    data: bytes, schema: object, policy: dict[str, Any]
) -> dict[str, Any]:
    try:
        source = data.decode("utf-8")
    except UnicodeDecodeError as error:
        raise ValueError("telemetry report is not UTF-8") from error
    if source.startswith("\ufeff"):
        fail("telemetry report has a byte-order mark")
    try:
        report = json.loads(source)
    except json.JSONDecodeError as error:
        raise ValueError(f"telemetry report is invalid JSON: {error}") from error
    scan_report_privacy(report, policy["privacy"])
    schema_validate(report, schema)
    if report != EXPECTED_REPORT:
        fail("telemetry statistics differ from the locked report")
    if data != canonical_report_bytes(report):
        fail("telemetry report is not canonical JSON")
    digest = hashlib.sha256(data).hexdigest()
    if digest != policy["acceptance"]["expected_sha256"]:
        fail("telemetry report checksum differs")
    return report


def validate(
    policy: object,
    *,
    schema: object,
    telemetry_header: str,
    telemetry_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    document: str,
    profile: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, POLICY_KEYS, "local telemetry policy")
    if root["schema_version"] != 1:
        fail("unsupported local telemetry policy schema")
    if root["requirement_id"] != "CR-PROD-008":
        fail("local telemetry requirement ID differs")
    exact_object(root["export"], EXPORT_KEYS, "telemetry export")
    if root["export"] != EXPECTED_EXPORT:
        fail("telemetry export contract differs")
    exact_object(root["fixed_seed"], FIXED_SEED_KEYS, "fixed seed")
    if root["fixed_seed"] != EXPECTED_FIXED_SEED:
        fail("telemetry fixed-seed contract differs")
    if root["sections"] != EXPECTED_SECTIONS:
        fail("telemetry section contract differs")
    exact_object(root["privacy"], PRIVACY_KEYS, "telemetry privacy")
    if root["privacy"] != EXPECTED_PRIVACY:
        fail("telemetry privacy contract differs")
    exact_object(root["acceptance"], ACCEPTANCE_KEYS, "telemetry acceptance")
    if root["acceptance"] != EXPECTED_ACCEPTANCE:
        fail("telemetry acceptance contract differs")
    validate_schema_contract(schema)

    require_tokens(
        telemetry_header,
        (
            "#define GAME_TELEMETRY_SCHEMA_VERSION 1",
            '#define GAME_TELEMETRY_BUILD_VERSION "0.65.0"',
            "game_telemetry_export(",
        ),
        "telemetry API",
    )
    require_tokens(
        telemetry_source,
        (
            "game_contract_selftest(",
            "game_economy_selftest(",
            "game_combat_choice_selftest(",
            "game_matrix_selftest(",
            "game_campaign_selftest(",
            "game_failure_selftest(",
            'fopen(temporary, "wb")',
            "fflush(stream)",
            "rename(temporary, path)",
            '".tmp"',
            '\\"local_only\\": true',
            '\\"network_access\\": false',
            '\\"personal_data\\": false',
            '\\"environment_data\\": false',
            '\\"timestamps\\": false',
        ),
        "telemetry runtime",
    )
    for call in root["privacy"]["forbidden_source_calls"]:
        if call in telemetry_source:
            fail(f"telemetry runtime uses prohibited source call: {call}")
    require_tokens(
        main_source,
        (
            '#include "telemetry.h"',
            "int telemetry_report(const char *path)",
            "game_telemetry_export(path, error, sizeof error)",
            'strcmp(argv[1], "--telemetry-report")',
            "PASS telemetry schema=%d sections=6",
            "0.65.0",
        ),
        "telemetry CLI",
    )
    branch = main_source.find(
        'if (argc == 3 && strcmp(argv[1], "--telemetry-report") == 0)'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("telemetry export must run before interactive environment setup")
    require_tokens(
        makefile,
        (
            "src/telemetry.c",
            "LOCAL_TELEMETRY_POLICY :=",
            "LOCAL_TELEMETRY_SCHEMA :=",
            "LOCAL_TELEMETRY_CHECKER :=",
            "test-local-telemetry:",
            "local-telemetry-policy:",
            "./$(BIN) --telemetry-report build/local-telemetry.json",
            "--binary ./$(BIN)",
            "chumrunner-0.65.0.tar.gz",
        ),
        "telemetry build wiring",
    )
    require_tokens(
        readme,
        (
            "`./chumrunner --telemetry-report FILE`",
            "`packaging/local-telemetry-schema.json`",
            "`packaging/local-telemetry-policy.json`",
            "`docs/local-telemetry.md`",
            "`make test-local-telemetry`",
        ),
        "telemetry documentation",
    )
    require_tokens(
        document,
        (
            "# Local Telemetry Export",
            "--telemetry-report build/local-telemetry.json",
            "open a network connection",
            "There are no timestamps",
            "six statistical sections",
            "make test-local-telemetry",
            "make local-telemetry-policy",
        ),
        "local telemetry guide",
    )

    requirement = profile_requirement(profile, "CR-PROD-008")
    if requirement.get("status") != "DONE":
        fail("CR-PROD-008 is not sealed DONE in the parity profile")
    evidence = requirement.get("evidence")
    required_evidence = {
        "src/telemetry.h",
        "src/telemetry.c",
        "src/main.c",
        "docs/local-telemetry.md",
        "packaging/local-telemetry-schema.json",
        "packaging/local-telemetry-policy.json",
        "tools/check_local_telemetry_policy.py",
        "tests/test_local_telemetry_policy.py",
        "tools/package_release.py",
        "Makefile",
    }
    if not isinstance(evidence, list) or not required_evidence.issubset(
        set(evidence)
    ):
        fail("CR-PROD-008 parity evidence is incomplete")

    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits telemetry support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "telemetry release package",
    )
    return {
        "sections": len(EXPECTED_SECTIONS),
        "fields": sum(len(fields) for fields in EXPECTED_SECTIONS.values()),
        "seeded_runs": (
            EXPECTED_FIXED_SEED["run_count"]
            + EXPECTED_FIXED_SEED["economy_profiles"]
            * EXPECTED_FIXED_SEED["economy_per_profile"]
            + EXPECTED_FIXED_SEED["matrix_count"]
        ),
        "privacy_rules": 5,
        "replays": EXPECTED_ACCEPTANCE["byte_replays"],
        "archive_support": len(SUPPORT_PATHS),
    }


def run_export(
    binary: Path, output: Path, environment_label: str
) -> bytes:
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"telemetry-{environment_label}",
            "LOGNAME": f"telemetry-{environment_label}",
            "HOSTNAME": f"telemetry-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": str(
                output.parent / f"assets-{environment_label}"
            ),
        }
    )
    completed = subprocess.run(
        [str(binary), "--telemetry-report", str(output)],
        check=False,
        capture_output=True,
        text=True,
        env=environment,
    )
    if completed.returncode != 0:
        fail(
            "telemetry binary export failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("telemetry binary wrote unexpected stderr")
    if completed.stdout != (
        "PASS telemetry schema=1 sections=6 seed-profile=fixed-v1 "
        "local-only=yes\n"
    ):
        fail("telemetry binary success output differs")
    if not output.is_file():
        fail("telemetry binary did not create its report")
    if output.with_name(output.name + ".tmp").exists():
        fail("telemetry binary left a temporary report")
    return output.read_bytes()


def verify_binary_replays(
    binary: Path, schema: object, policy: dict[str, Any]
) -> bytes:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"telemetry binary does not exist: {binary}")
    with tempfile.TemporaryDirectory(prefix="chumrunner-telemetry-") as name:
        directory = Path(name)
        first = run_export(executable, directory / "first.json", "alpha")
        second = run_export(executable, directory / "second.json", "beta")
        verify_report_bytes(first, schema, policy)
        verify_report_bytes(second, schema, policy)
        if first != second:
            fail("fixed-seed telemetry replays are not byte-identical")
        return first


def verify_archive(
    archive_path: Path, root: Path, binary: Path | None
) -> int:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        files = [member for member in archive.getmembers() if member.isfile()]
        prefixes = {
            PurePosixPath(member.name).parts[0]
            for member in files
            if PurePosixPath(member.name).parts
        }
        if len(prefixes) != 1:
            fail("release archive does not have one telemetry support prefix")
        prefix = next(iter(prefixes))
        members = {member.name: member for member in files}
        for relative in SUPPORT_PATHS:
            name = (PurePosixPath(prefix) / relative).as_posix()
            member = members.get(name)
            if member is None:
                fail(f"release archive omits telemetry support: {relative}")
            stream = archive.extractfile(member)
            if stream is None or stream.read() != (root / relative).read_bytes():
                fail(f"release telemetry support differs: {relative}")
        packaged_binary_name = (
            PurePosixPath(prefix) / "chumrunner"
        ).as_posix()
        packaged_binary = members.get(packaged_binary_name)
        if packaged_binary is None or packaged_binary.mode & 0o111 == 0:
            fail("release archive omits an executable telemetry binary")
        if binary is not None:
            stream = archive.extractfile(packaged_binary)
            if stream is None or stream.read() != binary.resolve().read_bytes():
                fail("release telemetry binary differs from the gated binary")
        if any(
            PurePosixPath(member.name).name == "local-telemetry.json"
            for member in files
        ):
            fail("release archive must not ship a generated telemetry report")
    return len(SUPPORT_PATHS)


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        raise ValueError(f"cannot read {label}: {error}") from error


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--report", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        policy = load_json(args.policy, "local telemetry policy")
        schema = load_json(
            root / "packaging/local-telemetry-schema.json",
            "local telemetry schema",
        )
        counts = validate(
            policy,
            schema=schema,
            telemetry_header=(root / "src/telemetry.h").read_text(
                encoding="utf-8"
            ),
            telemetry_source=(root / "src/telemetry.c").read_text(
                encoding="utf-8"
            ),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            document=(root / "docs/local-telemetry.md").read_text(
                encoding="utf-8"
            ),
            profile=load_json(
                root / "packaging/full-parity-profile.json",
                "parity profile",
            ),
            provenance=load_json(
                root / "packaging/release-provenance.json",
                "release provenance",
            ),
            package_source=(root / "tools/package_release.py").read_text(
                encoding="utf-8"
            ),
        )
        replay_bytes = None
        if args.binary is not None:
            replay_bytes = verify_binary_replays(args.binary, schema, policy)
        if args.report is not None:
            report_bytes = args.report.read_bytes()
            verify_report_bytes(report_bytes, schema, policy)
            if replay_bytes is not None and report_bytes != replay_bytes:
                fail("provided telemetry report differs from fresh replays")
        archive_support = 0
        if args.archive is not None:
            archive_support = verify_archive(args.archive, root, args.binary)
    except (OSError, ValueError, tarfile.TarError) as error:
        print(f"FAIL local-telemetry: {error}", file=sys.stderr)
        return 1
    suffix = (
        f" archive={archive_support}" if args.archive is not None else ""
    )
    print(
        "PASS local-telemetry "
        f"sections={counts['sections']} fields={counts['fields']} "
        f"seeded={counts['seeded_runs']} "
        f"privacy={counts['privacy_rules']} "
        f"replays={counts['replays']} support={counts['archive_support']}"
        f"{suffix}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
