"""Contracts for bounded, event-driven crew loyalty."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/loyalty-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_loyalty_policy",
    ROOT / "tools/check_loyalty_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
LOYALTY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LOYALTY)


class LoyaltyPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = (ROOT / "src/game.c").read_text(
            encoding="utf-8"
        )
        cls.contract_source = (ROOT / "src/contracts.c").read_text(
            encoding="utf-8"
        )
        cls.render_source = (ROOT / "src/render.c").read_text(
            encoding="utf-8"
        )
        cls.main_source = (ROOT / "src/main.c").read_text(
            encoding="utf-8"
        )
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.package_source = (
            ROOT / "tools/package_release.py"
        ).read_text(encoding="utf-8")
        cls.profile = json.loads(
            (ROOT / "packaging/full-parity-profile.json").read_text(
                encoding="utf-8"
            )
        )

    def validate(
        self,
        policy: object | None = None,
        *,
        game_source: str | None = None,
        contract_source: str | None = None,
    ) -> dict[str, int]:
        return LOYALTY.validate(
            self.policy if policy is None else policy,
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            contract_source=(
                self.contract_source
                if contract_source is None
                else contract_source
            ),
            render_source=self.render_source,
            main_source=self.main_source,
            makefile=self.makefile,
            readme=self.readme,
            package_source=self.package_source,
            profile=self.profile,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "sources": 6,
                "thresholds": 3,
                "table_cases": 12,
                "integration_paths": 6,
                "roundtrips": 1,
            },
        )

    def test_rejects_source_delta_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["sources"][2]["events"]["friendly_harm"] = -1
        with self.assertRaisesRegex(
            ValueError, "source contract differs"
        ):
            self.validate(changed)

    def test_rejects_threshold_gap(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["thresholds"][1]["minimum"] = 4
        with self.assertRaisesRegex(
            ValueError, "threshold contract differs"
        ):
            self.validate(changed)

    def test_rejects_unbounded_runtime_mutation(self) -> None:
        changed = self.game_source.replace(
            "member->loyalty = clamp_int(",
            "member->loyalty = maximum_int(",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "bounded loyalty mutation evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_missing_friendly_harm_integration(self) -> None:
        marker = self.game_source.index(
            "static game_event use_tactical_item("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "CHUM_LOYALTY_FRIENDLY_HARM",
                "CHUM_LOYALTY_PAY",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "friendly-harm integration evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_missing_mission_outcome_integration(self) -> None:
        changed = self.contract_source.replace(
            "CHUM_LOYALTY_MISSION_FAILURE",
            "CHUM_LOYALTY_MISSION_SUCCESS",
            1,
        )
        self.assertNotEqual(changed, self.contract_source)
        with self.assertRaisesRegex(
            ValueError, "mission-outcome integration evidence is missing"
        ):
            self.validate(contract_source=changed)


if __name__ == "__main__":
    unittest.main()
