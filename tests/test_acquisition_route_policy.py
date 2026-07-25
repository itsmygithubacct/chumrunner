"""Contracts for three distinct AP-ammunition acquisition routes."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/acquisition-route-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_acquisition_route_policy",
    ROOT / "tools/check_acquisition_route_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
ACQUISITION = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ACQUISITION)


class AcquisitionRoutePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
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
        cls.profile = json.loads(
            (ROOT / "packaging/full-parity-profile.json").read_text(
                encoding="utf-8"
            )
        )
        cls.store_policy = json.loads(
            (ROOT / "packaging/store-availability-policy.json").read_text(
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
        campaign: object | None = None,
        compiler_source: str | None = None,
        game_source: str | None = None,
        render_source: str | None = None,
        profile: object | None = None,
        store_policy: object | None = None,
        package_source: str | None = None,
    ) -> dict[str, int]:
        return ACQUISITION.validate(
            self.policy if policy is None else policy,
            campaign=self.campaign if campaign is None else campaign,
            compiler_source=(
                self.compiler_source
                if compiler_source is None
                else compiler_source
            ),
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            main_source=self.main_source,
            render_source=(
                self.render_source
                if render_source is None
                else render_source
            ),
            makefile=self.makefile,
            readme=self.readme,
            profile=self.profile if profile is None else profile,
            store_policy=(
                self.store_policy
                if store_policy is None
                else store_policy
            ),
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
                "routes": 3,
                "purchases": 3,
                "prices": 3,
                "social": 3,
                "rejected": 6,
                "atomic": 3,
                "hours": 3,
                "favors": 1,
                "closures": 1,
                "roundtrips": 3,
            },
        )

    def test_rejects_route_price_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["routes"][0]["low_social_price"] = 24
        with self.assertRaisesRegex(ValueError, "routes differ"):
            self.validate(changed)

    def test_rejects_missing_route(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["routes"].pop()
        with self.assertRaisesRegex(ValueError, "routes differ"):
            self.validate(changed)

    def test_rejects_target_stock_route_removal(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["vendors"][2]["items"].remove("ap-ammo")
        with self.assertRaisesRegex(ValueError, "exactly the three"):
            self.validate(campaign=changed)

    def test_rejects_compiler_cost_field_removal(self) -> None:
        changed = self.compiler_source.replace(
            '"fulfillment_hours", "faction_favor_cost",\n',
            "",
            1,
        )
        self.assertNotEqual(changed, self.compiler_source)
        with self.assertRaisesRegex(ValueError, "content compiler"):
            self.validate(compiler_source=changed)

    def test_rejects_runtime_time_cost_removal(self) -> None:
        changed = self.game_source.replace(
            "game_advance_campaign_time(game, vendor->fulfillment_hours);",
            "game_advance_campaign_time(game, 0);",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(ValueError, "vendor acquisition"):
            self.validate(game_source=changed)

    def test_rejects_ui_route_cost_removal(self) -> None:
        changed = self.render_source.replace(
            "COSTS APPLY ONLY AFTER A VALID BUY",
            "PURCHASE CONFIRMED",
            1,
        )
        self.assertNotEqual(changed, self.render_source)
        with self.assertRaisesRegex(ValueError, "vendor UI"):
            self.validate(render_source=changed)

    def test_rejects_store_policy_cost_drift(self) -> None:
        changed = copy.deepcopy(self.store_policy)
        changed["store_classes"][4]["faction_favor_cost"] = 0
        with self.assertRaisesRegex(
            ValueError, "store availability policy"
        ):
            self.validate(store_policy=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        row = next(
            row
            for row in changed["requirements"]
            if row["id"] == "CR-ECO-006"
        )
        row["status"] = "PARTIAL"
        with self.assertRaisesRegex(ValueError, "is not DONE"):
            self.validate(profile=changed)

    def test_rejects_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "packaging/acquisition-route-policy.json",\n',
            "",
            1,
        )
        self.assertNotEqual(changed, self.package_source)
        with self.assertRaisesRegex(ValueError, "release package omits"):
            self.validate(package_source=changed)


if __name__ == "__main__":
    unittest.main()
