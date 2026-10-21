#!/usr/bin/env python3
"""Validate persistent campaign cadence and its deterministic replay."""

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
    "clock",
    "suppliers",
    "encounters",
    "transit",
    "replay",
    "acceptance",
}
CLOCK_KEYS = {"hours_per_day", "starting_local_hour", "phases"}
PHASE_KEYS = {"id", "start_hour", "end_hour"}
SUPPLIER_KEYS = {
    "id",
    "open_hour",
    "close_hour",
    "around_the_clock",
}
ENCOUNTER_KEYS = {
    "pressure_phase",
    "ambient_only",
    "withdrawal_surcharge",
}
TRANSIT_KEYS = {
    "outbound_base",
    "inbound_base",
    "dusk_surcharge",
    "night_surcharge",
    "atomic_insufficient_funds",
}
REPLAY_KEYS = {
    "phases",
    "boundary_checks",
    "vendor_open_checks",
    "vendor_closed_checks",
    "encounter_comparisons",
    "transit_fare_checks",
    "transit_transactions",
    "transaction_rechecks",
    "canonical_roundtrips",
}
ACCEPTANCE_KEYS = {
    "make_target",
    "headless_before_graphics",
    "deterministic_process_pairs",
    "archive_replay",
    "archive_support_files",
}
EXPECTED_CLOCK = {
    "hours_per_day": 24,
    "starting_local_hour": 8,
    "phases": [
        {"id": "dawn", "start_hour": 5, "end_hour": 8},
        {"id": "day", "start_hour": 8, "end_hour": 18},
        {"id": "dusk", "start_hour": 18, "end_hour": 21},
        {"id": "night", "start_hour": 21, "end_hour": 5},
    ],
}
EXPECTED_SUPPLIERS = [
    {
        "id": "null-cooperative",
        "open_hour": 0,
        "close_hour": 0,
        "around_the_clock": True,
    },
    {
        "id": "razor-counter",
        "open_hour": 0,
        "close_hour": 0,
        "around_the_clock": True,
    },
    {
        "id": "signal-house",
        "open_hour": 6,
        "close_hour": 22,
        "around_the_clock": False,
    },
    {
        "id": "ember-exchange",
        "open_hour": 16,
        "close_hour": 6,
        "around_the_clock": False,
    },
    {
        "id": "undertow-cache",
        "open_hour": 18,
        "close_hour": 4,
        "around_the_clock": False,
    },
]
EXPECTED_ENCOUNTERS = {
    "pressure_phase": "night",
    "ambient_only": True,
    "withdrawal_surcharge": 4,
}
EXPECTED_TRANSIT = {
    "outbound_base": 12,
    "inbound_base": 8,
    "dusk_surcharge": 2,
    "night_surcharge": 4,
    "atomic_insufficient_funds": True,
}
EXPECTED_REPLAY = {
    "phases": 4,
    "boundary_checks": 8,
    "vendor_open_checks": 5,
    "vendor_closed_checks": 3,
    "encounter_comparisons": 1,
    "transit_fare_checks": 8,
    "transit_transactions": 1,
    "transaction_rechecks": 1,
    "canonical_roundtrips": 4,
}
EXPECTED_ACCEPTANCE = {
    "make_target": "test-campaign-cadence",
    "headless_before_graphics": True,
    "deterministic_process_pairs": 2,
    "archive_replay": True,
    "archive_support_files": 2,
}
EXPECTED_OUTPUT = (
    "PASS campaign-cadence phases=4 boundaries=8 "
    "vendors=5/3 encounters=1 fares=8/1 "
    "transactions=1 roundtrips=4\n"
)
SUPPORT_PATHS = (
    "docs/campaign-cadence.md",
    "packaging/campaign-cadence-policy.json",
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


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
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
    quote = ""
    escaped = False
    for index in range(brace, len(source)):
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
    *,
    campaign: object,
    compiler_source: str,
    header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    ci_source: str,
    readme: str,
    document: str,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "campaign cadence policy")
    if root["schema_version"] != 1:
        fail("campaign cadence policy schema must be 1")
    if root["requirement_id"] != "CR-WORLD-006":
        fail("campaign cadence requirement ID differs")
    if root["command"] != "--campaign-cadence-test":
        fail("campaign cadence command differs")
    if root["document"] != SUPPORT_PATHS[0]:
        fail("campaign cadence document differs")

    clock = exact_object(root["clock"], CLOCK_KEYS, "campaign clock")
    phases = clock["phases"]
    if not isinstance(phases, list) or len(phases) != 4:
        fail("campaign clock must contain exactly four phases")
    for index, phase in enumerate(phases):
        exact_object(phase, PHASE_KEYS, f"campaign phase {index}")
    if clock != EXPECTED_CLOCK:
        fail("campaign clock contract differs")

    suppliers = root["suppliers"]
    if not isinstance(suppliers, list) or len(suppliers) != 5:
        fail("campaign cadence must contain exactly five suppliers")
    for index, supplier in enumerate(suppliers):
        exact_object(
            supplier, SUPPLIER_KEYS, f"campaign cadence supplier {index}"
        )
    if suppliers != EXPECTED_SUPPLIERS:
        fail("campaign supplier cadence contract differs")
    encounters = exact_object(
        root["encounters"], ENCOUNTER_KEYS, "campaign encounters"
    )
    if encounters != EXPECTED_ENCOUNTERS:
        fail("campaign encounter cadence contract differs")
    transit = exact_object(
        root["transit"], TRANSIT_KEYS, "campaign transit"
    )
    if transit != EXPECTED_TRANSIT:
        fail("campaign transit cadence contract differs")
    replay = exact_object(root["replay"], REPLAY_KEYS, "cadence replay")
    if replay != EXPECTED_REPLAY:
        fail("campaign cadence replay contract differs")
    acceptance = exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "cadence acceptance"
    )
    if acceptance != EXPECTED_ACCEPTANCE:
        fail("campaign cadence acceptance contract differs")

    if not isinstance(campaign, dict):
        fail("campaign content must be an object")
    vendors = campaign.get("vendors")
    if not isinstance(vendors, list) or len(vendors) != len(suppliers):
        fail("campaign supplier count differs")
    authored = []
    for index, vendor in enumerate(vendors):
        if not isinstance(vendor, dict):
            fail(f"campaign vendor {index} must be an object")
        authored.append(
            {
                "id": vendor.get("id"),
                "open_hour": vendor.get("open_hour"),
                "close_hour": vendor.get("close_hour"),
                "around_the_clock":
                    vendor.get("open_hour") == vendor.get("close_hour"),
            }
        )
    if authored != EXPECTED_SUPPLIERS:
        fail("authored campaign supplier cadence differs")

    require_tokens(
        compiler_source,
        (
            '"open_hour", "close_hour"',
            "public policy must remain available ",
            "specialist policy requires ",
            "vendor['open_hour']",
            "vendor['close_hour']",
        ),
        "content compiler",
    )
    require_tokens(
        header,
        (
            "CHUM_CAMPAIGN_DAWN",
            "CHUM_CAMPAIGN_DAY",
            "CHUM_CAMPAIGN_DUSK",
            "CHUM_CAMPAIGN_NIGHT",
            "CHUM_CAMPAIGN_DAY_HOURS = 24",
            "CHUM_CAMPAIGN_START_LOCAL_HOUR = 8",
            "CHUM_TRANSIT_DUSK_SURCHARGE = 2",
            "CHUM_TRANSIT_NIGHT_SURCHARGE = 4",
            "int open_hour;",
            "int close_hour;",
            "typedef struct chum_campaign_cadence_report",
            "game_campaign_cadence_selftest(",
        ),
        "campaign cadence API",
    )
    phase_body = function_body(
        game_source, "chum_campaign_phase game_campaign_phase_for("
    )
    require_tokens(
        phase_body,
        (
            "hour >= 5 && hour < 8",
            "hour >= 8 && hour < 18",
            "hour >= 18 && hour < 21",
            "CHUM_CAMPAIGN_NIGHT",
        ),
        "campaign phase runtime",
    )
    supplier_body = function_body(
        game_source, "bool game_vendor_schedule_open("
    )
    require_tokens(
        supplier_body,
        (
            "game_campaign_local_hour(game)",
            "vendor->open_hour",
            "vendor->close_hour",
        ),
        "supplier cadence runtime",
    )
    pressure_body = function_body(
        game_source,
        "game_event escape_encounter(game_state *game)\n{",
    )
    require_tokens(
        pressure_body,
        (
            "game->encounter_origin == CHUM_ENCOUNTER_WORLD",
            "!facility_active(game)",
            "game->story_contract.state != CHUM_CONTRACT_ACTIVE",
            "game->generated_contract.state != CHUM_CONTRACT_ACTIVE",
            "game_campaign_encounter_pressure(game) * 4",
        ),
        "night encounter pressure",
    )
    fare_body = function_body(
        game_source, "int game_transit_fare("
    )
    require_tokens(
        fare_body,
        (
            "direction > 0 ? 12 : 8",
            "CHUM_TRANSIT_DUSK_SURCHARGE",
            "CHUM_TRANSIT_NIGHT_SURCHARGE",
        ),
        "transit cadence runtime",
    )
    replay_body = function_body(
        game_source, "bool game_campaign_cadence_selftest("
    )
    require_tokens(
        replay_body,
        (
            "boundary_hours[8]",
            "game_vendor_schedule_open(",
            "night_withdrawal_cost != day_withdrawal_cost + 4",
            "game_transit_fare(&game, 1)",
            "game_transit_fare(&game, -1)",
            "game_vendor_buy(",
            "game_save_encode(&game, first)",
            "memcmp(first, second, sizeof first)",
            "result.canonical_roundtrips != 4",
        ),
        "native campaign cadence replay",
    )
    require_tokens(
        main_source,
        (
            "int campaign_cadence_test(void)",
            'strcmp(argv[1], "--campaign-cadence-test")',
            "game_campaign_cadence_selftest(",
            "PASS campaign-cadence phases=%d boundaries=%d",
        ),
        "campaign cadence CLI",
    )
    branch = main_source.find(
        'strcmp(argv[1], "--campaign-cadence-test") == 0'
    )
    graphics = main_source.find("graphics_ready = game_graphics_init();")
    if branch < 0 or graphics < 0 or branch > graphics:
        fail("campaign cadence replay must run before graphics initialization")
    require_tokens(
        render_source,
        (
            "game_campaign_day(game)",
            "game_campaign_local_hour(game)",
            "game_campaign_phase_name(",
            "vendor->open_hour",
            "vendor->close_hour",
            "game_transit_fare(game, 1)",
            "game_transit_fare(game, -1)",
        ),
        "campaign cadence presentation",
    )
    require_tokens(
        makefile,
        (
            "CAMPAIGN_CADENCE_POLICY :=",
            "CAMPAIGN_CADENCE_CHECKER :=",
            "test-campaign-cadence:",
            "./$(BIN) --campaign-cadence-test",
            "campaign-cadence-policy:",
            "--archive $(DIST_ARCHIVE)",
            "chumrunner-0.65.0.tar.gz",
        ),
        "campaign cadence build wiring",
    )
    require_tokens(
        ci_source,
        (
            "run: make release-gate",
            "dist/chumrunner-0.65.0.tar.gz",
            "dist/chumrunner-0.65.0.tar.gz.sha256",
        ),
        "campaign cadence CI wiring",
    )
    require_tokens(
        readme,
        (
            "`./chumrunner --campaign-cadence-test`",
            "`packaging/campaign-cadence-policy.json`",
            "`docs/campaign-cadence.md`",
            "`make test-campaign-cadence`",
        ),
        "campaign cadence public documentation",
    )
    require_tokens(
        document,
        (
            "# Campaign Cadence",
            "| Dawn | 05:00-07:59 |",
            "| Night | 21:00-04:59 |",
            "| Signal House | 06:00 | 22:00 |",
            "four credits",
            "./chumrunner --campaign-cadence-test",
            "make test-campaign-cadence",
            "runs the replay directly from the archive",
        ),
        "campaign cadence guide",
    )
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if (
        not isinstance(archive_paths, list)
        or not set(SUPPORT_PATHS).issubset(set(archive_paths))
    ):
        fail("release provenance omits campaign cadence support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "campaign cadence release package",
    )
    return {
        "phases": len(EXPECTED_CLOCK["phases"]),
        "suppliers": len(EXPECTED_SUPPLIERS),
        "bounded_suppliers": sum(
            not item["around_the_clock"] for item in EXPECTED_SUPPLIERS
        ),
        "boundary_checks": replay["boundary_checks"],
        "fare_checks": replay["transit_fare_checks"],
        "transactions": (
            replay["transit_transactions"]
            + replay["transaction_rechecks"]
        ),
        "roundtrips": replay["canonical_roundtrips"],
        "archive_support": len(SUPPORT_PATHS),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"campaign cadence binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"cadence-{environment_label}",
            "LOGNAME": f"cadence-{environment_label}",
            "HOSTNAME": f"cadence-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-cadence-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--campaign-cadence-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "campaign cadence replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("campaign cadence replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("campaign cadence replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("campaign cadence process replays are not byte-identical")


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
            fail("release archive does not have one cadence prefix")
        prefix = next(iter(prefixes))
        members = {member.name: member for member in files}
        for relative in SUPPORT_PATHS:
            name = (PurePosixPath(prefix) / relative).as_posix()
            member = members.get(name)
            if member is None:
                fail(f"release archive omits cadence support: {relative}")
            stream = archive.extractfile(member)
            if stream is None or stream.read() != (root / relative).read_bytes():
                fail(f"release cadence support differs: {relative}")
        binary_name = (PurePosixPath(prefix) / "chumrunner").as_posix()
        packaged = members.get(binary_name)
        if packaged is None or packaged.mode & 0o111 == 0:
            fail("release archive omits an executable cadence binary")
        stream = archive.extractfile(packaged)
        if stream is None:
            fail("release cadence binary cannot be read")
        packaged_bytes = stream.read()
        if binary is not None and packaged_bytes != binary.resolve().read_bytes():
            fail("release cadence binary differs from the gated binary")

    with tempfile.TemporaryDirectory(
        prefix="chumrunner-cadence-archive-"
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
            load_json(args.policy, "campaign cadence policy"),
            campaign=load_json(
                root / "content/campaign.json", "campaign content"
            ),
            compiler_source=(
                root / "tools/compile_game_content.py"
            ).read_text(encoding="utf-8"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            render_source=read_source(root, "src/render.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            ci_source=(root / ".github/workflows/ci.yml").read_text(
                encoding="utf-8"
            ),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            document=(root / SUPPORT_PATHS[0]).read_text(encoding="utf-8"),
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
        print(f"FAIL campaign-cadence-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS campaign-cadence-policy "
        f"phases={counts['phases']} suppliers={counts['suppliers']} "
        f"bounded={counts['bounded_suppliers']} "
        f"boundaries={counts['boundary_checks']} "
        f"fares={counts['fare_checks']} "
        f"transactions={counts['transactions']} "
        f"roundtrips={counts['roundtrips']} "
        f"support={counts['archive_support']} archive={archive_support}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
