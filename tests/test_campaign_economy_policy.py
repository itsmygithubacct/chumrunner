"""Contracts for recurring runner pay and bounded campaign economics."""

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
POLICY_PATH = ROOT / "packaging/campaign-economy-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_campaign_economy_policy",
    ROOT / "tools/check_campaign_economy_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
ECONOMY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ECONOMY)


class CampaignEconomyPolicyTests(unittest.TestCase):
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
        contracts_source: str | None = None,
        profile: object | None = None,
        package_source: str | None = None,
    ) -> dict[str, int]:
        return ECONOMY.validate(
            self.policy if policy is None else policy,
            content=self.content if content is None else content,
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            contracts_source=(
                self.contracts_source
                if contracts_source is None
                else contracts_source
            ),
            main_source=self.main_source,
            render_source=self.render_source,
            makefile=self.makefile,
            readme=self.readme,
            profile=self.profile if profile is None else profile,
            provenance=self.provenance,
            package_source=(
                self.package_source
                if package_source is None
                else package_source
            ),
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "income": 2,
                "expenses": 11,
                "payroll_settlements": 3,
                "paid_runners": 3,
                "lapses": 2,
                "upgrades": 5,
                "anti_profit": 768,
                "simulations": 6144,
                "constrained": 3194,
                "bankruptcy_recoveries": 8340,
            },
        )

    def test_rejects_income_route_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["income_routes"][0]["records"] = 11
        with self.assertRaisesRegex(ValueError, "income_routes differs"):
            self.validate(changed)

    def test_rejects_missing_expense_family(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["expense_families"].pop()
        with self.assertRaisesRegex(ValueError, "expense_families differs"):
            self.validate(changed)

    def test_rejects_nonrecurring_payroll_trigger(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["runner_payroll"]["trigger"] = "rehire-only"
        with self.assertRaisesRegex(ValueError, "runner_payroll differs"):
            self.validate(changed)

    def test_rejects_missing_settlement_integration(self) -> None:
        changed = self.contracts_source.replace(
            "game_settle_runner_payroll(game, reward, &payroll)",
            "game_settle_runner_payroll(game, 0, &payroll)",
            1,
        )
        self.assertNotEqual(changed, self.contracts_source)
        with self.assertRaisesRegex(ValueError, "recurring pay"):
            self.validate(contracts_source=changed)

    def test_rejects_free_cyberdeck_upgrade(self) -> None:
        changed = copy.deepcopy(self.content)
        deck = next(
            row
            for row in changed["cyberdecks"]
            if row["id"] == "glass-eel"
        )
        deck["price"] = 0
        with self.assertRaisesRegex(ValueError, "positive authored"):
            self.validate(content=changed)

    def test_rejects_shortened_anti_profit_replay(self) -> None:
        changed = self.game_source.replace(
            "cycle < 256", "cycle < 255", 1
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(ValueError, "native campaign economy"):
            self.validate(game_source=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        row = next(
            row
            for row in changed["requirements"]
            if row["id"] == "CR-ECO-005"
        )
        row["status"] = "PARTIAL"
        with self.assertRaisesRegex(ValueError, "is not DONE"):
            self.validate(profile=changed)

    def test_rejects_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "packaging/campaign-economy-policy.json",\n',
            "",
            1,
        )
        self.assertNotEqual(changed, self.package_source)
        with self.assertRaisesRegex(ValueError, "release package omits"):
            self.validate(package_source=changed)


if __name__ == "__main__":
    unittest.main()
