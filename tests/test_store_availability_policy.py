"""Contracts for authored store classes and availability gates."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/store-availability-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_store_availability_policy",
    ROOT / "tools/check_store_availability_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
STORE_AVAILABILITY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(STORE_AVAILABILITY)


class StoreAvailabilityPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(
            POLICY_PATH.read_text(encoding="utf-8")
        )
        cls.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(
                encoding="utf-8"
            )
        )
        cls.compiler_source = (
            ROOT / "tools/compile_game_content.py"
        ).read_text(encoding="utf-8")
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = (ROOT / "src/game.c").read_text(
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
        cls.package_source = (
            ROOT / "tools/package_release.py"
        ).read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        *,
        campaign: object | None = None,
        compiler_source: str | None = None,
        game_source: str | None = None,
        render_source: str | None = None,
    ) -> dict[str, int]:
        return STORE_AVAILABILITY.validate(
            self.policy if policy is None else policy,
            campaign=self.campaign if campaign is None else campaign,
            compiler_source=(
                self.compiler_source
                if compiler_source is None
                else compiler_source
            ),
            header=self.header,
            game_source=(
                self.game_source
                if game_source is None
                else game_source
            ),
            main_source=self.main_source,
            render_source=(
                self.render_source
                if render_source is None
                else render_source
            ),
            makefile=self.makefile,
            readme=self.readme,
            package_source=self.package_source,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "stores": 5,
                "classes": 5,
                "dimensions": 5,
                "admissions": 5,
                "rejections": 18,
                "transaction_rechecks": 1,
            },
        )

    def test_rejects_store_class_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["store_classes"][2]["display_name"] = "TECH"
        with self.assertRaisesRegex(
            ValueError, "store class contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_missing_availability_dimension(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["availability_dimensions"].remove("faction")
        with self.assertRaisesRegex(
            ValueError, "availability dimensions differ"
        ):
            self.validate(policy=changed)

    def test_rejects_authored_faction_threshold_drift(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["vendors"][4]["minimum_faction_reputation"] = -1
        with self.assertRaisesRegex(
            ValueError, "campaign vendor 4 differs from policy"
        ):
            self.validate(campaign=changed)

    def test_rejects_authored_supplier_schedule_drift(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["vendors"][2]["close_hour"] = 21
        with self.assertRaisesRegex(
            ValueError, "campaign vendor 2 differs from policy"
        ):
            self.validate(campaign=changed)

    def test_rejects_compiler_contact_relation_removal(self) -> None:
        changed = self.compiler_source.replace(
            "vendor {index} required_contact must share its faction",
            "missing vendor contact faction relation",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "content compiler evidence is missing"
        ):
            self.validate(compiler_source=changed)

    def test_rejects_runtime_faction_gate_removal(self) -> None:
        marker = self.game_source.index(
            "static bool vendor_policy_accessible("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "game->faction_reputation[vendor->faction_id]",
                "game->missing_faction_reputation[vendor->faction_id]",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "runtime availability evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_runtime_schedule_gate_removal(self) -> None:
        marker = self.game_source.index(
            "static bool vendor_policy_accessible("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "!local_hour_in_window(",
                "!missing_local_hour_in_window(",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "runtime availability evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_transaction_recheck_removal(self) -> None:
        marker = self.game_source.index(
            "bool game_store_availability_selftest("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "game_vendor_buy(",
                "missing_vendor_buy(",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "native store availability selftest "
            "evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_readable_policy_label_removal(self) -> None:
        changed = self.render_source.replace(
            "game_vendor_policy_name(vendor->policy)",
            "(int)vendor->policy",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "store presentation evidence is missing"
        ):
            self.validate(render_source=changed)


if __name__ == "__main__":
    unittest.main()
