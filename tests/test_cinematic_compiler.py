"""Negative contracts for the game-owned cinematic index compiler."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "assets/graphics/cinematics/index.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_cinematic_compiler",
    ROOT / "tools/compile_cinematic_index.py",
)
assert SPEC is not None and SPEC.loader is not None
COMPILER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(COMPILER)


class CinematicCompilerTests(unittest.TestCase):
    def setUp(self) -> None:
        self.index = json.loads(SOURCE.read_text(encoding="utf-8"))

    def rejected(self, index: dict[str, object], expected: str) -> None:
        with self.assertRaisesRegex(ValueError, expected):
            COMPILER.validate(index, SOURCE)

    def test_current_index_emits_runtime_paths_and_captions(self) -> None:
        checked = COMPILER.validate(self.index, SOURCE)
        generated = COMPILER.emit(checked, SOURCE)
        self.assertIn("#define CHUM_GENERATED_CINEMATIC_COUNT 16", generated)
        self.assertIn(
            '"assets/graphics/cinematics/00-the-missed-call.png"',
            generated,
        )
        self.assertIn('"Gear first. Jokes on the stairs."', generated)

    def test_rejects_nonconsecutive_order(self) -> None:
        index = copy.deepcopy(self.index)
        index["scenes"][1]["order"] = 7
        self.rejected(index, "order must be consecutive")

    def test_rejects_parent_traversal(self) -> None:
        index = copy.deepcopy(self.index)
        index["scenes"][0]["image"] = "../outside.png"
        self.rejected(index, "stay within")

    def test_rejects_checksum_mismatch(self) -> None:
        index = copy.deepcopy(self.index)
        index["scenes"][0]["sha256"] = "0" * 64
        self.rejected(index, "does not match")

    def test_rejects_missing_accessibility_text(self) -> None:
        index = copy.deepcopy(self.index)
        index["scenes"][0]["alt_text"] = ""
        self.rejected(index, "alt_text")

    def test_rejects_empty_caption_sequence(self) -> None:
        index = copy.deepcopy(self.index)
        index["scenes"][0]["display"]["captions"] = []
        self.rejected(index, "captions must contain")

    def test_rejects_caption_line_too_wide_for_native_player(self) -> None:
        index = copy.deepcopy(self.index)
        index["scenes"][0]["display"]["captions"][0]["lines"] = ["x" * 55]
        self.rejected(index, "1-54 printable ASCII")

    def test_rejects_string_skip_policy(self) -> None:
        index = copy.deepcopy(self.index)
        index["scenes"][0]["skippable"] = "yes"
        self.rejected(index, "skippable must be a boolean")


if __name__ == "__main__":
    unittest.main()
