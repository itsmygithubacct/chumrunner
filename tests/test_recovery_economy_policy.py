"""Contracts for healing, stabilization, and recovery economics."""

from __future__ import annotations

import copy
import importlib.util
import json
import sys
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_PATH = ROOT / "packaging/recovery-economy-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_recovery_economy_policy",
    ROOT / "tools/check_recovery_economy_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
RECOVERY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(RECOVERY)


class RecoveryEconomyPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.content = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.contracts_source = (
            ROOT / "src/contracts.c"
        ).read_text(encoding="utf-8")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.render_source = read_source(ROOT, "src/render.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.profile = json.loads(
            (ROOT / "packaging/full-parity-profile.json").read_text(
                encoding="utf-8"
            )
        )
        cls.failure_matrix = json.loads(
            (ROOT / "packaging/failure-recovery-matrix.json").read_text(
                encoding="utf-8"
            )
        )
        cls.provenance = json.loads(
            (ROOT / "packaging/release-provenance.json").read_text(
                encoding="utf-8"
            )
        )
        cls.package_source = (
            ROOT / "tools/package_release.py"
        ).read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        *,
        content: object | None = None,
        game_source: str | None = None,
        profile: object | None = None,
        failure_matrix: object | None = None,
    ) -> dict[str, int]:
        return RECOVERY.validate(
            self.policy if policy is None else policy,
            content=self.content if content is None else content,
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            contracts_source=self.contracts_source,
            main_source=self.main_source,
            render_source=self.render_source,
            makefile=self.makefile,
            readme=self.readme,
            profile=self.profile if profile is None else profile,
            failure_matrix=(
                self.failure_matrix
                if failure_matrix is None
                else failure_matrix
            ),
            provenance=self.provenance,
            package_source=self.package_source,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "healing": 4,
                "stabilization": 2,
                "wounds": 4,
                "resource_costs": 4,
                "profiles": 3,
                "cycles": 768,
                "zero_credit": 256,
                "costed": 768,
                "static_armor": 1,
                "roundtrips": 1,
            },
        )

    def test_rejects_healing_route_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["healing_routes"][0]["cost"] = 0
        with self.assertRaisesRegex(ValueError, "healing_routes differs"):
            self.validate(changed)

    def test_rejects_free_medpatch_content(self) -> None:
        changed = copy.deepcopy(self.content)
        medpatch = next(
            row for row in changed["items"] if row["id"] == "medpatch"
        )
        medpatch["price"] = 0
        with self.assertRaisesRegex(ValueError, "priced finite"):
            self.validate(content=changed)

    def test_rejects_free_crew_wipe_recovery(self) -> None:
        changed = self.game_source.replace(
            "game_advance_campaign_time(game, CHUM_RECOVERY_WIPE_HOURS);",
            "",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(ValueError, "crew-loss recovery cost"):
            self.validate(game_source=changed)

    def test_rejects_persistent_wound_save_omission(self) -> None:
        changed = self.game_source.replace(
            "write_int(payload, &offset, member->recovery_runs);",
            "",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(ValueError, "save field is missing"):
            self.validate(game_source=changed)

    def test_rejects_undeclared_armor_degradation(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["armor_model"]["degradation"] = "durability"
        with self.assertRaisesRegex(ValueError, "armor_model differs"):
            self.validate(changed)

    def test_rejects_combat_loss_time_drift(self) -> None:
        changed = copy.deepcopy(self.failure_matrix)
        changed["cases"][0]["expected_costs"]["campaign_hours"] = 0
        with self.assertRaisesRegex(ValueError, "crew-wipe recovery time"):
            self.validate(failure_matrix=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        row = next(
            row
            for row in changed["requirements"]
            if row["id"] == "CR-COMBAT-010"
        )
        row["status"] = "PARTIAL"
        with self.assertRaisesRegex(ValueError, "is not DONE"):
            self.validate(profile=changed)


if __name__ == "__main__":
    unittest.main()
