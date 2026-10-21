#!/usr/bin/env python3
"""Validate deterministic low-, median-, and high-content campaign replays."""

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
    "command",
    "document",
    "profiles",
    "optional_work",
    "replay",
    "acceptance",
}
PROFILE_KEYS = {
    "id",
    "story_missions",
    "optional_cycles",
    "optional_contracts",
    "family_mask",
    "template_mask",
    "finale_choice",
    "ending",
}
OPTIONAL_KEYS = {
    "run_families",
    "run_templates",
    "seed_attempts",
    "seed_stride",
    "cycle_stride",
    "median_seed_base",
    "high_seed_base",
    "total_contracts",
    "matrix_contracts",
    "physical_contracts",
    "required_lifecycle",
}
REPLAY_KEYS = {
    "deterministic_pairs",
    "canonical_roundtrips",
    "soak_ticks_per_route",
    "soak_ticks_total",
    "ending_variants",
    "low_hash",
    "median_hash",
    "high_hash",
    "aggregate_hash",
}
ACCEPTANCE_KEYS = {
    "make_target",
    "ci_release_gate",
    "headless_before_graphics",
    "byte_identical_replays",
    "archive_replay",
    "archive_support_files",
}
EXPECTED_PROFILES = [
    {
        "id": "low",
        "story_missions": 12,
        "optional_cycles": 0,
        "optional_contracts": 0,
        "family_mask": "00",
        "template_mask": "000000",
        "finale_choice": 0,
        "ending": "breakwater",
    },
    {
        "id": "median",
        "story_missions": 12,
        "optional_cycles": 1,
        "optional_contracts": 7,
        "family_mask": "7f",
        "template_mask": "092492",
        "finale_choice": 2,
        "ending": "glass-harbor",
    },
    {
        "id": "high",
        "story_missions": 12,
        "optional_cycles": 3,
        "optional_contracts": 21,
        "family_mask": "7f",
        "template_mask": "1fffff",
        "finale_choice": 3,
        "ending": "price-of-friends",
    },
]
EXPECTED_OPTIONAL = {
    "run_families": 7,
    "run_templates": 21,
    "seed_attempts": 64,
    "seed_stride": 21,
    "cycle_stride": 700,
    "median_seed_base": 7000,
    "high_seed_base": 14000,
    "total_contracts": 28,
    "matrix_contracts": 4,
    "physical_contracts": 24,
    "required_lifecycle": [
        "generation",
        "negotiation",
        "acceptance",
        "activation",
        "world-travel",
        "objective",
        "extraction-if-required",
        "terminal-settlement",
    ],
}
EXPECTED_REPLAY = {
    "deterministic_pairs": 3,
    "canonical_roundtrips": 6,
    "soak_ticks_per_route": 4096,
    "soak_ticks_total": 12288,
    "ending_variants": 3,
    "low_hash": "e9149721",
    "median_hash": "e9149721",
    "high_hash": "e6d7e92d",
    "aggregate_hash": "7eaf7d2b",
}
EXPECTED_ACCEPTANCE = {
    "make_target": "test-campaign-routes",
    "ci_release_gate": True,
    "headless_before_graphics": True,
    "byte_identical_replays": True,
    "archive_replay": True,
    "archive_support_files": 2,
}
EXPECTED_OUTPUT = (
    "PASS campaign-routes routes=3 missions=36 "
    "optional=0/7/21 total=28 families=7f/7f "
    "templates=092492/1fffff "
    "matrix=4 physical=24 endings=3 pairs=3 "
    "roundtrips=6 ticks=12288 "
    "hashes=ba97abd3/e9149721/e6d7e92d "
    "aggregate=7eaf7d2b\n"
)
SUPPORT_PATHS = (
    "docs/campaign-route-replays.md",
    "packaging/campaign-route-policy.json",
)
PROFILE_EVIDENCE = {
    ".github/workflows/ci.yml",
    "src/game.h",
    "src/game.c",
    "src/main.c",
    "docs/campaign-route-replays.md",
    "packaging/campaign-route-policy.json",
    "packaging/release-provenance.json",
    "tools/check_campaign_route_policy.py",
    "tests/test_campaign_route_policy.py",
    "tools/package_release.py",
    "Makefile",
}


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


def require_tokens(source: str, tokens: tuple[str, ...], label: str) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing}")


