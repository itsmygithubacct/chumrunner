#!/usr/bin/env python3
"""Validate release licenses, asset provenance, and forbidden artifacts."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import sys
import tarfile
from typing import Any


SHA256 = re.compile(r"[0-9a-f]{64}\Z")


def fail(message: str) -> None:
    raise ValueError(message)


def safe_relative(value: object, label: str) -> PurePosixPath:
    if not isinstance(value, str) or not value:
        fail(f"{label} must be a non-empty path")
    path = PurePosixPath(value)
    if path.is_absolute() or ".." in path.parts or "\\" in value:
        fail(f"{label} is unsafe: {value}")
    return path


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ValueError(f"{label} is not readable JSON: {path}") from error


def validate_policy(root: object) -> dict[str, Any]:
    if not isinstance(root, dict) or root.get("schema_version") != 1:
        fail("release provenance schema_version must be 1")
    scan_roots = root.get("scan_roots")
    if not isinstance(scan_roots, list) or not scan_roots:
        fail("scan_roots must be a non-empty list")
    for index, path in enumerate(scan_roots):
        safe_relative(path, f"scan root {index}")

    forbidden = root.get("forbidden")
    if not isinstance(forbidden, dict):
        fail("forbidden policy must be an object")
    for field in (
        "extensions",
        "filename_fragments",
        "documentation_extensions",
        "documentation_phrases",
        "sha256",
        "signatures",
    ):
        if not isinstance(forbidden.get(field), list):
            fail(f"forbidden {field} must be a list")
    for digest in forbidden["sha256"]:
        if not isinstance(digest, str) or SHA256.fullmatch(digest) is None:
            fail("forbidden sha256 entry is invalid")
    for index, signature in enumerate(forbidden["signatures"]):
        if not isinstance(signature, dict):
            fail(f"forbidden signature {index} must be an object")
        offset = signature.get("offset")
        encoded = signature.get("hex")
        if (
            not isinstance(signature.get("label"), str)
            or type(offset) is not int
            or offset < 0
            or not isinstance(encoded, str)
        ):
            fail(f"forbidden signature {index} is invalid")
        try:
            bytes.fromhex(encoded)
        except ValueError as error:
            raise ValueError(
                f"forbidden signature {index} hex is invalid"
            ) from error

    licenses = root.get("licenses")
    if not isinstance(licenses, list) or not licenses:
        fail("licenses must be a non-empty list")
    license_ids: set[str] = set()
    archive_paths: set[PurePosixPath] = set()
    for index, license_entry in enumerate(licenses):
        label = f"license {index}"
        if not isinstance(license_entry, dict):
            fail(f"{label} must be an object")
        identifier = license_entry.get("id")
        if not isinstance(identifier, str) or not identifier:
            fail(f"{label} id is invalid")
        if identifier in license_ids:
            fail(f"duplicate license id: {identifier}")
        license_ids.add(identifier)
        safe_relative(license_entry.get("source_path"), f"{label} source_path")
        archive_path = safe_relative(
            license_entry.get("archive_path"), f"{label} archive_path"
        )
        if archive_path in archive_paths:
            fail(f"duplicate license archive path: {archive_path}")
        archive_paths.add(archive_path)
        if (
            not isinstance(license_entry.get("spdx"), str)
            or not isinstance(license_entry.get("marker"), str)
            or not license_entry["marker"]
        ):
            fail(f"{label} metadata is invalid")

    records = root.get("provenance_records")
    if not isinstance(records, list) or not records:
        fail("provenance_records must be a non-empty list")
    record_paths: set[PurePosixPath] = set()
    for index, record in enumerate(records):
        label = f"provenance record {index}"
        if not isinstance(record, dict):
            fail(f"{label} must be an object")
        path = safe_relative(record.get("path"), f"{label} path")
        if path in record_paths:
            fail(f"duplicate provenance record: {path}")
        record_paths.add(path)
        assertions = record.get("assertions")
        if not isinstance(assertions, list) or not assertions:
            fail(f"{label} assertions must be a non-empty list")
        for assertion_index, assertion in enumerate(assertions):
            assertion_label = f"{label} assertion {assertion_index}"
            if not isinstance(assertion, dict):
                fail(f"{assertion_label} must be an object")
            keys = assertion.get("path")
            if (
                not isinstance(keys, list)
                or not keys
                or not all(isinstance(key, str) and key for key in keys)
            ):
                fail(f"{assertion_label} path is invalid")
            modes = {"equals", "minimum_length"} & set(assertion)
            if len(modes) != 1:
                fail(f"{assertion_label} must define one comparison")
            if "minimum_length" in assertion and (
                type(assertion["minimum_length"]) is not int
                or assertion["minimum_length"] < 0
            ):
                fail(f"{assertion_label} minimum_length is invalid")

    required = root.get("required_archive_paths")
    if not isinstance(required, list) or not required:
        fail("required_archive_paths must be a non-empty list")
    for index, path in enumerate(required):
        safe_relative(path, f"required archive path {index}")
    return root


def collect_source_files(root: Path, scan_roots: list[object]) -> list[Path]:
    files: set[Path] = set()
    for index, value in enumerate(scan_roots):
        relative = safe_relative(value, f"scan root {index}")
        target = root / relative
        if target.is_symlink():
            fail(f"scan root is a symbolic link: {relative}")
        if target.is_file():
            files.add(target)
            continue
        if not target.is_dir():
            fail(f"scan root is missing: {relative}")
        for path in target.rglob("*"):
            if path.is_symlink():
                fail(f"source scan contains a symbolic link: {path.relative_to(root)}")
            if path.is_file():
                files.add(path)
    return sorted(files, key=lambda path: path.relative_to(root).as_posix())


def scan_blob(
    relative: PurePosixPath,
    data: bytes,
    forbidden: dict[str, Any],
) -> None:
    lower_name = relative.name.casefold()
    suffix = relative.suffix.casefold()
    extensions = {str(value).casefold() for value in forbidden["extensions"]}
    if suffix in extensions:
        fail(f"forbidden file extension: {relative}")
    for fragment in forbidden["filename_fragments"]:
        if str(fragment).casefold() in lower_name:
            fail(f"forbidden filename: {relative}")
    digest = hashlib.sha256(data).hexdigest()
    if digest in forbidden["sha256"]:
        fail(f"forbidden file hash: {relative}")
    for signature in forbidden["signatures"]:
        encoded = bytes.fromhex(signature["hex"])
        offset = signature["offset"]
        if data[offset:offset + len(encoded)] == encoded:
            fail(f"forbidden {signature['label']}: {relative}")
    documentation_extensions = {
        str(value).casefold()
        for value in forbidden["documentation_extensions"]
    }
    if suffix not in documentation_extensions:
        return
    try:
        text = data.decode("utf-8").casefold()
    except UnicodeDecodeError as error:
        raise ValueError(f"documentation is not UTF-8: {relative}") from error
    for phrase in forbidden["documentation_phrases"]:
        if str(phrase).casefold() in text:
            fail(f"forbidden public documentation phrase in {relative}")


def value_at_path(document: object, keys: list[str], label: str) -> object:
    value = document
    for key in keys:
        if not isinstance(value, dict) or key not in value:
            fail(f"{label} is missing assertion path: {'.'.join(keys)}")
        value = value[key]
    return value


def check_assertions(document: object, record: dict[str, Any]) -> None:
    label = str(record["path"])
    for assertion in record["assertions"]:
        value = value_at_path(document, assertion["path"], label)
        if "equals" in assertion and value != assertion["equals"]:
            fail(f"{label} assertion failed: {'.'.join(assertion['path'])}")
        if "minimum_length" in assertion and (
            not isinstance(value, (list, dict, str))
            or len(value) < assertion["minimum_length"]
        ):
            fail(f"{label} length assertion failed: {'.'.join(assertion['path'])}")


def source_dependency_path(root: Path, value: str) -> Path:
    roots = {
        "third_party/kilix-game-kit": "KILIX_GAME_KIT_DIR",
        "third_party/kilix-top-down-engine": "KILIX_TOP_DOWN_DIR",
        "third_party/kilix-world": "KILIX_WORLD_DIR",
        "third_party/kilix-assets": "KILIX_ASSETS_DIR",
        "third_party/kilix-ui": "KILIX_UI_DIR",
        "third_party/kilix-story": "KILIX_STORY_DIR",
    }
    if root.resolve() == Path.cwd().resolve():
        for prefix, variable in roots.items():
            if value == prefix or value.startswith(prefix + "/"):
                configured = os.environ.get(variable)
                if configured:
                    suffix = value[len(prefix):].lstrip("/")
                    return Path(configured) / suffix
    return root / value


def check_source(root: Path, policy: dict[str, Any]) -> dict[str, int]:
    files = collect_source_files(root, policy["scan_roots"])
    for path in files:
        relative = PurePosixPath(path.relative_to(root).as_posix())
        scan_blob(relative, path.read_bytes(), policy["forbidden"])
    for license_entry in policy["licenses"]:
        path = source_dependency_path(root, license_entry["source_path"])
        if not path.is_file() or path.is_symlink():
            fail(f"license source is missing: {license_entry['source_path']}")
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as error:
            raise ValueError(
                f"license source is unreadable: {license_entry['source_path']}"
            ) from error
        if license_entry["marker"] not in text:
            fail(f"license marker is missing: {license_entry['source_path']}")
    for record in policy["provenance_records"]:
        document = load_json(root / record["path"], str(record["path"]))
        check_assertions(document, record)
    return {
        "files": len(files),
        "licenses": len(policy["licenses"]),
        "records": len(policy["provenance_records"]),
    }


def archive_inventory(archive_path: Path) -> tuple[dict[PurePosixPath, bytes], str]:
    files: dict[PurePosixPath, bytes] = {}
    prefixes: set[str] = set()
    try:
        archive = tarfile.open(archive_path, mode="r:gz")
    except (OSError, tarfile.TarError) as error:
        raise ValueError(f"release archive is unreadable: {archive_path}") from error
    with archive:
        for member in archive.getmembers():
            path = PurePosixPath(member.name)
            if path.is_absolute() or ".." in path.parts or len(path.parts) < 2:
                fail(f"unsafe release member: {member.name}")
            if not member.isfile():
                fail(f"release member is not a regular file: {member.name}")
            prefixes.add(path.parts[0])
            relative = PurePosixPath(*path.parts[1:])
            extracted = archive.extractfile(member)
            if extracted is None:
                fail(f"release member is unreadable: {member.name}")
            if relative in files:
                fail(f"duplicate release member: {relative}")
            files[relative] = extracted.read()
    if len(prefixes) != 1:
        fail("release archive must have exactly one top-level prefix")
    return files, next(iter(prefixes))


def check_archive(
    archive_path: Path,
    policy_path: Path,
    policy: dict[str, Any],
) -> dict[str, object]:
    files, prefix = archive_inventory(archive_path)
    for relative, data in files.items():
        scan_blob(relative, data, policy["forbidden"])
    required = {
        safe_relative(path, "required archive path")
        for path in policy["required_archive_paths"]
    }
    missing = sorted(str(path) for path in required - set(files))
    if missing:
        fail(f"release archive is missing required provenance files: {missing}")
    policy_relative = PurePosixPath(
        policy_path.resolve().relative_to(policy_path.parent.parent.resolve()).as_posix()
    )
    if files.get(policy_relative) != policy_path.read_bytes():
        fail("release archive provenance policy does not match the source")

    expected_licenses = {
        safe_relative(entry["archive_path"], "license archive path")
        for entry in policy["licenses"]
    }
    actual_licenses = {
        path
        for path in files
        if path == PurePosixPath("LICENSE") or path.parts[0] == "licenses"
    }
    if actual_licenses != expected_licenses:
        fail(
            "release license inventory mismatch "
            f"missing={sorted(str(path) for path in expected_licenses - actual_licenses)} "
            f"extra={sorted(str(path) for path in actual_licenses - expected_licenses)}"
        )
    for license_entry in policy["licenses"]:
        relative = safe_relative(
            license_entry["archive_path"], "license archive path"
        )
        try:
            text = files[relative].decode("utf-8")
        except UnicodeDecodeError as error:
            raise ValueError(f"archived license is not UTF-8: {relative}") from error
        if license_entry["marker"] not in text:
            fail(f"archived license marker is missing: {relative}")
    for record in policy["provenance_records"]:
        relative = safe_relative(record["path"], "provenance record path")
        try:
            document = json.loads(files[relative].decode("utf-8"))
        except (KeyError, UnicodeDecodeError, json.JSONDecodeError) as error:
            raise ValueError(
                f"archived provenance record is invalid: {relative}"
            ) from error
        check_assertions(document, record)
    return {"files": len(files), "prefix": prefix}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--source-root", type=Path, default=Path("."))
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    try:
        policy = validate_policy(load_json(args.policy, "release provenance policy"))
        source = check_source(args.source_root.resolve(), policy)
        archive = (
            check_archive(args.archive, args.policy, policy)
            if args.archive is not None
            else None
        )
    except (OSError, ValueError) as error:
        print(f"release provenance error: {error}", file=sys.stderr)
        return 1
    archive_text = (
        f" archive={archive['files']} prefix={archive['prefix']}"
        if archive is not None
        else ""
    )
    print(
        "PASS release-provenance "
        f"source={source['files']} licenses={source['licenses']} "
        f"records={source['records']}{archive_text}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
