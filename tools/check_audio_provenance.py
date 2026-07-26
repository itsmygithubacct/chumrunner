#!/usr/bin/env python3
"""Validate every shipped audio recipe, source chain, and archive member."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
import tarfile
from typing import Any
import wave


SHA256 = re.compile(r"[0-9a-f]{64}\Z")
GIT_REVISION = re.compile(r"[0-9a-f]{40}\Z")
AUDIO_EXTENSIONS = frozenset(
    {".wav", ".wave", ".aif", ".aiff", ".flac", ".mp3", ".ogg", ".opus", ".m4a"}
)
ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "audio_root",
    "generator_checkout",
    "recipes",
    "licensed_sources",
    "release",
}
GENERATOR_CHECKOUT_KEYS = {
    "package",
    "version",
    "revision",
}
RECIPE_KEYS = {
    "id",
    "manifest",
    "manifest_sha256",
    "generator",
    "generator_package",
    "generator_version",
    "command",
    "artifact_count",
    "invocation",
}
LICENSED_KEYS = {
    "ledger",
    "ledger_sha256",
    "source_lock",
    "source_lock_sha256",
    "source_lock_collections",
    "transformations",
    "transformations_sha256",
    "allowed_licenses",
    "source_policy",
    "collections",
    "source_inventory",
    "used_sources",
}
RELEASE_KEYS = {
    "source_wavs",
    "recipe_only_wavs",
    "recipe_with_foley_wavs",
    "manifests",
    "reject_untracked_audio",
    "archive_scan",
    "document",
    "make_target",
}
EXPECTED_AUDIO = {
    "sample_rate": 44100,
    "channels": 1,
    "sample_width": 2,
    "encoding": "signed PCM WAV",
}
EXPECTED_GENERATOR_CHECKOUT = {
    "package": "python-sound-generator",
    "version": "0.2.0",
    "revision": "476ea448f9e60ac6a805a77c9d77806c6cf81280",
}
EXPECTED_RECIPE_DATA = {
    "core-noir": {
        "manifest": "assets/audio/core/noir/manifest.json",
        "manifest_sha256": "17494fadb7ccd0c3dd1f814b9d4f188bea12610c26e78d0072b52594a9ecf5fa",
        "generator": "cyberpunk_sound_generator",
        "command": "pack",
        "artifact_count": 64,
        "invocation": [
            "cyberpunk",
            "pack",
            "core",
            "--style",
            "noir",
            "--foley-mix",
            "0.92",
            "--out",
            "assets/audio",
        ],
    },
    "world-ambience": {
        "manifest": "assets/audio/state/world-ambience/manifest.json",
        "manifest_sha256": "83de95cdaadd201f71804d2a7b2ada275e5823d2eefe61deb89425d9c574e286",
        "generator": "environment_ambience_generator",
        "command": "render",
        "artifact_count": 1,
        "invocation": [
            "python-api",
            "python_sound_generator.generators.environment_ambience_generator.render",
            "cue=crowd",
            "seed=911948580004874392",
            "seconds=8.0",
            "intensity=0.55",
            "stem=world_crowd",
        ],
    },
    "world-music": {
        "manifest": "assets/audio/state/world-music/manifest.json",
        "manifest_sha256": "aadf43d604340b8358d47e1d29b91529bae21949c019d47bf8a39c2289d9ad1d",
        "generator": "environment_ambience_generator",
        "command": "render",
        "artifact_count": 1,
        "invocation": [
            "python-api",
            "python_sound_generator.generators.environment_ambience_generator.render",
            "cue=mechanical",
            "seed=1585586603020969056",
            "seconds=8.0",
            "intensity=0.45",
            "stem=world_score",
        ],
    },
    "combat-music": {
        "manifest": "assets/audio/state/combat-music/manifest.json",
        "manifest_sha256": "2123628c8b80274c73d63f3564043ebdd5816d83620541c5e3bebbade7674055",
        "generator": "environment_ambience_generator",
        "command": "render",
        "artifact_count": 1,
        "invocation": [
            "python-api",
            "python_sound_generator.generators.environment_ambience_generator.render",
            "cue=dungeon",
            "seed=5191255562714422063",
            "seconds=12.0",
            "intensity=0.68",
            "stem=combat_score",
        ],
    },
    "matrix-music": {
        "manifest": "assets/audio/state/matrix-music/manifest.json",
        "manifest_sha256": "37a5f944d9df5d00c46d702d7a3ca281dd200be9bfc6d9b05a123743206ae0cc",
        "generator": "environment_ambience_generator",
        "command": "render",
        "artifact_count": 1,
        "invocation": [
            "python-api",
            "python_sound_generator.generators.environment_ambience_generator.render",
            "cue=space",
            "seed=3718998625325908476",
            "seconds=12.0",
            "intensity=0.58",
            "stem=matrix_score",
        ],
    },
    "adaptive-score": {
        "manifest": "assets/audio/adaptive/manifest.json",
        "manifest_sha256": "63659e4e9a573883d63fe0c08fb54dd4058bca22dc3cf27973da1a44196b0fa3",
        "generator": "chumrunner_adaptive_audio_generator",
        "command": "render",
        "artifact_count": 17,
        "invocation": [
            "python3",
            "tools/generate_adaptive_audio.py",
            "--output",
            "assets/audio/adaptive",
        ],
    },
}
EXPECTED_LICENSED = {
    "ledger": "assets/audio/source-provenance.json",
    "ledger_sha256": "7153574901c720ee4d49200928ae67253b6e06ffae216fd9a56b8d6f250cd6cc",
    "source_lock": "assets/audio/recording-source-lock.json",
    "source_lock_sha256": "5643ac69bb81ccf22187deb03d27386c228f213eb782cbe54f17e42382662aa0",
    "source_lock_collections": 8,
    "transformations": "assets/audio/foley-transformations.json",
    "transformations_sha256": "15e952c5fefcd3358b9221fffed2932350c3082615e85219cae99b55afa03e4b",
    "allowed_licenses": ["CC0 1.0", "Public Domain"],
    "source_policy": "CC0 1.0 or public domain only",
    "collections": 6,
    "source_inventory": 42,
    "used_sources": 29,
}
EXPECTED_RELEASE = {
    "source_wavs": 85,
    "recipe_only_wavs": 75,
    "recipe_with_foley_wavs": 10,
    "manifests": 6,
    "reject_untracked_audio": True,
    "archive_scan": True,
    "document": "docs/audio-provenance.md",
    "make_target": "test-audio-provenance",
}
EXPECTED_SOURCE_RECORDS = {
    "computer_sounds_generator/sources/key_cc0.wav": {
        "collection": "Enter Key Press Mechanical Keyboard",
        "author": "alpinemesh",
        "license": "CC0 1.0",
        "source_page": "https://freesound.org/s/627647/",
        "original_file": "627647__alpinemesh__enter-key-press-mechanical-keyboard.wav",
        "original_sha256": "6bd2ee414d9c1a53c508fdb3fb76422acc73fd06d0a55ea1a52c52290ad1c708",
        "operations": [
            "decode",
            "downmix-mono",
            "resample-44100-hz",
            "trim",
            "signed-16-bit-pcm",
            "strip-metadata",
        ],
        "source_start_seconds": 0.0,
        "source_duration_seconds": 0.18275,
        "excerpt_sha256": "e9de4698b3487ba9e84308b76e03aab1824530c51ad758bd1b1c0468c3681c6b",
    },
    "cyberpunk_sound_generator/sources/derjuli_servo_impulse_03.wav": {
        "collection": "ServoMotor.wav",
        "author": "derjuli",
        "license": "CC0 1.0",
        "source_page": "https://freesound.org/people/derjuli/sounds/824121/",
        "original_file": "824121__derjuli__servomotor.wav",
        "original_sha256": "6f4827139a3e1cb45bfcb5a7e0017b24b3861020c366300c269781bdad73102a",
        "operations": [
            "decode",
            "downmix-mono",
            "resample-44100-hz",
            "trim",
            "edge-fade",
            "signed-16-bit-pcm",
            "strip-metadata",
        ],
        "source_start_seconds": 14.31,
        "source_duration_seconds": 0.43,
        "excerpt_sha256": "3894efae8cb57ba6cd354f77f0de55ab4252dfc1680d850614d61a2cd25dae73",
    },
}
EXPECTED_ARTIFACT_USES = {
    "assets/audio/core/noir/interface/terminal_key.wav": {
        "source": "computer_sounds_generator/sources/key_cc0.wav",
        "foley_mix": 0.92,
        "output_sha256": "f1db9257dbcb43b33325c1734f321ea9bf5a91b86c969a923520e5cc74544188",
    },
    "assets/audio/core/noir/cyberware/implant_activate.wav": {
        "source": "cyberpunk_sound_generator/sources/derjuli_servo_impulse_03.wav",
        "foley_mix": 0.92,
        "output_sha256": "76c3d0d14c0a5bff38b0f0729321f2d526168523bc57b2e976c092fd1fd49ccd",
    },
}


class AudioInventory:
    def __init__(
        self,
        *,
        assets: dict[str, str],
        artifact_sources: dict[str, list[str]],
        recipe_only: int,
        with_foley: int,
        manifests: list[str],
        provider_groups: int,
        source_collections: int,
        used_sources: int,
    ) -> None:
        self.assets = assets
        self.artifact_sources = artifact_sources
        self.recipe_only = recipe_only
        self.with_foley = with_foley
        self.manifests = manifests
        self.provider_groups = provider_groups
        self.source_collections = source_collections
        self.used_sources = used_sources


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    if set(value) != keys:
        fail(
            f"{label} fields differ: "
            f"missing={sorted(keys - set(value))} "
            f"extra={sorted(set(value) - keys)}"
        )
    return value


def safe_relative(
    value: object, label: str, *, suffix: str | None = None
) -> PurePosixPath:
    if not isinstance(value, str) or not value:
        fail(f"{label} must be a non-empty path")
    path = PurePosixPath(value)
    if (
        path.is_absolute()
        or ".." in path.parts
        or "." in path.parts
        or "\\" in value
    ):
        fail(f"{label} is unsafe: {value}")
    if suffix is not None and path.suffix.casefold() != suffix:
        fail(f"{label} must end in {suffix}: {value}")
    return path


def valid_sha(value: object, label: str) -> str:
    if not isinstance(value, str) or SHA256.fullmatch(value) is None:
        fail(f"{label} is not a SHA-256")
    return value


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ValueError(f"{label} is not readable JSON: {path}") from error


def validate_policy(value: object) -> dict[str, Any]:
    policy = exact_object(value, ROOT_KEYS, "audio provenance policy")
    if policy["schema_version"] != 2:
        fail("unsupported audio provenance policy schema")
    if policy["requirement_id"] != "CR-PROD-007":
        fail("audio provenance requirement ID differs")
    if policy["audio_root"] != "assets/audio":
        fail("audio provenance root differs")
    generator_checkout = exact_object(
        policy["generator_checkout"],
        GENERATOR_CHECKOUT_KEYS,
        "audio generator checkout",
    )
    if generator_checkout != EXPECTED_GENERATOR_CHECKOUT:
        fail("audio generator checkout contract differs")
    if not GIT_REVISION.fullmatch(generator_checkout["revision"]):
        fail("audio generator revision is invalid")
    recipes = policy["recipes"]
    if not isinstance(recipes, list) or len(recipes) != 6:
        fail("audio provenance recipes must contain six records")
    identifiers: list[str] = []
    for index, value in enumerate(recipes):
        recipe = exact_object(value, RECIPE_KEYS, f"recipe {index}")
        identifier = recipe["id"]
        if not isinstance(identifier, str) or identifier in identifiers:
            fail(f"recipe {index} has an invalid or duplicate id")
        identifiers.append(identifier)
        expected = EXPECTED_RECIPE_DATA.get(identifier)
        if expected is None:
            fail(f"unexpected audio recipe: {identifier}")
        actual = {
            key: recipe[key]
            for key in (
                "manifest",
                "manifest_sha256",
                "generator",
                "command",
                "artifact_count",
                "invocation",
            )
        }
        if actual != expected:
            fail(f"audio recipe differs: {identifier}")
        expected_identity = (
            ("chumrunner", "1.0")
            if identifier == "adaptive-score"
            else ("python-sound-generator", "0.2.0")
        )
        if (
            recipe["generator_package"],
            recipe["generator_version"],
        ) != expected_identity:
            fail(f"audio generator identity differs: {identifier}")
        safe_relative(recipe["manifest"], "recipe manifest", suffix=".json")
        valid_sha(recipe["manifest_sha256"], "recipe manifest hash")
    if identifiers != list(EXPECTED_RECIPE_DATA):
        fail("audio recipe ordering or identity differs")
    licensed = exact_object(
        policy["licensed_sources"], LICENSED_KEYS, "licensed sources"
    )
    if licensed != EXPECTED_LICENSED:
        fail("licensed source contract differs")
    safe_relative(licensed["ledger"], "source ledger", suffix=".json")
    safe_relative(
        licensed["source_lock"], "recording source lock", suffix=".json"
    )
    safe_relative(
        licensed["transformations"],
        "source transformations",
        suffix=".json",
    )
    valid_sha(licensed["ledger_sha256"], "source ledger hash")
    valid_sha(licensed["source_lock_sha256"], "recording source lock hash")
    valid_sha(
        licensed["transformations_sha256"],
        "recording transformation hash",
    )
    release = exact_object(policy["release"], RELEASE_KEYS, "audio release")
    if release != EXPECTED_RELEASE:
        fail("audio release contract differs")
    safe_relative(release["document"], "audio provenance document", suffix=".md")
    return policy


def validate_wav(path: Path, relative: str) -> None:
    if not path.is_file() or path.is_symlink():
        fail(f"audio artifact is missing, non-regular, or linked: {relative}")
    try:
        with wave.open(str(path), "rb") as stream:
            if (
                stream.getnchannels() != EXPECTED_AUDIO["channels"]
                or stream.getsampwidth() != EXPECTED_AUDIO["sample_width"]
                or stream.getframerate() != EXPECTED_AUDIO["sample_rate"]
                or stream.getcomptype() != "NONE"
                or stream.getnframes() <= 0
            ):
                fail(f"audio format differs: {relative}")
    except (OSError, EOFError, wave.Error) as error:
        raise ValueError(f"audio artifact is not readable PCM WAV: {relative}") from error


def inspect_manifest(
    manifest: object, recipe: dict[str, Any]
) -> tuple[dict[str, str], dict[str, list[str]]]:
    if not isinstance(manifest, dict):
        fail(f"audio manifest must be an object: {recipe['id']}")
    if (
        manifest.get("schema_version") != 1
        or manifest.get("generator") != recipe["generator"]
        or manifest.get("command") != recipe["command"]
        or manifest.get("format") != "mono 44100 Hz signed 16-bit PCM WAV"
        or manifest.get("audio") != EXPECTED_AUDIO
        or manifest.get("seed_scheme") != "stable-v2"
    ):
        fail(f"audio manifest recipe metadata differs: {recipe['id']}")
    artifacts = manifest.get("artifacts")
    if (
        not isinstance(artifacts, list)
        or len(artifacts) != recipe["artifact_count"]
        or any(not isinstance(item, dict) for item in artifacts)
    ):
        fail(f"audio manifest artifact count differs: {recipe['id']}")
    manifest_path = safe_relative(
        recipe["manifest"], "recipe manifest", suffix=".json"
    )
    assets: dict[str, str] = {}
    sources_by_asset: dict[str, list[str]] = {}
    cues: set[str] = set()
    for index, artifact in enumerate(artifacts):
        label = f"{recipe['id']} artifact {index}"
        logical = safe_relative(
            artifact.get("file"), f"{label} file", suffix=".wav"
        )
        path = manifest_path.parent / logical
        relative = path.as_posix()
        if relative in assets:
            fail(f"duplicate audio artifact path: {relative}")
        cue = artifact.get("cue")
        if not isinstance(cue, str) or not cue or cue in cues:
            fail(f"{label} cue is invalid or duplicate")
        cues.add(cue)
        if (
            type(artifact.get("seed")) is not int
            or artifact["seed"] < 0
            or type(artifact.get("variation")) is not int
            or artifact["variation"] < 1
            or not isinstance(artifact.get("options"), dict)
            or not artifact["options"]
            or type(artifact.get("loop")) is not bool
        ):
            fail(f"{label} recipe fields are invalid")
        for metric in ("duration_seconds", "peak_dbfs", "rms_dbfs"):
            if (
                not isinstance(artifact.get(metric), (int, float))
                or isinstance(artifact.get(metric), bool)
            ):
                fail(f"{label} metric is invalid: {metric}")
        if artifact["duration_seconds"] <= 0:
            fail(f"{label} duration is invalid")
        sources = artifact.get("sources")
        if (
            not isinstance(sources, list)
            or any(not isinstance(source, str) or not source for source in sources)
            or len(sources) != len(set(sources))
        ):
            fail(f"{label} source list is invalid")
        if artifact["loop"]:
            seam = artifact.get("seam")
            if (
                not isinstance(seam, dict)
                or seam.get("seamless") is not True
                or not isinstance(seam.get("step_ratio"), (int, float))
                or not isinstance(seam.get("level_ratio"), (int, float))
            ):
                fail(f"{label} loop seam is invalid")
        assets[relative] = valid_sha(
            artifact.get("sha256"), f"{label} hash"
        )
        sources_by_asset[relative] = list(sources)
    return assets, sources_by_asset


def collect_manifest_inventory(
    root: Path, policy: dict[str, Any]
) -> tuple[dict[str, str], dict[str, list[str]], list[str]]:
    assets: dict[str, str] = {}
    sources: dict[str, list[str]] = {}
    manifests: list[str] = []
    for recipe in policy["recipes"]:
        relative = safe_relative(
            recipe["manifest"], "recipe manifest", suffix=".json"
        )
        path = root / relative
        if not path.is_file() or path.is_symlink():
            fail(f"audio manifest is missing or linked: {relative}")
        if sha256_file(path) != recipe["manifest_sha256"]:
            fail(f"audio manifest checksum differs: {recipe['id']}")
        discovered, discovered_sources = inspect_manifest(
            load_json(path, str(relative)), recipe
        )
        overlap = set(assets) & set(discovered)
        if overlap:
            fail(f"audio manifests duplicate paths: {sorted(overlap)}")
        assets.update(discovered)
        sources.update(discovered_sources)
        manifests.append(relative.as_posix())
    return assets, sources, manifests


def compare_audio_inventory(
    expected: set[str], actual: set[str], label: str
) -> None:
    if actual != expected:
        fail(
            f"{label} audio inventory mismatch "
            f"missing={sorted(expected - actual)} "
            f"extra={sorted(actual - expected)}"
        )


def collect_source_audio(root: Path, audio_root: PurePosixPath) -> set[str]:
    directory = root / audio_root
    if not directory.is_dir() or directory.is_symlink():
        fail(f"audio root is missing or linked: {audio_root}")
    files: set[str] = set()
    for path in directory.rglob("*"):
        if path.is_symlink():
            fail(f"audio source tree contains a symbolic link: {path}")
        if path.is_file() and path.suffix.casefold() in AUDIO_EXTENSIONS:
            files.add(path.relative_to(root).as_posix())
    return files


def ledger_source_paths(ledger: object) -> set[str]:
    if not isinstance(ledger, dict) or ledger.get("schema_version") != 1:
        fail("audio source ledger schema differs")
    if (
        ledger.get("source_audio_policy") != EXPECTED_LICENSED["source_policy"]
        or ledger.get("missing") != []
        or ledger.get("invalid") != []
    ):
        fail("audio source ledger policy or resolution state differs")
    collections = ledger.get("collections")
    inventory = ledger.get("inventory")
    if (
        not isinstance(collections, list)
        or len(collections) != EXPECTED_LICENSED["collections"]
        or any(not isinstance(item, dict) for item in collections)
        or not isinstance(inventory, list)
        or len(inventory) != EXPECTED_LICENSED["source_inventory"]
        or any(not isinstance(item, str) for item in inventory)
        or len(inventory) != len(set(inventory))
    ):
        fail("audio source ledger inventory differs")
    allowed = set(EXPECTED_LICENSED["allowed_licenses"])
    for index, collection in enumerate(collections):
        source_page = collection.get("source_page")
        owner_provenance = collection.get("owner_provenance")
        source_page_is_valid = (
            isinstance(source_page, str)
            and (
                source_page.startswith("https://")
                or (
                    isinstance(owner_provenance, str)
                    and source_page == f"See {owner_provenance}"
                )
            )
        )
        if (
            collection.get("license") not in allowed
            or not isinstance(collection.get("author"), str)
            or not collection["author"]
            or not source_page_is_valid
        ):
            fail(f"audio source collection {index} is incomplete")
    return set(inventory)


def inspect_source_lock(
    source_lock: object, allowed_licenses: list[str]
) -> tuple[dict[str, dict[str, Any]], int]:
    expected_policy = (
        "Every recording referenced by a shipped manifest is locked here by "
        "logical path, converted-file SHA-256, byte count, author, license, "
        "and public source page."
    )
    if (
        not isinstance(source_lock, dict)
        or set(source_lock) != {
            "schema_version",
            "policy",
            "reviewed_utc",
            "generator_asset_catalog_sha256",
            "collections",
        }
        or source_lock.get("schema_version") != 1
        or source_lock.get("policy") != expected_policy
        or source_lock.get("reviewed_utc") != "2026-07-26"
        or source_lock.get("generator_asset_catalog_sha256")
        != "9ce7e82164c592b761bdd611aaf0c3e483fb6c11cafa1664153a042a70c9b932"
    ):
        fail("recording source lock metadata differs")
    valid_sha(
        source_lock["generator_asset_catalog_sha256"],
        "recording source asset catalog hash",
    )
    collections = source_lock.get("collections")
    if (
        not isinstance(collections, list)
        or len(collections) != EXPECTED_LICENSED["source_lock_collections"]
        or any(not isinstance(item, dict) for item in collections)
    ):
        fail("recording source lock collection count differs")
    allowed = set(allowed_licenses)
    identifiers: set[str] = set()
    records: dict[str, dict[str, Any]] = {}
    common_keys = {
        "id",
        "name",
        "author",
        "license",
        "source_page",
        "provider_provenance",
        "files",
    }
    for index, collection in enumerate(collections):
        hash_keys = set(collection) & {
            "upstream_master_sha256",
            "upstream_archive_sha256",
        }
        if (
            len(hash_keys) != 1
            or set(collection) != common_keys | hash_keys
            or not isinstance(collection.get("id"), str)
            or not collection["id"]
            or collection["id"] in identifiers
            or not isinstance(collection.get("name"), str)
            or not collection["name"]
            or not isinstance(collection.get("author"), str)
            or not collection["author"]
            or collection.get("license") not in allowed
            or not isinstance(collection.get("source_page"), str)
            or not collection["source_page"].startswith("https://")
        ):
            fail(f"recording source collection {index} differs")
        identifiers.add(collection["id"])
        upstream_hash = collection[next(iter(hash_keys))]
        valid_sha(
            upstream_hash,
            f"recording source collection {index} upstream hash",
        )
        safe_relative(
            collection.get("provider_provenance"),
            f"recording source collection {index} provider provenance",
            suffix=".json",
        )
        files = collection.get("files")
        if (
            not isinstance(files, list)
            or not files
            or any(
                not isinstance(record, dict)
                or set(record) != {"logical_path", "sha256", "bytes"}
                for record in files
            )
        ):
            fail(f"recording source collection {index} files differ")
        for record_index, record in enumerate(files):
            logical = safe_relative(
                record["logical_path"],
                f"recording source {index}:{record_index}",
                suffix=".wav",
            )
            if (
                len(logical.parts) != 3
                or logical.parts[1] != "sources"
                or logical.as_posix() in records
                or type(record["bytes"]) is not int
                or record["bytes"] <= 44
            ):
                fail(
                    f"recording source {index}:{record_index} identity differs"
                )
            valid_sha(
                record["sha256"],
                f"recording source {index}:{record_index} hash",
            )
            records[logical.as_posix()] = {
                **record,
                "collection": collection["id"],
                "author": collection["author"],
                "license": collection["license"],
                "source_page": collection["source_page"],
                "provider_provenance": collection["provider_provenance"],
            }
    if len(records) != EXPECTED_LICENSED["used_sources"]:
        fail("recording source lock file count differs")
    return records, len(collections)


def inspect_transformations(
    transformations: object,
) -> tuple[dict[str, dict[str, Any]], dict[str, dict[str, Any]]]:
    if (
        not isinstance(transformations, dict)
        or set(transformations) != {
            "schema_version",
            "policy",
            "sources",
            "artifact_uses",
        }
        or transformations.get("schema_version") != 1
        or not isinstance(transformations.get("policy"), str)
    ):
        fail("Foley transformation manifest schema differs")
    raw_sources = transformations.get("sources")
    raw_uses = transformations.get("artifact_uses")
    if (
        not isinstance(raw_sources, list)
        or len(raw_sources) != 2
        or any(not isinstance(item, dict) for item in raw_sources)
        or not isinstance(raw_uses, list)
        or len(raw_uses) != 2
        or any(not isinstance(item, dict) for item in raw_uses)
    ):
        fail("Foley transformation counts differ")
    sources: dict[str, dict[str, Any]] = {}
    for record in raw_sources:
        logical = record.get("logical_path")
        expected = EXPECTED_SOURCE_RECORDS.get(logical)
        if expected is None or logical in sources:
            fail(f"unknown or duplicate Foley source: {logical}")
        original = record.get("original")
        transformation = record.get("transformation")
        if not isinstance(original, dict) or not isinstance(transformation, dict):
            fail(f"Foley source transformation is incomplete: {logical}")
        actual = {
            "collection": record.get("collection"),
            "author": record.get("author"),
            "license": record.get("license"),
            "source_page": record.get("source_page"),
            "original_file": original.get("file"),
            "original_sha256": original.get("sha256"),
            "operations": transformation.get("operations"),
            "source_start_seconds": transformation.get(
                "source_start_seconds"
            ),
            "source_duration_seconds": transformation.get(
                "source_duration_seconds"
            ),
            "excerpt_sha256": transformation.get("excerpt_sha256"),
        }
        if actual != expected:
            fail(f"Foley source transformation differs: {logical}")
        valid_sha(actual["original_sha256"], f"{logical} original hash")
        valid_sha(actual["excerpt_sha256"], f"{logical} excerpt hash")
        sources[logical] = record
    uses: dict[str, dict[str, Any]] = {}
    for record in raw_uses:
        artifact = record.get("artifact")
        expected = EXPECTED_ARTIFACT_USES.get(artifact)
        if expected is None or artifact in uses:
            fail(f"unknown or duplicate Foley artifact use: {artifact}")
        actual = {
            "source": record.get("source"),
            "foley_mix": record.get("foley_mix"),
            "output_sha256": record.get("output_sha256"),
        }
        if (
            record.get("recipe_manifest")
            != "assets/audio/core/noir/manifest.json"
            or actual != expected
        ):
            fail(f"Foley artifact use differs: {artifact}")
        valid_sha(actual["output_sha256"], f"{artifact} output hash")
        uses[artifact] = record
    if set(sources) != set(EXPECTED_SOURCE_RECORDS):
        fail("Foley source transformation identity differs")
    if set(uses) != set(EXPECTED_ARTIFACT_USES):
        fail("Foley artifact use identity differs")
    return sources, uses


def validate_source_chain(
    root: Path,
    policy: dict[str, Any],
    assets: dict[str, str],
    artifact_sources: dict[str, list[str]],
) -> tuple[int, int, int]:
    licensed = policy["licensed_sources"]
    ledger_path = root / safe_relative(
        licensed["ledger"], "source ledger", suffix=".json"
    )
    if sha256_file(ledger_path) != licensed["ledger_sha256"]:
        fail("audio source ledger checksum differs")
    ledger = load_json(ledger_path, "audio source ledger")
    available = ledger_source_paths(ledger)
    source_lock_path = root / safe_relative(
        licensed["source_lock"],
        "recording source lock",
        suffix=".json",
    )
    if sha256_file(source_lock_path) != licensed["source_lock_sha256"]:
        fail("recording source lock checksum differs")
    locked_sources, locked_collections = inspect_source_lock(
        load_json(source_lock_path, "recording source lock"),
        licensed["allowed_licenses"],
    )
    if locked_collections != licensed["source_lock_collections"]:
        fail("recording source lock collection contract differs")
    transformations_path = root / safe_relative(
        licensed["transformations"],
        "Foley transformations",
        suffix=".json",
    )
    if (
        sha256_file(transformations_path)
        != licensed["transformations_sha256"]
    ):
        fail("recording transformation checksum differs")
    source_records, uses = inspect_transformations(
        load_json(transformations_path, "Foley transformations")
    )
    for source, record in source_records.items():
        if source not in available:
            fail(f"Foley source is absent from the source ledger: {source}")
        expected = EXPECTED_SOURCE_RECORDS[source]
        if (
            record["license"] not in licensed["allowed_licenses"]
            or record["author"] != expected["author"]
            or locked_sources.get(source, {}).get("sha256")
            != expected["excerpt_sha256"]
        ):
            fail(f"Foley source license identity differs: {source}")
    discovered_uses = {
        artifact: source_list
        for artifact, source_list in artifact_sources.items()
        if source_list
    }
    unknown_sources = {
        source
        for source_list in discovered_uses.values()
        for source in source_list
        if source not in available
    }
    if unknown_sources:
        fail(
            "manifest Foley source chain differs; "
            f"unknown={sorted(unknown_sources)}"
        )
    if not set(uses).issubset(discovered_uses):
        fail("manifest Foley transformation inventory differs")
    for artifact, use in uses.items():
        source_list = discovered_uses[artifact]
        if (
            source_list != [use["source"]]
            or use["source"] not in source_records
            or assets.get(artifact) != use["output_sha256"]
        ):
            fail(f"manifest Foley source chain differs: {artifact}")
    used_sources = {
        source
        for source_list in discovered_uses.values()
        for source in source_list
    }
    if set(locked_sources) != used_sources:
        fail("recording source lock does not match shipped source use")
    return len(used_sources), len(discovered_uses), locked_collections


def validate_generator_revision(
    generator_root: Path,
    expected_revision: str,
) -> str:
    root = generator_root.resolve()

    def git(*arguments: str) -> subprocess.CompletedProcess[str]:
        try:
            return subprocess.run(
                ("git", "-C", str(root), *arguments),
                check=False,
                capture_output=True,
                text=True,
                timeout=10,
            )
        except (OSError, subprocess.SubprocessError) as error:
            raise ValueError(
                "audio generator revision is not readable"
            ) from error

    top_level = git("rev-parse", "--show-toplevel")
    if (
        top_level.returncode != 0
        or Path(top_level.stdout.strip()).resolve() != root
    ):
        fail("audio generator root is not the pinned Git checkout")
    revision = git("rev-parse", "--verify", "HEAD")
    actual_revision = revision.stdout.strip()
    if (
        revision.returncode != 0
        or not GIT_REVISION.fullmatch(actual_revision)
        or actual_revision != expected_revision
    ):
        fail("audio generator revision differs")
    tracked_status = git("status", "--porcelain=v1", "--untracked-files=no")
    if tracked_status.returncode != 0 or tracked_status.stdout:
        fail("audio generator tracked checkout differs from its revision")
    return actual_revision


def validate_generator_sources(
    generator_root: Path,
    project_root: Path,
    policy: dict[str, Any],
) -> int:
    validate_generator_revision(
        generator_root,
        policy["generator_checkout"]["revision"],
    )
    licensed = policy["licensed_sources"]
    source_lock_path = project_root / safe_relative(
        licensed["source_lock"],
        "recording source lock",
        suffix=".json",
    )
    source_lock = load_json(source_lock_path, "recording source lock")
    locked_sources, _ = inspect_source_lock(
        source_lock,
        licensed["allowed_licenses"],
    )
    package_root = generator_root.resolve() / "python_sound_generator"
    catalog_path = package_root / "assets/catalog.json"
    if not catalog_path.is_file() or catalog_path.is_symlink():
        fail("generator asset catalog is missing, non-regular, or linked")
    if (
        sha256_file(catalog_path)
        != source_lock["generator_asset_catalog_sha256"]
    ):
        fail("generator asset catalog checksum differs")
    catalog = load_json(catalog_path, "generator asset catalog")
    if (
        not isinstance(catalog, dict)
        or set(catalog)
        != {"schema_version", "algorithm", "description", "aliases"}
        or catalog.get("schema_version") != 1
        or catalog.get("algorithm") != "sha256"
        or not isinstance(catalog.get("aliases"), dict)
    ):
        fail("generator asset catalog metadata differs")
    aliases = catalog["aliases"]
    for logical_name, expected in locked_sources.items():
        logical = safe_relative(
            logical_name,
            "locked generator source",
            suffix=".wav",
        )
        provenance = package_root / safe_relative(
            expected["provider_provenance"],
            "generator source provenance",
            suffix=".json",
        )
        if not provenance.is_file() or provenance.is_symlink():
            fail(
                "generator source provenance is missing, non-regular, "
                f"or linked: {logical_name}"
            )
        direct = package_root / "generators" / logical
        if direct.is_file() and not direct.is_symlink():
            source_path = direct
        else:
            alias = aliases.get(logical_name)
            if (
                not isinstance(alias, dict)
                or set(alias) != {"sha256", "file", "bytes", "provenance"}
                or alias.get("sha256") != expected["sha256"]
                or alias.get("bytes") != expected["bytes"]
                or alias.get("provenance")
                != expected["provider_provenance"]
            ):
                fail(f"generator source catalog record differs: {logical_name}")
            source_path = package_root / "assets" / safe_relative(
                alias["file"],
                "generator source asset",
                suffix=".wav",
            )
        if (
            not source_path.is_file()
            or source_path.is_symlink()
            or source_path.stat().st_size != expected["bytes"]
            or sha256_file(source_path) != expected["sha256"]
        ):
            fail(f"generator source bytes differ: {logical_name}")
    return len(locked_sources)


def require_tokens(source: str, tokens: tuple[str, ...], label: str) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def profile_requirement(profile: object, identifier: str) -> dict[str, Any]:
    if not isinstance(profile, dict):
        fail("parity profile must be an object")
    requirements = profile.get("requirements")
    if not isinstance(requirements, list):
        fail("parity profile requirements must be a list")
    matches = [
        record
        for record in requirements
        if isinstance(record, dict) and record.get("id") == identifier
    ]
    if len(matches) != 1:
        fail(f"parity profile must contain one {identifier} record")
    return matches[0]


def validate_project_wiring(root: Path, policy: dict[str, Any]) -> None:
    document_path = safe_relative(
        policy["release"]["document"],
        "audio provenance document",
        suffix=".md",
    )
    document = (root / document_path).read_text(encoding="utf-8")
    require_tokens(
        document,
        (
            "# Audio Provenance and Release Inventory",
            "85 mono 44.1 kHz signed 16-bit PCM WAV files",
            "Seventy-five shipped WAVs are entirely procedural",
            "29 exact recording inputs",
            "476ea448f9e60ac6a805a77c9d77806c6cf81280",
            "assets/audio/recording-source-lock.json",
            "byte-for-byte reproducible",
            "CC0 1.0 physical layers",
            "assets/audio/foley-transformations.json",
            "make test-audio-provenance",
            "finished archive",
        ),
        "audio provenance document",
    )
    makefile = (root / "Makefile").read_text(encoding="utf-8")
    require_tokens(
        makefile,
        (
            "AUDIO_PROVENANCE_POLICY :=",
            "AUDIO_PROVENANCE_CHECKER :=",
            "AUDIO_GENERATOR_VERSION := 0.2.0",
            "ADAPTIVE_AUDIO_GENERATOR := tools/generate_adaptive_audio.py",
            "adaptive-audio-check:",
            "test-audio-provenance:",
            "audio-provenance-policy:",
            "--archive $(DIST_ARCHIVE)",
            "chumrunner-0.65.0.tar.gz",
        ),
        "audio provenance build wiring",
    )
    package_source = (root / "tools/package_release.py").read_text(
        encoding="utf-8"
    )
    for path in (
        "docs/audio-provenance.md",
        "packaging/audio-provenance-policy.json",
        "assets/audio/foley-transformations.json",
        "assets/audio/recording-source-lock.json",
        "assets/audio/adaptive/manifest.json",
        "tools/generate_adaptive_audio.py",
    ):
        if f'"{path}"' not in package_source:
            fail(f"release package omits audio provenance artifact: {path}")
    provenance = load_json(
        root / "packaging/release-provenance.json",
        "release provenance",
    )
    if not isinstance(provenance, dict) or not isinstance(
        provenance.get("required_archive_paths"), list
    ):
        fail("release provenance required paths are invalid")
    required_paths = {
        "docs/audio-provenance.md",
        "packaging/audio-provenance-policy.json",
        "assets/audio/foley-transformations.json",
        "assets/audio/recording-source-lock.json",
        "assets/audio/source-provenance.json",
        "tools/generate_adaptive_audio.py",
        *(recipe["manifest"] for recipe in policy["recipes"]),
    }
    if not required_paths.issubset(set(provenance["required_archive_paths"])):
        fail("release provenance omits audio provenance artifacts")
    profile = load_json(
        root / "packaging/full-parity-profile.json",
        "parity profile",
    )
    requirement = profile_requirement(profile, "CR-PROD-007")
    if requirement.get("status") != "DONE":
        fail("CR-PROD-007 is not sealed DONE in the parity profile")
    evidence = requirement.get("evidence")
    required_evidence = {
        "assets/audio/core/noir/manifest.json",
        "assets/audio/source-provenance.json",
        "assets/audio/foley-transformations.json",
        "assets/audio/recording-source-lock.json",
        "assets/audio/adaptive/manifest.json",
        "tools/generate_adaptive_audio.py",
        "docs/audio-provenance.md",
        "packaging/audio-provenance-policy.json",
        "tools/check_audio_provenance.py",
        "tests/test_audio_provenance.py",
        "tools/package_release.py",
        "Makefile",
    }
    if (
        not isinstance(evidence, list)
        or not required_evidence.issubset(set(evidence))
    ):
        fail("CR-PROD-007 parity evidence is incomplete")


def check_source(root: Path, policy: dict[str, Any]) -> AudioInventory:
    assets, artifact_sources, manifests = collect_manifest_inventory(
        root, policy
    )
    audio_root = safe_relative(policy["audio_root"], "audio root")
    compare_audio_inventory(
        set(assets),
        collect_source_audio(root, audio_root),
        "source",
    )
    for relative, digest in assets.items():
        path = root / relative
        validate_wav(path, relative)
        if sha256_file(path) != digest:
            fail(f"audio artifact checksum differs: {relative}")
    used_sources, with_foley, source_collections = validate_source_chain(
        root, policy, assets, artifact_sources
    )
    recipe_only = sum(not sources for sources in artifact_sources.values())
    release = policy["release"]
    if (
        len(assets) != release["source_wavs"]
        or recipe_only != release["recipe_only_wavs"]
        or with_foley != release["recipe_with_foley_wavs"]
        or len(manifests) != release["manifests"]
        or used_sources != policy["licensed_sources"]["used_sources"]
    ):
        fail("audio provenance acceptance counts differ")
    validate_project_wiring(root, policy)
    return AudioInventory(
        assets=assets,
        artifact_sources=artifact_sources,
        recipe_only=recipe_only,
        with_foley=with_foley,
        manifests=manifests,
        provider_groups=policy["licensed_sources"]["collections"],
        source_collections=source_collections,
        used_sources=used_sources,
    )


def archive_files(path: Path) -> tuple[dict[str, bytes], str]:
    files: dict[str, bytes] = {}
    prefixes: set[str] = set()
    try:
        archive = tarfile.open(path, mode="r:gz")
    except (OSError, tarfile.TarError) as error:
        raise ValueError(f"audio release archive is unreadable: {path}") from error
    with archive:
        for member in archive.getmembers():
            logical = PurePosixPath(member.name)
            if (
                logical.is_absolute()
                or ".." in logical.parts
                or len(logical.parts) < 2
                or not member.isfile()
            ):
                fail(f"unsafe audio release member: {member.name}")
            prefixes.add(logical.parts[0])
            relative = PurePosixPath(*logical.parts[1:]).as_posix()
            if relative in files:
                fail(f"duplicate audio release member: {relative}")
            stream = archive.extractfile(member)
            if stream is None:
                fail(f"unreadable audio release member: {relative}")
            files[relative] = stream.read()
    if len(prefixes) != 1:
        fail("audio release archive must have one top-level prefix")
    return files, next(iter(prefixes))


def check_archive(
    archive_path: Path,
    root: Path,
    policy_path: Path,
    policy: dict[str, Any],
    inventory: AudioInventory,
) -> dict[str, object]:
    files, prefix = archive_files(archive_path)
    actual_audio = {
        path
        for path in files
        if PurePosixPath(path).suffix.casefold() in AUDIO_EXTENSIONS
    }
    compare_audio_inventory(
        set(inventory.assets), actual_audio, "archive"
    )
    for relative, expected in inventory.assets.items():
        if sha256_bytes(files[relative]) != expected:
            fail(f"archived audio checksum differs: {relative}")
    support = {
        *inventory.manifests,
        policy["licensed_sources"]["ledger"],
        policy["licensed_sources"]["source_lock"],
        policy["licensed_sources"]["transformations"],
        policy["release"]["document"],
        policy_path.resolve().relative_to(root).as_posix(),
        "assets/audio/README.md",
        "tools/generate_adaptive_audio.py",
    }
    for relative in support:
        source = root / safe_relative(relative, "audio support path")
        if files.get(relative) != source.read_bytes():
            fail(f"archived audio support file differs: {relative}")
    return {
        "audio": len(actual_audio),
        "support": len(support),
        "prefix": prefix,
    }


def check(
    policy_path: Path,
    project_root: Path,
    archive_path: Path | None = None,
) -> tuple[AudioInventory, dict[str, object] | None]:
    root = project_root.resolve()
    policy = validate_policy(
        load_json(policy_path.resolve(), "audio provenance policy")
    )
    inventory = check_source(root, policy)
    archive = (
        check_archive(
            archive_path.resolve(),
            root,
            policy_path,
            policy,
            inventory,
        )
        if archive_path is not None
        else None
    )
    return inventory, archive


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate Chumrunner's complete audio provenance"
    )
    parser.add_argument(
        "policy", type=Path, help="path to audio-provenance-policy.json"
    )
    parser.add_argument(
        "--project-root",
        type=Path,
        default=Path("."),
        help="project root containing assets and policies",
    )
    parser.add_argument(
        "--archive",
        type=Path,
        help="optional finished release archive to compare",
    )
    parser.add_argument(
        "--generator-root",
        type=Path,
        help=(
            "optional pinned python-sound-generator checkout whose revision "
            "and source bytes must match"
        ),
    )
    args = parser.parse_args()
    try:
        inventory, archive = check(
            args.policy, args.project_root, args.archive
        )
        generator_sources = (
            validate_generator_sources(
                args.generator_root,
                args.project_root.resolve(),
                validate_policy(
                    load_json(
                        args.policy.resolve(),
                        "audio provenance policy",
                    )
                ),
            )
            if args.generator_root is not None
            else None
        )
    except (OSError, ValueError) as error:
        print(f"FAIL audio-provenance: {error}", file=sys.stderr)
        return 1
    archive_text = (
        f" archive={archive['audio']} support={archive['support']}"
        if archive is not None
        else ""
    )
    generator_text = (
        " generator_revision="
        f"{EXPECTED_GENERATOR_CHECKOUT['revision'][:12]} "
        f"generator_sources={generator_sources}"
        if generator_sources is not None
        else ""
    )
    print(
        "PASS audio-provenance "
        f"wavs={len(inventory.assets)} "
        f"recipes={inventory.recipe_only} "
        f"foley={inventory.with_foley} "
        f"sources={inventory.used_sources} "
        f"providers={inventory.provider_groups} "
        f"source_collections={inventory.source_collections} "
        f"manifests={len(inventory.manifests)}"
        f"{archive_text}"
        f"{generator_text}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
