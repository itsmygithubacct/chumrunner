"""Contracts for bounded per-runner inventory and loadout ownership."""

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
POLICY_PATH = ROOT / "packaging/inventory-ownership-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_inventory_ownership_policy",
    ROOT / "tools/check_inventory_ownership_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
INVENTORY_OWNERSHIP = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(INVENTORY_OWNERSHIP)


class InventoryOwnershipPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(
            POLICY_PATH.read_text(encoding="utf-8")
        )
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.package_source = (
            ROOT / "tools/package_release.py"
        ).read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        *,
        game_source: str | None = None,
    ) -> dict[str, int]:
        return INVENTORY_OWNERSHIP.validate(
            self.policy if policy is None else policy,
            header=self.header,
            game_source=(
                self.game_source
                if game_source is None
                else game_source
            ),
            main_source=self.main_source,
            makefile=self.makefile,
            readme=self.readme,
            package_source=self.package_source,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "runners": 3,
                "ownership_families": 7,
                "capacity_models": 4,
                "transfer_checks": 4,
                "equip_checks": 6,
                "roundtrips": 1,
            },
        )

    def test_rejects_personal_capacity_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["capacities"]["personal_slots"] = 13
        with self.assertRaisesRegex(
            ValueError, "capacity contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_program_ownership_field_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["ownership_families"][-1][
            "ownership_field"
        ] = "active_program_mask"
        with self.assertRaisesRegex(
            ValueError, "ownership family contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_equipped_transfer_protection_removal(self) -> None:
        marker = self.game_source.index(
            "game_event game_inventory_transfer("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "equipment_is_equipped(",
                "missing_equipped_protection(",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "inventory transfer evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_program_save_omission(self) -> None:
        marker = self.game_source.index("size_t game_save_encode(")
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "member->program_library_mask",
                "member->missing_program_library",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "save encoder evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_program_equip_replay_removal(self) -> None:
        marker = self.game_source.index(
            "bool game_inventory_ownership_selftest("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "game_program_toggle(",
                "missing_program_toggle(",
            )
        )
        with self.assertRaisesRegex(
            ValueError, "native ownership selftest evidence is missing"
        ):
            self.validate(game_source=changed)


if __name__ == "__main__":
    unittest.main()
