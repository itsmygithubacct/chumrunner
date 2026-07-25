"""Contracts for controller-only inventory verb coverage."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/inventory-verbs-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_inventory_verbs_policy",
    ROOT / "tools/check_inventory_verbs_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
INVENTORY_VERBS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(INVENTORY_VERBS)


class InventoryVerbsPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(
            POLICY_PATH.read_text(encoding="utf-8")
        )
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
        main_source: str | None = None,
        game_source: str | None = None,
    ) -> dict[str, int]:
        return INVENTORY_VERBS.validate(
            self.policy if policy is None else policy,
            game_source=(
                self.game_source
                if game_source is None
                else game_source
            ),
            main_source=(
                self.main_source
                if main_source is None
                else main_source
            ),
            render_source=self.render_source,
            makefile=self.makefile,
            readme=self.readme,
            package_source=self.package_source,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "verbs": 8,
                "invalid_cases": 11,
                "protected_records": 2,
                "protected_rejections": 4,
                "controller_events": 52,
            },
        )

    def test_rejects_inventory_verb_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["verbs"][4]["keys"] = ["R"]
        with self.assertRaisesRegex(
            ValueError, "inventory verb contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_missing_invalid_case(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["invalid_cases"].pop()
        with self.assertRaisesRegex(
            ValueError, "invalid case contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_controller_handler_route_removal(self) -> None:
        changed = self.main_source.replace(
            "game_vendor_sell(",
            "missing_vendor_sell(",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "controller handler evidence is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_direct_action_call_in_controller_replay(self) -> None:
        marker = self.main_source.index(
            "static bool inventory_verbs_controller_selftest("
        )
        changed = (
            self.main_source[:marker]
            + self.main_source[marker:].replace(
                "game_init(&game);",
                "game_inventory_drop(&game, 0, "
                "CHUM_INVENTORY_ITEMS, 0, 1);\n"
                "    game_init(&game);",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "controller replay bypasses input handler"
        ):
            self.validate(main_source=changed)

    def test_rejects_controller_boundary_bypass(self) -> None:
        changed = self.main_source.replace(
            "handle_key(&event, game, NULL, NULL, false);",
            "missing_handler(&event, game);",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "controller boundary evidence is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_mission_file_protection_removal(self) -> None:
        marker = self.game_source.index(
            "game_event game_matrix_file_delete("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "file->mission_bound",
                "file->missing_mission_bound",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "mission-file delete protection evidence is missing"
        ):
            self.validate(game_source=changed)


if __name__ == "__main__":
    unittest.main()
