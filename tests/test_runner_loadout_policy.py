"""Contracts for runner-owned loadouts and their controller quick actions."""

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
POLICY_PATH = ROOT / "packaging/runner-loadout-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_runner_loadout_policy",
    ROOT / "tools/check_runner_loadout_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
LOADOUT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LOADOUT)


class RunnerLoadoutPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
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
        game_source: str | None = None,
        main_source: str | None = None,
        profile: object | None = None,
    ) -> dict[str, int]:
        return LOADOUT.validate(
            self.policy if policy is None else policy,
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            main_source=(
                self.main_source if main_source is None else main_source
            ),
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
                "families": 8,
                "quick_actions": 8,
                "transfers": 4,
                "loadouts": 9,
                "controller": 8,
                "roundtrips": 1,
            },
        )

    def test_rejects_ownership_family_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["ownership_families"][6]["ownership_field"] = "shared_spells"
        with self.assertRaisesRegex(ValueError, "ownership family differs"):
            self.validate(changed)

    def test_rejects_quick_action_mapping_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["quick_actions"][3]["input"] = "k"
        with self.assertRaisesRegex(ValueError, "quick action differs"):
            self.validate(changed)

    def test_rejects_active_program_guard_removal(self) -> None:
        changed = self.game_source.replace(
            "(operator->active_program_mask & bit) == 0u",
            "(operator->program_library_mask & bit) == 0u",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "active program ownership"
        ):
            self.validate(game_source=changed)

    def test_rejects_controller_quick_action_bypass(self) -> None:
        changed = self.main_source.replace(
            "game_quick_action(game, CHUM_QUICK_PROGRAM_SPIKE)",
            "game_matrix_action(game, CHUM_PROGRAM_SPIKE)",
            1,
        )
        self.assertNotEqual(changed, self.main_source)
        with self.assertRaisesRegex(
            ValueError, "controller quick-action route is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_native_save_replay_removal(self) -> None:
        marker = "bool game_runner_loadout_selftest("
        prefix, replay = self.game_source.split(marker, 1)
        changed_replay = replay.replace(
            "game_save_decode(&restored, first, sizeof first)",
            "false",
            1,
        )
        changed = prefix + marker + changed_replay
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "native runner-loadout coverage is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        row = next(
            row
            for row in changed["requirements"]
            if row["id"] == "CR-RUNNER-010"
        )
        row["status"] = "PARTIAL"
        with self.assertRaisesRegex(ValueError, "is not DONE"):
            self.validate(profile=changed)


if __name__ == "__main__":
    unittest.main()
