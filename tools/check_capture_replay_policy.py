#!/usr/bin/env python3
"""Validate the deterministic scripted gameplay capture."""

from __future__ import annotations

import argparse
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
    "command",
    "document",
    "script",
    "script_crc32",
    "size",
    "ticks",
    "every",
    "frames",
    "distinct_frames",
    "modes",
    "required_modes",
    "digest",
}
MODE_ORDER = (
    "world", "encounter", "matrix", "dialogue", "cinematic", "journal",
    "interlude", "new-game", "character", "inventory", "vendor",
    "services", "terminal",
)
REQUIRED_MODES = ["new-game", "cinematic", "world"]
HEX = re.compile(r"[0-9a-f]{8}\Z")
SUPPORT_PATHS = (
    "docs/capture-replay.md",
    "packaging/capture-replay-policy.json",
    "packaging/capture/traversal.replay",
)
MAKEFILE_TOKENS = (
    "CAPTURE_REPLAY_POLICY := packaging/capture-replay-policy.json",
    "CAPTURE_REPLAY_CHECKER := tools/check_capture_replay_policy.py",
    "test-capture-replay: $(BIN)",
    "capture-replay-policy:",
    "src/main_capture.c",
)
FRAME_LINE = re.compile(
    r"(\d{6}) ([0-9a-f]{8}) capture-(\d{6})\.ppm ([a-z-]+)\Z"
)


def fail(message: str) -> None:
    raise ValueError(message)


def positive(value: object, label: str) -> int:
    if not isinstance(value, int) or isinstance(value, bool) or value <= 0:
        fail(f"{label} must be a positive integer")
    return value


