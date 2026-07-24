#!/usr/bin/env python3
"""Validate and report Chumrunner's required full-parity profile."""

from __future__ import annotations

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import sys


EXPECTED_REQUIREMENTS = 73
EXPECTED_PRIORITIES = {"P0": 33, "P1": 40}
EXPECTED_ID_FINGERPRINT = (
    "bde3fcc00c634d26311a77a0fd302db067517b0058b60d8b1bbc2b0cebd11e1d"
)
REQUIREMENT_ID = re.compile(r"CR-[A-Z]+-[0-9]{3}\Z")
VALID_STATUSES = {"DONE", "PARTIAL", "MISSING"}


def fail(message: str) -> None:
    raise ValueError(message)


def validate(root: object, source: Path) -> dict[str, object]:
    if not isinstance(root, dict) or type(root.get("schema_version")) is not int:
        fail("schema_version must be an integer")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root.get("profile_id") != "chumrunner-full-parity":
        fail("profile_id is invalid")
    if root.get("required_priorities") != ["P0", "P1"]:
        fail("required_priorities must be exactly P0 and P1")
    requirements = root.get("requirements")
    if not isinstance(requirements, list) or len(requirements) != EXPECTED_REQUIREMENTS:
        fail(f"requirements must contain exactly {EXPECTED_REQUIREMENTS} entries")

    project_root = source.resolve().parent.parent
    seen: set[str] = set()
    priorities: Counter[str] = Counter()
    statuses: Counter[str] = Counter()
    identity: list[str] = []
    entries: list[dict[str, object]] = []
    for index, requirement in enumerate(requirements):
        label = f"requirement {index}"
        if not isinstance(requirement, dict):
            fail(f"{label} must be an object")
        identifier = requirement.get("id")
        priority = requirement.get("priority")
        status = requirement.get("status")
        evidence = requirement.get("evidence")
        if not isinstance(identifier, str) or REQUIREMENT_ID.fullmatch(identifier) is None:
            fail(f"{label} id is invalid")
        if identifier in seen:
            fail(f"duplicate requirement id: {identifier}")
        if priority not in EXPECTED_PRIORITIES:
            fail(f"{identifier} priority is invalid")
        if status not in VALID_STATUSES:
            fail(f"{identifier} status is invalid")
        if not isinstance(evidence, list) or not all(
                isinstance(item, str) for item in evidence):
            fail(f"{identifier} evidence must be a string list")
        if status == "MISSING" and evidence:
            fail(f"{identifier} cannot claim evidence while MISSING")
        if status != "MISSING" and not evidence:
            fail(f"{identifier} requires evidence while {status}")
        if len(set(evidence)) != len(evidence):
            fail(f"{identifier} evidence contains duplicates")
        for item in evidence:
            path = PurePosixPath(item)
            if path.is_absolute() or ".." in path.parts or "\\" in item:
                fail(f"{identifier} evidence path is unsafe: {item}")
            resolved = (project_root / path).resolve()
            try:
                resolved.relative_to(project_root)
            except ValueError as error:
                raise ValueError(
                    f"{identifier} evidence escapes the project: {item}"
                ) from error
            if not resolved.is_file():
                fail(f"{identifier} evidence does not exist: {item}")
        seen.add(identifier)
        priorities[priority] += 1
        statuses[status] += 1
        identity.append(f"{identifier}|{priority}")
        entries.append(
            {
                "id": identifier,
                "priority": priority,
                "status": status,
                "result": "PASS" if status == "DONE" else "FAIL",
                "evidence": evidence,
            }
        )

    if dict(priorities) != EXPECTED_PRIORITIES:
        fail(f"priority totals drifted: {dict(priorities)}")
    fingerprint = hashlib.sha256(
        "\n".join(sorted(identity)).encode("ascii")
    ).hexdigest()
    if fingerprint != EXPECTED_ID_FINGERPRINT:
        fail("required ID set does not match the locked profile")
    return {
        "profile_id": root["profile_id"],
        "required": len(requirements),
        "p0": priorities["P0"],
        "p1": priorities["P1"],
        "done": statuses["DONE"],
        "partial": statuses["PARTIAL"],
        "missing": statuses["MISSING"],
        "complete": statuses["DONE"] == len(requirements),
        "id_fingerprint": fingerprint,
        "requirements": entries,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--details", action="store_true")
    parser.add_argument("--require-complete", action="store_true")
    args = parser.parse_args()
    try:
        root = json.loads(args.source.read_text(encoding="utf-8"))
        report = validate(root, args.source)
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"parity profile error: {error}", file=sys.stderr)
        return 1
    if args.json:
        print(json.dumps(report, sort_keys=True))
    else:
        if args.details:
            for requirement in report["requirements"]:
                evidence = ",".join(requirement["evidence"]) or "-"
                print(
                    f"REQ {requirement['id']} "
                    f"priority={requirement['priority']} "
                    f"status={requirement['status']} "
                    f"result={requirement['result']} "
                    f"evidence={evidence}"
                )
        print(
            "PASS parity-profile "
            f"required={report['required']} p0={report['p0']} p1={report['p1']} "
            f"done={report['done']} partial={report['partial']} "
            f"missing={report['missing']}"
        )
    if args.require_complete and not report["complete"]:
        print(
            "parity profile incomplete: "
            f"{report['partial']} partial, {report['missing']} missing",
            file=sys.stderr,
        )
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
