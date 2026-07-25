"""Contracts for the machine-readable full-parity profile."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import unittest


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "packaging/full-parity-profile.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_parity_profile",
    ROOT / "tools/check_parity_profile.py",
)
assert SPEC is not None and SPEC.loader is not None
PROFILE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PROFILE)


class ParityProfileTests(unittest.TestCase):
    def setUp(self) -> None:
        self.profile = json.loads(SOURCE.read_text(encoding="utf-8"))

    def rejected(self, profile: dict[str, object], expected: str) -> None:
        with self.assertRaisesRegex(ValueError, expected):
            PROFILE.validate(profile, SOURCE)

    def test_current_required_profile_is_locked_and_honest(self) -> None:
        report = PROFILE.validate(self.profile, SOURCE)
        self.assertEqual(report["required"], 73)
        self.assertEqual(report["p0"], 33)
        self.assertEqual(report["p1"], 40)
        self.assertTrue(report["complete"])
        self.assertEqual(report["done"], 73)
        self.assertEqual(report["partial"], 0)
        self.assertEqual(report["missing"], 0)
        self.assertEqual(len(report["requirements"]), 73)
        self.assertEqual(
            {
                entry["result"]
                for entry in report["requirements"]
                if entry["status"] == "DONE"
            },
            {"PASS"},
        )
        self.assertFalse(
            [
                entry
                for entry in report["requirements"]
                if entry["status"] != "DONE"
            ]
        )

    def test_detail_report_covers_every_required_id(self) -> None:
        completed = subprocess.run(
            [
                sys.executable,
                str(ROOT / "tools/check_parity_profile.py"),
                str(SOURCE),
                "--details",
            ],
            check=True,
            capture_output=True,
            text=True,
        )
        lines = completed.stdout.splitlines()
        requirements = [line for line in lines if line.startswith("REQ ")]
        self.assertEqual(len(requirements), 73)
        self.assertTrue(
            all(" result=" in line and " evidence=" in line
                for line in requirements)
        )
        self.assertTrue(lines[-1].startswith("PASS parity-profile "))

    def test_rejects_duplicate_requirement(self) -> None:
        profile = copy.deepcopy(self.profile)
        profile["requirements"][1]["id"] = profile["requirements"][0]["id"]
        self.rejected(profile, "duplicate requirement id")

    def test_rejects_partial_requirement_without_evidence(self) -> None:
        profile = copy.deepcopy(self.profile)
        profile["requirements"][0]["evidence"] = []
        self.rejected(profile, "requires evidence")

    def test_rejects_unsafe_evidence_path(self) -> None:
        profile = copy.deepcopy(self.profile)
        profile["requirements"][0]["evidence"] = ["../private-notes"]
        self.rejected(profile, "evidence path is unsafe")


if __name__ == "__main__":
    unittest.main()
