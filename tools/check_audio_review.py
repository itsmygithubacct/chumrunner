#!/usr/bin/env python3
"""Validate waveform metrics and the complete audio audition playlist."""

from __future__ import annotations

import argparse
from array import array
import hashlib
import io
import json
import math
from pathlib import Path, PurePosixPath
import re
import sys
import tarfile
from typing import Any
import wave


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "contract",
    "inventory",
    "format",
    "thresholds",
    "audition",
    "automated_test",
    "manual_review",
}
INVENTORY_KEYS = {
    "manifests",
    "wav_files",
    "one_shots",
    "loops",
    "runtime_selected",
    "library_only",
    "procedural_only",
    "recording_backed",
    "recording_inputs",
}
FORMAT_KEYS = {
    "container",
    "encoding",
    "channels",
    "sample_width_bytes",
    "sample_rate_hz",
}
THRESHOLD_KEYS = {
    "duration_tolerance_seconds",
    "manifest_metric_tolerance_db",
    "minimum_peak_dbfs",
    "maximum_peak_dbfs",
    "minimum_rms_dbfs",
    "maximum_rms_dbfs",
    "maximum_absolute_dc_offset_ratio",
    "maximum_clipped_samples",
    "maximum_loop_boundary_step_ratio",
}
AUDITION_KEYS = {
    "playlist",
    "document",
    "format",
    "entries",
    "runtime_tag",
    "library_tag",
    "recording_tag",
    "procedural_tag",
}
AUTOMATED_KEYS = {
    "checker",
    "command",
    "archive_replay",
    "report_sha256",
}
MANUAL_KEYS = {"release_blocking", "devices", "checks"}
SHA256 = re.compile(r"[0-9a-f]{64}\Z")
PROFILE_AUDIO = re.compile(r'"(assets/audio/[^"\n]+\.wav)"')


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict) or set(value) != keys:
        fail(f"{label} schema differs")
    return value


def safe_relative(
    value: object, label: str, *, suffix: str | None = None
) -> PurePosixPath:
    if not isinstance(value, str) or not value:
        fail(f"{label} path is invalid")
    path = PurePosixPath(value)
    if path.is_absolute() or ".." in path.parts or "\\" in value:
        fail(f"{label} path is unsafe")
    if suffix is not None and path.suffix.casefold() != suffix:
        fail(f"{label} path has the wrong suffix")
    return path


