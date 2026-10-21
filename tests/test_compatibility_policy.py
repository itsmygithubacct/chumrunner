"""Contracts for stable content IDs and save migrations."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_SOURCE = ROOT / "packaging/compatibility-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_compatibility_policy",
    ROOT / "tools/check_compatibility_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
COMPATIBILITY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(COMPATIBILITY)


class CompatibilityPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(POLICY_SOURCE.read_text(encoding="utf-8"))
        self.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        self.cinematics = json.loads(
            (ROOT / "assets/graphics/cinematics/index.json").read_text(
                encoding="utf-8"
            )
        )
        self.game_source = read_source(ROOT, "src/game.c")
        self.header_source = (ROOT / "src/game.h").read_text(encoding="utf-8")
        self.fixtures = ROOT / "tests/fixtures"

    def validate(
        self,
        policy: object | None = None,
        campaign: object | None = None,
        fixtures: Path | None = None,
    ) -> dict[str, object]:
        return COMPATIBILITY.validate(
            self.policy if policy is None else policy,
            self.campaign if campaign is None else campaign,
            self.cinematics,
            self.game_source,
            self.header_source,
            self.fixtures if fixtures is None else fixtures,
        )

    def test_current_policy_locks_content_and_every_save_reader(self) -> None:
        report = self.validate()
        self.assertEqual(report["content_ids"], 358)
        self.assertEqual(
            report["save_versions"],
            [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17],
        )
        self.assertEqual(report["payload_bytes"], 4096)
        self.assertEqual(
            report["fingerprint"],
            COMPATIBILITY.EXPECTED_POLICY_FINGERPRINT,
        )

    def test_rejects_unmigrated_content_id_rename(self) -> None:
        policy = copy.deepcopy(self.policy)
        policy["content_ids"]["missions"][0] = "renamed-ledger"
        with self.assertRaisesRegex(ValueError, "missions content IDs drifted"):
            self.validate(policy=policy)

    def test_rejects_unmigrated_site_kit_id_rename(self) -> None:
        policy = copy.deepcopy(self.policy)
        policy["content_ids"]["site_kits"][0] = "renamed-site"
        with self.assertRaisesRegex(ValueError, "site_kits content IDs drifted"):
            self.validate(policy=policy)

    def test_identity_lock_requires_explicit_policy_review(self) -> None:
        policy = copy.deepcopy(self.policy)
        campaign = copy.deepcopy(self.campaign)
        policy["content_ids"]["missions"][0] = "renamed-ledger"
        campaign["missions"][0]["id"] = "renamed-ledger"
        with self.assertRaisesRegex(ValueError, "locked policy"):
            self.validate(policy=policy, campaign=campaign)

    def test_rejects_save_payload_size_drift(self) -> None:
        policy = copy.deepcopy(self.policy)
        policy["save_policy"]["payload_bytes"] = 513
        with self.assertRaisesRegex(ValueError, "payload size drifted"):
            self.validate(policy=policy)

    def test_rejects_missing_prior_version_fixture(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            fixtures = Path(temporary)
            for version in (
                1, 2, 3, 4, 5, 6, 7, 8, 9,
                10, 11, 12, 13, 14, 15,
            ):
                shutil.copy(
                    self.fixtures / f"save-v{version}.hex",
                    fixtures / f"save-v{version}.hex",
                )
            with self.assertRaisesRegex(ValueError, "version-16 fixture"):
                self.validate(fixtures=fixtures)


if __name__ == "__main__":
    unittest.main()
