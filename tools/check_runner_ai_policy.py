#!/usr/bin/env python3
"""Validate data-driven authored and generated runner AI."""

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
    "profile_fields",
    "profiles",
    "sources",
    "decision_order",
    "fixture",
    "save_contract",
    "native_test",
}
PROFILE_KEYS = {
    "id",
    "specialty",
    "posture",
    "risk_tolerance",
    "preferred_range",
    "retreat_rule",
    "retreat_hp_percent",
}
BINDING_KEYS = {"runner", "profile"}
FIXTURE_KEYS = {
    "specialty",
    "authored_runner",
    "generated_seed",
    "expected_action",
}
EXPECTED_FIELDS = [
    "posture",
    "risk_tolerance",
    "preferred_range",
    "retreat_rule",
    "retreat_hp_percent",
]
EXPECTED_PROFILES = [
    {
        "id": "vanguard-runner-ai",
        "specialty": "VANGUARD",
        "posture": "hold",
        "risk_tolerance": 100,
        "preferred_range": 2,
        "retreat_rule": "health",
        "retreat_hp_percent": 20,
    },
    {
        "id": "operator-runner-ai",
        "specialty": "OPERATOR",
        "posture": "follow",
        "risk_tolerance": 99,
        "preferred_range": 4,
        "retreat_rule": "pressure",
        "retreat_hp_percent": 35,
    },
    {
        "id": "support-runner-ai",
        "specialty": "SUPPORT",
        "posture": "follow",
        "risk_tolerance": 90,
        "preferred_range": 6,
        "retreat_rule": "isolation",
        "retreat_hp_percent": 50,
    },
]
EXPECTED_BINDINGS = [
    {"runner": "rook-runner", "profile": "vanguard-runner-ai"},
    {"runner": "cipher-runner", "profile": "operator-runner-ai"},
    {"runner": "patch-runner", "profile": "support-runner-ai"},
    {"runner": "moth-runner", "profile": "support-runner-ai"},
    {"runner": "latch-runner", "profile": "operator-runner-ai"},
    {"runner": "tern-runner", "profile": "support-runner-ai"},
    {"runner": "kilo-runner", "profile": "vanguard-runner-ai"},
    {"runner": "canto-runner", "profile": "operator-runner-ai"},
    {"runner": "oriel-runner", "profile": "support-runner-ai"},
    {"runner": "knell-runner", "profile": "vanguard-runner-ai"},
]
EXPECTED_FIXTURE = [
    {
        "specialty": "VANGUARD",
        "authored_runner": "rook-runner",
        "generated_seed": 0,
        "expected_action": "overwatch",
    },
    {
        "specialty": "OPERATOR",
        "authored_runner": "cipher-runner",
        "generated_seed": 1,
        "expected_action": "regroup",
    },
    {
        "specialty": "SUPPORT",
        "authored_runner": "patch-runner",
        "generated_seed": 2,
        "expected_action": "withdraw",
    },
]
EXPECTED_DECISION_ORDER = [
    "retreat-rule",
    "risk-tolerance",
    "posture",
    "preferred-range",
    "legal-fire",
]
EXPECTED_SAVE = {
    "version": 17,
    "bytes": 4096,
    "profile_storage": "content-derived",
    "posture_storage": "existing-crew-posture",
    "new_wire_fields": 0,
    "roundtrips": 1,
}
EXPECTED_NATIVE = {
    "function": "game_runner_ai_selftest",
    "command": "--runner-ai-test",
    "make_target": "test-runner-ai",
    "profiles": 3,
    "authored_runners": 10,
    "generated_runners": 3,
    "distinct_behaviors": 3,
    "risk_checks": 3,
    "retreat_checks": 3,
    "deterministic_replays": 6,
    "roundtrips": 1,
}
EXPECTED_OUTPUT = (
    "PASS runner-ai profiles=3 authored=10 generated=3 behaviors=3 "
    "risk=3 retreats=3 deterministic=6 roundtrips=1\n"
)
SUPPORT_PATHS = (
    "docs/runner-ai.md",
    "packaging/runner-ai-policy.json",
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
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def validate(
    policy: object,
    campaign: object,
    *,
    compiler_source: str,
    header: str,
    content_source: str,
    game_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
    ci_source: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "runner AI policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-RUNNER-011":
        fail("requirement_id differs")
    if checked["profile_fields"] != EXPECTED_FIELDS:
        fail("profile field inventory differs")
    profiles = exact_records(
        checked["profiles"],
        EXPECTED_PROFILES,
        PROFILE_KEYS,
        "runner AI profiles",
    )
    if checked["decision_order"] != EXPECTED_DECISION_ORDER:
        fail("runner AI decision order differs")
    fixture = exact_records(
        checked["fixture"],
        EXPECTED_FIXTURE,
        FIXTURE_KEYS,
        "runner AI fixture",
    )
    save = exact_object(
        checked["save_contract"], set(EXPECTED_SAVE), "save contract"
    )
    if save != EXPECTED_SAVE:
        fail("runner AI save contract differs")
    native = exact_object(
        checked["native_test"], set(EXPECTED_NATIVE), "native test"
    )
    if native != EXPECTED_NATIVE:
        fail("runner AI native-test contract differs")

    sources = exact_object(
        checked["sources"], {"authored", "generated"}, "runner AI sources"
    )
    authored = exact_object(
        sources["authored"],
        {"record_group", "kind", "bindings"},
        "authored runner source",
    )
    if (
        authored["record_group"] != "contacts"
        or authored["kind"] != "runner"
    ):
        fail("authored runner source differs")
    bindings = exact_records(
        authored["bindings"],
        EXPECTED_BINDINGS,
        BINDING_KEYS,
        "authored runner bindings",
    )
    generated = exact_object(
        sources["generated"],
        {"selector", "seeds", "profiles"},
        "generated runner source",
    )
    if generated != {
        "selector": "seed-modulo-profile-count",
        "seeds": [0, 1, 2],
        "profiles": [profile["id"] for profile in EXPECTED_PROFILES],
    }:
        fail("generated runner source differs")

    if not isinstance(campaign, dict):
        fail("campaign must be an object")
    if campaign.get("runner_ai_profiles") != profiles:
        fail("campaign runner AI profiles differ from policy")
    contacts = campaign.get("contacts")
    if not isinstance(contacts, list):
        fail("campaign contacts must be a list")
    actual_bindings = [
        {"runner": contact.get("id"), "profile": contact.get("ai_profile")}
        for contact in contacts
        if isinstance(contact, dict) and contact.get("kind") == "runner"
    ]
    if actual_bindings != bindings:
        fail("campaign authored runner bindings differ")
    if any(
        contact.get("ai_profile") is not None
        for contact in contacts
        if isinstance(contact, dict) and contact.get("kind") != "runner"
    ):
        fail("non-runner contact has an AI profile")
    archetypes = campaign.get("starter_archetypes")
    if (
        not isinstance(archetypes, list)
        or [record.get("ai_profile") for record in archetypes]
        != [profile["id"] for profile in profiles]
    ):
        fail("starter archetype runner AI bindings differ")

    require_tokens(
        compiler_source,
        (
            '"runner_ai_profiles"',
            '"risk_tolerance"',
            '"preferred_range"',
            '"retreat_rule"',
            '"retreat_hp_percent"',
            "runner_ai_profile_index",
            "CHUM_GENERATED_RUNNER_AI_PROFILES",
        ),
        "runner AI content compiler",
    )
    require_tokens(
        header,
        (
            "#define CHUM_RUNNER_AI_PROFILE_COUNT 3",
            "typedef enum chum_runner_retreat_rule",
            "typedef enum chum_runner_ai_action",
            "typedef struct chum_runner_ai_profile",
            "typedef struct chum_runner_ai_report",
            "game_authored_runner_ai_profile(",
            "game_generate_runner_ai_profile(",
            "game_runner_ai_selftest(",
        ),
        "runner AI API",
    )
    require_tokens(
        content_source,
        (
            "game_content_runner_ai_profile(",
            "CHUM_GENERATED_RUNNER_AI_PROFILES",
            "profile->risk_tolerance",
            "profile->preferred_range",
            "profile->retreat_rule",
            "profile->retreat_hp_percent",
        ),
        "compiled runner AI validation",
    )
    authored_body = function_body(
        game_source,
        "const chum_runner_ai_profile *game_authored_runner_ai_profile(",
    )
    generated_body = function_body(
        game_source,
        "const chum_runner_ai_profile *game_generate_runner_ai_profile(",
    )
    decision_body = function_body(
        game_source, "chum_runner_ai_action companion_ai_step("
    )
    retreat_body = function_body(
        game_source, "bool runner_should_retreat("
    )
    native_body = function_body(
        game_source, "bool game_runner_ai_selftest("
    )
    require_tokens(
        authored_body,
        (
            "game_content_recruitable_runner(runner_id)",
            "runner->ai_profile_id",
            "game_content_runner_ai_profile(",
        ),
        "authored runner AI binding",
    )
    require_tokens(
        generated_body,
        (
            "seed % CHUM_RUNNER_AI_PROFILE_COUNT",
            "game_content_runner_ai_profile(",
        ),
        "generated runner AI binding",
    )
    require_tokens(
        retreat_body,
        (
            "profile->retreat_hp_percent",
            "profile->risk_tolerance",
            "CHUM_RETREAT_PRESSURE",
            "CHUM_RETREAT_ISOLATION",
            "runner_is_isolated(",
        ),
        "runner AI retreat policy",
    )
    require_tokens(
        decision_body,
        (
            "runner_should_retreat(",
            "pressure > profile->risk_tolerance",
            "profile->preferred_range",
            "CHUM_POSTURE_HOLD",
            "CHUM_POSTURE_FOLLOW",
            "companion_fire(",
            "move_crew_away_one_step(",
        ),
        "runner AI decision runtime",
    )
    require_tokens(
        native_body,
        (
            "game_authored_runner_ai_profile(",
            "game_generate_runner_ai_profile(",
            "CHUM_RUNNER_AI_OVERWATCH",
            "CHUM_RUNNER_AI_REGROUP",
            "CHUM_RUNNER_AI_WITHDRAW",
            "result.distinct_behaviors != 3",
            "result.authored_runners != CHUM_RECRUITABLE_RUNNER_COUNT",
            "result.deterministic_replays != 6",
            "result.canonical_roundtrips != 1",
        ),
        "native runner AI replay",
    )
    require_tokens(
        main_source,
        (
            "int runner_ai_test(void)",
            'strcmp(argv[1], "--runner-ai-test")',
            "game_runner_ai_selftest(",
            "PASS runner-ai profiles=%d authored=%d generated=%d",
        ),
        "runner AI CLI",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--runner-ai-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("runner AI replay must run before graphics initialization")
    require_tokens(
        makefile,
        (
            "RUNNER_AI_POLICY :=",
            "RUNNER_AI_CHECKER :=",
            "test-runner-ai:",
            "./$(BIN) --runner-ai-test",
            "runner-ai-policy:",
            "chumrunner-0.65.0.tar.gz",
        ),
        "runner AI build wiring",
    )
    require_tokens(
        ci_source,
        (
            "run: make release-gate",
            "dist/chumrunner-0.65.0.tar.gz",
            "dist/chumrunner-0.65.0.tar.gz.sha256",
        ),
        "runner AI CI wiring",
    )
    require_tokens(
        readme,
        (
            "`./chumrunner --runner-ai-test`",
            "`packaging/runner-ai-policy.json`",
            "`docs/runner-ai.md`",
            "`make test-runner-ai`",
        ),
        "runner AI public documentation",
    )
    require_tokens(
        document,
        (
            "# Runner AI profiles",
            "Vanguard",
            "Operator",
            "Support",
            "risk tolerance",
            "preferred range",
            "./chumrunner --runner-ai-test",
            "make test-runner-ai",
        ),
        "runner AI guide",
    )
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits runner AI support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "runner AI release package",
    )
    return {
        "profiles": len(profiles),
        "fields": len(EXPECTED_FIELDS),
        "authored": len(bindings),
        "generated": len(generated["seeds"]),
        "behaviors": len({record["expected_action"] for record in fixture}),
        "risk": native["risk_checks"],
        "retreats": native["retreat_checks"],
        "roundtrips": save["roundtrips"],
        "archive_support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"runner AI binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"runner-ai-{environment_label}",
            "LOGNAME": f"runner-ai-{environment_label}",
            "HOSTNAME": f"runner-ai-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-runner-ai-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--runner-ai-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "runner AI replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("runner AI replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("runner AI replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("runner AI process replays are not byte-identical")


def verify_archive(archive_path: Path, root: Path) -> None:
    archive = archive_path.resolve()
    if not archive.is_file():
        fail(f"runner AI archive does not exist: {archive_path}")
    prefix = PurePosixPath(archive.name.removesuffix(".tar.gz"))
    with tarfile.open(archive, mode="r:gz") as bundle:
        members = {member.name: member for member in bundle.getmembers()}
        for support in SUPPORT_PATHS:
            name = (prefix / support).as_posix()
            member = members.get(name)
            if not member or not member.isfile():
                fail(f"runner AI archive omits {support}")
            source = (root / support).read_bytes()
            extracted = bundle.extractfile(member)
            if extracted is None or extracted.read() != source:
                fail(f"runner AI archive support differs: {support}")
        executable_name = (prefix / "chumrunner").as_posix()
        executable_member = members.get(executable_name)
        if not executable_member or not executable_member.isfile():
            fail("runner AI archive omits executable")
        executable = bundle.extractfile(executable_member)
        if executable is None:
            fail("runner AI archive executable is unreadable")
        binary_data = executable.read()
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-runner-ai-archive-"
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
            json.loads(
                (root / "content/campaign.json").read_text(
                    encoding="utf-8"
                )
            ),
            compiler_source=(
                root / "tools/compile_game_content.py"
            ).read_text(encoding="utf-8"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            content_source=(
                root / "src/content.c"
            ).read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            document=(
                root / "docs/runner-ai.md"
            ).read_text(encoding="utf-8"),
            package_source=(
                root / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
            provenance=json.loads(
                (root / "packaging/release-provenance.json").read_text(
                    encoding="utf-8"
                )
            ),
            ci_source=(
                root / ".github/workflows/ci.yml"
            ).read_text(encoding="utf-8"),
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
        print(f"runner AI policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS runner-ai-policy "
        f"profiles={report['profiles']} fields={report['fields']} "
        f"authored={report['authored']} generated={report['generated']} "
        f"behaviors={report['behaviors']} risk={report['risk']} "
        f"retreats={report['retreats']} "
        f"roundtrips={report['roundtrips']} "
        f"archive-support={report['archive_support']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
