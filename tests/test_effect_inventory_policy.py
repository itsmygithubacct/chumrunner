"""Contracts for the enumerated combat and Matrix effect-family inventory."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
BINARY = ROOT / "chumrunner"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_effect_inventory_policy",
    ROOT / "tools/check_effect_inventory_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
EFFECTS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(EFFECTS)


class EffectInventoryPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/effect-inventory-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = EFFECTS.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, object]:
        sources = dict(self.sources)
        sources.update(changes)
        return EFFECTS.validate(
            self.policy if policy is None else policy, **sources
        )

    def changed(self) -> dict[str, object]:
        return copy.deepcopy(self.policy)

    def family(self, policy: dict[str, object], family_id: str) -> dict:
        for family in policy["families"]:
            if family["id"] == family_id:
                return family
        raise AssertionError(family_id)

    def test_current_policy_matches_the_native_measurement(self) -> None:
        checked = self.validate()
        self.assertEqual(checked["acceptance"]["families"], 13)
        self.assertEqual(checked["acceptance"]["visible_in_world"], 13)
        self.assertEqual(checked["acceptance"]["on_logical_grid"], 13)
        self.assertEqual(checked["acceptance"]["reduced_motion_cues"], 13)
        self.assertEqual(checked["acceptance"]["reduced_motion_blank"], [])
        self.assertEqual(checked["acceptance"]["fractional_seams"], 0)
        EFFECTS.verify_binary(checked, BINARY)

    def test_every_feedback_kind_is_inventoried(self) -> None:
        kinds = EFFECTS.feedback_kinds(self.sources["header"])
        triggers = {family["trigger"] for family in self.policy["families"]}
        self.assertEqual(len(kinds), 8)
        self.assertTrue(set(kinds) <= triggers)

    def test_rejects_a_new_feedback_kind_left_out(self) -> None:
        original = "    CHUM_SPECIAL_FEEDBACK_MATRIX_ICE = 8\n"
        self.assertIn(original, self.sources["header"])
        header = self.sources["header"].replace(
            original,
            "    CHUM_SPECIAL_FEEDBACK_MATRIX_ICE = 8,\n"
            "    CHUM_SPECIAL_FEEDBACK_SHOCKWAVE = 9\n",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "special feedback kinds are not inventoried"
        ):
            self.validate(header=header)

    def test_rejects_a_dropped_state_family(self) -> None:
        changed = self.changed()
        changed["families"] = [
            family for family in changed["families"]
            if family["id"] != "downed"
        ]
        changed["acceptance"] = EFFECTS.summarize(changed["families"])
        with self.assertRaisesRegex(
            ValueError, "effect families are not inventoried"
        ):
            self.validate(changed)

    def test_rejects_a_flattered_tag_count(self) -> None:
        changed = self.changed()
        changed["acceptance"]["ui_tagged"] = 13
        with self.assertRaisesRegex(
            ValueError, "acceptance disagrees with its families"
        ):
            self.validate(changed)

    def test_rejects_effect_art_split_across_logical_pixels(self) -> None:
        changed = self.changed()
        self.family(changed, "spell")["measure"]["split"] = 3
        with self.assertRaisesRegex(
            ValueError, "leaves the logical grid: spell"
        ):
            self.validate(changed)

    def test_rejects_reduced_motion_art_split_across_pixels(self) -> None:
        changed = self.changed()
        self.family(changed, "matrix-travel")["reduced"]["split"] = 2
        with self.assertRaisesRegex(
            ValueError, "grid in reduced motion: matrix-travel"
        ):
            self.validate(changed)

    def test_rejects_off_grid_drawing_in_an_effect_function(self) -> None:
        source = self.sources["render_source"]
        body = EFFECTS.function_body(source, "draw_enemy_attack")
        self.assertIn("grid_line(", body)
        source = source.replace(
            body, body.replace("grid_line(", "ki_td_soft_line(", 1), 1
        )
        with self.assertRaisesRegex(
            ValueError, "draws off the logical grid"
        ):
            self.validate(render_source=source)

    def test_rejects_a_fixture_without_the_seam_check(self) -> None:
        source = self.sources["effect_source"].replace(
            "game_render_grid_seams()", "0", 1
        )
        with self.assertRaisesRegex(
            ValueError, "never checks fractional seams"
        ):
            self.validate(effect_source=source)

    def test_rejects_an_effect_missing_from_the_world(self) -> None:
        changed = self.changed()
        self.family(changed, "reload")["measure"]["world"] = 0
        with self.assertRaisesRegex(ValueError, "not drawn in the world"):
            self.validate(changed)

    def test_box_stops_at_the_active_rail(self) -> None:
        for name, width in (
            ("spell", 258), ("cooldown", 256),
            ("matrix-travel", 256), ("matrix-ice", 256),
        ):
            with self.subTest(name=name):
                changed = self.changed()
                box = self.family(changed, name)["measure"]["box"]
                box[2] = width - 1
                self.validate(changed)
                box[2] = width
                with self.assertRaisesRegex(ValueError, "leaves the world view"):
                    self.validate(changed)

    def test_rejects_a_box_outside_the_world_view(self) -> None:
        changed = self.changed()
        self.family(changed, "spell")["measure"]["box"] = [0, 0, 300, 10]
        with self.assertRaisesRegex(ValueError, "leaves the world view"):
            self.validate(changed)

    def test_rejects_a_reduced_motion_blank(self) -> None:
        changed = self.changed()
        self.family(changed, "ranged-attack")["reduced"] = {
            "world": 0, "hud": 0, "split": 0, "text": 0,
        }
        changed["acceptance"] = EFFECTS.summarize(changed["families"])
        with self.assertRaisesRegex(
            ValueError, "vanishes in reduced motion: ranged-attack"
        ):
            self.validate(changed)

    def test_rejects_fixtures_that_drift_from_the_inventory(self) -> None:
        source = self.sources["effect_source"].replace(
            '{"defeated", setup_defeated}', '{"defeat", setup_defeated}', 1
        )
        with self.assertRaisesRegex(
            ValueError, "native effect fixtures differ"
        ):
            self.validate(effect_source=source)

    def test_rejects_a_measurement_edited_after_the_run(self) -> None:
        changed = self.changed()
        self.family(changed, "impact")["measure"]["colors"] -= 1
        with self.assertRaisesRegex(
            ValueError, "disagrees with the native measurement"
        ):
            EFFECTS.verify_binary(changed, BINARY)

    def test_rejects_a_summary_that_disagrees_with_its_lines(self) -> None:
        output = EFFECTS.expected_output(self.policy).replace(
            "on-grid=13", "on-grid=12", 1
        )
        with self.assertRaisesRegex(ValueError, "summary disagrees"):
            EFFECTS.parse_output(output)

    def test_rejects_grid_primitives_that_seam(self) -> None:
        output = EFFECTS.expected_output(self.policy).replace(
            "fractional-seams=0", "fractional-seams=12871", 1
        )
        with self.assertRaisesRegex(ValueError, "seam at a fractional"):
            EFFECTS.parse_output(output)

    def test_rejects_support_left_out_of_the_release(self) -> None:
        package = self.sources["package_source"].replace(
            '"docs/effect-inventory.md",\n', "", 1
        )
        with self.assertRaisesRegex(
            ValueError, "release package omits effect inventory support"
        ):
            self.validate(package_source=package)


if __name__ == "__main__":
    unittest.main()
