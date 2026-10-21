"""Contracts for special actions, reactions, and reduced-effects feedback."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_special_feedback_policy",
    ROOT / "tools/check_special_feedback_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
SPECIAL_FEEDBACK = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SPECIAL_FEEDBACK)


class SpecialFeedbackPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/special-feedback-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = SPECIAL_FEEDBACK.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return SPECIAL_FEEDBACK.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "spell_states": 3,
                "values": 8,
                "cyberware": 3,
                "cooldown": 2,
                "actions": 4,
                "audio": 6,
                "semantics": 6,
                "reduced": 2,
                "renders": 9,
                "archive_support": 2,
            },
        )

    def test_rejects_spell_numeric_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["spell_feedback"]["force_checks"] = 2
        with self.assertRaisesRegex(
            ValueError, "spell feedback contract differs"
        ):
            self.validate(changed)

    def test_rejects_cooldown_state_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["cooldown_feedback"]["states"][1] = "ready"
        with self.assertRaisesRegex(
            ValueError, "cooldown feedback contract differs"
        ):
            self.validate(changed)

    def test_rejects_audio_path_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["audio_contract"]["cues"][0]["path"] = "missing.wav"
        with self.assertRaisesRegex(
            ValueError, "special feedback audio contract differs"
        ):
            self.validate(changed)

    def test_rejects_nonprocedural_feedback_cue(self) -> None:
        manifest = copy.deepcopy(self.sources["audio_manifest"])
        for artifact in manifest["artifacts"]:
            if artifact["file"] == "magic/magic_cast.wav":
                artifact["sources"] = ["recording"]
                break
        with self.assertRaisesRegex(
            ValueError, "special feedback cue is not fully procedural"
        ):
            self.validate(audio_manifest=manifest)

    def test_rejects_action_state_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["action_feedback"]["states"][0] = "generic-hit"
        with self.assertRaisesRegex(
            ValueError, "action feedback contract differs"
        ):
            self.validate(changed)

    def test_render_records_are_the_header_locks(self) -> None:
        header = self.sources["header"]
        for macro, render in zip(
            SPECIAL_FEEDBACK.HASH_MACROS, SPECIAL_FEEDBACK.RENDERS, strict=True
        ):
            self.assertIn(
                f"#define {macro} UINT32_C(0x{render['crc32']})", header
            )
        token = f"UINT32_C(0x{SPECIAL_FEEDBACK.RENDERS[-1]['crc32']})"
        with self.assertRaisesRegex(ValueError, "render hash macro differs"):
            self.validate(
                header=header.replace(token, "UINT32_C(0x00000000)", 1)
            )

    def test_rejects_render_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["visual_contract"]["renders"][0]["crc32"] = "00000000"
        with self.assertRaisesRegex(
            ValueError, "special feedback render contract differs"
        ):
            self.validate(changed)

    def test_rejects_unanchored_feedback_banner(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["visual_contract"]["target_anchored_banner"] = False
        with self.assertRaisesRegex(ValueError, "must be target anchored"):
            self.validate(changed)

    def test_rejects_missing_static_semantic_marker(self) -> None:
        source = self.sources["render_source"].replace(
            "                      '*', GAME_PROFILE.text);",
            "                      '?', GAME_PROFILE.text);",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "color-independent reduced-effects renderer"
        ):
            self.validate(render_source=source)

    def test_rejects_removed_reduced_effects_guard(self) -> None:
        source = self.sources["render_source"].replace(
            "if (!reduced && have_source)",
            "if (have_source)",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "color-independent reduced-effects renderer"
        ):
            self.validate(render_source=source)

    def test_rejects_removed_authored_reaction_pose(self) -> None:
        source = self.sources["render_source"].replace(
            "if (feedback_enemy_is_reacting(game, enemy_index))\n"
            "        return PHYSICAL_ACTOR_HIT;",
            "if (feedback_enemy_is_reacting(game, enemy_index))\n"
            "        return PHYSICAL_ACTOR_IDLE;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "authored action and reaction poses"
        ):
            self.validate(render_source=source)

    def test_rejects_missing_matrix_feedback_kind(self) -> None:
        source = self.sources["header"].replace(
            "CHUM_SPECIAL_FEEDBACK_MATRIX_TRAVEL = 7",
            "CHUM_SPECIAL_FEEDBACK_UNUSED_TRAVEL = 7",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "public special feedback contract"
        ):
            self.validate(header=source)

    def test_rejects_replay_after_graphics_initialization(self) -> None:
        source = self.sources["main_source"]
        branch = (
            '    if (argc == 2 && '
            'strcmp(argv[1], "--special-feedback-test") == 0)\n'
            "        return special_feedback_test();\n"
        )
        source = source.replace(branch, "")
        source += "\n" + branch
        with self.assertRaisesRegex(
            ValueError, "before graphics initialization"
        ):
            self.validate(main_source=source)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/special-feedback.md"
        )
        with self.assertRaisesRegex(
            ValueError, "provenance omits special feedback"
        ):
            self.validate(provenance=provenance)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS special-feedback forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                SPECIAL_FEEDBACK.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
