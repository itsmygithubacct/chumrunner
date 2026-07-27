"""Contracts for authored area and district landmark presentation."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/district-landmark-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_district_landmark_policy",
    ROOT / "tools/check_district_landmark_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
LANDMARKS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LANDMARKS)


class DistrictLandmarkPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.inputs = LANDMARKS.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        arguments = dict(self.inputs)
        arguments.update(changes)
        return LANDMARKS.validate(
            self.policy if policy is None else policy, **arguments
        )

    def test_current_policy_covers_every_native_landmark_cell(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "areas": 30,
                "exterior": 14,
                "residents": 8,
                "stories": 4,
                "cells": 56,
                "renders": 57,
                "support": 3,
            },
        )

    def test_native_render_process_replays_are_identical(self) -> None:
        LANDMARKS.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_coverage_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["coverage"]["area_signatures"] = 29
        with self.assertRaisesRegex(
            ValueError, "coverage contract differs"
        ):
            self.validate(changed)

    def test_rejects_capture_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["captures"]["story_crc32"][2] = "00000000"
        with self.assertRaisesRegex(
            ValueError, "capture contract differs"
        ):
            self.validate(changed)

    def test_rejects_atlas_digest_drift(self) -> None:
        changed = self.inputs["atlas_bytes"] + b"drift"
        with self.assertRaisesRegex(
            ValueError, "native landmark atlas digest differs"
        ):
            self.validate(atlas_bytes=changed)

    def test_rejects_manifest_geometry_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["manifest"])
        atlas = next(
            item
            for item in changed["atlases"]
            if item["id"] == "landmarks-native"
        )
        atlas["grid"]["cell_width"] = 63
        with self.assertRaisesRegex(
            ValueError, "graphics manifest contract differs"
        ):
            self.validate(manifest=changed)

    def test_rejects_campaign_area_order_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["campaign"])
        changed["areas"][0], changed["areas"][1] = (
            changed["areas"][1],
            changed["areas"][0],
        )
        with self.assertRaisesRegex(
            ValueError, "campaign area order differs"
        ):
            self.validate(campaign=changed)

    def test_rejects_generator_identity_drift(self) -> None:
        changed = self.inputs["generator_source"].replace(
            '"azure-platform-clock",',
            '"generic-platform-object",',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "EXTERIOR_LABELS differs"
        ):
            self.validate(generator_source=changed)

    def test_rejects_background_layer_removal(self) -> None:
        changed = self.inputs["render_source"].replace(
            "draw_native_area_landmark_layer(",
            "missing_native_area_landmark_layer(",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "function is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_encounter_foreground_regression(self) -> None:
        marker = "static void draw_tactical("
        offset = self.inputs["render_source"].index(marker)
        prefix = self.inputs["render_source"][:offset]
        suffix = self.inputs["render_source"][offset:].replace(
            "draw_native_area_landmark_foreground_layer(",
            "missing_native_area_landmark_foreground_layer(",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "encounter landmark foreground evidence is missing"
        ):
            self.validate(render_source=prefix + suffix)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.inputs["package_source"].replace(
            '    "packaging/district-landmark-policy.json",\n',
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "release package omits district landmark support"
        ):
            self.validate(package_source=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix=".district-landmark-fake-", dir=ROOT
        ) as directory:
            binary = Path(directory) / "fake-landmarks"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS district-landmarks forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "capture inventory differs"
            ):
                LANDMARKS.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
