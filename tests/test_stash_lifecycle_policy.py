"""Contracts for shared-stash and personal-loadout lifecycle behavior."""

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
POLICY_PATH = ROOT / "packaging/stash-lifecycle-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_stash_lifecycle_policy",
    ROOT / "tools/check_stash_lifecycle_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
STASH_LIFECYCLE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(STASH_LIFECYCLE)


class StashLifecyclePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.profile = json.loads(
            (ROOT / "packaging/full-parity-profile.json").read_text(
                encoding="utf-8"
            )
        )
        cls.inventory_policy = json.loads(
            (ROOT / "packaging/inventory-ownership-policy.json").read_text(
                encoding="utf-8"
            )
        )
        cls.roster_policy = json.loads(
            (ROOT / "packaging/roster-consequence-policy.json").read_text(
                encoding="utf-8"
            )
        )
        cls.verbs_policy = json.loads(
            (ROOT / "packaging/inventory-verbs-policy.json").read_text(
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
        readme: str | None = None,
        profile: object | None = None,
        provenance: object | None = None,
        package_source: str | None = None,
    ) -> dict[str, int]:
        return STASH_LIFECYCLE.validate(
            self.policy if policy is None else policy,
            header=self.header,
            game_source=(
                self.game_source
                if game_source is None
                else game_source
            ),
            main_source=self.main_source,
            makefile=self.makefile,
            readme=self.readme if readme is None else readme,
            profile=self.profile if profile is None else profile,
            inventory_policy=self.inventory_policy,
            roster_policy=self.roster_policy,
            verbs_policy=self.verbs_policy,
            provenance=(
                self.provenance
                if provenance is None
                else provenance
            ),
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
                "domains": 6,
                "states": 6,
                "preserved": 6,
                "accessible": 4,
                "locked": 2,
                "transfers": 6,
                "protected": 4,
                "migrations": 6,
                "roundtrips": 6,
            },
        )

    def test_rejects_shared_storage_domain_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["storage_domains"][1]["field"] = "ammo"
        with self.assertRaisesRegex(
            ValueError, "storage domain contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_incapacitated_access_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["access_states"][3]["inventory_access"] = False
        with self.assertRaisesRegex(
            ValueError, "runner-state access contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_protected_record_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["protected_records"][1][
            "protection"
        ] = "sale-rejected"
        with self.assertRaisesRegex(
            ValueError, "protected record contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_matrix_transfer_access_removal(self) -> None:
        marker = self.game_source.index(
            "game_event game_matrix_file_transfer("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "member_inventory_accessible(source)",
                "missing_source_access(source)",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "Matrix-file transfer access evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_v6_normalization_removal(self) -> None:
        marker = self.game_source.index(
            "static void normalize_migrated_economy("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "game->stash_equipment_mask = 0u",
                "game->missing_stash_equipment = 0u",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "legacy stash normalization evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_normal_transition_replay_removal(self) -> None:
        marker = self.game_source.index(
            "static bool stash_lifecycle_prepare_state("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "CHUM_SERVICE_RUNNER_CONTRACT",
                "CHUM_SERVICE_MISSING_CONTRACT",
            )
        )
        with self.assertRaisesRegex(
            ValueError,
            "normal-action lifecycle transitions evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        requirement = next(
            record
            for record in changed["requirements"]
            if record["id"] == "CR-ECO-007"
        )
        requirement["status"] = "PARTIAL"
        with self.assertRaisesRegex(
            ValueError, "CR-ECO-007 is not sealed DONE"
        ):
            self.validate(profile=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.provenance)
        changed["required_archive_paths"].remove(
            "packaging/stash-lifecycle-policy.json"
        )
        with self.assertRaisesRegex(
            ValueError,
            "release provenance does not require the stash lifecycle policy",
        ):
            self.validate(provenance=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "packaging/stash-lifecycle-policy.json",\n',
            "",
        )
        with self.assertRaisesRegex(
            ValueError, "release package omits the stash lifecycle policy"
        ):
            self.validate(package_source=changed)


if __name__ == "__main__":
    unittest.main()
