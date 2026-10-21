#!/usr/bin/env python3
"""Validate clean-machine startup, runtime storage, and platform packaging."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


EXPECTED_PLATFORM = {
    "operating_system": "linux",
    "architecture": "x86_64",
    "executable_format": "ELF64",
    "byte_order": "little",
    "abi": "System V",
    "object_type": "DYN",
    "interpreter": "/lib64/ld-linux-x86-64.so.2",
    "dynamic_dependencies": ["libc.so.6", "libm.so.6", "libz.so.1"],
    "maximum_glibc_version": "2.34",
    "forbidden_dynamic_tags": ["RPATH", "RUNPATH"],
    "require_pie": True,
    "require_relro": True,
    "require_bind_now": True,
    "require_non_executable_stack": True,
    "require_stripped": True,
    "forbid_private_build_paths": True,
}

EXPECTED_COMMANDS = [
    (["--version"], ["chumrunner 0.66.0"]),
    (["--selftest"], ["PASS selftest", "hash=da90be1e"]),
    (
        ["--graphics-check"],
        ["PASS graphics-runtime", "assets=loaded"],
    ),
    (["--audio-test"], ["PASS audio", "assets=40"]),
    (
        ["--campaign-routes-test"],
        ["PASS campaign-routes", "aggregate=7eaf7d2b"],
    ),
    (
        ["--release-readiness-test", "{state}"],
        [
            "PASS release-readiness",
            "checks=0000003f",
            "updates=36000",
            "seconds=1200",
            "hash=62636da9",
        ],
    ),
]

EXPECTED_READINESS = {
    "update_hz": 30,
    "updates": 36000,
    "simulated_seconds": 1200,
    "checks": "0000003f",
    "world_updates": 571,
    "encounter_updates": 35429,
    "matrix_updates": 0,
    "other_updates": 0,
    "mode_transitions": 15,
    "save_roundtrips": 4,
    "durable_saves": 2,
    "log_records": 4,
    "crc32": "62636da9",
}

LOG_PATTERN = re.compile(
    rb"CHUM1 seq=([1-9][0-9]*) event=([a-z]+) result=([a-z]+) "
    rb"code=([0-9]+) campaign=([0-9a-f]{8}) save=([0-9]+)\n"
)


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


def require_tokens(source: str, tokens: list[str], label: str) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} is missing required integration: {token}")


def validate_policy(root: object) -> dict[str, Any]:
    if not isinstance(root, dict) or root.get("schema_version") != 1:
        fail("release readiness schema_version must be 1")
    if root.get("requirement_id") != "CR-PROD-011":
        fail("release readiness requirement_id differs")
    if root.get("contract") != "chumrunner-release-readiness-v1":
        fail("release readiness contract differs")
    platform = root.get("platform")
    if platform != EXPECTED_PLATFORM:
        fail("declared platform contract differs")
    runtime = root.get("runtime")
    if not isinstance(runtime, dict):
        fail("runtime contract must be an object")
    expected_runtime_scalars = {
        "data_environment": "XDG_DATA_HOME",
        "asset_environment": "CHUMRUNNER_ASSET_ROOT",
        "application_directory": "chumrunner",
        "state_directory_mode": "0700",
        "state_file_mode": "0600",
        "interactive_files": ["campaign.save", "runtime.log"],
        "readiness_files": ["release-recovery.save", "runtime.log"],
        "read_only_install": True,
        "read_only_working_directory": True,
        "minimal_environment": True,
        "uninstall_preserves_state": True,
    }
    for key, expected in expected_runtime_scalars.items():
        if runtime.get(key) != expected:
            fail(f"runtime {key} contract differs")
    runtime_log = runtime.get("runtime_log")
    if not isinstance(runtime_log, dict):
        fail("runtime log contract must be an object")
    if runtime_log != {
        "filename": "runtime.log",
        "format": "CHUM1",
        "max_bytes": 16384,
        "fixed_fields": [
            "sequence",
            "event",
            "result",
            "code",
            "campaign",
            "save",
        ],
        "forbidden_fields": [
            "timestamp",
            "hostname",
            "filesystem_path",
            "player_name",
            "dialogue",
            "free_text",
        ],
    }:
        fail("bounded runtime log contract differs")
    if runtime.get("readiness") != EXPECTED_READINESS:
        fail("native readiness replay contract differs")
    commands = runtime.get("clean_install_commands")
    if not isinstance(commands, list) or len(commands) != len(EXPECTED_COMMANDS):
        fail("clean-install command count differs")
    for index, (arguments, output) in enumerate(EXPECTED_COMMANDS):
        command = commands[index]
        if not isinstance(command, dict):
            fail(f"clean-install command {index} must be an object")
        if (
            command.get("arguments") != arguments
            or command.get("required_output") != output
        ):
            fail(f"clean-install command {index} differs")
    support = root.get("archive_support")
    if support != [
        "docs/release-readiness.md",
        "packaging/release-readiness-policy.json",
    ]:
        fail("release readiness archive support differs")
    for index, value in enumerate(support):
        safe_relative(value, f"archive support {index}")
    return root


def validate(
    policy: object,
    *,
    release_header: str,
    release_source: str,
    main_source: str,
    audio_source: str,
    game_source: str,
    state_source: str,
    makefile: str,
    readme: str,
    documentation: str,
    packager_source: str,
    provenance: object,
    workflow: str,
) -> dict[str, int]:
    checked = validate_policy(policy)
    require_tokens(
        release_header,
        [
            "#define CHUM_RUNTIME_LOG_MAX_BYTES (16u * 1024u)",
            "#define CHUM_RELEASE_UPDATE_HZ UINT32_C(30)",
            "#define CHUM_RELEASE_QUICK_UPDATES UINT32_C(36000)",
            "#define CHUM_RELEASE_SAVE_VERSION UINT32_C(17)",
            "#define CHUM_RELEASE_QUICK_EXPECTED_CRC "
            "UINT32_C(0x62636da9)",
            "typedef struct chum_runtime_log",
            "typedef struct chum_release_readiness_report",
        ],
        "release header",
    )
    require_tokens(
        release_source,
        [
            'options.filename = "runtime.log";',
            "options.format = KILIXSTATE_FORMAT_RAW;",
            '"CHUM1 seq=%"',
            "CHUM_RUNTIME_EVENT_ROTATE",
            "CHUM_RUNTIME_EVENT_RECOVERY",
            "CHUM_RELEASE_CHECK_ALL UINT32_C(0x3f)",
            "O_NOFOLLOW",
            "raise(SIGTERM)",
            "game_save_store(&recovery_store",
            "game_load_store(&recovery_store",
            "game_validate(&soak",
            "measured.save_roundtrips != 4u",
            "measured.durable_saves != 2u",
        ],
        "release runtime",
    )
    require_tokens(
        main_source,
        [
            '#include "release.h"',
            "--release-readiness-test",
            "--graphics-check",
            "chum_runtime_log_init(&runtime_log, NULL)",
            "CHUM_RUNTIME_EVENT_GRAPHICS",
            "CHUM_RUNTIME_EVENT_SAVE",
            "CHUM_RUNTIME_EVENT_CONTROLS",
            "CHUM_RUNTIME_EVENT_ACCESSIBILITY",
            "CHUM_RUNTIME_EVENT_AUDIO",
            "CHUM_RUNTIME_EVENT_TERMINAL",
            "CHUM_RUNTIME_EVENT_RENDERER",
            "CHUM_RUNTIME_EVENT_CLOCK",
            "CHUM_RUNTIME_EVENT_SIGNAL",
            "CHUM_RUNTIME_EVENT_STOP",
            "kilix_game_signals_requested(&signals)",
        ],
        "interactive runtime",
    )
    require_tokens(
        audio_source,
        [
            'options.data.environment_variable = "CHUMRUNNER_ASSET_ROOT";',
            "GAME_PROFILE.audio_paths[cue]",
        ],
        "packaged audio lookup",
    )
    require_tokens(
        game_source,
        ["#define GAME_SAVE_VERSION UINT32_C(17)"],
        "save version",
    )
    require_tokens(
        state_source,
        [
            'getenv("XDG_DATA_HOME")',
            'getenv("HOME")',
            "mkdirat(directory_fd, component, 0700)",
            "fchmod(temporary_fd, 0600)",
            "fsync(temporary_fd)",
            "renameat(",
            "fsync(store->directory_fd)",
        ],
        "atomic state dependency",
    )
    require_tokens(
        makefile,
        [
            "HARDEN_CFLAGS := -fPIE",
            "HARDEN_LDFLAGS := -pie -Wl,-z,relro,-z,now",
            "PATH_MAP_CFLAGS := -ffile-prefix-map=$(CURDIR)=.",
            "export EXTRA_CFLAGS += $(PATH_MAP_CFLAGS)",
            'grep -qF "$(CURDIR)" "$<"',
            "RELEASE_BIN := build/chumrunner-release",
            "$(STRIP) --strip-all",
            "--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)",
            "src/localization.c src/release.c",
            "test-release-readiness",
            "release-readiness-policy",
            "$(RELEASE_READINESS_CHECKER)",
            "--archive $(DIST_ARCHIVE)",
            "chumrunner-0.66.0.tar.gz",
        ],
        "release Makefile",
    )
    require_tokens(
        workflow,
        [
            "make release-gate",
            "dist/chumrunner-0.66.0.tar.gz",
            "runs-on: ubuntu-latest",
        ],
        "release CI",
    )
    require_tokens(
        readme,
        [
            "## Release readiness",
            "`$XDG_DATA_HOME/chumrunner`",
            "`CHUMRUNNER_ASSET_ROOT`",
            "Linux x86-64",
            "stripped",
            "private build paths",
            "`make test-release-readiness`",
            "`make test-package`",
        ],
        "release documentation",
    )
    require_tokens(
        documentation,
        [
            "# Release readiness",
            "Linux x86-64",
            "`0700`",
            "`0600`",
            "`runtime.log`",
            "read-only",
            "stripped",
            "private build paths",
            "uninstall",
            "SIGTERM",
            "36,000",
            "`62636da9`",
        ],
        "release checklist",
    )
    require_tokens(
        packager_source,
        [
            '"docs/release-readiness.md"',
            '"packaging/release-readiness-policy.json"',
            "def audit_public_binary(",
            "private filesystem path",
            "debug or static-symbol sections",
        ],
        "release packager",
    )
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    required_paths = provenance.get("required_archive_paths")
    if not isinstance(required_paths, list):
        fail("release provenance required paths are missing")
    for path in checked["archive_support"]:
        if path not in required_paths:
            fail(f"release provenance omits {path}")
    return {
        "commands": len(EXPECTED_COMMANDS),
        "updates": int(EXPECTED_READINESS["updates"]),
        "checks": int(str(EXPECTED_READINESS["checks"]), 16),
        "state_files": len(checked["runtime"]["readiness_files"]),
        "log_bytes": int(checked["runtime"]["runtime_log"]["max_bytes"]),
    }


def load_inputs(root: Path) -> dict[str, object]:
    game_kit = Path(
        os.environ.get(
            "KILIX_GAME_KIT_DIR",
            str(root / "third_party/kilix-game-kit"),
        )
    )
    return {
        "release_header": (root / "src/release.h").read_text(encoding="utf-8"),
        "release_source": (root / "src/release.c").read_text(encoding="utf-8"),
        "main_source": read_source(root, "src/main.c"),
        "audio_source": (root / "src/audio.c").read_text(encoding="utf-8"),
        "game_source": read_source(root, "src/game.c"),
        "state_source": (
            game_kit / "third_party/kilix-state/src/kilix_state.c"
        ).read_text(encoding="utf-8"),
        "makefile": (root / "Makefile").read_text(encoding="utf-8"),
        "readme": (root / "README.md").read_text(encoding="utf-8"),
        "documentation": (
            root / "docs/release-readiness.md"
        ).read_text(encoding="utf-8"),
        "packager_source": (
            root / "tools/package_release.py"
        ).read_text(encoding="utf-8"),
        "provenance": load_json(
            root / "packaging/release-provenance.json",
            "release provenance",
        ),
        "workflow": (
            root / ".github/workflows/ci.yml"
        ).read_text(encoding="utf-8"),
    }


def expected_native_output(policy: dict[str, Any]) -> str:
    ready = policy["runtime"]["readiness"]
    return (
        f"PASS release-readiness checks={ready['checks']} "
        f"updates={ready['updates']} seconds={ready['simulated_seconds']} "
        f"world={ready['world_updates']} "
        f"encounter={ready['encounter_updates']} "
        f"matrix={ready['matrix_updates']} other={ready['other_updates']} "
        f"transitions={ready['mode_transitions']} "
        f"roundtrips={ready['save_roundtrips']} "
        f"durable={ready['durable_saves']} logs={ready['log_records']} "
        f"hash={ready['crc32']}\n"
    )


def file_mode(path: Path) -> int:
    return stat.S_IMODE(path.lstat().st_mode)


def validate_runtime_state(
    policy: dict[str, Any], state_root: Path
) -> dict[str, str]:
    runtime = policy["runtime"]
    app = state_root / runtime["application_directory"]
    if not app.is_dir() or app.is_symlink() or file_mode(app) != 0o700:
        fail("runtime application directory mode differs")
    entries = sorted(path.name for path in app.iterdir())
    if entries != sorted(runtime["readiness_files"]):
        fail(f"runtime state inventory differs: {entries}")
    snapshots: dict[str, str] = {}
    for name in entries:
        path = app / name
        if not path.is_file() or path.is_symlink() or file_mode(path) != 0o600:
            fail(f"runtime state file mode differs: {name}")
        data = path.read_bytes()
        if not data:
            fail(f"runtime state file is empty: {name}")
        snapshots[name] = hashlib.sha256(data).hexdigest()
    log = (app / runtime["runtime_log"]["filename"]).read_bytes()
    if len(log) > runtime["runtime_log"]["max_bytes"]:
        fail("runtime log exceeds its byte bound")
    matches = list(LOG_PATTERN.finditer(log))
    if not matches or b"".join(match.group(0) for match in matches) != log:
        fail("runtime log grammar differs")
    sequences = [int(match.group(1)) for match in matches]
    if sequences != list(range(sequences[0], sequences[0] + len(sequences))):
        fail("runtime log sequence is not contiguous")
    if len(matches) < runtime["readiness"]["log_records"]:
        fail("runtime log record count is too small")
    if any(match.group(5) != b"eab42569" for match in matches):
        fail("runtime log campaign identity differs")
    if any(match.group(6) != b"17" for match in matches):
        fail("runtime log save identity differs")
    return snapshots


def run_native(
    policy: dict[str, Any], binary: Path, state_root: Path
) -> dict[str, str]:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"release readiness binary is missing: {executable}")
    state = state_root.resolve()
    if state.exists() and any(state.iterdir()):
        fail("native readiness state root must start empty")
    state.mkdir(parents=True, exist_ok=True, mode=0o700)
    state.chmod(0o700)
    result = subprocess.run(
        [
            str(executable),
            "--release-readiness-test",
            str(state),
        ],
        cwd=executable.parent,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=120,
        check=False,
    )
    if result.returncode != 0:
        fail(
            "native readiness replay failed: "
            f"{result.stderr.strip() or result.stdout.strip()}"
        )
    expected = expected_native_output(policy)
    if result.stdout != expected or result.stderr:
        fail("native readiness replay output differs")
    return validate_runtime_state(policy, state)


def run_readelf(binary: Path, option: str) -> str:
    result = subprocess.run(
        ["readelf", option, str(binary)],
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=30,
        check=False,
    )
    if result.returncode != 0:
        fail(f"readelf {option} failed: {result.stderr.strip()}")
    return result.stdout


def glibc_version(name: str) -> tuple[int, ...]:
    return tuple(int(part) for part in name.split("."))


def newer_glibc_versions(version_needs: str, maximum: str) -> list[str]:
    """Return the needed GLIBC_ symbol versions above the declared baseline.

    A symbol version names the oldest glibc that provides it, so one above
    the baseline stops the executable from loading on that baseline even
    when the dependency allowlist is unchanged.
    """
    limit = glibc_version(maximum)
    names = set(
        re.findall(r"Name: GLIBC_([0-9]+(?:\.[0-9]+)+)\b", version_needs)
    )
    return [
        f"GLIBC_{name}"
        for name in sorted(names, key=glibc_version)
        if glibc_version(name) > limit
    ]


def validate_elf(binary: Path, platform: dict[str, Any]) -> None:
    header = run_readelf(binary, "-hW")
    program = run_readelf(binary, "-lW")
    dynamic = run_readelf(binary, "-dW")
    sections = run_readelf(binary, "-SW")
    versions = run_readelf(binary, "-VW")
    require_tokens(
        header,
        [
            "Class:                             ELF64",
            "Data:                              2's complement, little endian",
            "OS/ABI:                            UNIX - System V",
            "Type:                              DYN",
            "Machine:                           Advanced Micro Devices X86-64",
        ],
        "packaged ELF header",
    )
    interpreter = re.search(
        r"Requesting program interpreter: ([^\]]+)", program
    )
    if not interpreter or interpreter.group(1) != platform["interpreter"]:
        fail("packaged ELF interpreter differs")
    dependencies = sorted(
        re.findall(r"\(NEEDED\).*Shared library: \[([^\]]+)\]", dynamic)
    )
    if dependencies != sorted(platform["dynamic_dependencies"]):
        fail(f"packaged ELF dependencies differ: {dependencies}")
    if "Version needs section '.gnu.version_r'" not in versions:
        fail("packaged ELF has no symbol version requirements")
    newer = newer_glibc_versions(
        versions, platform["maximum_glibc_version"]
    )
    if newer:
        fail(
            "packaged ELF needs glibc newer than "
            f"{platform['maximum_glibc_version']}: {', '.join(newer)}"
        )
    for tag in platform["forbidden_dynamic_tags"]:
        if re.search(rf"\({re.escape(tag)}\)", dynamic):
            fail(f"packaged ELF contains forbidden {tag}")
    if re.search(r"Flags:.*\bPIE\b", dynamic) is None:
        fail("packaged ELF is not marked PIE")
    if "GNU_RELRO" not in program:
        fail("packaged ELF has no GNU_RELRO segment")
    if "BIND_NOW" not in dynamic:
        fail("packaged ELF does not bind now")
    stack_lines = [
        line for line in program.splitlines() if "GNU_STACK" in line
    ]
    if len(stack_lines) != 1:
        fail("packaged ELF GNU_STACK contract differs")
    stack = stack_lines[0]
    flags = re.search(r"\s([RWE ]+)\s+0x[0-9a-fA-F]+\s*$", stack)
    if not flags or "E" in flags.group(1):
        fail("packaged ELF stack is executable")
    section_names = set(
        re.findall(r"\[\s*[0-9]+\]\s+(\.[^\s]+)", sections)
    )
    if platform["require_stripped"] and (
        ".symtab" in section_names
        or ".strtab" in section_names
        or any(name.startswith(".debug") for name in section_names)
    ):
        fail("packaged ELF is not stripped")
    if platform["forbid_private_build_paths"]:
        printable = b"\n".join(
            re.findall(rb"[\x20-\x7e]{4,}", binary.read_bytes())
        )
        private_path = re.compile(
            rb"(?:^|[^A-Za-z0-9])(?:"
            rb"/home/[A-Za-z0-9._-]+|"
            rb"/Users/[A-Za-z0-9._-]+|"
            rb"[A-Za-z]:\\Users\\[A-Za-z0-9._-]+"
            rb")",
            re.IGNORECASE,
        )
        if private_path.search(printable):
            fail("packaged ELF contains a private build path")


def tree_snapshot(root: Path) -> dict[str, tuple[str, int, str]]:
    snapshot: dict[str, tuple[str, int, str]] = {}
    if not root.exists():
        return snapshot
    paths = [root, *sorted(root.rglob("*"))]
    for path in paths:
        relative = "." if path == root else path.relative_to(root).as_posix()
        status = path.lstat()
        if stat.S_ISDIR(status.st_mode):
            snapshot[relative] = ("directory", stat.S_IMODE(status.st_mode), "")
        elif stat.S_ISREG(status.st_mode):
            snapshot[relative] = (
                "file",
                stat.S_IMODE(status.st_mode),
                hashlib.sha256(path.read_bytes()).hexdigest(),
            )
        else:
            fail(f"runtime tree contains unsupported entry: {relative}")
    return snapshot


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
            prefixes.add(logical.parts[0])
            names.add(member.name)
            if member.uid != 0 or member.gid != 0 or member.mtime != 0:
                fail(f"release archive metadata differs: {member.name}")
        if len(prefixes) != 1:
            fail("release archive must have one top-level directory")
        for member in members:
            target = destination / PurePosixPath(member.name)
            target.parent.mkdir(parents=True, exist_ok=True)
            stream = archive.extractfile(member)
            if stream is None:
                fail(f"release member is unreadable: {member.name}")
            target.write_bytes(stream.read())
            target.chmod(member.mode & 0o777)
    return destination / next(iter(prefixes))


def make_read_only(root: Path) -> None:
    for path in sorted(root.rglob("*")):
        if path.is_dir():
            path.chmod(0o555)
        elif path.is_file():
            path.chmod(0o555 if file_mode(path) & 0o111 else 0o444)
        else:
            fail("release installation contains a non-regular entry")
    root.chmod(0o555)


def remove_read_only_tree(root: Path) -> None:
    for path in [root, *root.rglob("*")]:
        if path.is_dir():
            path.chmod(0o755)
        elif path.is_file():
            path.chmod(0o644)
    shutil.rmtree(root)


def validate_archive(
    policy: dict[str, Any], archive_path: Path
) -> dict[str, int]:
    archive = archive_path.resolve()
    if not archive.is_file():
        fail(f"release archive is missing: {archive}")
    with tempfile.TemporaryDirectory(prefix="chumrunner-platform-") as directory:
        temporary = Path(directory)
        install_parent = temporary / "install"
        install_parent.mkdir()
        package_root = extract_archive(archive, install_parent)
        expected_prefix = "chumrunner-0.66.0"
        if package_root.name != expected_prefix:
            fail("release archive prefix differs")
        for relative in policy["archive_support"]:
            if not (package_root / safe_relative(relative, "support")).is_file():
                fail(f"release archive omits {relative}")
        binary = package_root / "chumrunner"
        if not binary.is_file() or binary.is_symlink():
            fail("release archive omits its regular executable")
        validate_elf(binary, policy["platform"])

        state_root = temporary / "state"
        state_root.mkdir(mode=0o700)
        work = temporary / "work"
        work.mkdir(mode=0o755)
        make_read_only(package_root)
        work.chmod(0o555)
        install_before = tree_snapshot(package_root)
        work_before = tree_snapshot(work)
        environment = {
            "PATH": "/usr/bin:/bin",
            "LANG": "C",
            "LC_ALL": "C",
            policy["runtime"]["data_environment"]: str(state_root),
            policy["runtime"]["asset_environment"]: str(package_root),
        }
        for index, command in enumerate(
            policy["runtime"]["clean_install_commands"]
        ):
            arguments = [
                str(state_root) if value == "{state}" else value
                for value in command["arguments"]
            ]
            result = subprocess.run(
                [str(binary), *arguments],
                cwd=work,
                env=environment,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                timeout=120,
                check=False,
            )
            if result.returncode != 0:
                fail(
                    f"clean-install command {index} failed: "
                    f"{result.stderr.strip() or result.stdout.strip()}"
                )
            output = result.stdout + result.stderr
            for required in command["required_output"]:
                if required not in output:
                    fail(
                        f"clean-install command {index} output "
                        f"omits {required}"
                    )
        if tree_snapshot(package_root) != install_before:
            fail("read-only release installation changed at runtime")
        if tree_snapshot(work) != work_before:
            fail("read-only working directory changed at runtime")
        runtime_before_uninstall = validate_runtime_state(policy, state_root)
        state_before_uninstall = tree_snapshot(state_root)
        work.chmod(0o755)
        remove_read_only_tree(package_root)
        if package_root.exists():
            fail("release uninstall did not remove the installation")
        if tree_snapshot(state_root) != state_before_uninstall:
            fail("release uninstall changed private runtime state")
        runtime_after_uninstall = validate_runtime_state(policy, state_root)
        if runtime_after_uninstall != runtime_before_uninstall:
            fail("release uninstall did not preserve save bytes")
    return {
        "archive": 1,
        "commands": len(policy["runtime"]["clean_install_commands"]),
        "uninstall": 1,
    }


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
            load_json(args.policy, "release readiness policy")
        )
        report = validate(policy, **load_inputs(project))
        archive_report = {"archive": 0, "uninstall": 0}
        if args.archive:
            archive_report = validate_archive(policy, args.archive)
        elif args.binary:
            if not args.state_root:
                fail("--state-root is required with --binary")
            run_native(policy, args.binary, args.state_root)
        print(
            "PASS release-readiness-policy "
            f"platform={policy['platform']['operating_system']}-"
            f"{policy['platform']['architecture']} "
            f"commands={report['commands']} updates={report['updates']} "
            f"checks={report['checks']:08x} "
            f"state-files={report['state_files']} "
            f"log-bytes={report['log_bytes']} "
            f"archive={archive_report['archive']} "
            f"uninstall={archive_report['uninstall']}"
        )
        return 0
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL release-readiness-policy: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