def validate_wiring(root: Path) -> None:
    makefile = (root / "Makefile").read_text(encoding="utf-8")
    missing = [token for token in MAKEFILE_TOKENS if token not in makefile]
    if missing:
        fail(f"capture replay Makefile wiring is missing: {missing}")
    if makefile.count("$(CAPTURE_REPLAY_CHECKER)") < 3:
        fail(
            "capture replay checker is not used by source, test and "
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
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in package_source:
            fail(f"release package omits capture replay support: {path}")
        if not isinstance(required, list) or path not in required:
            fail(f"release provenance omits capture replay support: {path}")


def validate_policy(policy: object, root: Path) -> dict[str, Any]:
    if not isinstance(policy, dict) or set(policy) != ROOT_KEYS:
        fail("capture replay policy keys differ")
    if policy["schema_version"] != 1:
        fail("capture replay schema must be 1")
    if policy["requirement_id"] != "CR-PRESENT-015":
        fail("capture replay must serve CR-PRESENT-015")
    if policy["command"] != "--capture-replay":
        fail("capture replay command differs")
    if not (root / str(policy["document"])).is_file():
        fail("capture replay document is missing")
    script = root / str(policy["script"])
    if not script.is_file():
        fail("capture replay script is missing")
    for key in ("script_crc32", "digest"):
        if not isinstance(policy[key], str) or not HEX.match(policy[key]):
            fail(f"capture replay {key} must be eight lowercase hex digits")
    if f"{zlib.crc32(script.read_bytes()):08x}" != policy["script_crc32"]:
        fail("capture replay script checksum differs")
    size = policy["size"]
    if not isinstance(size, dict) or set(size) != {"width", "height"}:
        fail("capture replay size must name width and height")
    positive(size["width"], "capture width")
    positive(size["height"], "capture height")
    ticks = positive(policy["ticks"], "capture ticks")
    every = positive(policy["every"], "capture interval")
    frames = positive(policy["frames"], "capture frame count")
    if frames != ticks // every:
        fail("capture frame count is not ticks divided by the interval")
    distinct = positive(policy["distinct_frames"], "distinct frame count")
    if distinct > frames:
        fail("distinct frames exceed captured frames")
    if distinct * 2 < frames:
        fail("most captures repeat; the script does not drive play")
    if policy["required_modes"] != REQUIRED_MODES:
        fail("capture replay required modes differ")
    modes = policy["modes"]
    if not isinstance(modes, dict) or any(
        name not in MODE_ORDER for name in modes
    ):
        fail("capture replay names an unknown mode")
    if sum(positive(count, f"{name} frames") for name, count
           in modes.items()) != frames:
        fail("capture replay mode counts do not sum to the frames")
    for name in REQUIRED_MODES:
        if name not in modes:
            fail(f"capture replay never shows required mode: {name}")
    return policy


def parse_manifest(text: str) -> dict[str, Any]:
    lines = text.split("\n")
    if lines[-1] != "":
        fail("capture manifest does not end with a newline")
    lines = lines[:-1]
    if len(lines) < 6 or lines[0] != "chumrunner capture-replay 1":
        fail("capture manifest header differs")
    script = re.fullmatch(r"script ([0-9a-f]{8})", lines[1])
    size = re.fullmatch(r"size (\d+)x(\d+)", lines[2])
    timing = re.fullmatch(
        r"ticks (\d+) every (\d+)(?: from (\d+))?", lines[3]
    )
    footer = re.fullmatch(r"frames (\d+) digest ([0-9a-f]{8})", lines[-1])
    if not script or not size or not timing or not footer:
        fail("capture manifest header differs")
    every = int(timing.group(2))
    first = int(timing.group(3) or every)
    frames = []
    for index, line in enumerate(lines[4:-1], start=1):
        match = FRAME_LINE.fullmatch(line)
        if not match or match.group(1) != match.group(3):
            fail(f"capture manifest frame line differs: {index}")
        if int(match.group(1)) != first + (index - 1) * every:
            fail(f"capture manifest frame tick differs: {index}")
        if match.group(4) not in MODE_ORDER:
            fail(f"capture manifest names an unknown mode: {index}")
        frames.append((match.group(1), match.group(2), match.group(4)))
    if int(footer.group(1)) != len(frames):
        fail("capture manifest frame count differs")
    packed = b"".join(
        int(checksum, 16).to_bytes(4, "little") for _, checksum, _ in frames
    )
    if f"{zlib.crc32(packed):08x}" != footer.group(2):
        fail("capture manifest digest does not cover its frames")
    modes: dict[str, int] = {}
    for _, _, mode in frames:
        modes[mode] = modes.get(mode, 0) + 1
    return {
        "script_crc32": script.group(1),
        "size": {
            "width": int(size.group(1)),
            "height": int(size.group(2)),
        },
        "ticks": int(timing.group(1)),
        "every": every,
        "from": first,
        "frames": len(frames),
        "distinct_frames": len({checksum for _, checksum, _ in frames}),
        "modes": {
            name: modes[name] for name in MODE_ORDER if name in modes
        },
        "digest": footer.group(2),
        "ticks_list": [tick for tick, _, _ in frames],
        "checksums": [checksum for _, checksum, _ in frames],
    }


def expected_output(measured: dict[str, Any]) -> str:
    modes = ",".join(
        f"{name}:{count}" for name, count in measured["modes"].items()
    )
    return (
        f"PASS capture-replay script={measured['script_crc32']} "
        f"ticks={measured['ticks']} frames={measured['frames']} "
        f"digest={measured['digest']} modes={modes}\n"
    )


def compare(policy: dict[str, Any], measured: dict[str, Any]) -> None:
    for key in (
        "script_crc32", "size", "ticks", "every", "frames",
        "distinct_frames", "modes", "digest",
    ):
        if measured[key] != policy[key]:
            fail(f"capture replay {key} disagrees with the native run")


def ppm_frame(path: Path) -> tuple[int, int, str]:
    """Return a capture's size and the CRC-32 of its packed RGBA pixels.

    The renderer's frames are opaque, so the PPM's RGB samples plus an
    alpha of 255 reproduce the bytes the binary hashed.
    """
    magic, dimensions, maximum, pixels = path.read_bytes().split(b"\n", 3)
    if magic != b"P6" or maximum != b"255":
        fail(f"capture format differs: {path.name}")
    width, height = (int(value) for value in dimensions.split())
    if len(pixels) != width * height * 3:
        fail(f"capture pixel data is truncated: {path.name}")
    rgba = bytearray(width * height * 4)
    for channel in range(3):
        rgba[channel::4] = pixels[channel::3]
    rgba[3::4] = b"\xff" * (width * height)
    return width, height, f"{zlib.crc32(rgba):08x}"


def run_capture(binary: Path, script: Path, marker: str) -> tuple[str, str]:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"capture binary does not exist: {binary}")
    environment = os.environ.copy()
    for candidate in (executable.parent, executable.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate)
            break
    else:
        fail("capture replay cannot locate packaged graphics")
    environment.update({"USER": marker, "LOGNAME": marker})
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-capture-{marker}-"
    ) as directory:
        output = Path(directory) / "capture"
        completed = subprocess.run(
            [str(executable), "--capture-replay", str(script.resolve()),
             str(output)],
            cwd=executable.parent,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=300,
        )
        if completed.returncode != 0:
            fail(
                "capture replay failed: "
                f"{completed.stderr.strip() or completed.stdout.strip()}"
            )
        if completed.stderr:
            fail("capture replay wrote unexpected stderr")
        manifest = (output / "manifest.txt").read_text(encoding="utf-8")
        measured = parse_manifest(manifest)
        captures = sorted(path.name for path in output.glob("*.ppm"))
        if captures != [
            f"capture-{tick}.ppm" for tick in measured["ticks_list"]
        ]:
            fail("capture inventory differs from the manifest")
        for name, checksum in zip(captures, measured["checksums"]):
            width, height, actual = ppm_frame(output / name)
            if (width, height) != (
                measured["size"]["width"], measured["size"]["height"]
            ):
                fail(f"capture size differs: {name}")
            if actual != checksum:
                fail(f"capture pixels disagree with the manifest: {name}")
    if completed.stdout != expected_output(measured):
        fail("capture replay output differs from its manifest")
    return manifest, completed.stdout