def validate_policy(value: object) -> dict[str, Any]:
    root = exact_object(value, ROOT_KEYS, "audio review policy")
    if (
        root["schema_version"] != 1
        or root["requirement_id"] != "CR-PROD-006"
        or root["contract"] != "chumrunner-audio-review-v1"
    ):
        fail("audio review identity differs")

    inventory = exact_object(
        root["inventory"], INVENTORY_KEYS, "audio review inventory"
    )
    manifests = inventory["manifests"]
    if (
        not isinstance(manifests, list)
        or len(manifests) != 6
        or len(set(manifests)) != 6
    ):
        fail("audio review manifest inventory differs")
    for index, manifest in enumerate(manifests):
        safe_relative(
            manifest, f"audio review manifest {index}", suffix=".json"
        )
    expected_counts = {
        "wav_files": 85,
        "one_shots": 64,
        "loops": 21,
        "runtime_selected": 40,
        "library_only": 45,
        "procedural_only": 75,
        "recording_backed": 10,
        "recording_inputs": 29,
    }
    if any(inventory.get(key) != count
           for key, count in expected_counts.items()):
        fail("audio review acceptance counts differ")

    audio_format = exact_object(
        root["format"], FORMAT_KEYS, "audio review format"
    )
    if audio_format != {
        "container": "WAVE",
        "encoding": "PCM",
        "channels": 1,
        "sample_width_bytes": 2,
        "sample_rate_hz": 44100,
    }:
        fail("audio review format differs")

    thresholds = exact_object(
        root["thresholds"], THRESHOLD_KEYS, "audio review thresholds"
    )
    expected_thresholds = {
        "duration_tolerance_seconds": 0.00051,
        "manifest_metric_tolerance_db": 0.0015,
        "minimum_peak_dbfs": -15.1,
        "maximum_peak_dbfs": -0.45,
        "minimum_rms_dbfs": -26.5,
        "maximum_rms_dbfs": -11.7,
        "maximum_absolute_dc_offset_ratio": 0.02,
        "maximum_clipped_samples": 0,
        "maximum_loop_boundary_step_ratio": 0.19,
    }
    if thresholds != expected_thresholds:
        fail("audio review thresholds differ")

    audition = exact_object(
        root["audition"], AUDITION_KEYS, "audio review audition"
    )
    if audition != {
        "playlist": "docs/audio-review.m3u8",
        "document": "docs/audio-review.md",
        "format": "extended-m3u-utf8",
        "entries": 85,
        "runtime_tag": "RUNTIME",
        "library_tag": "LIBRARY",
        "recording_tag": "RECORDING",
        "procedural_tag": "PROCEDURAL",
    }:
        fail("audio review audition contract differs")

    automated = exact_object(
        root["automated_test"], AUTOMATED_KEYS, "audio review automation"
    )
    if (
        automated["checker"] != "tools/check_audio_review.py"
        or automated["command"] != "make test-audio-review"
        or automated["archive_replay"] is not True
        or not isinstance(automated["report_sha256"], str)
        or SHA256.fullmatch(automated["report_sha256"]) is None
    ):
        fail("audio review automation differs")

    manual = exact_object(
        root["manual_review"], MANUAL_KEYS, "audio review manual contract"
    )
    if manual != {
        "release_blocking": True,
        "devices": [
            "headphones",
            "stereo-speakers",
            "integrated-speakers",
        ],
        "checks": [
            "identity-and-intelligibility",
            "relative-loudness",
            "loop-seams",
            "transition-and-ducking",
            "recording-layer-cohesion",
            "missing-device-fallback",
        ],
    }:
        fail("audio review manual contract differs")
    return root


