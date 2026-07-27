"""Contracts for authored mission-site landmark presentation."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/mission-site-landmark-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_mission_site_landmark_policy",
    ROOT / "tools/check_mission_site_landmark_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
MISSION_SITES = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MISSION_SITES)


class MissionSiteLandmarkPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.inputs = MISSION_SITES.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        arguments = dict(self.inputs)
        arguments.update(changes)
        return MISSION_SITES.validate(
            self.policy if policy is None else policy, **arguments
        )

    def test_current_policy_covers_every_mission_site_cell(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "missions": 12,
                "sites": 12,
                "parts": 3,
                "cells": 36,
                "renders": 52,
                "support": 3,
            },
        )

    def test_native_render_process_replays_are_identical(self) -> None:
        MISSION_SITES.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_coverage_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["coverage"]["objective_landmarks"] = 11
        with self.assertRaisesRegex(
            ValueError, "coverage contract differs"
        ):
            self.validate(changed)

    def test_rejects_placement_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["placements"][8]["security"] = [496, 64]
        with self.assertRaisesRegex(
            ValueError, "placement differs: 8"
        ):
            self.validate(changed)

    def test_rejects_capture_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["captures"]["encounter_crc32"][7] = "00000000"
        with self.assertRaisesRegex(
            ValueError, "capture contract differs"
        ):
            self.validate(changed)

    def test_rejects_instance_placement_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["mission_instance"]["objective"] = [304, 160]
        with self.assertRaisesRegex(
            ValueError, "instance placement differs"
        ):
            self.validate(changed)

    def test_rejects_atlas_digest_drift(self) -> None:
        changed = self.inputs["atlas_bytes"] + b"drift"
        with self.assertRaisesRegex(
            ValueError, "native mission-site atlas digest differs"
        ):
            self.validate(atlas_bytes=changed)

    def test_rejects_manifest_geometry_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["manifest"])
        atlas = next(
            item
            for item in changed["atlases"]
            if item["id"] == "mission-sites-native"
        )
        atlas["grid"]["cell_width"] = 63
        with self.assertRaisesRegex(
            ValueError, "graphics manifest contract differs"
        ):
            self.validate(manifest=changed)

    def test_rejects_campaign_mission_order_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["campaign"])
        changed["missions"][0], changed["missions"][1] = (
            changed["missions"][1],
            changed["missions"][0],
        )
        with self.assertRaisesRegex(
            ValueError, "mission order or targets differ"
        ):
            self.validate(campaign=changed)

    def test_rejects_site_route_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["campaign"])
        changed["site_kits"][4]["routes"].pop()
        with self.assertRaisesRegex(
            ValueError, "site-kit order or route coverage differs"
        ):
            self.validate(campaign=changed)

    def test_rejects_generator_identity_drift(self) -> None:
        changed = self.inputs["generator_source"].replace(
            '"azure-ghost-carriage",',
            '"generic-transit-site",',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "SITE_IDS differs"
        ):
            self.validate(generator_source=changed)

    def test_rejects_background_layer_removal(self) -> None:
        changed = self.inputs["render_source"].replace(
            "static void draw_native_mission_site_layer(",
            "static void missing_native_mission_site_layer(",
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
            "draw_native_mission_site_foreground_layer(",
            "missing_native_mission_site_foreground_layer(",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "encounter mission-site foreground evidence is missing",
        ):
            self.validate(render_source=prefix + suffix)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.inputs["package_source"].replace(
            '    "packaging/mission-site-landmark-policy.json",\n',
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "release package omits mission-site support"
        ):
            self.validate(package_source=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix=".mission-site-fake-", dir=ROOT
        ) as directory:
            binary = Path(directory) / "fake-mission-sites"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS mission-sites forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "capture inventory differs"
            ):
                MISSION_SITES.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
