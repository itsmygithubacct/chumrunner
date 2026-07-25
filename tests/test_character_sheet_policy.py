"""Contracts for explained derived statistics and exact upgrade previews."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_character_sheet_policy",
    ROOT / "tools/check_character_sheet_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
CHARACTER_SHEET = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CHARACTER_SHEET)


class CharacterSheetPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/character-sheet-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = {
            "header": (ROOT / "src/game.h").read_text(encoding="utf-8"),
            "game_source": (ROOT / "src/game.c").read_text(
                encoding="utf-8"
            ),
            "render_source": (ROOT / "src/render.c").read_text(
                encoding="utf-8"
            ),
            "main_source": (ROOT / "src/main.c").read_text(
                encoding="utf-8"
            ),
            "makefile": (ROOT / "Makefile").read_text(encoding="utf-8"),
            "readme": (ROOT / "README.md").read_text(encoding="utf-8"),
            "document": (ROOT / "docs/character-sheet.md").read_text(
                encoding="utf-8"
            ),
            "package_source": (
                ROOT / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
            "provenance": json.loads(
                (ROOT / "packaging/release-provenance.json").read_text(
                    encoding="utf-8"
                )
            ),
            "ci_source": (ROOT / ".github/workflows/ci.yml").read_text(
                encoding="utf-8"
            ),
        }

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return CHARACTER_SHEET.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "sections": 3,
                "stats": 10,
                "explanations": 10,
                "previews": 12,
                "deltas": 12,
                "locks": 2,
                "roundtrips": 3,
                "renders": 2,
                "archive_support": 2,
            },
        )

    def test_rejects_formula_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["derived_stats"][3]["formula"] = "RFX + GRT"
        with self.assertRaisesRegex(
            ValueError, "derived statistics contract differs"
        ):
            self.validate(changed)

    def test_rejects_missing_runtime_explanation(self) -> None:
        source = self.sources["game_source"].replace(
            '"Reduces incoming physical damage."',
            '"Defense has no documented use."',
        )
        with self.assertRaisesRegex(
            ValueError, "defense metadata evidence is missing"
        ):
            self.validate(game_source=source)

    def test_rejects_mutating_preview_implementation(self) -> None:
        source = self.sources["game_source"].replace(
            "upgraded = *member;",
            "upgraded = baseline;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "upgrade-preview runtime evidence is missing"
        ):
            self.validate(game_source=source)

    def test_rejects_missing_derived_render_purpose(self) -> None:
        source = self.sources["render_source"].replace(
            '"USE %s"',
            '"DETAIL %s"',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "character-sheet rendering evidence is missing"
        ):
            self.validate(render_source=source)

    def test_rejects_replay_after_graphics_initialization(self) -> None:
        source = self.sources["main_source"]
        branch = (
            "    if (argc == 2 &&\n"
            '        strcmp(argv[1], "--character-sheet-test") == 0)\n'
            "        return character_sheet_test();\n"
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
            "docs/character-sheet.md"
        )
        with self.assertRaisesRegex(
            ValueError, "provenance omits character-sheet"
        ):
            self.validate(provenance=provenance)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS character-sheet forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                CHARACTER_SHEET.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
