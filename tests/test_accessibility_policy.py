"""Contracts for accessibility settings, behavior, and golden captures."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_PATH = ROOT / "packaging/accessibility-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_accessibility_policy",
    ROOT / "tools/check_accessibility_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
ACCESSIBILITY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ACCESSIBILITY)


class AccessibilityPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.config_source = (ROOT / "accessibility.cfg").read_text(
            encoding="utf-8"
        )
        cls.accessibility_header = (
            ROOT / "src/accessibility.h"
        ).read_text(encoding="utf-8")
        cls.accessibility_source = (
            ROOT / "src/accessibility.c"
        ).read_text(encoding="utf-8")
        cls.game_header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.input_source = (ROOT / "src/input.c").read_text(encoding="utf-8")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.render_source = read_source(ROOT, "src/render.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.checklist = (
            ROOT / "docs/accessibility-checklist.md"
        ).read_text(encoding="utf-8")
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
        config_source: str | None = None,
        accessibility_source: str | None = None,
        game_source: str | None = None,
        main_source: str | None = None,
        render_source: str | None = None,
        checklist: str | None = None,
        profile: object | None = None,
        provenance: object | None = None,
        package_source: str | None = None,
    ) -> dict[str, int]:
        return ACCESSIBILITY.validate(
            self.policy if policy is None else policy,
            config_source=(
                self.config_source
                if config_source is None
                else config_source
            ),
            accessibility_header=self.accessibility_header,
            accessibility_source=(
                self.accessibility_source
                if accessibility_source is None
                else accessibility_source
            ),
            game_header=self.game_header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            input_source=self.input_source,
            main_source=(
                self.main_source if main_source is None else main_source
            ),
            render_source=(
                self.render_source
                if render_source is None
                else render_source
            ),
            makefile=self.makefile,
            readme=self.readme,
            checklist=(
                self.checklist if checklist is None else checklist
            ),
            profile=self.profile if profile is None else profile,
            provenance=(
                self.provenance if provenance is None else provenance
            ),
            package_source=(
                self.package_source
                if package_source is None
                else package_source
            ),
        )

    def run_config_check(self, source: str) -> subprocess.CompletedProcess[str]:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "accessibility.cfg"
            path.write_text(source, encoding="utf-8")
            return subprocess.run(
                [str(ROOT / "chumrunner"), "--accessibility-check", str(path)],
                check=False,
                capture_output=True,
                text=True,
            )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "settings": 6,
                "text_speeds": 4,
                "battle_speeds": 3,
                "story_modes": 3,
                "modes": 13,
                "viewports": 3,
                "renders": 39,
                "goldens": 5,
                "cues": 9,
                "reduced_checks": 2,
                "hold_modes": 2,
                "tactical_assists": 2,
                "manual_scenarios": 8,
            },
        )

    def test_rejects_text_speed_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["features"]["text_speed"]["values"].remove("slow")
        with self.assertRaisesRegex(
            ValueError, "accessibility feature contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_golden_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["automated_test"]["goldens"][0]["crc32"] = "00000000"
        with self.assertRaisesRegex(
            ValueError, "automated accessibility contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_default_config_drift(self) -> None:
        changed = self.config_source.replace(
            "hold-actions=hold", "hold-actions=toggle"
        )
        with self.assertRaisesRegex(
            ValueError, "accessibility.cfg defaults differ"
        ):
            self.validate(config_source=changed)

    def test_native_parser_accepts_only_the_complete_packaged_schema(self) -> None:
        self.assertEqual(self.run_config_check(self.config_source).returncode, 0)
        missing = self.config_source.replace("reduced-flash=false\n", "")
        self.assertNotEqual(self.run_config_check(missing).returncode, 0)

    def test_native_parser_rejects_duplicate_and_unknown_keys(self) -> None:
        duplicate = self.config_source + "text-speed=slow\n"
        unknown = self.config_source + "future-setting=true\n"
        self.assertNotEqual(self.run_config_check(duplicate).returncode, 0)
        self.assertNotEqual(self.run_config_check(unknown).returncode, 0)

    def test_native_parser_rejects_invalid_values(self) -> None:
        invalid = self.config_source.replace(
            "battle-speed=normal", "battle-speed=turbo"
        )
        self.assertNotEqual(self.run_config_check(invalid).returncode, 0)

    def test_rejects_transactional_config_removal(self) -> None:
        changed = self.accessibility_source.replace(
            "*settings = candidate;", "*settings = *settings;"
        )
        with self.assertRaisesRegex(
            ValueError, "accessibility runtime evidence is missing"
        ):
            self.validate(accessibility_source=changed)

    def test_rejects_battle_speed_runtime_removal(self) -> None:
        changed = self.game_source.replace(
            "presentation_step", "visual_delta"
        )
        with self.assertRaisesRegex(
            ValueError, "accessibility game behavior evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_world_prop_cue_removal(self) -> None:
        changed = self.render_source.replace(
            "case 'J':",
            "case 'X':",
        )
        with self.assertRaisesRegex(
            ValueError, "accessible rendering evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_null_market_depth_layer_removal(self) -> None:
        changed = self.render_source.replace(
            "draw_scrolling_world_depth_layer(",
            "missing_scrolling_world_depth_layer(",
        )
        with self.assertRaisesRegex(
            ValueError, "accessible rendering evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_null_market_landmark_layer_removal(self) -> None:
        changed = self.render_source.replace(
            "collect_null_market_depth_items(",
            "missing_null_market_depth_items(",
        )
        with self.assertRaisesRegex(
            ValueError, "accessible rendering evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_ambient_resident_removal(self) -> None:
        changed = self.render_source.replace(
            "draw_null_market_resident(",
            "missing_null_market_resident(",
        )
        with self.assertRaisesRegex(
            ValueError, "accessible rendering evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_non_native_district_atlas(self) -> None:
        changed = self.render_source.replace(
            '"district-native"',
            '"environment"',
        )
        with self.assertRaisesRegex(
            ValueError, "accessible rendering evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_geometry_based_actor_identity_removal(self) -> None:
        changed = self.render_source.replace(
            "draw_enemy_role_overlay(",
            "missing_enemy_role_overlay(",
        )
        with self.assertRaisesRegex(
            ValueError, "accessible rendering evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_semantic_interior_capture_removal(self) -> None:
        changed = self.main_source.replace(
            '"clinic-interior"',
            '"generic-interior"',
        )
        with self.assertRaisesRegex(
            ValueError, "accessibility CLI acceptance evidence is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_landmark_encounter_capture_removal(self) -> None:
        changed = self.main_source.replace(
            '"null-market-landmarks-encounter"',
            '"generic-market-encounter"',
        )
        with self.assertRaisesRegex(
            ValueError, "accessibility CLI acceptance evidence is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_all_mode_render_walk_removal(self) -> None:
        changed = self.main_source.replace(
            "accessibility_all_mode_render_selftest(",
            "missing_all_mode_render_selftest(",
        )
        with self.assertRaisesRegex(
            ValueError, "accessibility CLI acceptance evidence is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_manual_checklist_omission(self) -> None:
        changed = self.checklist.replace(
            "Physical-device checks", "Device checks"
        )
        with self.assertRaisesRegex(
            ValueError, "manual accessibility checklist evidence is missing"
        ):
            self.validate(checklist=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        requirement = next(
            record
            for record in changed["requirements"]
            if record["id"] == "CR-PROD-005"
        )
        requirement["status"] = "PARTIAL"
        with self.assertRaisesRegex(
            ValueError, "CR-PROD-005 is not sealed DONE"
        ):
            self.validate(profile=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.provenance)
        changed["required_archive_paths"].remove("accessibility.cfg")
        with self.assertRaisesRegex(
            ValueError, "release provenance omits accessibility artifacts"
        ):
            self.validate(provenance=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "accessibility.cfg",\n', ""
        )
        with self.assertRaisesRegex(
            ValueError, "release package omits accessibility artifact"
        ):
            self.validate(package_source=changed)


if __name__ == "__main__":
    unittest.main()
