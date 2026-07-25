"""Contracts for earned advancement, final purchases, and migration."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/advancement-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_advancement_policy",
    ROOT / "tools/check_advancement_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
ADVANCEMENT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ADVANCEMENT)


class AdvancementPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = (ROOT / "src/game.c").read_text(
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

    def validate(
        self,
        policy: object | None = None,
        *,
        game_source: str | None = None,
    ) -> dict[str, int]:
        return ADVANCEMENT.validate(
            self.policy if policy is None else policy,
            root=ROOT,
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            render_source=self.render_source,
            main_source=self.main_source,
            makefile=self.makefile,
            readme=self.readme,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "upgrade_paths": 4,
                "prerequisite_checks": 3,
                "cap_checks": 2,
                "refund_checks": 1,
                "migrations": 2,
                "roundtrips": 1,
            },
        )

    def test_rejects_earned_currency_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["currency"]["xp_threshold"] = 20
        with self.assertRaisesRegex(
            ValueError, "currency contract differs"
        ):
            self.validate(changed)

    def test_rejects_refundable_advancement(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["refund_policy"]["allowed"] = True
        with self.assertRaisesRegex(ValueError, "refund policy differs"):
            self.validate(changed)

    def test_rejects_legacy_xp_double_credit(self) -> None:
        changed = self.game_source.replace(
            "member->xp %= 40;",
            "member->xp = member->xp;",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "migration evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_missing_magic_expertise_replay(self) -> None:
        marker = self.game_source.index(
            "bool game_advancement_selftest("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "CHUM_SKILL_MAGIC",
                "CHUM_SKILL_SECURITY",
            )
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "selftest evidence is missing"
        ):
            self.validate(game_source=changed)


if __name__ == "__main__":
    unittest.main()
