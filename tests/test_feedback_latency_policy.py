"""Contracts for the instrumented action-feedback latency budget."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import unit_files  # noqa: E402
POLICY_PATH = ROOT / "packaging/feedback-latency-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_feedback_latency_policy",
    ROOT / "tools/check_feedback_latency_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
LATENCY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LATENCY)

TREE_PATHS = (
    "src/game.h",
    "src/main.c",
    "src/render.c",
    "src/audio.h",
    "src/audio.c",
    "Makefile",
    "docs/feedback-latency.md",
    "tools/package_release.py",
    "packaging/release-provenance.json",
)


class FeedbackLatencyPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.inputs = LATENCY.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        arguments = dict(self.inputs)
        arguments.update(changes)
        return LATENCY.validate(
            self.policy if policy is None else policy, **arguments
        )

    def copied_tree(
        self, directory: str, **edits: tuple[str, str]
    ) -> Path:
        root = Path(directory)
        for relative in TREE_PATHS:
            edit = edits.get(relative.replace("/", "_").replace(".", "_"))
            applied = edit is None
            for path in unit_files(relative):
                source = (ROOT / path).read_text(encoding="utf-8")
                if edit is not None and not applied and edit[0] in source:
                    source = source.replace(edit[0], edit[1], 1)
                    applied = True
                target = root / path
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(source, encoding="utf-8")
            self.assertTrue(applied, f"edit target is missing: {relative}")
        return root

    def test_current_policy_matches_the_instrumented_evidence(
        self,
    ) -> None:
        self.assertEqual(
            self.validate(),
            {
                "budget": 2,
                "cases": 6,
                "devices": 2,
                "speeds": 3,
                "controls": 1,
                "visible_fields": 3,
                "renderer_consumers": 4,
                "support": 2,
            },
        )

    def test_copied_tree_validates_unmodified(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-latency-tree-"
        ) as directory:
            root = self.copied_tree(directory)
            self.assertEqual(
                LATENCY.validate(
                    self.policy, **LATENCY.load_inputs(root)
                )["budget"],
                2,
            )

    def test_native_process_replays_are_identical(self) -> None:
        LATENCY.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_budget_integer_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["budget"]["ticks"] = 3
        with self.assertRaisesRegex(ValueError, "budget contract differs"):
            self.validate(changed)

    def test_rejects_case_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["matrix"]["cases"] = 5
        with self.assertRaisesRegex(ValueError, "matrix contract differs"):
            self.validate(changed)

    def test_rejects_macro_drift_in_a_copied_tree(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-latency-macro-"
        ) as directory:
            root = self.copied_tree(
                directory,
                src_game_h=(
                    "#define CHUM_FEEDBACK_LATENCY_TICKS 2",
                    "#define CHUM_FEEDBACK_LATENCY_TICKS 4",
                ),
            )
            with self.assertRaisesRegex(
                ValueError, "CHUM_FEEDBACK_LATENCY_TICKS differs"
            ):
                LATENCY.validate(
                    self.policy, **LATENCY.load_inputs(root)
                )

    def test_rejects_renderer_dropping_observed_state(self) -> None:
        marker = "bool game_render("
        offset = self.inputs["render_source"].index(marker)
        changed = (
            self.inputs["render_source"][:offset]
            + self.inputs["render_source"][offset:].replace(
                "game->flash_ticks", "game->tick", 3
            )
        )
        with self.assertRaisesRegex(
            ValueError, "renderer consumption of flash_ticks"
        ):
            self.validate(render_source=changed)

    def test_rejects_renderer_dropping_special_feedback(self) -> None:
        changed = self.inputs["render_source"].replace(
            "void draw_special_feedback(",
            "static void draw_removed_feedback(",
            1,
        )
        with self.assertRaisesRegex(ValueError, "function is missing"):
            self.validate(render_source=changed)

    def test_rejects_missing_instrument_function(self) -> None:
        changed = self.inputs["main_source"].replace(
            "static bool feedback_latency_absent_case(",
            "static bool feedback_latency_removed_case(",
            1,
        )
        with self.assertRaisesRegex(ValueError, "function is missing"):
            self.validate(main_source=changed)

    def test_rejects_raw_key_handling_in_the_measured_case(self) -> None:
        changed = self.inputs["main_source"].replace(
            "    handle_input_actions(\n"
            "        &input, actions, count, &game, &audio, NULL, false);\n"
            "    if (game.input_prompt_device !=",
            "    handle_key(&key, &game, &audio, NULL, false);\n"
            "    handle_input_actions(\n"
            "        &input, actions, count, &game, &audio, NULL, false);\n"
            "    if (game.input_prompt_device !=",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "must enter through the semantic boundary"
        ):
            self.validate(main_source=changed)

    def test_rejects_audio_counted_after_the_mixer_call(self) -> None:
        changed = self.inputs["audio_source"].replace(
            "    audio->trace.bus_events[bus]++;\n"
            "    (void)kilix_game_audio_play(\n"
            "        &audio->runtime, (uint32_t)cue, bus, 1.0f, 1.0f);\n",
            "    (void)kilix_game_audio_play(\n"
            "        &audio->runtime, (uint32_t)cue, bus, 1.0f, 1.0f);\n"
            "    audio->trace.bus_events[bus]++;\n",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "counted before the mixer call"
        ):
            self.validate(audio_source=changed)

    def test_rejects_expected_output_drift(self) -> None:
        original = LATENCY.EXPECTED_OUTPUT
        LATENCY.EXPECTED_OUTPUT = original.replace(
            "visible-worst=0", "visible-worst=1"
        )
        try:
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                LATENCY.run_replay(ROOT / "chumrunner", "drift")
        finally:
            LATENCY.EXPECTED_OUTPUT = original

    def test_rejects_release_package_omission(self) -> None:
        changed = self.inputs["package_source"].replace(
            '    "packaging/feedback-latency-policy.json",\n',
            "",
            1,
        )
        with self.assertRaisesRegex(ValueError, "release package omits"):
            self.validate(package_source=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.inputs["provenance"])
        changed["required_archive_paths"].remove("docs/feedback-latency.md")
        with self.assertRaisesRegex(ValueError, "release provenance omits"):
            self.validate(provenance=changed)

    def test_rejects_makefile_gate_omission(self) -> None:
        changed = self.inputs["makefile"].replace(
            "\t$(PYTHON) $(FEEDBACK_LATENCY_CHECKER) \\\n"
            "\t\t$(FEEDBACK_LATENCY_POLICY) --project-root . \\\n"
            "\t\t--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)\n",
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "source and archive gates"
        ):
            self.validate(makefile=changed)

    def test_rejects_documentation_omission(self) -> None:
        changed = self.inputs["document"].replace(
            "negative control", "control"
        )
        with self.assertRaisesRegex(
            ValueError, "feedback latency documentation"
        ):
            self.validate(document=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix=".feedback-latency-fake-", dir=ROOT
        ) as directory:
            binary = Path(directory) / "fake-feedback-latency"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS feedback-latency forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                LATENCY.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
