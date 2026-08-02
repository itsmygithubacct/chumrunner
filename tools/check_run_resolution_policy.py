#!/usr/bin/env python3
"""Validate optional run objectives, extraction routes, and settlements."""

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


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "command",
    "document",
    "optional_objectives",
    "extraction_routes",
    "settlement_outcomes",
    "replay",
    "acceptance",
}
OPTIONAL_KEYS = {
    "families",
    "objective",
    "hotspots",
    "persisted_field",
    "bonus_divisor",
    "bonus_minimum",
}
ROUTE_KEYS = {
    "id",
    "outcome",
    "requires_optional",
    "cost",
    "hours",
}
OUTCOME_KEYS = {"id", "reward_percent"}
REPLAY_KEYS = {
    "optional_families",
    "opportunity_hotspots",
    "optional_completions",
    "extraction_routes",
    "settlement_outcomes",
    "distinct_records",
    "atomic_rejections",
    "canonical_roundtrips",
}
ACCEPTANCE_KEYS = {
    "make_target",
    "headless_before_graphics",
    "deterministic_process_pairs",
    "archive_replay",
    "archive_support_files",
    "save_format",
}
EXPECTED_OPTIONAL = {
    "families": 7,
    "objective": "opportunity",
    "hotspots": 8,
    "persisted_field": "completed_mask",
    "bonus_divisor": 10,
    "bonus_minimum": 10,
}
EXPECTED_ROUTES = [
    {
        "id": "district-link",
        "outcome": "route-preserved",
        "requires_optional": False,
        "cost": 0,
        "hours": 1,
    },
    {
        "id": "marked-exit",
        "outcome": "route-preserved",
        "requires_optional": False,
        "cost": 0,
        "hours": 0,
    },
    {
        "id": "paid-transit",
        "outcome": "route-preserved",
        "requires_optional": False,
        "cost": -1,
        "hours": 1,
    },
    {
        "id": "safehouse-handoff",
        "outcome": "alternate",
        "requires_optional": True,
        "cost": 15,
        "hours": 2,
    },
]
EXPECTED_OUTCOMES = [
    {"id": "quiet", "reward_percent": 110},
    {"id": "loud", "reward_percent": 100},
    {"id": "collateral", "reward_percent": 50},
    {"id": "alternate", "reward_percent": 85},
]
EXPECTED_REPLAY = {
    "optional_families": 7,
    "opportunity_hotspots": 8,
    "optional_completions": 4,
    "extraction_routes": 4,
    "settlement_outcomes": 4,
    "distinct_records": 4,
    "atomic_rejections": 3,
    "canonical_roundtrips": 4,
}
EXPECTED_ACCEPTANCE = {
    "make_target": "test-run-resolutions",
    "headless_before_graphics": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "archive_support_files": 2,
    "save_format": "v17",
}
EXPECTED_OUTPUT = (
    "PASS run-resolutions families=7 hotspots=8 optionals=4 "
    "routes=4 outcomes=4 records=4 rejects=3 roundtrips=4\n"
)
SUPPORT_PATHS = (
    "docs/run-resolutions.md",
    "packaging/run-resolution-policy.json",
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
        exact_object(item, keys, f"{label} {index}")
        for index, item in enumerate(value)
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
    search = 0
    while True:
        offset = source.find(marker, search)
        if offset < 0:
            fail(f"function is missing: {marker}")
        start = source.find("{", offset)
        semicolon = source.find(";", offset)
        if start >= 0 and (semicolon < 0 or start < semicolon):
            break
        search = offset + len(marker)
    depth = 0
    quote = ""
    escaped = False
    for index in range(start, len(source)):
        character = source[index]
        if quote:
            if escaped:
                escaped = False
            elif character == "\\":
                escaped = True
            elif character == quote:
                quote = ""
        elif character in {'"', "'"}:
            quote = character
        elif character == "{":
            depth += 1
        elif character == "}":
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
    contracts_source: str,
    game_source: str,
    render_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
    ci_source: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "run-resolution policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-RUN-009":
        fail("requirement_id must be CR-RUN-009")
    if checked["command"] != "--run-resolution-test":
        fail("run-resolution command differs")
    if checked["document"] != "docs/run-resolutions.md":
        fail("run-resolution document differs")
    optional = exact_object(
        checked["optional_objectives"],
        OPTIONAL_KEYS,
        "optional_objectives",
    )
    if optional != EXPECTED_OPTIONAL:
        fail("optional-objective contract differs")
    routes = exact_records(
        checked["extraction_routes"],
        EXPECTED_ROUTES,
        ROUTE_KEYS,
        "extraction_routes",
    )
    outcomes = exact_records(
        checked["settlement_outcomes"],
        EXPECTED_OUTCOMES,
        OUTCOME_KEYS,
        "settlement_outcomes",
    )
    replay = exact_object(checked["replay"], REPLAY_KEYS, "replay")
    if replay != EXPECTED_REPLAY:
        fail("run-resolution replay contract differs")
    acceptance = exact_object(
        checked["acceptance"], ACCEPTANCE_KEYS, "acceptance"
    )
    if acceptance != EXPECTED_ACCEPTANCE:
        fail("run-resolution acceptance contract differs")

    if not isinstance(campaign, dict):
        fail("campaign must be an object")
    families = campaign.get("run_families")
    areas = campaign.get("areas")
    if not isinstance(families, list) or len(families) != optional["families"]:
        fail("campaign run-family count differs")
    for index, family in enumerate(families):
        if (
            not isinstance(family, dict)
            or family.get("optional_objectives") != ["opportunity"]
            or not isinstance(family.get("optional_objective"), str)
            or not family["optional_objective"]
            or "opportunity" in family.get("objectives", [])
        ):
            fail(f"campaign run family {index} optional contract differs")
    if not isinstance(areas, list):
        fail("campaign areas are missing")
    hotspots = [
        (area_index, action)
        for area_index, area in enumerate(areas)
        if isinstance(area, dict)
        for action in area.get("actions", [])
        if isinstance(action, dict)
        and action.get("contract_opportunity") is True
    ]
    if len(hotspots) != optional["hotspots"]:
        fail("campaign opportunity hotspot count differs")
    if any(
        area_index >= 8
        or action.get("verb") != "inspect"
        or action.get("effect") != "message"
        for area_index, action in hotspots
    ):
        fail("campaign opportunity hotspot contract differs")
    eligible = [
        family
        for family in families
        if "extract" in family["objectives"]
        and family["alternate_outcome"] is True
    ]
    if len(eligible) != 4:
        fail("alternate extraction family coverage differs")

    require_tokens(
        compiler_source,
        (
            '"optional_objective"',
            '"optional_objectives"',
            "AREA_ACTION_OPTIONAL_FIELDS",
            '"contract_opportunity"',
            '"opportunity": "CHUM_OBJECTIVE_OPPORTUNITY"',
            "optional_objective_mask",
        ),
        "content compiler",
    )
    require_tokens(
        header,
        (
            "#define CHUM_CONTRACT_OPPORTUNITY_COUNT 8",
            "CHUM_OBJECTIVE_OPPORTUNITY = 1 << 6",
            "CHUM_ALTERNATE_EXTRACTION_COST = 15",
            "CHUM_ALTERNATE_EXTRACTION_HOURS = 2",
            "const char *optional_objective;",
            "uint32_t optional_objective_mask;",
            "bool contract_opportunity;",
            "typedef struct chum_run_resolution_report",
            "game_run_resolution_selftest(",
        ),
        "run-resolution API",
    )
    require_tokens(
        content_source,
        (
            "contract_opportunity_count",
            "CHUM_CONTRACT_OPPORTUNITY_COUNT",
            "family->optional_objective_mask",
            "CHUM_OBJECTIVE_OPPORTUNITY",
        ),
        "compiled run-resolution validation",
    )
    optional_mask = function_body(
        contracts_source, "uint32_t game_contract_optional_mask("
    )
    record_objective = function_body(
        contracts_source, "static bool contract_record_objective("
    )
    settlement = function_body(
        contracts_source, "static int settle_contract("
    )
    require_tokens(
        optional_mask,
        (
            "CHUM_CONTRACT_GENERATED",
            "family->optional_objective_mask",
        ),
        "optional-objective mask",
    )
    require_tokens(
        record_objective,
        (
            "game_contract_optional_mask(contract)",
            "contract_normalized_completed_mask(contract)",
            "contract_objective_order_valid(contract, candidate)",
            "contract->completed_mask = candidate",
        ),
        "optional-objective recording",
    )
    require_tokens(
        settlement,
        (
            "game_contract_optional_complete(contract)",
            "CHUM_OPTIONAL_OBJECTIVE_BONUS_MINIMUM",
            "CHUM_OPTIONAL_OBJECTIVE_BONUS_DIVISOR",
            "contact_delta++",
        ),
        "optional-objective settlement",
    )
    opportunity = function_body(
        game_source, "static game_event area_contract_opportunity_action("
    )
    require_tokens(
        opportunity,
        (
            "CHUM_OBJECTIVE_OPPORTUNITY",
            "game_contract_optional_complete(contract)",
            "CHUM_ALTERNATE_EXTRACTION_COST",
            "CHUM_ALTERNATE_EXTRACTION_HOURS",
            "CHUM_OUTCOME_COLLATERAL",
            "CHUM_OUTCOME_ALTERNATE",
            "game_contract_required_complete(contract)",
            "game->area_id = 0",
        ),
        "alternate extraction runtime",
    )
    native = function_body(
        game_source, "bool game_run_resolution_selftest("
    )
    require_tokens(
        native,
        (
            "CHUM_OUTCOME_QUIET",
            "CHUM_OUTCOME_LOUD",
            "CHUM_OUTCOME_COLLATERAL",
            "CHUM_OUTCOME_ALTERNATE",
            "travel_to_area(&variants[0], 3)",
            "route_world_to(&variants[1], 'E')",
            "CHUM_SERVICE_TRANSIT_FORWARD",
            "game_action(&variants[3])",
            "result.atomic_rejections != 3",
            "result.canonical_roundtrips != 4",
        ),
        "native run-resolution replay",
    )
    require_tokens(
        render_source,
        (
            "contract_opportunity_at(",
            "game_contract_optional_complete(",
            "if (opportunity_complete) {",
            "draw_legacy_world_prop(",
            "game_contract_goal_view(",
            'goal.optional ? "SIDE" : "GOAL"',
            "game_goal_status_name(goal.status)",
            '"%s %-7s"',
            "goal.text, 56u, 2, 8.0f, color",
            "OPTIONAL %s // CODE %d",
        ),
        "run-resolution presentation",
    )
    require_tokens(
        main_source,
        (
            "static int run_resolution_test(void)",
            'strcmp(argv[1], "--run-resolution-test")',
            "game_run_resolution_selftest(",
            "PASS run-resolutions families=%d hotspots=%d",
        ),
        "run-resolution CLI",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--run-resolution-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("run-resolution replay must run before graphics initialization")
    require_tokens(
        makefile,
        (
            "RUN_RESOLUTION_POLICY :=",
            "RUN_RESOLUTION_CHECKER :=",
            "test-run-resolutions:",
            "./$(BIN) --run-resolution-test",
            "run-resolution-policy:",
            "chumrunner-0.65.0.tar.gz",
        ),
        "run-resolution build wiring",
    )
    require_tokens(
        ci_source,
        (
            "run: make release-gate",
            "dist/chumrunner-0.65.0.tar.gz",
            "dist/chumrunner-0.65.0.tar.gz.sha256",
        ),
        "run-resolution CI wiring",
    )
    require_tokens(
        readme,
        (
            "`./chumrunner --run-resolution-test`",
            "`packaging/run-resolution-policy.json`",
            "`docs/run-resolutions.md`",
            "`make test-run-resolutions`",
        ),
        "run-resolution public documentation",
    )
    require_tokens(
        document,
        (
            "# Run Resolutions",
            "## Optional opportunities",
            "open diamond",
            "framed tick",
            "safehouse handoff",
            "costs 15 credits",
            "two hours",
            "./chumrunner --run-resolution-test",
            "make test-run-resolutions",
        ),
        "run-resolution guide",
    )
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits run-resolution support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "run-resolution release package",
    )
    return {
        "families": len(families),
        "hotspots": len(hotspots),
        "eligible_alternate": len(eligible),
        "routes": len(routes),
        "outcomes": len(outcomes),
        "records": replay["distinct_records"],
        "rejections": replay["atomic_rejections"],
        "roundtrips": replay["canonical_roundtrips"],
        "archive_support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"run-resolution binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"resolution-{environment_label}",
            "LOGNAME": f"resolution-{environment_label}",
            "HOSTNAME": f"resolution-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-resolution-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--run-resolution-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "run-resolution replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("run-resolution replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("run-resolution replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("run-resolution process replays are not byte-identical")


def verify_archive(archive_path: Path, root: Path) -> None:
    archive = archive_path.resolve()
    if not archive.is_file():
        fail(f"run-resolution archive does not exist: {archive_path}")
    prefix = PurePosixPath(archive.name.removesuffix(".tar.gz"))
    with tarfile.open(archive, mode="r:gz") as bundle:
        members = {member.name: member for member in bundle.getmembers()}
        for support in SUPPORT_PATHS:
            name = (prefix / support).as_posix()
            member = members.get(name)
            if not member or not member.isfile():
                fail(f"run-resolution archive omits {support}")
            source = (root / support).read_bytes()
            extracted = bundle.extractfile(member)
            if extracted is None or extracted.read() != source:
                fail(f"run-resolution archive support differs: {support}")
        executable_name = (prefix / "chumrunner").as_posix()
        executable_member = members.get(executable_name)
        if not executable_member or not executable_member.isfile():
            fail("run-resolution archive omits executable")
        executable = bundle.extractfile(executable_member)
        if executable is None:
            fail("run-resolution archive executable is unreadable")
        binary_data = executable.read()
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-resolution-archive-"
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
            contracts_source=(
                root / "src/contracts.c"
            ).read_text(encoding="utf-8"),
            game_source=(
                root / "src/game.c"
            ).read_text(encoding="utf-8"),
            render_source=(
                root / "src/render.c"
            ).read_text(encoding="utf-8"),
            main_source=(
                root / "src/main.c"
            ).read_text(encoding="utf-8"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            document=(
                root / "docs/run-resolutions.md"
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
        print(f"run-resolution policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS run-resolution-policy "
        f"families={report['families']} hotspots={report['hotspots']} "
        f"alternate={report['eligible_alternate']} "
        f"routes={report['routes']} outcomes={report['outcomes']} "
        f"records={report['records']} rejects={report['rejections']} "
        f"roundtrips={report['roundtrips']} "
        f"archive-support={report['archive_support']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
