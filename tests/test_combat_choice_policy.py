"""Contracts for category-optimal physical-combat scenarios."""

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
POLICY_PATH = ROOT / "packaging/combat-choice-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_combat_choice_policy",
    ROOT / "tools/check_combat_choice_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
COMBAT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(COMBAT)


class CombatChoicePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.content = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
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
        profile: object | None = None,
    ) -> dict[str, int]:
        return COMBAT.validate(
            self.policy if policy is None else policy,
            content=self.content if content is None else content,
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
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
                "categories": 4,
                "scenarios": 4,
                "comparisons": 12,
                "optimal": 4,
                "positioning": 4,
                "resources": 4,
                "collateral": 2,
                "capture": 4,
                "ordinary_armor": 4,
            },
        )

    def test_rejects_category_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["categories"][2]["resource"] = "free-area-effect"
        with self.assertRaisesRegex(ValueError, "combat category differs"):
            self.validate(changed)

    def test_rejects_scenario_winner_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["scenarios"][3]["winner"] = "firearms"
        with self.assertRaisesRegex(ValueError, "combat scenario differs"):
            self.validate(changed)

    def test_rejects_enemy_without_ordinary_armor(self) -> None:
        changed = copy.deepcopy(self.content)
        enemy = next(
            row
            for row in changed["enemies"]
            if row["id"] == "street-enforcer"
        )
        enemy["armor"] = 0
        with self.assertRaisesRegex(ValueError, "positive ordinary armor"):
            self.validate(content=changed)

    def test_rejects_area_collateral_consequence_removal(self) -> None:
        changed = self.game_source.replace(
            "CHUM_LOYALTY_FRIENDLY_HARM",
            "CHUM_LOYALTY_PAY",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "area-effect tradeoff is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_category_comparator_removal(self) -> None:
        marker = "bool game_combat_choice_selftest("
        prefix, replay = self.game_source.split(marker, 1)
        changed_replay = replay.replace(
            "choices[COMBAT_CHOICE_AREA].enemy_damage <=",
            "choices[COMBAT_CHOICE_AREA].enemy_damage <",
            1,
        )
        changed = prefix + marker + changed_replay
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "category-optimal comparator is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        row = next(
            row
            for row in changed["requirements"]
            if row["id"] == "CR-COMBAT-004"
        )
        row["status"] = "PARTIAL"
        with self.assertRaisesRegex(ValueError, "is not DONE"):
            self.validate(profile=changed)


if __name__ == "__main__":
    unittest.main()
