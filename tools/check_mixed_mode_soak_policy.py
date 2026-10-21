#!/usr/bin/env python3
"""Validate the deterministic 24-hour mixed-mode release soak."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import stat
import subprocess
import sys
import tarfile
import tempfile
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "gate_id",
    "contract",
    "duration",
    "coverage",
    "persistence",
    "determinism",
    "archive_support",
}
DURATION = {
    "update_hz": 30,
    "updates": 2592000,
    "simulated_seconds": 86400,
    "quarter_updates": 27000,
    "quarter_segments": 96,
}
COVERAGE = {
    "world_updates": 1296000,
    "encounter_updates": 648000,
    "matrix_updates": 648000,
    "mode_transitions": 96,
    "physical_sessions": 24,
    "matrix_sessions": 24,
    "campaign_hours": 24,
    "campaign_phase_mask": "0f",
    "invariant_samples": 86400,
    "boundary_modes": 13,
    "boundary_updates_per_mode": 120,
    "boundary_updates": 1560,
    "boundary_roundtrips": 13,
}
PERSISTENCE = {
    "codec_roundtrips": 96,
    "durable_saves": 24,
    "state_root_mode": "0700",
    "application_directory": "chumrunner",
    "application_directory_mode": "0700",
    "filename": "mixed-mode-soak.save",
    "file_mode": "0600",
    "save_sha256": (
        "846c2b58ef9b95455a5978d5514abbf4ea68b777135f0dd3c5dfa8f4ae3bf967"
    ),
}
DETERMINISM = {
    "native_replays": 2,
    "archive_replays": 1,
    "crc32": "1cde7cb9",
    "package_prefix": "chumrunner-0.66.0",
}
ARCHIVE_SUPPORT = [
    "docs/mixed-mode-soak.md",
    "packaging/mixed-mode-soak-policy.json",
]
SHA256 = re.compile(r"[0-9a-f]{64}\Z")


def fail(message: str) -> None:
    raise ValueError(message)


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ValueError(f"{label} is not readable JSON: {path}") from error


def safe_relative(value: object, label: str) -> PurePosixPath:
    if not isinstance(value, str) or not value:
        fail(f"{label} must be a non-empty path")
    path = PurePosixPath(value)
    if (
        path.is_absolute()
        or ".." in path.parts
        or "\\" in value
        or len(path.parts) == 0
    ):
        fail(f"{label} is unsafe")
    return path


def require_tokens(source: str, tokens: tuple[str, ...], label: str) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing}")


def validate_policy(root: object) -> dict[str, Any]:
    if not isinstance(root, dict) or set(root) != ROOT_KEYS:
        fail("mixed-mode soak policy keys differ")
    if root["schema_version"] != 1:
        fail("mixed-mode soak schema_version must be 1")
    if root["gate_id"] != "full-parity-mixed-mode-soak":
        fail("mixed-mode soak gate_id differs")
    if root["contract"] != "chumrunner-mixed-mode-soak-v1":
        fail("mixed-mode soak contract differs")
    if root["duration"] != DURATION:
        fail("mixed-mode soak duration contract differs")
    if root["coverage"] != COVERAGE:
        fail("mixed-mode soak coverage contract differs")
    if root["persistence"] != PERSISTENCE:
        fail("mixed-mode soak persistence contract differs")
    if root["determinism"] != DETERMINISM:
        fail("mixed-mode soak determinism contract differs")
    if root["archive_support"] != ARCHIVE_SUPPORT:
        fail("mixed-mode soak archive support differs")
    for index, value in enumerate(root["archive_support"]):
        safe_relative(value, f"archive support {index}")
    if (
        DURATION["updates"]
        != DURATION["update_hz"] * DURATION["simulated_seconds"]
        or DURATION["updates"]
        != DURATION["quarter_updates"] * DURATION["quarter_segments"]
        or COVERAGE["world_updates"]
        + COVERAGE["encounter_updates"]
        + COVERAGE["matrix_updates"]
        != DURATION["updates"]
        or COVERAGE["boundary_updates"]
        != COVERAGE["boundary_modes"]
        * COVERAGE["boundary_updates_per_mode"]
        or SHA256.fullmatch(PERSISTENCE["save_sha256"]) is None
    ):
        fail("mixed-mode soak arithmetic contract differs")
    return root


def load_inputs(root: Path) -> dict[str, object]:
    return {
        "game_header": (root / "src/game.h").read_text(encoding="utf-8"),
        "game_source": read_source(root, "src/game.c"),
        "release_header": (
            root / "src/release.h"
        ).read_text(encoding="utf-8"),
        "release_source": (
            root / "src/release.c"
        ).read_text(encoding="utf-8"),
        "main_source": read_source(root, "src/main.c"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "document": (
            root / "docs/mixed-mode-soak.md"
        ).read_text(encoding="utf-8"),
        "packager": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
        "provenance": load_json(
            root / "packaging/release-provenance.json",
            "release provenance",
        ),
    }


def validate(
    policy: object,
    *,
    game_header: str,
    game_source: str,
    release_header: str,
    release_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    document: str,
    packager: str,
    provenance: object,
) -> dict[str, int]:
    checked = validate_policy(policy)
    require_tokens(
        game_header,
        (
            "#define GAME_MIXED_SOAK_UPDATE_HZ UINT32_C(30)",
            "#define GAME_MIXED_SOAK_QUARTER_UPDATES UINT32_C(27000)",
            "#define GAME_MIXED_SOAK_QUARTERS UINT32_C(96)",
            "#define GAME_MIXED_SOAK_BOUNDARY_UPDATES UINT32_C(120)",
            "typedef struct chum_mixed_mode_soak_report",
            "bool game_mixed_mode_soak_init(",
            "bool game_mixed_mode_soak_quarter(",
        ),
        "game header",
    )
    require_tokens(
        game_source,
        (
            "bool game_mixed_mode_soak_init(",
            "bool game_mixed_mode_soak_quarter(",
            "game_prepare_input_mode_fixture(",
            "game_update(&probe);",
            "game_validate(&probe",
            "save_boundary_round_trip(",
            "travel_to_area(game, 1)",
            "game_begin_encounter(game)",
            "game_enter_matrix(game)",
            "game_back(game)",
            "report->updates % GAME_MIXED_SOAK_UPDATE_HZ",
            "if (facility_active(game))\n        game->escape_pressure++;",
        ),
        "mixed-mode simulation",
    )
    require_tokens(
        release_header,
        (
            "#define CHUM_MIXED_SOAK_EXPECTED_CRC "
            "UINT32_C(0x1cde7cb9)",
            "bool chum_mixed_mode_soak_test(",
        ),
        "release header",
    )
    require_tokens(
        release_source,
        (
            'options.filename = "mixed-mode-soak.save";',
            "mixed_soak_report_hash(",
            "game_mixed_mode_soak_init(",
            "game_mixed_mode_soak_quarter(",
            "roundtrip_state(&game)",
            "game_save_store(&store, &game)",
            "game_load_store(&store, &loaded)",
            "measured.updates != UINT32_C(2592000)",
            "measured.invariant_samples != UINT32_C(86400)",
            "measured.boundary_modes != UINT32_C(13)",
            "measured.codec_roundtrips != GAME_MIXED_SOAK_QUARTERS",
            "measured.durable_saves != UINT32_C(24)",
        ),
        "release soak",
    )
    require_tokens(
        main_source,
        (
            "int mixed_mode_soak_test(",
            "--mixed-mode-soak-test",
            "PASS mixed-mode-soak updates=%",
            "boundaries=%",
        ),
        "headless CLI",
    )
    require_tokens(
        makefile,
        (
            "MIXED_MODE_SOAK_POLICY :=",
            "MIXED_MODE_SOAK_CHECKER :=",
            "test-mixed-mode-soak",
            "mixed-mode-soak-policy",
            "$(MIXED_MODE_SOAK_CHECKER)",
            "--archive $(DIST_ARCHIVE)",
        ),
        "release build",
    )
    require_tokens(
        readme,
        (
            "`make test-mixed-mode-soak`",
            "`docs/mixed-mode-soak.md`",
            "2,592,000",
            "86,400",
        ),
        "public overview",
    )
    require_tokens(
        document,
        (
            "# Mixed-mode soak",
            "2,592,000",
            "86,400",
            "13 game modes",
            "96 codec round trips",
            "24 disk save/reloads",
            "`1cde7cb9`",
            PERSISTENCE["save_sha256"],
        ),
        "mixed-mode soak guide",
    )
    for path in ARCHIVE_SUPPORT:
        if f'"{path}"' not in packager:
            fail(f"release packager omits {path}")
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    required = provenance.get("required_archive_paths")
    if not isinstance(required, list):
        fail("release provenance required paths are missing")
    for path in ARCHIVE_SUPPORT:
        if path not in required:
            fail(f"release provenance omits {path}")
    return {
        "updates": int(checked["duration"]["updates"]),
        "seconds": int(checked["duration"]["simulated_seconds"]),
        "samples": int(checked["coverage"]["invariant_samples"]),
        "modes": int(checked["coverage"]["boundary_modes"]),
        "transitions": int(checked["coverage"]["mode_transitions"]),
        "roundtrips": int(checked["persistence"]["codec_roundtrips"]),
        "durable": int(checked["persistence"]["durable_saves"]),
    }


def expected_output(policy: dict[str, Any]) -> str:
    duration = policy["duration"]
    coverage = policy["coverage"]
    persistence = policy["persistence"]
    determinism = policy["determinism"]
    return (
        f"PASS mixed-mode-soak updates={duration['updates']} "
        f"seconds={duration['simulated_seconds']} "
        f"world={coverage['world_updates']} "
        f"encounter={coverage['encounter_updates']} "
        f"matrix={coverage['matrix_updates']} "
        f"transitions={coverage['mode_transitions']} "
        f"sessions={coverage['physical_sessions']}/"
        f"{coverage['matrix_sessions']} "
        f"quarters={duration['quarter_segments']} "
        f"boundaries={coverage['boundary_modes']}/"
        f"{coverage['boundary_updates']}/"
        f"{coverage['boundary_roundtrips']} "
        f"samples={coverage['invariant_samples']} "
        f"roundtrips={persistence['codec_roundtrips']} "
        f"durable={persistence['durable_saves']} "
        f"hours={coverage['campaign_hours']} "
        f"phases={coverage['campaign_phase_mask']} "
        f"hash={determinism['crc32']}\n"
    )


def file_mode(path: Path) -> int:
    return stat.S_IMODE(path.lstat().st_mode)


def validate_state(policy: dict[str, Any], state_root: Path) -> str:
    persistence = policy["persistence"]
    if (
        not state_root.is_dir()
        or state_root.is_symlink()
        or file_mode(state_root)
        != int(persistence["state_root_mode"], 8)
    ):
        fail("mixed-mode soak state root mode differs")
    root_entries = sorted(path.name for path in state_root.iterdir())
    if root_entries != [persistence["application_directory"]]:
        fail(f"mixed-mode soak state root inventory differs: {root_entries}")
    application = state_root / persistence["application_directory"]
    if (
        not application.is_dir()
        or application.is_symlink()
        or file_mode(application)
        != int(persistence["application_directory_mode"], 8)
    ):
        fail("mixed-mode soak application directory mode differs")
    entries = sorted(path.name for path in application.iterdir())
    if entries != [persistence["filename"]]:
        fail(f"mixed-mode soak file inventory differs: {entries}")
    save = application / persistence["filename"]
    if (
        not save.is_file()
        or save.is_symlink()
        or file_mode(save) != int(persistence["file_mode"], 8)
    ):
        fail("mixed-mode soak save mode differs")
    digest = hashlib.sha256(save.read_bytes()).hexdigest()
    if digest != persistence["save_sha256"]:
        fail("mixed-mode soak save bytes differ")
    return digest


def run_replay(
    policy: dict[str, Any],
    binary: Path,
    state_root: Path,
    *,
    marker: str,
    asset_root: Path | None = None,
) -> tuple[str, str]:
    executable = binary.resolve()
    if not executable.is_file() or executable.is_symlink():
        fail(f"mixed-mode soak binary is missing: {executable}")
    state = state_root.resolve()
    if state.exists():
        fail("mixed-mode soak replay state must not already exist")
    state.parent.mkdir(parents=True, exist_ok=True)
    environment = {
        "PATH": "/usr/bin:/bin",
        "LANG": "C",
        "LC_ALL": "C",
        "CHUMRUNNER_SOAK_REPLAY": marker,
    }
    if asset_root is not None:
        environment["CHUMRUNNER_ASSET_ROOT"] = str(asset_root.resolve())
    result = subprocess.run(
        [
            str(executable),
            "--mixed-mode-soak-test",
            str(state),
        ],
        cwd=executable.parent,
        env=environment,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=120,
        check=False,
    )
    if result.returncode != 0:
        fail(
            "mixed-mode soak replay failed: "
            f"{result.stderr.strip() or result.stdout.strip()}"
        )
    if result.stdout != expected_output(policy) or result.stderr:
        fail("mixed-mode soak replay output differs")
    return result.stdout, validate_state(policy, state)


def run_native_replays(
    policy: dict[str, Any], binary: Path, state_root: Path
) -> dict[str, int]:
    root = state_root.resolve()
    if root.exists():
        if root.is_symlink() or not root.is_dir() or any(root.iterdir()):
            fail("mixed-mode soak state parent must start empty")
    else:
        root.mkdir(parents=True, mode=0o700)
    root.chmod(0o700)
    evidence = [
        run_replay(
            policy,
            binary,
            root / f"native-{index + 1}",
            marker=f"native-{index + 1}",
        )
        for index in range(policy["determinism"]["native_replays"])
    ]
    if len({item[0] for item in evidence}) != 1:
        fail("mixed-mode soak native console output is not deterministic")
    if len({item[1] for item in evidence}) != 1:
        fail("mixed-mode soak native save bytes are not deterministic")
    return {"native": len(evidence)}


def extract_archive(archive_path: Path, destination: Path) -> Path:
    with tarfile.open(archive_path, mode="r:gz") as archive:
        members = archive.getmembers()
        if not members:
            fail("release archive is empty")
        prefixes: set[str] = set()
        names: set[str] = set()
        for member in members:
            logical = PurePosixPath(member.name)
            if (
                logical.is_absolute()
                or ".." in logical.parts
                or len(logical.parts) < 2
                or not member.isfile()
                or member.name in names
            ):
                fail(f"unsafe release archive member: {member.name}")
            if member.uid != 0 or member.gid != 0 or member.mtime != 0:
                fail(f"release archive metadata differs: {member.name}")
            prefixes.add(logical.parts[0])
            names.add(member.name)
        if len(prefixes) != 1:
            fail("release archive must have one top-level directory")
        for member in members:
            target = destination.joinpath(*PurePosixPath(member.name).parts)
            target.parent.mkdir(parents=True, exist_ok=True)
            stream = archive.extractfile(member)
            if stream is None:
                fail(f"release archive member is unreadable: {member.name}")
            target.write_bytes(stream.read())
            target.chmod(member.mode & 0o777)
    return destination / next(iter(prefixes))


def validate_archive(
    policy: dict[str, Any], archive_path: Path
) -> dict[str, int]:
    archive = archive_path.resolve()
    if not archive.is_file() or archive.is_symlink():
        fail(f"release archive is missing: {archive}")
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-mixed-soak-"
    ) as directory:
        temporary = Path(directory)
        package = extract_archive(archive, temporary / "install")
        if package.name != policy["determinism"]["package_prefix"]:
            fail("mixed-mode soak package prefix differs")
        for relative in policy["archive_support"]:
            support = package / safe_relative(relative, "archive support")
            if not support.is_file() or support.is_symlink():
                fail(f"release archive omits {relative}")
        run_replay(
            policy,
            package / "chumrunner",
            temporary / "archive-state",
            marker="archive-1",
            asset_root=package,
        )
    return {"archive": policy["determinism"]["archive_replays"]}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--state-root", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    try:
        project = args.project_root.resolve()
        policy = validate_policy(
            load_json(args.policy, "mixed-mode soak policy")
        )
        report = validate(policy, **load_inputs(project))
        native = {"native": 0}
        archived = {"archive": 0}
        if args.binary:
            if not args.state_root:
                fail("--state-root is required with --binary")
            native = run_native_replays(
                policy, args.binary, args.state_root
            )
        elif args.state_root:
            fail("--state-root requires --binary")
        if args.archive:
            archived = validate_archive(policy, args.archive)
        print(
            "PASS mixed-mode-soak-policy "
            f"updates={report['updates']} seconds={report['seconds']} "
            f"samples={report['samples']} modes={report['modes']} "
            f"transitions={report['transitions']} "
            f"roundtrips={report['roundtrips']} "
            f"durable={report['durable']} "
            f"native={native['native']} archive={archived['archive']} "
            f"hash={policy['determinism']['crc32']} "
            f"save={policy['persistence']['save_sha256']}"
        )
        return 0
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL mixed-mode-soak-policy: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
