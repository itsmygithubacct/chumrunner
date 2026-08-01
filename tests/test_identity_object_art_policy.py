"""Contracts for native recurring-identity and gameplay-object art."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/identity-object-art-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_identity_object_art_policy",
    ROOT / "tools/check_identity_object_art_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
IDENTITY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(IDENTITY)


class IdentityObjectArtPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.inputs = IDENTITY.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        arguments = dict(self.inputs)
        arguments.update(changes)
        return IDENTITY.validate(
            self.policy if policy is None else policy, **arguments
        )

    def test_current_policy_covers_every_identity_and_object_cell(
        self,
    ) -> None:
        self.assertEqual(
            self.validate(),
            {
                "identities": 20,
                "portrait_cells": 40,
                "object_cells": 96,
                "dialogues": 12,
                "cinematic_pages": 46,
                "interlude_pages": 13,
                "placements": 8,
                "renders": 8,
                "support": 3,
            },
        )

    def test_native_render_process_replays_are_identical(self) -> None:
        IDENTITY.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_coverage_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["coverage"]["portrait_cells"] = 39
        with self.assertRaisesRegex(ValueError, "coverage contract differs"):
            self.validate(changed)

    def test_rejects_capture_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["captures"][6]["crc32"] = "00000000"
        with self.assertRaisesRegex(ValueError, "capture contract differs"):
            self.validate(changed)

    def test_rejects_portrait_atlas_digest_drift(self) -> None:
        changed = self.inputs["portrait_bytes"] + b"drift"
        with self.assertRaisesRegex(ValueError, "portrait atlas digest"):
            self.validate(portrait_bytes=changed)

    def test_rejects_object_atlas_digest_drift(self) -> None:
        changed = self.inputs["object_bytes"] + b"drift"
        with self.assertRaisesRegex(ValueError, "object atlas digest"):
            self.validate(object_bytes=changed)

    def test_rejects_manifest_geometry_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["manifest"])
        atlas = next(
            item
            for item in changed["atlases"]
            if item["id"] == "objects-native"
        )
        atlas["grid"]["cell_width"] = 23
        with self.assertRaisesRegex(
            ValueError, "graphics manifest contract differs"
        ):
            self.validate(manifest=changed)

    def test_rejects_content_catalog_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["campaign"])
        changed["spells"].pop()
        with self.assertRaisesRegex(ValueError, "catalog differs: spells"):
            self.validate(campaign=changed)

    def test_rejects_speaker_mapping_drift(self) -> None:
        changed = self.inputs["game_source"].replace(
            'strcmp(speaker, "CHOIR NINE") == 0',
            'strcmp(speaker, "UNMAPPED") == 0',
            1,
        )
        with self.assertRaisesRegex(ValueError, "speaker identity mapping"):
            self.validate(game_source=changed)

    def test_rejects_inventory_icon_regression(self) -> None:
        changed = self.inputs["render_source"].replace(
            "static void draw_inventory(",
            "static void missing_draw_inventory(",
            1,
        )
        with self.assertRaisesRegex(ValueError, "function is missing"):
            self.validate(render_source=changed)

    def test_rejects_encounter_status_icon_regression(self) -> None:
        marker = "static void draw_tactical_enemy_actor("
        offset = self.inputs["render_source"].index(marker)
        changed = (
            self.inputs["render_source"][:offset]
            + self.inputs["render_source"][offset:].replace(
                "status_art_index(enemy->status)",
                "OBJECT_STATUS_START",
                1,
            )
        )
        with self.assertRaisesRegex(ValueError, "draw_tactical"):
            self.validate(render_source=changed)

    def test_rejects_story_text_width_regression(self) -> None:
        changed = self.inputs["render_source"].replace(
            "NULL,\n        game_l10n_source(caption->speaker)",
            "selected_portrait,\n"
            "        game_l10n_source(caption->speaker)",
            1,
        )
        with self.assertRaisesRegex(ValueError, "draw_cinematic"):
            self.validate(render_source=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.inputs["package_source"].replace(
            '    "packaging/identity-object-art-policy.json",\n',
            "",
            1,
        )
        with self.assertRaisesRegex(ValueError, "release package omits"):
            self.validate(package_source=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix=".identity-object-fake-", dir=ROOT
        ) as directory:
            binary = Path(directory) / "fake-identity-object"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS identity-object-art forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "replay output differs"):
                IDENTITY.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
