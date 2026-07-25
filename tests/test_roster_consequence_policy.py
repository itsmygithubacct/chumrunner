"""Contracts for captured, recoverable, and permanent roster loss."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/roster-consequence-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_roster_consequence_policy",
    ROOT / "tools/check_roster_consequence_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
ROSTER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ROSTER)


class RosterConsequencePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = (ROOT / "src/game.c").read_text(
            encoding="utf-8"
        )
        cls.contracts_source = (ROOT / "src/contracts.c").read_text(
            encoding="utf-8"
        )
        cls.main_source = (ROOT / "src/main.c").read_text(
            encoding="utf-8"
        )
        cls.render_source = (ROOT / "src/render.c").read_text(
            encoding="utf-8"
        )
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.profile = json.loads(
            (ROOT / "packaging/full-parity-profile.json").read_text(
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
        game_source: str | None = None,
        profile: object | None = None,
    ) -> dict[str, int]:
        return ROSTER.validate(
            self.policy if policy is None else policy,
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
            provenance=self.provenance,
            package_source=self.package_source,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "states": 6,
                "modes": 2,
                "transitions": 10,
                "access_locks": 7,
                "roundtrips": 2,
            },
        )

    def test_rejects_state_semantic_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["states"][4]["inventory_access"] = True
        with self.assertRaisesRegex(ValueError, "state contract differs"):
            self.validate(changed)

    def test_rejects_transition_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["transitions"][6]["to"] = "captured"
        with self.assertRaisesRegex(ValueError, "transition contract differs"):
            self.validate(changed)

    def test_rejects_recovery_quote_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["recovery"]["quote"] = "fee"
        with self.assertRaisesRegex(ValueError, "recovery differs"):
            self.validate(changed)

    def test_rejects_missing_permanent_withdrawal_path(self) -> None:
        changed = self.game_source.replace(
            "member->runner_state = CHUM_RUNNER_LOST;",
            "member->runner_state = CHUM_RUNNER_CAPTURED;",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "withdrawal roster consequence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        row = next(
            row
            for row in changed["requirements"]
            if row["id"] == "CR-RUNNER-009"
        )
        row["status"] = "PARTIAL"
        with self.assertRaisesRegex(ValueError, "is not DONE"):
            self.validate(profile=changed)


if __name__ == "__main__":
    unittest.main()
