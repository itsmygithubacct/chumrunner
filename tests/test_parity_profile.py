"""Contracts for the machine-readable full-parity profile."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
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
        self.assertFalse(report["complete"])
        self.assertGreater(report["missing"], 0)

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