def validate(policy: object, root: Path, binary: Path) -> dict[str, Any]:
    validate_wiring(root)
    checked = validate_policy(policy, root)
    return replay(checked, root / checked["script"], binary)


def replay(
    checked: dict[str, Any], script: Path, binary: Path
) -> dict[str, Any]:
    first = run_capture(binary, script, "alpha")
    second = run_capture(binary, script, "beta")
    if first != second:
        fail("capture replays are not byte-identical")
    measured = parse_manifest(first[0])
    compare(checked, measured)
    return measured


def archive_replay(
    checked: dict[str, Any], archive_path: Path
) -> dict[str, Any]:
    """Replay the packaged script with the packaged executable."""
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-capture-archive-"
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
                *(f"{root_name}/{path}" for path in SUPPORT_PATHS),
            }
            if not required.issubset(names):
                fail("archive omits capture replay runtime or support")
            for member in members:
                output = destination / member.name
                output.parent.mkdir(parents=True, exist_ok=True)
                stream = archive.extractfile(member)
                if stream is None:
                    fail(f"archive member cannot be read: {member.name}")
                output.write_bytes(stream.read())
                output.chmod(member.mode & 0o777)
        packaged = destination / root_name
        return replay(
            checked, packaged / checked["script"], packaged / "chumrunner"
        )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    replays = 0
    try:
        policy = json.loads(args.policy.read_text(encoding="utf-8"))
        validate_wiring(root)
        measured = validate_policy(policy, root)
        if args.binary:
            measured = replay(measured, root / measured["script"],
                              args.binary)
            replays += 2
        if args.archive:
            measured = archive_replay(policy, args.archive)
            replays += 2
    except (
        OSError,
        ValueError,
        json.JSONDecodeError,
        subprocess.SubprocessError,
        tarfile.TarError,
    ) as error:
        print(f"FAIL capture-replay-policy: {error}", file=sys.stderr)
        return 1
    modes = ",".join(
        f"{name}:{count}" for name, count in measured["modes"].items()
    )
    print(
        "PASS capture-replay-policy "
        f"frames={measured['frames']} "
        f"distinct={measured['distinct_frames']} modes={modes} "
        f"digest={measured['digest']} replays={replays}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
