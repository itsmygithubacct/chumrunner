#!/usr/bin/env python3
"""Validate the store capture manifest against the build that renders it.

The store screenshots, the trailer stills and the trailer clips are frames
from the game's own renderer. The manifest names the fixture frame or the
replay script behind each one and locks its pixels; with --binary or
--archive the checker renders them again and requires the same pixels, so
a build whose screens have moved on can no longer claim the store media.
The delivery files themselves are scaled and encoded outside this tree;
their SHA-256 values are recorded for the production record.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile
from typing import Any
import zlib


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "document",
    "release",
    "capture_revision",
    "capture_executable_sha256",
    "native_size",
    "delivery",
    "screenshots",
    "trailer",
}
DELIVERY_KEYS = {"width", "height", "filter", "converter"}
SCREENSHOT_KEYS = {
    "file", "subject", "command", "frame", "native_sha256",
    "delivery_sha256",
}
TRAILER_KEYS = {
    "master", "master_sha256", "width", "height", "fps",
    "duration_seconds", "clips", "stills",
}
CLIP_KEYS = {
    "script", "script_crc32", "from", "ticks", "frames", "digest",
    "segment_sha256",
}
# Fixture entry points and the output prefix each one is given.
FIXTURES = {
    "--render-test": "core.ppm",
    "--matrix-ui-test": "matrix",
    "--equipment-preview-test": "equipment",
    "--conversation-ui-test": "conversation",
}
REQUIRED_SCREENSHOTS = 6
REQUIRED_CLIPS = 1
HEX8 = re.compile(r"[0-9a-f]{8}\Z")
HEX40 = re.compile(r"[0-9a-f]{40}\Z")
HEX64 = re.compile(r"[0-9a-f]{64}\Z")
DELIVERY_FILE = re.compile(r"[0-9]{2}-[a-z0-9-]+\.png\Z")
CLIP_SCRIPT = re.compile(r"packaging/capture/trailer/[0-9]{2}-[a-z-]+\.replay\Z")
MAKEFILE_TOKENS = (
    "STORE_CAPTURE_CHECKER := tools/check_store_capture_policy.py",
    "test-store-capture: $(BIN)",
    "store-capture-policy:",
)
CAPTURE_CHECKER = Path(__file__).resolve().with_name(
    "check_capture_replay_policy.py"
)


def load_capture() -> Any:
    spec = importlib.util.spec_from_file_location(
        "check_capture_replay_policy", CAPTURE_CHECKER
    )
    if spec is None or spec.loader is None:
        raise ImportError("capture replay checker cannot be loaded")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CAPTURE = load_capture()


def fail(message: str) -> None:
    raise ValueError(message)


def positive(value: object, label: str) -> int:
    if not isinstance(value, int) or isinstance(value, bool) or value <= 0:
        fail(f"{label} must be a positive integer")
    return value


def exact(value: object, keys: set[str], label: str) -> dict[str, Any]:
    if not isinstance(value, dict) or set(value) != keys:
        fail(f"{label} keys differ")
    return value


def digest(value: object, pattern: re.Pattern[str], label: str) -> str:
    if not isinstance(value, str) or not pattern.match(value):
        fail(f"{label} is not a lowercase hex digest")
    return value


def support_paths(policy: dict[str, Any], policy_path: str) -> list[str]:
    return [
        str(policy["document"]),
        policy_path,
        *(str(clip["script"]) for clip in policy["trailer"]["clips"]),
    ]


def validate_wiring(
    root: Path, policy: dict[str, Any], policy_path: str
) -> None:
    makefile = (root / "Makefile").read_text(encoding="utf-8")
    tokens = (
        *MAKEFILE_TOKENS,
        f"STORE_CAPTURE_POLICY := {policy_path}",
        f"chumrunner-{policy['release']}.tar.gz",
    )
    missing = [token for token in tokens if token not in makefile]
    if missing:
        fail(f"store capture Makefile wiring is missing: {missing}")
    if makefile.count("$(STORE_CAPTURE_CHECKER)") < 3:
        fail(
            "store capture checker is not used by source, test and "
            "archive gates"
        )
    package_source = (root / "tools/package_release.py").read_text(
        encoding="utf-8"
    )
    provenance = json.loads(
        (root / "packaging/release-provenance.json").read_text(
            encoding="utf-8"
        )
    )
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict) else None
    )
    for path in support_paths(policy, policy_path):
        if f'"{path}"' not in package_source:
            fail(f"release package omits store capture support: {path}")
        if not isinstance(required, list) or path not in required:
            fail(f"release provenance omits store capture support: {path}")


def validate_frame_entry(
    entry: object, keys: set[str], label: str
) -> dict[str, Any]:
    checked = exact(entry, keys, label)
    if not isinstance(checked["file"], str) or not DELIVERY_FILE.match(
        checked["file"]
    ):
        fail(f"{label} delivery file name differs")
    if checked["command"] not in FIXTURES:
        fail(f"{label} names an unknown capture fixture")
    prefix = FIXTURES[checked["command"]]
    frame = checked["frame"]
    if (
        not isinstance(frame, str)
        or not frame.startswith(f"{prefix}.")
        or not frame.endswith(".ppm")
        or "/" in frame
    ):
        fail(f"{label} frame is not an output of {checked['command']}")
    digest(checked["native_sha256"], HEX64, f"{label} native frame")
    digest(checked["delivery_sha256"], HEX64, f"{label} delivery file")
    return checked


def validate_policy(
    policy: object, root: Path, policy_path: str
) -> dict[str, Any]:
    checked = exact(policy, ROOT_KEYS, "store capture policy")
    if checked["schema_version"] != 1:
        fail("store capture schema must be 1")
    if checked["requirement_id"] != "CR-PRESENT-015":
        fail("store capture must serve CR-PRESENT-015")
    if not isinstance(checked["release"], str) or not re.fullmatch(
        r"[0-9]+\.[0-9]+\.[0-9]+", checked["release"]
    ):
        fail("store capture release must be a version")
    if policy_path != f"packaging/store-capture-{checked['release']}.json":
        fail("store capture manifest is not named for its release")
    if not (root / str(checked["document"])).is_file():
        fail("store capture document is missing")
    digest(checked["capture_revision"], HEX40, "capture revision")
    digest(
        checked["capture_executable_sha256"], HEX64, "capture executable"
    )
    size = exact(checked["native_size"], {"width", "height"}, "native size")
    width = positive(size["width"], "native width")
    height = positive(size["height"], "native height")
    delivery = exact(checked["delivery"], DELIVERY_KEYS, "delivery")
    if (
        delivery["width"] != width * 2
        or delivery["height"] != height * 2
        or delivery["filter"] != "point"
    ):
        fail("delivery is not the native frame scaled 2x with point sampling")
    if not isinstance(delivery["converter"], str) or not delivery[
        "converter"
    ].strip():
        fail("delivery converter is not recorded")

    screenshots = checked["screenshots"]
    if not isinstance(screenshots, list) or len(
        screenshots
    ) < REQUIRED_SCREENSHOTS:
        fail(
            f"store capture needs {REQUIRED_SCREENSHOTS} screenshots"
        )
    for index, entry in enumerate(screenshots, start=1):
        shot = validate_frame_entry(
            entry, SCREENSHOT_KEYS, f"screenshot {index}"
        )
        if not isinstance(shot["subject"], str) or not shot[
            "subject"
        ].strip():
            fail(f"screenshot {index} has no subject")
    files = [shot["file"] for shot in screenshots]
    if len(set(files)) != len(files) or files != sorted(files):
        fail("screenshot files must be unique and in sequence order")
    if len({shot["native_sha256"] for shot in screenshots}) != len(files):
        fail("two screenshots lock the same native frame")

    trailer = exact(checked["trailer"], TRAILER_KEYS, "trailer")
    if not isinstance(trailer["master"], str) or not trailer[
        "master"
    ].endswith(".mp4"):
        fail("trailer master must be an MP4 file")
    digest(trailer["master_sha256"], HEX64, "trailer master")
    if trailer["width"] != delivery["width"] or trailer[
        "height"
    ] != delivery["height"]:
        fail("trailer master is not the delivery size")
    positive(trailer["fps"], "trailer frame rate")
    duration = trailer["duration_seconds"]
    if (
        not isinstance(duration, (int, float))
        or isinstance(duration, bool)
        or duration <= 0
    ):
        fail("trailer duration must be positive")
    clips = trailer["clips"]
    if not isinstance(clips, list) or len(clips) < REQUIRED_CLIPS:
        fail("trailer records no gameplay clip")
    scripts = []
    for index, entry in enumerate(clips, start=1):
        clip = exact(entry, CLIP_KEYS, f"clip {index}")
        if not isinstance(clip["script"], str) or not CLIP_SCRIPT.match(
            clip["script"]
        ):
            fail(f"clip {index} script is not a trailer replay")
        script = root / clip["script"]
        if not script.is_file():
            fail(f"clip {index} script is missing")
        crc = digest(clip["script_crc32"], HEX8, f"clip {index} script")
        if f"{zlib.crc32(script.read_bytes()):08x}" != crc:
            fail(f"clip {index} script checksum differs")
        first = positive(clip["from"], f"clip {index} first tick")
        ticks = positive(clip["ticks"], f"clip {index} ticks")
        frames = positive(clip["frames"], f"clip {index} frames")
        if first > ticks or frames != ticks - first + 1:
            fail(f"clip {index} does not capture every tick it spans")
        digest(clip["digest"], HEX8, f"clip {index} digest")
        digest(clip["segment_sha256"], HEX64, f"clip {index} segment")
        scripts.append(clip["script"])
    if len(set(scripts)) != len(scripts) or scripts != sorted(scripts):
        fail("clip scripts must be unique and in cut order")
    stills = trailer["stills"]
    if not isinstance(stills, list):
        fail("trailer stills must be a list")
    for index, entry in enumerate(stills, start=1):
        validate_frame_entry(
            entry, SCREENSHOT_KEYS - {"subject"}, f"still {index}"
        )
    return checked


def asset_environment(executable: Path) -> dict[str, str]:
    environment = os.environ.copy()
    for candidate in (executable.parent, executable.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate)
            return environment
    fail("store capture cannot locate packaged graphics")
    return environment


def fixture_frames(
    binary: Path, entries: list[dict[str, Any]]
) -> dict[str, str]:
    """Render each fixture the entries use and hash the frames they name."""
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"store capture binary does not exist: {binary}")
    environment = asset_environment(executable)
    hashes: dict[str, str] = {}
    commands = sorted({entry["command"] for entry in entries})
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-store-capture-"
    ) as directory:
        output = Path(directory)
        for command in commands:
            completed = subprocess.run(
                [str(executable), command,
                 str(output / FIXTURES[command])],
                cwd=executable.parent,
                env=environment,
                check=False,
                capture_output=True,
                text=True,
                timeout=600,
            )
            if completed.returncode != 0:
                fail(
                    f"store capture fixture failed: {command}: "
                    f"{completed.stderr.strip() or completed.stdout.strip()}"
                )
        for entry in entries:
            frame = output / entry["frame"]
            if not frame.is_file():
                fail(f"store capture fixture omits {entry['frame']}")
            hashes[entry["frame"]] = hashlib.sha256(
                frame.read_bytes()
            ).hexdigest()
    return hashes


def verify(
    checked: dict[str, Any], root: Path, binary: Path
) -> dict[str, int]:
    """Render every locked frame and clip again with BINARY."""
    entries = [*checked["screenshots"], *checked["trailer"]["stills"]]
    hashes = fixture_frames(binary, entries)
    for entry in entries:
        if hashes[entry["frame"]] != entry["native_sha256"]:
            fail(
                f"{entry['file']} no longer matches the build: "
                f"{entry['frame']}"
            )
    size = checked["native_size"]
    for clip in checked["trailer"]["clips"]:
        manifest, _ = CAPTURE.run_capture(
            binary, root / clip["script"], "store"
        )
        measured = CAPTURE.parse_manifest(manifest)
        if measured["size"] != size or measured["every"] != 1:
            fail(f"{clip['script']} does not capture native frames")
        for key in ("script_crc32", "from", "ticks", "frames", "digest"):
            if measured[key] != clip[key]:
                fail(
                    f"{clip['script']} no longer matches the build: {key}"
                )
    return {
        "frames": len(entries),
        "clips": len(checked["trailer"]["clips"]),
    }


def archive_verify(
    checked: dict[str, Any], policy_path: str, archive_path: Path
) -> dict[str, int]:
    """Verify the store media with the packaged executable and files."""
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-store-archive-"
    ) as directory:
        destination = Path(directory)
        with tarfile.open(archive_path, mode="r:gz") as archive:
            members = archive.getmembers()
            roots: set[str] = set()
            for member in members:
                parts = Path(member.name).parts
                if (
                    Path(member.name).is_absolute()
                    or ".." in parts
                    or len(parts) < 2
                    or not member.isfile()
                ):
                    fail(f"unsafe archive member: {member.name}")
                roots.add(parts[0])
            if len(roots) != 1:
                fail("archive must have one release root")
            root_name = next(iter(roots))
            names = {member.name for member in members}
            required = {
                f"{root_name}/chumrunner",
                *(f"{root_name}/{path}"
                  for path in support_paths(checked, policy_path)),
            }
            if not required.issubset(names):
                fail("archive omits store capture runtime or support")
            for member in members:
                output = destination / member.name
                output.parent.mkdir(parents=True, exist_ok=True)
                stream = archive.extractfile(member)
                if stream is None:
                    fail(f"archive member cannot be read: {member.name}")
                output.write_bytes(stream.read())
                output.chmod(member.mode & 0o777)
        packaged = destination / root_name
        packaged_policy = json.loads(
            (packaged / policy_path).read_text(encoding="utf-8")
        )
        if packaged_policy != checked:
            fail("archived store capture manifest differs from the tree")
        return verify(checked, packaged, packaged / "chumrunner")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    renders = 0
    try:
        policy_path = args.policy.resolve().relative_to(root).as_posix()
        policy = json.loads(args.policy.read_text(encoding="utf-8"))
        checked = validate_policy(policy, root, policy_path)
        validate_wiring(root, checked, policy_path)
        if args.binary:
            verify(checked, root, args.binary)
            renders += 1
        if args.archive:
            archive_verify(checked, policy_path, args.archive)
            renders += 1
    except (
        ImportError,
        OSError,
        ValueError,
        json.JSONDecodeError,
        subprocess.SubprocessError,
        tarfile.TarError,
    ) as error:
        print(f"FAIL store-capture-policy: {error}", file=sys.stderr)
        return 1
    trailer = checked["trailer"]
    print(
        "PASS store-capture-policy "
        f"release={checked['release']} "
        f"screenshots={len(checked['screenshots'])} "
        f"clips={len(trailer['clips'])} stills={len(trailer['stills'])} "
        f"frames={sum(clip['frames'] for clip in trailer['clips'])} "
        f"renders={renders}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