def load_json_bytes(payload: bytes, label: str) -> object:
    try:
        return json.loads(payload.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ValueError(f"{label} is not readable JSON") from error


def artifact_inventory(
    manifest_payloads: dict[str, bytes],
    manifest_paths: list[str],
) -> dict[str, dict[str, Any]]:
    artifacts: dict[str, dict[str, Any]] = {}
    for manifest_path in manifest_paths:
        root = load_json_bytes(
            manifest_payloads[manifest_path], manifest_path
        )
        if not isinstance(root, dict) or not isinstance(
            root.get("artifacts"), list
        ):
            fail(f"audio review manifest is incomplete: {manifest_path}")
        base = PurePosixPath(manifest_path).parent
        for index, artifact in enumerate(root["artifacts"]):
            label = f"{manifest_path} artifact {index}"
            if (
                not isinstance(artifact, dict)
                or type(artifact.get("loop")) is not bool
                or not isinstance(artifact.get("cue"), str)
                or not artifact["cue"]
                or not isinstance(artifact.get("duration_seconds"), (int, float))
                or not isinstance(artifact.get("peak_dbfs"), (int, float))
                or not isinstance(artifact.get("rms_dbfs"), (int, float))
                or not isinstance(artifact.get("sources"), list)
                or not all(
                    isinstance(source, str) and source
                    for source in artifact["sources"]
                )
                or not isinstance(artifact.get("sha256"), str)
                or SHA256.fullmatch(artifact["sha256"]) is None
            ):
                fail(f"{label} metrics are incomplete")
            relative = safe_relative(
                artifact.get("file"), label, suffix=".wav"
            )
            path = (base / relative).as_posix()
            if path in artifacts:
                fail(f"duplicate audio review artifact: {path}")
            artifacts[path] = {
                "path": path,
                "cue": artifact["cue"],
                "loop": artifact["loop"],
                "duration_seconds": float(artifact["duration_seconds"]),
                "peak_dbfs": float(artifact["peak_dbfs"]),
                "rms_dbfs": float(artifact["rms_dbfs"]),
                "sources": list(artifact["sources"]),
                "sha256": artifact["sha256"],
            }
    return artifacts


def runtime_paths(profile_source: str, expected: int) -> list[str]:
    paths = PROFILE_AUDIO.findall(profile_source)
    if len(paths) != expected or len(set(paths)) != expected:
        fail("audio review runtime selection differs")
    return paths


def dbfs(value: float) -> float:
    return 20.0 * math.log10(value) if value > 0.0 else -math.inf


def inspect_wave(
    payload: bytes,
    artifact: dict[str, Any],
    policy: dict[str, Any],
) -> dict[str, int]:
    path = artifact["path"]
    try:
        with wave.open(io.BytesIO(payload), "rb") as stream:
            if (
                stream.getcomptype() != "NONE"
                or stream.getnchannels() != policy["format"]["channels"]
                or stream.getsampwidth()
                != policy["format"]["sample_width_bytes"]
                or stream.getframerate()
                != policy["format"]["sample_rate_hz"]
            ):
                fail(f"audio review WAV format differs: {path}")
            frames = stream.getnframes()
            raw = stream.readframes(frames)
    except (EOFError, wave.Error) as error:
        raise ValueError(
            f"audio review WAV is unreadable: {path}"
        ) from error
    samples = array("h")
    samples.frombytes(raw)
    if sys.byteorder != "little":
        samples.byteswap()
    if frames <= 0 or len(samples) != frames:
        fail(f"audio review WAV sample count differs: {path}")

    peak_sample = max(abs(sample) for sample in samples)
    square_sum = sum(sample * sample for sample in samples)
    peak = dbfs(peak_sample / 32768.0)
    rms = dbfs(math.sqrt(square_sum / frames) / 32768.0)
    dc_offset = abs(sum(samples) / frames) / 32768.0
    clipped = sum(
        1 for sample in samples if sample <= -32768 or sample >= 32767
    )
    loop_step = (
        abs(samples[0] - samples[-1]) / max(1, peak_sample)
        if artifact["loop"] else 0.0
    )
    duration = frames / policy["format"]["sample_rate_hz"]
    thresholds = policy["thresholds"]

    if (
        abs(duration - artifact["duration_seconds"])
        > thresholds["duration_tolerance_seconds"]
    ):
        fail(f"audio review duration metric differs: {path}")
    if (
        abs(peak - artifact["peak_dbfs"])
        > thresholds["manifest_metric_tolerance_db"]
        or abs(rms - artifact["rms_dbfs"])
        > thresholds["manifest_metric_tolerance_db"]
    ):
        fail(f"audio review manifest level metric differs: {path}")
    if not (
        thresholds["minimum_peak_dbfs"]
        <= peak
        <= thresholds["maximum_peak_dbfs"]
    ):
        fail(f"audio review peak threshold failed: {path}")
    if not (
        thresholds["minimum_rms_dbfs"]
        <= rms
        <= thresholds["maximum_rms_dbfs"]
    ):
        fail(f"audio review RMS threshold failed: {path}")
    if dc_offset > thresholds["maximum_absolute_dc_offset_ratio"]:
        fail(f"audio review DC-offset threshold failed: {path}")
    if clipped > thresholds["maximum_clipped_samples"]:
        fail(f"audio review clipping threshold failed: {path}")
    if (
        artifact["loop"]
        and loop_step > thresholds["maximum_loop_boundary_step_ratio"]
    ):
        fail(f"audio review loop-boundary threshold failed: {path}")
    return {
        "frames": frames,
        "peak_mdbfs": int(round(peak * 1000.0)),
        "rms_mdbfs": int(round(rms * 1000.0)),
        "dc_offset_ppm": int(round(dc_offset * 1_000_000.0)),
        "clipped_samples": clipped,
        "loop_step_ppm": int(round(loop_step * 1_000_000.0)),
    }


def playlist_source(
    artifacts: dict[str, dict[str, Any]],
    selected: list[str],
    policy: dict[str, Any],
) -> str:
    audition = policy["audition"]
    selected_set = set(selected)
    ordered = selected + sorted(set(artifacts) - selected_set)
    lines = [
        "#EXTM3U",
        (
            "#CHUMRUNNER-AUDIO-REVIEW v1 "
            f"runtime={len(selected)} "
            f"library={len(artifacts) - len(selected)} "
            f"recording={sum(bool(item['sources']) for item in artifacts.values())} "
            f"procedural={sum(not item['sources'] for item in artifacts.values())} "
            f"loops={sum(item['loop'] for item in artifacts.values())}"
        ),
    ]
    for path in ordered:
        artifact = artifacts[path]
        selection = (
            audition["runtime_tag"]
            if path in selected_set else audition["library_tag"]
        )
        source = (
            audition["recording_tag"]
            if artifact["sources"] else audition["procedural_tag"]
        )
        lines.append(
            f"#EXTINF:{artifact['duration_seconds']:.6f},"
            f"[{selection}] [{source}] {artifact['cue']}"
        )
        lines.append(f"../{path}")
    return "\n".join(lines) + "\n"


def report_hash(records: list[dict[str, Any]]) -> str:
    payload = json.dumps(
        records, ensure_ascii=True, separators=(",", ":"), sort_keys=True
    ).encode("ascii")
    return hashlib.sha256(payload).hexdigest()


def require_tokens(source: str, tokens: tuple[str, ...], label: str) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def validate_project_wiring(
    root: Path, policy_path: Path, policy: dict[str, Any]
) -> None:
    policy_relative = policy_path.resolve().relative_to(root).as_posix()
    evidence = {
        policy_relative,
        policy["audition"]["document"],
        policy["audition"]["playlist"],
        policy["automated_test"]["checker"],
        "tests/test_audio_review_policy.py",
    }
    profile = json.loads(
        (root / "packaging/full-parity-profile.json").read_text(
            encoding="utf-8"
        )
    )
    requirements = profile.get("requirements")
    matches = [
        item
        for item in requirements
        if isinstance(item, dict) and item.get("id") == "CR-PROD-006"
    ] if isinstance(requirements, list) else []
    if (
        len(matches) != 1
        or matches[0].get("status") != "DONE"
        or not evidence.issubset(set(matches[0].get("evidence", [])))
    ):
        fail("audio review parity evidence differs")

    provenance = json.loads(
        (root / "packaging/release-provenance.json").read_text(
            encoding="utf-8"
        )
    )
    required = provenance.get("required_archive_paths")
    if (
        not isinstance(required, list)
        or not {
            policy_relative,
            policy["audition"]["document"],
            policy["audition"]["playlist"],
        }.issubset(set(required))
    ):
        fail("audio review release provenance differs")

    require_tokens(
        (root / "Makefile").read_text(encoding="utf-8"),
        (
            "AUDIO_REVIEW_POLICY := packaging/audio-review-policy.json",
            "AUDIO_REVIEW_CHECKER := tools/check_audio_review.py",
            "test-audio-review:",
            "audio-review-policy:",
            "--archive $(DIST_ARCHIVE)",
        ),
        "audio review Makefile",
    )
    require_tokens(
        (root / "tools/package_release.py").read_text(encoding="utf-8"),
        (
            '"docs/audio-review.md"',
            '"docs/audio-review.m3u8"',
            '"packaging/audio-review-policy.json"',
        ),
        "audio review package",
    )
    require_tokens(
        (root / "README.md").read_text(encoding="utf-8"),
        (
            "`packaging/audio-review-policy.json`",
            "`make test-audio-review`",
            "`docs/audio-review.m3u8`",
            "Physical listening remains a separate",
        ),
        "audio review README",
    )
    require_tokens(
        (root / policy["audition"]["document"]).read_text(encoding="utf-8"),
        (
            "make test-audio-review",
            "40/45 runtime/library split",
            "75/10 procedural/recording split",
            "Physical listening remains release-blocking",
        ),
        "audio review document",
    )


def inspect_inventory(
    blobs: dict[str, bytes],
    policy: dict[str, Any],
    selected: list[str],
) -> tuple[dict[str, int | str], str]:
    manifest_paths = policy["inventory"]["manifests"]
    artifacts = artifact_inventory(blobs, manifest_paths)
    selected_set = set(selected)
    if (
        len(artifacts) != policy["inventory"]["wav_files"]
        or not selected_set.issubset(artifacts)
    ):
        fail("audio review artifact inventory differs")
    loops = sum(artifact["loop"] for artifact in artifacts.values())
    recording = sum(bool(artifact["sources"])
                    for artifact in artifacts.values())
    sources = {
        source
        for artifact in artifacts.values()
        for source in artifact["sources"]
    }
    expected = policy["inventory"]
    if (
        loops != expected["loops"]
        or len(artifacts) - loops != expected["one_shots"]
        or len(selected) != expected["runtime_selected"]
        or len(artifacts) - len(selected) != expected["library_only"]
        or recording != expected["recording_backed"]
        or len(artifacts) - recording != expected["procedural_only"]
        or len(sources) != expected["recording_inputs"]
    ):
        fail("audio review classification counts differ")

    records: list[dict[str, Any]] = []
    max_dc = 0
    max_loop_step = 0
    for path in sorted(artifacts):
        artifact = artifacts[path]
        payload = blobs.get(path)
        if payload is None:
            fail(f"audio review WAV is missing: {path}")
        if hashlib.sha256(payload).hexdigest() != artifact["sha256"]:
            fail(f"audio review WAV checksum differs: {path}")
        metrics = inspect_wave(payload, artifact, policy)
        max_dc = max(max_dc, metrics["dc_offset_ppm"])
        max_loop_step = max(max_loop_step, metrics["loop_step_ppm"])
        records.append(
            {
                "path": path,
                "cue": artifact["cue"],
                "sha256": artifact["sha256"],
                "sources": artifact["sources"],
                "runtime": path in selected_set,
                "recording": bool(artifact["sources"]),
                "loop": artifact["loop"],
                **metrics,
            }
        )
    digest = report_hash(records)
    expected_playlist = playlist_source(artifacts, selected, policy)
    playlist_path = policy["audition"]["playlist"]
    try:
        actual_playlist = blobs[playlist_path].decode("utf-8")
    except (KeyError, UnicodeDecodeError) as error:
        raise ValueError("audio review playlist is missing or invalid") from error
    if actual_playlist != expected_playlist:
        fail("audio review playlist is stale")
    return {
        "wavs": len(artifacts),
        "runtime": len(selected),
        "library": len(artifacts) - len(selected),
        "loops": loops,
        "recording": recording,
        "procedural": len(artifacts) - recording,
        "inputs": len(sources),
        "max_dc_ppm": max_dc,
        "max_loop_step_ppm": max_loop_step,
        "report_sha256": digest,
    }, expected_playlist


def source_blobs(root: Path, policy: dict[str, Any]) -> dict[str, bytes]:
    paths = {
        *policy["inventory"]["manifests"],
        policy["audition"]["playlist"],
    }
    manifests = {
        path: (root / safe_relative(path, "audio review source")).read_bytes()
        for path in policy["inventory"]["manifests"]
    }
    artifacts = artifact_inventory(
        manifests, policy["inventory"]["manifests"]
    )
    paths.update(artifacts)
    return {
        path: (root / safe_relative(path, "audio review source")).read_bytes()
        for path in paths
    }


def archive_blobs(path: Path) -> tuple[dict[str, bytes], str]:
    files: dict[str, bytes] = {}
    prefixes: set[str] = set()
    try:
        archive = tarfile.open(path, mode="r:gz")
    except (OSError, tarfile.TarError) as error:
        raise ValueError(f"audio review archive is unreadable: {path}") from error
    with archive:
        for member in archive.getmembers():
            logical = PurePosixPath(member.name)
            if (
                logical.is_absolute()
                or ".." in logical.parts
                or len(logical.parts) < 2
                or not member.isfile()
            ):
                fail(f"unsafe audio review archive member: {member.name}")
            prefixes.add(logical.parts[0])
            relative = PurePosixPath(*logical.parts[1:]).as_posix()
            if relative in files:
                fail(f"duplicate audio review archive member: {relative}")
            stream = archive.extractfile(member)
            if stream is None:
                fail(f"unreadable audio review archive member: {relative}")
            files[relative] = stream.read()
    if len(prefixes) != 1:
        fail("audio review archive must have one top-level prefix")
    return files, next(iter(prefixes))


def check(
    policy_path: Path,
    project_root: Path,
    archive_path: Path | None = None,
    *,
    enforce_report_hash: bool = True,
) -> tuple[dict[str, int | str], dict[str, int | str] | None, str]:
    root = project_root.resolve()
    policy = validate_policy(
        json.loads(policy_path.resolve().read_text(encoding="utf-8"))
    )
    validate_project_wiring(root, policy_path, policy)
    profile = (root / "src/profile.c").read_text(encoding="utf-8")
    selected = runtime_paths(
        profile, policy["inventory"]["runtime_selected"]
    )
    source, playlist = inspect_inventory(
        source_blobs(root, policy), policy, selected
    )
    if (
        enforce_report_hash
        and source["report_sha256"]
        != policy["automated_test"]["report_sha256"]
    ):
        fail("audio review technical report hash differs")

    archive_report = None
    if archive_path is not None:
        archive_files, prefix = archive_blobs(archive_path.resolve())
        for support in (
            policy_path.resolve().relative_to(root).as_posix(),
            policy["audition"]["document"],
            policy["audition"]["playlist"],
            *policy["inventory"]["manifests"],
        ):
            if archive_files.get(support) != (root / support).read_bytes():
                fail(f"archived audio review support differs: {support}")
        archive_report, _ = inspect_inventory(
            archive_files, policy, selected
        )
        archive_report["prefix"] = prefix
        if archive_report["report_sha256"] != source["report_sha256"]:
            fail("archived audio review technical report differs")
    return source, archive_report, playlist


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate Chumrunner's technical audio review"
    )
    parser.add_argument(
        "policy", type=Path, help="path to audio-review-policy.json"
    )
    parser.add_argument(
        "--project-root", type=Path, default=Path(".")
    )
    parser.add_argument("--archive", type=Path)
    parser.add_argument(
        "--write-playlist",
        action="store_true",
        help="regenerate the exact audition playlist before checking",
    )
    args = parser.parse_args()
    try:
        policy = validate_policy(
            json.loads(args.policy.read_text(encoding="utf-8"))
        )
        if args.write_playlist:
            root = args.project_root.resolve()
            manifests = {
                path: (root / path).read_bytes()
                for path in policy["inventory"]["manifests"]
            }
            artifacts = artifact_inventory(
                manifests, policy["inventory"]["manifests"]
            )
            selected = runtime_paths(
                (root / "src/profile.c").read_text(encoding="utf-8"),
                policy["inventory"]["runtime_selected"],
            )
            playlist = playlist_source(artifacts, selected, policy)
            playlist_path = root / policy["audition"]["playlist"]
            playlist_path.write_text(playlist, encoding="utf-8")
        source, archive, _ = check(
            args.policy,
            args.project_root,
            args.archive,
            enforce_report_hash=not args.write_playlist,
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"FAIL audio-review: {error}", file=sys.stderr)
        return 1
    archive_text = (
        f" archive={archive['wavs']} prefix={archive['prefix']}"
        if archive is not None else ""
    )
    print(
        "PASS audio-review "
        f"wavs={source['wavs']} runtime={source['runtime']} "
        f"library={source['library']} loops={source['loops']} "
        f"recording={source['recording']} "
        f"procedural={source['procedural']} inputs={source['inputs']} "
        f"max_dc_ppm={source['max_dc_ppm']} "
        f"max_loop_step_ppm={source['max_loop_step_ppm']} "
        f"report={source['report_sha256']}{archive_text}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
