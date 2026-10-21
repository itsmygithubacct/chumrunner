#!/usr/bin/env python3
"""Validate deterministic corrupted-save rejection and exact recovery."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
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
    "payload",
    "durable_record",
    "transactionality",
    "determinism",
    "archive_support",
}
PAYLOAD = {
    "current_version": 17,
    "payload_bytes": 4096,
    "state_bytes": 3872,
    "mutation_seed": "4352554d",
    "mutations": 65536,
    "accepted": 21456,
    "rejected": 44080,
    "length_cases": 4098,
    "length_accepted": 1,
}
DURABLE_RECORD = {
    "format": "KST1 CRC32 v1",
    "header_bytes": 16,
    "record_bytes": 4112,
    "single_bit_flips": 32896,
    "truncations": 4112,
    "valid_crc_invalid_payloads": 4,
    "oversize_records": 1,
    "state_root_mode": "0700",
    "application_directory": "chumrunner",
    "application_directory_mode": "0700",
    "filename": "save-corruption.save",
    "file_mode": "0600",
    "save_sha256": (
        "d9d2146884360c71b3aafb09bbdcd9b7"
        "acc6f36d74392df17b9a7ab387e0f284"
    ),
}
TRANSACTIONALITY = {
    "rejected_payload_preserves_destination": True,
    "rejected_record_preserves_destination": True,
    "accepted_payload_requires_validation": True,
    "accepted_payload_requires_canonical_roundtrip": True,
    "final_valid_record_recovers_exactly": True,
    "temporary_artifacts_allowed": 0,
}
DETERMINISM = {
    "native_replays": 2,
    "archive_replays": 1,
    "crc32": "65c51841",
    "package_prefix": "chumrunner-0.66.0",
}
ARCHIVE_SUPPORT = [
    "docs/save-corruption.md",
    "packaging/save-corruption-policy.json",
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
        fail("save-corruption policy keys differ")
    if root["schema_version"] != 1:
        fail("save-corruption schema_version must be 1")
    if root["gate_id"] != "full-parity-save-corruption":
        fail("save-corruption gate_id differs")
    if root["contract"] != "chumrunner-save-corruption-v1":
        fail("save-corruption contract differs")
    if root["payload"] != PAYLOAD:
        fail("save-corruption payload contract differs")
    if root["durable_record"] != DURABLE_RECORD:
        fail("save-corruption durable record contract differs")
    if root["transactionality"] != TRANSACTIONALITY:
        fail("save-corruption transactionality contract differs")
    if root["determinism"] != DETERMINISM:
        fail("save-corruption determinism contract differs")
    if root["archive_support"] != ARCHIVE_SUPPORT:
        fail("save-corruption archive support differs")
    for index, value in enumerate(root["archive_support"]):
        safe_relative(value, f"archive support {index}")
    if (
        PAYLOAD["accepted"] + PAYLOAD["rejected"]
        != PAYLOAD["mutations"]
        or PAYLOAD["length_cases"] != PAYLOAD["payload_bytes"] + 2
        or DURABLE_RECORD["record_bytes"]
        != PAYLOAD["payload_bytes"] + DURABLE_RECORD["header_bytes"]
        or DURABLE_RECORD["single_bit_flips"]
        != DURABLE_RECORD["record_bytes"] * 8
        or DURABLE_RECORD["truncations"]
        != DURABLE_RECORD["record_bytes"]
        or SHA256.fullmatch(DURABLE_RECORD["save_sha256"]) is None
    ):
        fail("save-corruption arithmetic contract differs")
    return root


def load_inputs(root: Path) -> dict[str, object]:
    game_kit = Path(
        os.environ.get(
            "KILIX_GAME_KIT_DIR",
            str(root / "third_party/kilix-game-kit"),
        )
    )
    state_source = (
        game_kit / "third_party/kilix-state/src/kilix_state.c"
    )
    return {
        "header": (
            root / "src/save_corruption.h"
        ).read_text(encoding="utf-8"),
        "source": (
            root / "src/save_corruption.c"
        ).read_text(encoding="utf-8"),
        "game_source": read_source(root, "src/game.c"),
        "state_source": state_source.read_text(encoding="utf-8"),
        "main_source": read_source(root, "src/main.c"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "document": (
            root / "docs/save-corruption.md"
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
    header: str,
    source: str,
    game_source: str,
    state_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    document: str,
    packager: str,
    provenance: object,
) -> dict[str, int]:
    checked = validate_policy(policy)
    require_tokens(
        header,
        (
            "#define CHUM_SAVE_CORRUPTION_MUTATIONS UINT32_C(65536)",
            "#define CHUM_SAVE_CORRUPTION_LENGTH_CASES UINT32_C(4098)",
            "#define CHUM_SAVE_CORRUPTION_RECORD_BITS UINT32_C(32896)",
            "#define CHUM_SAVE_CORRUPTION_TRUNCATIONS UINT32_C(4112)",
            "typedef struct chum_save_corruption_report",
            "bool chum_save_corruption_test(",
        ),
        "save-corruption header",
    )
    require_tokens(
        source,
        (
            "#define SAVE_CORRUPTION_SEED UINT32_C(0x4352554d)",
            "raw_mutation_test(",
            "length_test(",
            "durable_test(",
            "state_unchanged(",
            "!canonical_state(&destination, &checksum)",
            "game_save_decode(",
            "game_validate(state",
            "game_save_encode(",
            "game_load_store(",
            "kilixstate_crc32(",
            "KILIXSTATE_CORRUPT",
            "KILIXSTATE_TOO_LARGE",
            'memcmp(baseline, "KST1", 4u)',
            'options.filename = "save-corruption.save";',
        ),
        "save-corruption implementation",
    )
    require_tokens(
        game_source,
        (
            "#define GAME_SAVE_VERSION UINT32_C(17)",
            "#define GAME_V17_STATE_BYTES 3872u",
            "game_state restored;",
            "*game = restored;",
        ),
        "transactional game decoder",
    )
    require_tokens(
        state_source,
        (
            "memcmp(header, record_magic",
            "kilixstate_crc32(payload, required)",
            "O_NOFOLLOW",
            "status.st_uid != geteuid()",
        ),
        "durable state dependency",
    )
    require_tokens(
        main_source,
        (
            '#include "save_corruption.h"',
            "int save_corruption_test(",
            "--save-corruption-test",
            "PASS save-corruption raw=%",
            "record-bits=%",
        ),
        "headless CLI",
    )
    require_tokens(
        makefile,
        (
            "src/save_corruption.c",
            "SAVE_CORRUPTION_POLICY :=",
            "SAVE_CORRUPTION_CHECKER :=",
            "test-save-corruption",
            "save-corruption-policy",
            "$(SAVE_CORRUPTION_CHECKER)",
            "--archive $(DIST_ARCHIVE)",
        ),
        "release build",
    )
    require_tokens(
        readme,
        (
            "`make test-save-corruption`",
            "`docs/save-corruption.md`",
            "65,536",
            "32,896",
        ),
        "public overview",
    )
    require_tokens(
        document,
        (
            "# Corrupted-save recovery",
            "65,536",
            "21,456",
            "44,080",
            "32,896",
            "4,112 truncated",
            "`65c51841`",
            DURABLE_RECORD["save_sha256"],
        ),
        "save-corruption guide",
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
        "mutations": int(checked["payload"]["mutations"]),
        "accepted": int(checked["payload"]["accepted"]),
        "rejected": int(checked["payload"]["rejected"]),
        "lengths": int(checked["payload"]["length_cases"]),
        "bits": int(checked["durable_record"]["single_bit_flips"]),
        "truncations": int(checked["durable_record"]["truncations"]),
    }


def expected_output(policy: dict[str, Any]) -> str:
    payload = policy["payload"]
    durable = policy["durable_record"]
    determinism = policy["determinism"]
    canonical = payload["accepted"] + payload["length_accepted"] + 1
    return (
        f"PASS save-corruption raw={payload['mutations']} "
        f"accepted={payload['accepted']} "
        f"rejected={payload['rejected']} "
        f"lengths={payload['length_cases']} "
        f"record-bits={durable['single_bit_flips']} "
        f"truncations={durable['truncations']} "
        f"semantics={durable['valid_crc_invalid_payloads']} "
        f"oversize={durable['oversize_records']} "
        f"canonical={canonical} "
        f"hash={determinism['crc32']}\n"
    )


def file_mode(path: Path) -> int:
    return stat.S_IMODE(path.lstat().st_mode)


def validate_state(policy: dict[str, Any], state_root: Path) -> str:
    durable = policy["durable_record"]
    if (
        not state_root.is_dir()
        or state_root.is_symlink()
        or file_mode(state_root) != int(durable["state_root_mode"], 8)
    ):
        fail("save-corruption state root mode differs")
    root_entries = sorted(path.name for path in state_root.iterdir())
    if root_entries != [durable["application_directory"]]:
        fail(f"save-corruption state root inventory differs: {root_entries}")
    application = state_root / durable["application_directory"]
    if (
        not application.is_dir()
        or application.is_symlink()
        or file_mode(application)
        != int(durable["application_directory_mode"], 8)
    ):
        fail("save-corruption application directory mode differs")
    entries = sorted(path.name for path in application.iterdir())
    if entries != [durable["filename"]]:
        fail(f"save-corruption file inventory differs: {entries}")
    save = application / durable["filename"]
    if (
        not save.is_file()
        or save.is_symlink()
        or file_mode(save) != int(durable["file_mode"], 8)
        or save.stat().st_size != durable["record_bytes"]
    ):
        fail("save-corruption final record differs")
    digest = hashlib.sha256(save.read_bytes()).hexdigest()
    if digest != durable["save_sha256"]:
        fail("save-corruption final record bytes differ")
    return digest


def run_replay(
    policy: dict[str, Any],
    binary: Path,
    state_root: Path,
    *,
    asset_root: Path | None = None,
    timeout: float = 120,
) -> tuple[str, str]:
    executable = binary.resolve()
    if not executable.is_file() or executable.is_symlink():
        fail(f"save-corruption binary is missing: {executable}")
    state = state_root.resolve()
    if state.exists():
        fail("save-corruption replay state must not already exist")
    state.parent.mkdir(parents=True, exist_ok=True)
    environment = {
        "PATH": "/usr/bin:/bin",
        "LANG": "C",
        "LC_ALL": "C",
    }
    if asset_root is not None:
        environment["CHUMRUNNER_ASSET_ROOT"] = str(asset_root.resolve())
    result = subprocess.run(
        [
            str(executable),
            "--save-corruption-test",
            str(state),
        ],
        cwd=executable.parent,
        env=environment,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=timeout,
        check=False,
    )
    if result.returncode != 0:
        fail(
            "save-corruption replay failed: "
            f"{result.stderr.strip() or result.stdout.strip()}"
        )
    if result.stdout != expected_output(policy) or result.stderr:
        fail("save-corruption replay output differs")
    return result.stdout, validate_state(policy, state)


def run_native_replays(
    policy: dict[str, Any],
    binary: Path,
    state_root: Path,
    *,
    timeout: float = 120,
) -> dict[str, int]:
    root = state_root.resolve()
    if root.exists():
        if root.is_symlink() or not root.is_dir() or any(root.iterdir()):
            fail("save-corruption state parent must start empty")
    else:
        root.mkdir(parents=True, mode=0o700)
    root.chmod(0o700)
    evidence = [
        run_replay(
            policy, binary, root / f"native-{index + 1}", timeout=timeout
        )
        for index in range(policy["determinism"]["native_replays"])
    ]
    if len({item[0] for item in evidence}) != 1:
        fail("save-corruption native output is not deterministic")
    if len({item[1] for item in evidence}) != 1:
        fail("save-corruption native record is not deterministic")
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
        prefix="chumrunner-save-corruption-"
    ) as directory:
        temporary = Path(directory)
        package = extract_archive(archive, temporary / "install")
        if package.name != policy["determinism"]["package_prefix"]:
            fail("save-corruption package prefix differs")
        for relative in policy["archive_support"]:
            support = package / safe_relative(relative, "archive support")
            if not support.is_file() or support.is_symlink():
                fail(f"release archive omits {relative}")
        run_replay(
            policy,
            package / "chumrunner",
            temporary / "archive-state",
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
    parser.add_argument(
        "--timeout",
        type=float,
        default=120,
        help="seconds each native replay may run before it fails",
    )
    args = parser.parse_args()
    try:
        if args.timeout <= 0:
            fail("--timeout must be positive")
        project = args.project_root.resolve()
        policy = validate_policy(
            load_json(args.policy, "save-corruption policy")
        )
        report = validate(policy, **load_inputs(project))
        native = {"native": 0}
        archived = {"archive": 0}
        if args.binary:
            if not args.state_root:
                fail("--state-root is required with --binary")
            native = run_native_replays(
                policy, args.binary, args.state_root, timeout=args.timeout
            )
        elif args.state_root:
            fail("--state-root requires --binary")
        if args.archive:
            archived = validate_archive(policy, args.archive)
        print(
            "PASS save-corruption-policy "
            f"mutations={report['mutations']} "
            f"accepted={report['accepted']} "
            f"rejected={report['rejected']} "
            f"lengths={report['lengths']} bits={report['bits']} "
            f"truncations={report['truncations']} "
            f"native={native['native']} archive={archived['archive']} "
            f"hash={policy['determinism']['crc32']} "
            f"save={policy['durable_record']['save_sha256']}"
        )
        return 0
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL save-corruption-policy: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