def function_body(source: str, marker: str) -> str:
    start = source.find(marker)
    if start < 0:
        fail(f"function is missing: {marker}")
    brace = source.find("{", start)
    if brace < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    for index in range(brace, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def profile_requirement(
    profile: object, requirement_id: str
) -> dict[str, Any]:
    if not isinstance(profile, dict):
        fail("parity profile must be an object")
    requirements = profile.get("requirements")
    if not isinstance(requirements, list):
        fail("parity profile requirements must be a list")
    rows = [
        row
        for row in requirements
        if isinstance(row, dict) and row.get("id") == requirement_id
    ]
    if len(rows) != 1:
        fail(f"parity profile must contain exactly one {requirement_id}")
    return rows[0]


def validate(
    policy: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    makefile: str,
    ci_source: str,
    readme: str,
    document: str,
    profile: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "campaign route policy")
    if root["schema_version"] != 1:
        fail("campaign route policy schema must be 1")
    if root["requirement_id"] != "CR-PROD-009":
        fail("campaign route requirement ID differs")
    if root["command"] != "--campaign-routes-test":
        fail("campaign route command differs")
    if root["document"] != "docs/campaign-route-replays.md":
        fail("campaign route document differs")

    profiles = root["profiles"]
    if not isinstance(profiles, list) or len(profiles) != 3:
        fail("campaign route policy must contain exactly three profiles")
    for index, (actual_value, expected) in enumerate(
        zip(profiles, EXPECTED_PROFILES, strict=True)
    ):
        actual = exact_object(
            actual_value, PROFILE_KEYS, f"campaign profile {index}"
        )
        if actual != expected:
            fail(f"campaign profile differs: {actual.get('id')}")
    optional = exact_object(
        root["optional_work"], OPTIONAL_KEYS, "optional work"
    )
    if optional != EXPECTED_OPTIONAL:
        fail("campaign optional-work contract differs")
    replay = exact_object(root["replay"], REPLAY_KEYS, "campaign replay")
    if replay != EXPECTED_REPLAY:
        fail("campaign replay contract differs")
    acceptance = exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "campaign acceptance"
    )
    if acceptance != EXPECTED_ACCEPTANCE:
        fail("campaign acceptance contract differs")

    require_tokens(
        header,
        (
            "typedef struct chum_campaign_route_report",
            "uint32_t median_template_mask;",
            "uint32_t high_template_mask;",
            "GAME_EXPECTED_CAMPAIGN_ROUTE_LOW_CRC UINT32_C(0xba97abd3)",
            "GAME_EXPECTED_CAMPAIGN_ROUTE_MEDIAN_CRC UINT32_C(0xe9149721)",
            "GAME_EXPECTED_CAMPAIGN_ROUTE_HIGH_CRC UINT32_C(0xe6d7e92d)",
            "GAME_EXPECTED_CAMPAIGN_ROUTE_AGGREGATE_CRC UINT32_C(0x7eaf7d2b)",
            "game_campaign_route_selftest(",
        ),
        "campaign route API",
    )
    require_tokens(
        game_source,
        (
            '"low", 0, UINT32_C(0), 0,',
            '"median", 1, UINT32_C(7000), 2,',
            '"high", 3, UINT32_C(14000), 3,',
            "CAMPAIGN_OPTIONAL_SEED_ATTEMPTS = 64",
            "attempt * CHUM_RUN_TEMPLATE_COUNT",
            "cycle * 700 + family",
            "result.median_template_mask != UINT32_C(0x092492)",
            "result.high_template_mask !=",
            "prepare_campaign_route_crew(game)",
            "CAMPAIGN_ROUTE_SOAK_TICKS = 4096",
            "game_campaign_route_selftest(",
        ),
        "campaign route runtime",
    )
    optional_body = function_body(
        game_source, "static bool run_campaign_optional_contract("
    )
    require_tokens(
        optional_body,
        (
            "game_contract_generate(game, seed)",
            "game_contract_negotiate(game, false)",
            "game_contract_accept(game)",
            "game_contract_activate(game)",
            "travel_to_area(game, target_area)",
            "complete_matrix_objective_script(game)",
            "resolve_scripted_encounter(game)",
            "game_terminal_action(game)",
        ),
        "campaign optional lifecycle",
    )
    canonical_body = function_body(
        game_source, "static bool campaign_route_canonical_payload("
    )
    require_tokens(
        canonical_body,
        (
            "game_save_encode(game, payload)",
            "game_save_decode(&restored, payload, GAME_SAVE_BYTES)",
            "memcmp(payload, encoded, GAME_SAVE_BYTES)",
        ),
        "campaign canonical save",
    )
    replay_body = function_body(
        game_source, "bool game_campaign_route_selftest("
    )
    require_tokens(
        replay_body,
        ("first_payload, second_payload,",),
        "campaign deterministic comparison",
    )
    require_tokens(
        main_source,
        (
            "int campaign_routes_test(void)",
            'strcmp(argv[1], "--campaign-routes-test")',
            "game_campaign_route_selftest(",
            "PASS campaign-routes routes=%d missions=%d",
        ),
        "campaign route CLI",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--campaign-routes-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("campaign route replay must run before graphics initialization")
    require_tokens(
        makefile,
        (
            "CAMPAIGN_ROUTE_POLICY :=",
            "CAMPAIGN_ROUTE_CHECKER :=",
            "test-campaign-routes:",
            "./$(BIN) --campaign-routes-test",
            "campaign-route-policy:",
            "--archive $(DIST_ARCHIVE)",
            "chumrunner-0.65.0.tar.gz",
        ),
        "campaign route build wiring",
    )
    require_tokens(
        ci_source,
        (
            "run: make release-gate",
            "dist/chumrunner-0.65.0.tar.gz",
            "dist/chumrunner-0.65.0.tar.gz.sha256",
        ),
        "campaign route CI wiring",
    )
    require_tokens(
        readme,
        (
            "`./chumrunner --campaign-routes-test`",
            "`packaging/campaign-route-policy.json`",
            "`docs/campaign-route-replays.md`",
            "`make test-campaign-routes`",
        ),
        "campaign route public documentation",
    )
    require_tokens(
        document,
        (
            "# Campaign Route Replays",
            "./chumrunner --campaign-routes-test",
            "| low | 12 | 0 |",
            "| median | 12 | 7 |",
            "| high | 12 | 21 |",
            "byte-for-byte",
            "make test-campaign-routes",
            "runs the replay directly from the archive",
        ),
        "campaign route guide",
    )

    requirement = profile_requirement(profile, "CR-PROD-009")
    if requirement.get("status") != "DONE":
        fail("CR-PROD-009 is not sealed DONE in the parity profile")
    evidence = requirement.get("evidence")
    if not isinstance(evidence, list) or not PROFILE_EVIDENCE.issubset(
        set(evidence)
    ):
        fail("CR-PROD-009 parity evidence is incomplete")

    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits campaign route support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "campaign route release package",
    )
    return {
        "routes": len(EXPECTED_PROFILES),
        "story_missions": sum(
            item["story_missions"] for item in EXPECTED_PROFILES
        ),
        "optional_contracts": EXPECTED_OPTIONAL["total_contracts"],
        "family_profiles": 2,
        "ending_variants": EXPECTED_REPLAY["ending_variants"],
        "deterministic_pairs": EXPECTED_REPLAY["deterministic_pairs"],
        "roundtrips": EXPECTED_REPLAY["canonical_roundtrips"],
        "soak_ticks": EXPECTED_REPLAY["soak_ticks_total"],
        "archive_support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"campaign route binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"route-{environment_label}",
            "LOGNAME": f"route-{environment_label}",
            "HOSTNAME": f"route-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-route-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--campaign-routes-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=120,
        )
    if completed.returncode != 0:
        fail(
            "campaign route replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("campaign route replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("campaign route replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("campaign route process replays are not byte-identical")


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
            fail("release archive does not have one campaign route prefix")
        prefix = next(iter(prefixes))
        members = {member.name: member for member in files}
        for relative in SUPPORT_PATHS:
            name = (PurePosixPath(prefix) / relative).as_posix()
            member = members.get(name)
            if member is None:
                fail(f"release archive omits campaign route support: {relative}")
            stream = archive.extractfile(member)
            if stream is None or stream.read() != (root / relative).read_bytes():
                fail(f"release campaign route support differs: {relative}")
        binary_name = (PurePosixPath(prefix) / "chumrunner").as_posix()
        packaged = members.get(binary_name)
        if packaged is None or packaged.mode & 0o111 == 0:
            fail("release archive omits an executable campaign route binary")
        stream = archive.extractfile(packaged)
        if stream is None:
            fail("release campaign route binary cannot be read")
        packaged_bytes = stream.read()
        if binary is not None and packaged_bytes != binary.resolve().read_bytes():
            fail("release campaign route binary differs from the gated binary")

    with tempfile.TemporaryDirectory(
        prefix="chumrunner-route-archive-"
    ) as directory:
        executable = Path(directory) / "chumrunner"
        executable.write_bytes(packaged_bytes)
        executable.chmod(0o755)
        run_replay(executable, "archive")
    return len(SUPPORT_PATHS)


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        fail(f"cannot read {label}: {error}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        counts = validate(
            load_json(args.policy, "campaign route policy"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            ci_source=(root / ".github/workflows/ci.yml").read_text(
                encoding="utf-8"
            ),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            document=(root / SUPPORT_PATHS[0]).read_text(encoding="utf-8"),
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
        if args.binary is not None:
            verify_binary_replays(args.binary)
        archive_support = 0
        if args.archive is not None:
            archive_support = verify_archive(
                args.archive, root, args.binary
            )
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL campaign-route-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS campaign-route-policy "
        f"routes={counts['routes']} missions={counts['story_missions']} "
        f"optional={counts['optional_contracts']} "
        f"family-profiles={counts['family_profiles']} "
        f"endings={counts['ending_variants']} "
        f"pairs={counts['deterministic_pairs']} "
        f"roundtrips={counts['roundtrips']} "
        f"ticks={counts['soak_ticks']} "
        f"support={counts['archive_support']} archive={archive_support}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
