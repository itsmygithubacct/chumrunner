"""Contracts for exact equipment comparison previews."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_equipment_preview_policy",
    ROOT / "tools/check_equipment_preview_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
EQUIPMENT_PREVIEW = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(EQUIPMENT_PREVIEW)


class EquipmentPreviewPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (
                ROOT / "packaging/equipment-preview-policy.json"
            ).read_text(encoding="utf-8")
        )
        self.sources = EQUIPMENT_PREVIEW.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return EQUIPMENT_PREVIEW.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "families": 3,
                "records": 51,
                "stats": 9,
                "capacity": 3,
                "compatibility": 6,
                "tradeoffs": 4,
                "nonmutating": 51,
                "keyboard": 6,
                "controller": 7,
                "viewports": 2,
                "renders": 3,
                "archive_support": 2,
            },
        )

    def test_rejects_missing_weapon_stat(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["families"][0]["fields"].remove("optimal-range")
        with self.assertRaisesRegex(ValueError, "family contract"):
            self.validate(changed)

    def test_rejects_capacity_semantic_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["semantic_contract"]["capacity_checks"] = 2
        with self.assertRaisesRegex(ValueError, "semantic contract"):
            self.validate(changed)

    def test_rejects_render_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["render_contract"]["renders"][0]["crc32"] = "00000000"
        with self.assertRaisesRegex(ValueError, "render contract"):
            self.validate(changed)

    def test_rejects_missing_persistent_strain_projection(self) -> None:
        source = self.sources["game_source"].replace(
            "projected.integrated_cyberware_mask |= bit;",
            "projected.integrated_cyberware_mask = "
            "member->integrated_cyberware_mask;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "shared equipment projection"
        ):
            self.validate(game_source=source)

    def test_rejects_missing_nonmutating_replay(self) -> None:
        source = self.sources["game_source"].replace(
            "memcmp(&game, &unchanged, sizeof game)",
            "memcmp(&game, &game, sizeof game)",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "equipment preview semantic replay"
        ):
            self.validate(game_source=source)

    def test_rejects_incomplete_weapon_renderer(self) -> None:
        source = self.sources["render_source"].replace(
            '"%s // PWR %d>%d RNG %d>%d OPT %d>%d AP %d>%d"',
            '"%s // PWR %d>%d RNG %d>%d AP %d>%d"',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "complete equipment comparison renderer"
        ):
            self.validate(render_source=source)

    def test_rejects_incomplete_clinic_renderer(self) -> None:
        source = self.sources["render_source"].replace(
            "equipment_derived_change_line(\n"
            "                &preview, line, sizeof line);",
            "(void)preview;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "clinic equipment comparison renderer"
        ):
            self.validate(render_source=source)

    def test_rejects_controller_workflow_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["input_contract"]["controller_presses"] = 6
        with self.assertRaisesRegex(ValueError, "input contract"):
            self.validate(changed)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/equipment-previews.md"
        )
        with self.assertRaisesRegex(
            ValueError, "provenance omits equipment preview"
        ):
            self.validate(provenance=provenance)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS equipment-preview forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                EQUIPMENT_PREVIEW.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
