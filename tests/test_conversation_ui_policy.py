"""Contracts for conversation identity, advance, and history UI."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_conversation_ui_policy",
    ROOT / "tools/check_conversation_ui_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
CONVERSATION = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CONVERSATION)


class ConversationUiPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (
                ROOT / "packaging/conversation-ui-policy.json"
            ).read_text(encoding="utf-8")
        )
        self.sources = CONVERSATION.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return CONVERSATION.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "full_screen": 1,
                "dialogues": 12,
                "portraits": 12,
                "fallbacks": 0,
                "history": 12,
                "text_speeds": 4,
                "reveal_gates": 8,
                "interrupts": 2,
                "keyboard": 7,
                "controller": 5,
                "viewports": 2,
                "renders": 3,
                "archive_support": 2,
            },
        )

    def test_rejects_portrait_mapping_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["identity_contract"]["portrait_dialogues"][0]["column"] = 0
        with self.assertRaisesRegex(ValueError, "identity contract"):
            self.validate(changed)

    def test_rejects_layout_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["layout_contract"]["full_screen"] = False
        with self.assertRaisesRegex(ValueError, "layout contract"):
            self.validate(changed)

    def test_rejects_fallback_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["identity_contract"]["speaker_label_fallbacks"] = 1
        with self.assertRaisesRegex(ValueError, "identity contract"):
            self.validate(changed)

    def test_rejects_accessible_advance_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["advance_contract"]["unfinished_choice_reveals_first"] = False
        with self.assertRaisesRegex(ValueError, "advance contract"):
            self.validate(changed)

    def test_rejects_history_slot_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["history_contract"]["slots"] = 11
        with self.assertRaisesRegex(ValueError, "history contract"):
            self.validate(changed)

    def test_rejects_input_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["input_contract"]["keyboard_presses"] = 6
        with self.assertRaisesRegex(ValueError, "input contract"):
            self.validate(changed)

    def test_rejects_render_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["render_contract"]["renders"][1]["crc32"] = "00000000"
        with self.assertRaisesRegex(ValueError, "render contract"):
            self.validate(changed)

    def test_rejects_missing_reveal_gate(self) -> None:
        source = self.sources["game_source"].replace(
            "game_accessibility_complete_current_text(game);",
            "(void)game;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "accessible dialogue choice"
        ):
            self.validate(game_source=source)

    def test_rejects_raw_supportive_pragmatic_shortcut(self) -> None:
        source = self.sources["game_source"].replace(
            "return game_dialogue_choose_visible(game, supportive ? 0 : 1);",
            "return game_dialogue_choose(game, supportive ? 0 : 1);",
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "visible projection"):
            self.validate(game_source=source)

    def test_rejects_missing_portrait_rendering(self) -> None:
        source = self.sources["render_source"].replace(
            "selected_portrait, localized_speaker);",
            "NULL, localized_speaker);",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "conversation renderer"
        ):
            self.validate(render_source=source)

    def test_rejects_dialogue_over_world_backdrop(self) -> None:
        source = self.sources["render_source"].replace(
            "if (game->mode == GAME_MODE_DIALOGUE) {",
            "if (false && game->mode == GAME_MODE_DIALOGUE) {",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "bypass the world backdrop"
        ):
            self.validate(render_source=source)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/conversation-ui.md"
        )
        with self.assertRaisesRegex(
            ValueError, "provenance omits conversation UI"
        ):
            self.validate(provenance=provenance)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS conversation-ui forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                CONVERSATION.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
