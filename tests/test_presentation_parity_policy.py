"""Contracts for the presentation and feel parity ledger."""

from __future__ import annotations

import copy
import importlib.util
import inspect
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/presentation-parity-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_presentation_parity_policy",
    ROOT / "tools/check_presentation_parity_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
LEDGER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LEDGER)


class PresentationParityPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.inputs = LEDGER.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, object]:
        arguments = dict(self.inputs)
        arguments.update(changes)
        return LEDGER.validate(
            self.policy if policy is None else policy, **arguments
        )

    def changed(self) -> dict[str, object]:
        return copy.deepcopy(self.policy)

    def row(self, policy: dict[str, object], identifier: str) -> dict:
        for entry in policy["requirements"]:
            if entry["id"] == identifier:
                return entry
        raise AssertionError(f"row is missing: {identifier}")

    def threshold(self, policy: dict[str, object], identifier: str) -> dict:
        for entry in policy["measurable_thresholds"]:
            if entry["id"] == identifier:
                return entry
        raise AssertionError(f"threshold is missing: {identifier}")

    # -- baseline ------------------------------------------------------

    def test_current_ledger_matches_the_tree(self) -> None:
        report = self.validate()
        self.assertEqual(report["rows"], 25)
        self.assertEqual(report["priorities"], {"P0": 14, "P1": 11})
        self.assertEqual(
            report["statuses"],
            {"DONE": 10, "PARTIAL": 0, "HUMAN-GATE": 15, "FAIL": 0},
        )
        self.assertEqual(
            report["by_priority"]["P0"],
            {"DONE": 6, "PARTIAL": 0, "HUMAN-GATE": 8, "FAIL": 0},
        )
        self.assertEqual(
            report["by_priority"]["P1"],
            {"DONE": 4, "PARTIAL": 0, "HUMAN-GATE": 7, "FAIL": 0},
        )
        self.assertEqual(report["thresholds"], 9)
        self.assertEqual(report["thresholds_met"], 9)
        self.assertFalse(report["complete"])
        self.assertEqual(len(report["outstanding"]), 15)

    def test_frame_split_records_both_bases_exactly(self) -> None:
        split = self.threshold(self.policy, "world-hud-frame-split")
        whole, action = split["bases"]
        self.assertEqual(whole["id"], "whole_frame")
        self.assertEqual(whole["world_percent"], "75.250")
        self.assertEqual(whole["hud_percent"], "24.750")
        self.assertTrue(whole["meets_threshold"])
        self.assertEqual(action["id"], "action_frame")
        self.assertEqual(action["world_percent"], "80.625")
        self.assertEqual(action["hud_percent"], "19.375")
        self.assertTrue(action["meets_threshold"])
        self.assertEqual(split["judged_basis"], "whole_frame")
        self.assertEqual(split["shortfall_percentage_points"], "0.000")
        self.assertTrue(split["meets_threshold"])
        self.assertEqual(
            split["world"]["area"] + split["party_rail"]["area"]
            + split["message_bar"]["area"],
            split["frame"]["area"],
        )

    def test_decimal_rendering_is_exact_and_half_up(self) -> None:
        from fractions import Fraction

        self.assertEqual(
            LEDGER.decimal_string(Fraction(5600, 75)), "74.667")
        self.assertEqual(
            LEDGER.decimal_string(Fraction(1900, 75)), "25.333")
        self.assertEqual(LEDGER.decimal_string(Fraction(80)), "80.000")
        self.assertEqual(LEDGER.decimal_string(Fraction(16, 7)), "2.286")

    # -- ledger mutations ----------------------------------------------

    def test_rejects_a_dropped_row(self) -> None:
        changed = self.changed()
        del changed["requirements"][3]
        with self.assertRaisesRegex(ValueError, "requirement ids differ"):
            self.validate(changed)

    def test_rejects_an_invalid_status_word(self) -> None:
        changed = self.changed()
        self.row(changed, "CR-PRESENT-003")["status"] = "PASS"
        with self.assertRaisesRegex(
            ValueError, "status is not in the vocabulary"
        ):
            self.validate(changed)

    def test_rejects_a_done_row_without_evidence(self) -> None:
        changed = self.changed()
        row = self.row(changed, "CR-PRESENT-004")
        self.assertEqual(row["status"], "DONE")
        row["evidence"] = []
        with self.assertRaisesRegex(
            ValueError, "CR-PRESENT-004 claims DONE with no evidence"
        ):
            self.validate(changed)

    def test_rejects_the_store_row_promoted_to_done(self) -> None:
        changed = self.changed()
        row = self.row(changed, "CR-PRESENT-015")
        row["status"] = "DONE"
        row["blocker"] = None
        with self.assertRaisesRegex(
            ValueError, "CR-PRESENT-015 claims DONE behind a human protocol"
        ):
            self.validate(changed)

    def test_store_lock_counts_what_the_manifest_locks(self) -> None:
        path = "packaging/store-capture-0.66.0.json"
        self.assertEqual(set(self.inputs["store_captures"]), {path})
        manifest = copy.deepcopy(self.inputs["store_captures"][path])
        manifest["screenshots"].pop()
        with self.assertRaisesRegex(
            ValueError,
            "store-revision-lock disagrees with the source measurement",
        ):
            self.validate(store_captures={path: manifest})
        with self.assertRaisesRegex(
            ValueError, "store-revision-lock names a source that is not"
        ):
            self.validate(
                tree_files=self.inputs["tree_files"] - {path},
                store_captures={},
            )

    def test_rejects_a_fail_row_promoted_to_partial_without_evidence(
        self,
    ) -> None:
        changed = self.changed()
        row = self.row(changed, "CR-PRESENT-015")
        row["status"] = "PARTIAL"
        # The media row carries external evidence rather than a tree path,
        # so both forms must be stripped for the invariant to bite.
        row["evidence"] = []
        row["external_evidence"] = None
        with self.assertRaisesRegex(
            ValueError, "CR-PRESENT-015 claims PARTIAL with no evidence"
        ):
            self.validate(changed)

    def test_rejects_a_done_row_downgraded_to_fail_with_evidence(
        self,
    ) -> None:
        changed = self.changed()
        row = self.row(changed, "CR-PRESENT-002")
        row["status"] = "FAIL"
        row["blocker"] = "invented"
        with self.assertRaisesRegex(
            ValueError, "CR-PRESENT-002 claims evidence while FAIL"
        ):
            self.validate(changed)

    def test_rejects_a_done_row_that_references_an_unmet_threshold(
        self,
    ) -> None:
        # Restore the old split in the source and its companion policy.
        # It meets the action-frame threshold but misses the full frame.
        inputs = dict(self.inputs)
        render = inputs["render_source"].replace(
            "#define WORLD_VIEW_WIDTH 258", "#define WORLD_VIEW_WIDTH 256"
        ).replace("258.0f, 0.0f, 62.0f,", "256.0f, 0.0f, 64.0f,")
        scroll = copy.deepcopy(inputs["world_scroll_policy"])
        scroll["extent"]["view_width"] = 256
        inputs.update(render_source=render, world_scroll_policy=scroll)
        measured = LEDGER.build_thresholds(**{
            key: inputs[key]
            for key in inspect.signature(LEDGER.build_thresholds).parameters
        })
        changed = self.changed()
        for threshold in changed["measurable_thresholds"]:
            threshold.update(measured[threshold["id"]])
        split = self.threshold(changed, "world-hud-frame-split")
        self.assertEqual(split["shortfall_percentage_points"], "0.333")
        self.assertFalse(split["bases"][0]["meets_threshold"])
        self.assertTrue(split["bases"][1]["meets_threshold"])
        self.row(changed, "CR-PRESENT-002")["thresholds"].append(
            "world-hud-frame-split"
        )
        with self.assertRaisesRegex(
            ValueError, "claims DONE while these thresholds are unmet"
        ):
            self.validate(changed, **inputs)

    def test_layout_measurements_cannot_approve_a_capture(self) -> None:
        for identifier in ("CR-PRESENT-001", "CR-PRESENT-008"):
            with self.subTest(identifier=identifier):
                changed = self.changed()
                row = self.row(changed, identifier)
                self.assertEqual(row["status"], "HUMAN-GATE")
                self.assertTrue(row["human_protocol"])
                row["blocker"] = None
                row["status"] = "DONE"
                with self.assertRaisesRegex(
                    ValueError, "claims DONE behind a human protocol"
                ):
                    self.validate(changed)

    def test_rejects_a_human_gate_row_without_a_protocol(self) -> None:
        changed = self.changed()
        self.row(changed, "CR-FEEL-010")["human_protocol"] = None
        with self.assertRaisesRegex(
            ValueError, "CR-FEEL-010 is HUMAN-GATE without a protocol"
        ):
            self.validate(changed)

    def test_rejects_an_open_row_without_a_blocker(self) -> None:
        changed = self.changed()
        self.row(changed, "CR-PRESENT-001")["blocker"] = None
        with self.assertRaisesRegex(
            ValueError, "CR-PRESENT-001 is HUMAN-GATE without a blocker"
        ):
            self.validate(changed)

    def test_rejects_a_reworded_requirement(self) -> None:
        changed = self.changed()
        self.row(changed, "CR-PRESENT-001")["requirement"] = (
            "The canonical action frame gives most of its area to the "
            "physical world"
        )
        with self.assertRaisesRegex(
            ValueError, "requirement text differs from section 11"
        ):
            self.validate(changed)

    def test_rejects_a_downgraded_priority(self) -> None:
        changed = self.changed()
        self.row(changed, "CR-PRESENT-015")["priority"] = "P1"
        with self.assertRaisesRegex(
            ValueError, "priority differs from section 11"
        ):
            self.validate(changed)

    def test_rejects_a_missing_evidence_file(self) -> None:
        missing = self.inputs["tree_files"] - {"docs/world-scroll.md"}
        with self.assertRaisesRegex(
            ValueError,
            "CR-PRESENT-002 evidence file is missing: docs/world-scroll.md",
        ):
            self.validate(tree_files=missing)

    def test_rejects_an_unknown_make_target(self) -> None:
        changed = self.changed()
        self.row(changed, "CR-PRESENT-002")["make_targets"] = [
            "test-world-scroll-imaginary"
        ]
        with self.assertRaisesRegex(
            ValueError, "names a missing make target"
        ):
            self.validate(changed)

    def test_rejects_an_unknown_threshold_reference(self) -> None:
        changed = self.changed()
        self.row(changed, "CR-PRESENT-004")["thresholds"] = ["invented"]
        with self.assertRaisesRegex(
            ValueError, "references an unknown threshold"
        ):
            self.validate(changed)

    def test_rejects_a_ledger_that_claims_completion(self) -> None:
        changed = self.changed()
        changed["acceptance"]["complete_target_expected_red"] = False
        with self.assertRaisesRegex(
            ValueError, "complete_target_expected_red disagrees"
        ):
            self.validate(changed)

    # -- threshold mutations -------------------------------------------

    def test_rejects_a_flattered_frame_percentage(self) -> None:
        changed = self.changed()
        split = self.threshold(changed, "world-hud-frame-split")
        split["bases"][0]["world_percent"] = "76.000"
        with self.assertRaisesRegex(
            ValueError,
            "world-hud-frame-split disagrees with the source measurement",
        ):
            self.validate(changed)

    def test_rejects_a_flipped_frame_verdict(self) -> None:
        changed = self.changed()
        split = self.threshold(changed, "world-hud-frame-split")
        split["meets_threshold"] = False
        with self.assertRaisesRegex(
            ValueError,
            "world-hud-frame-split disagrees with the source measurement",
        ):
            self.validate(changed)

    def test_rejects_a_judged_basis_swap(self) -> None:
        changed = self.changed()
        split = self.threshold(changed, "world-hud-frame-split")
        split["judged_basis"] = "action_frame"
        with self.assertRaisesRegex(
            ValueError,
            "world-hud-frame-split disagrees with the source measurement",
        ):
            self.validate(changed)

    def test_rejects_an_invented_store_capture(self) -> None:
        changed = self.changed()
        lock = self.threshold(changed, "store-revision-lock")
        lock["qualifying_captures_in_tree"] = 7
        with self.assertRaisesRegex(
            ValueError,
            "store-revision-lock disagrees with the source measurement",
        ):
            self.validate(changed)

    def test_rejects_a_dropped_threshold(self) -> None:
        changed = self.changed()
        changed["measurable_thresholds"] = [
            entry
            for entry in changed["measurable_thresholds"]
            if entry["id"] != "traversal-prose-lines"
        ]
        with self.assertRaisesRegex(
            ValueError, "measurable threshold ids differ"
        ):
            self.validate(changed)

    def test_rejects_a_threshold_without_a_measurement_basis(self) -> None:
        changed = self.changed()
        self.threshold(changed, "runner-identity-count")[
            "measurement_basis"
        ] = ""
        with self.assertRaisesRegex(
            ValueError, "does not state its measurement_basis"
        ):
            self.validate(changed)

    # -- source drift --------------------------------------------------

    def test_rejects_a_shrunken_world(self) -> None:
        header = self.inputs["game_header"].replace(
            "#define GAME_WORLD_ROWS 16", "#define GAME_WORLD_ROWS 12", 1
        )
        with self.assertRaisesRegex(
            ValueError, "world scroll policy disagrees on world_rows"
        ):
            self.validate(game_header=header)

    def test_rejects_a_shortened_message_bar(self) -> None:
        original = (
            "        renderer, view, 0.0f, 224.0f, 320.0f, 16.0f,\n"
            "        UINT32_C(0x0e0b09), 1.0f);"
        )
        self.assertIn(original, self.inputs["render_source"])
        render = self.inputs["render_source"].replace(
            original,
            "        renderer, view, 0.0f, 224.0f, 320.0f, 8.0f,\n"
            "        UINT32_C(0x0e0b09), 1.0f);",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "message bar does not close the logical frame height"
        ):
            self.validate(render_source=render)

    def test_rejects_an_ungated_context_line(self) -> None:
        original = "    if (game_message_visible(game)) {\n"
        self.assertIn(original, self.inputs["render_source"])
        render = self.inputs["render_source"].replace(
            original, "    {\n", 1
        )
        with self.assertRaisesRegex(
            ValueError,
            "traversal-prose-lines disagrees with the source measurement",
        ):
            self.validate(render_source=render)

    def test_rejects_a_message_gate_that_never_expires(self) -> None:
        original = "    return game->tick - game->message_tick < hold;\n"
        self.assertIn(original, self.inputs["game_source"])
        game = self.inputs["game_source"].replace(
            original, "    return hold > 0u;\n", 1
        )
        with self.assertRaisesRegex(
            ValueError, "message gate does not bound traversal prose"
        ):
            self.validate(game_source=game)

    def test_rejects_text_leaking_into_the_world_layer(self) -> None:
        original = (
            "    draw_scrolling_world_environment(renderer, view, game);\n"
            "    draw_scrolling_world_depth_layer(\n"
            "        renderer, view, game, area, palette);\n"
        )
        self.assertIn(original, self.inputs["render_source"])
        render = self.inputs["render_source"].replace(
            original,
            original
            + "    text_at(ki_td_soft_canvas(renderer), view, 0.0f, "
            "0.0f, \"#\", 0u, 1);\n",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "world-layer-text-cells disagrees with the source measurement",
        ):
            self.validate(render_source=render)

    def test_rejects_a_party_rail_that_is_never_drawn(self) -> None:
        render = self.inputs["render_source"].replace(
            "draw_world_party_rail(renderer,", "unused_party_rail(renderer,"
        )
        with self.assertRaisesRegex(
            ValueError, "renderer function is never called"
        ):
            self.validate(render_source=render)

    def test_rejects_a_missing_enemy_archetype(self) -> None:
        content = copy.deepcopy(self.inputs["content"])
        content["enemies"] = content["enemies"][:-1]
        with self.assertRaisesRegex(
            ValueError, "content enemy count disagrees with the header macro"
        ):
            self.validate(content=content)

    def test_rejects_a_reordered_runner_roster(self) -> None:
        content = copy.deepcopy(self.inputs["content"])
        content["recruitable_runners"][0], content["recruitable_runners"][1] \
            = (
                content["recruitable_runners"][1],
                content["recruitable_runners"][0],
            )
        with self.assertRaisesRegex(
            ValueError, "runner sprite rows are not the content runner order"
        ):
            self.validate(content=content)

    def test_rejects_a_feedback_budget_that_drifts_from_the_header(
        self,
    ) -> None:
        feedback = copy.deepcopy(self.inputs["feedback_policy"])
        feedback["budget"]["ticks"] = 3
        with self.assertRaisesRegex(
            ValueError, "feedback latency policy disagrees with the header"
        ):
            self.validate(feedback_policy=feedback)

    # -- wiring --------------------------------------------------------

    def test_rejects_a_missing_require_complete_invocation(self) -> None:
        makefile = self.inputs["makefile"].replace(
            "\t\t--require-complete\n", "\n", 1
        )
        with self.assertRaisesRegex(
            ValueError, "exactly one invocation of this checker must pass"
        ):
            self.validate(makefile=makefile)

    def test_rejects_the_complete_target_in_the_aggregate_gate(self) -> None:
        makefile = self.inputs["makefile"].replace(
            "\tpresentation-parity-policy\n",
            "\tpresentation-parity-policy presentation-parity-complete\n",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "must stay out of authoring-gate"
        ):
            self.validate(makefile=makefile)

    def test_rejects_dropping_the_policy_target_from_the_gate(self) -> None:
        makefile = self.inputs["makefile"].replace(
            " \\\n\tpresentation-parity-policy\n", "\n", 1
        )
        with self.assertRaisesRegex(
            ValueError, "is not aggregated by authoring-gate"
        ):
            self.validate(makefile=makefile)

    def test_rejects_documentation_that_omits_the_frame_measurement(self) -> None:
        document = self.inputs["document"].replace("75.250", "75.000")
        with self.assertRaisesRegex(
            ValueError, "documentation is missing: 75.250"
        ):
            self.validate(document=document)

    def test_rejects_release_package_omission(self) -> None:
        package = self.inputs["package_source"].replace(
            '    "packaging/presentation-parity-policy.json",\n', "", 1
        )
        with self.assertRaisesRegex(ValueError, "release package omits"):
            self.validate(package_source=package)

    def test_rejects_release_provenance_omission(self) -> None:
        provenance = copy.deepcopy(self.inputs["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/presentation-parity.md"
        )
        with self.assertRaisesRegex(ValueError, "release provenance omits"):
            self.validate(provenance=provenance)


if __name__ == "__main__":
    unittest.main()
