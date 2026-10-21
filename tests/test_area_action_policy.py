"""Contracts for data-driven world-area actions."""

from __future__ import annotations

import copy
import importlib.util
import json
import sys
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_PATH = ROOT / "packaging/area-action-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_area_action_policy",
    ROOT / "tools/check_area_action_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
AREA_ACTIONS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AREA_ACTIONS)


class AreaActionPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(
            POLICY_PATH.read_text(encoding="utf-8")
        )
        cls.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        cls.compiler_source = (
            ROOT / "tools/compile_game_content.py"
        ).read_text(encoding="utf-8")
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.content_source = (
            ROOT / "src/content.c"
        ).read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.package_source = (
            ROOT / "tools/package_release.py"
        ).read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        campaign: object | None = None,
        *,
        compiler_source: str | None = None,
        game_source: str | None = None,
    ) -> dict[str, int]:
        return AREA_ACTIONS.validate(
            self.policy if policy is None else policy,
            self.campaign if campaign is None else campaign,
            compiler_source=(
                self.compiler_source
                if compiler_source is None
                else compiler_source
            ),
            header=self.header,
            content_source=self.content_source,
            game_source=(
                self.game_source
                if game_source is None
                else game_source
            ),
            main_source=self.main_source,
            makefile=self.makefile,
            readme=self.readme,
            package_source=self.package_source,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "areas": 30,
                "actions": 174,
                "verbs": 6,
                "effects": 11,
                "marker_bindings": 9,
                "fixtures": 9,
            },
        )

    def test_rejects_verb_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["verbs"][0]["count"] = 10
        with self.assertRaisesRegex(
            ValueError, "verbs contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_missing_authored_fixture(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["areas"][0]["actions"][0]["id"] = "renamed-inspect"
        with self.assertRaisesRegex(
            ValueError, "campaign fixture action differs"
        ):
            self.validate(campaign=changed)

    def test_rejects_marker_action_drift(self) -> None:
        changed = copy.deepcopy(self.campaign)
        action = changed["areas"][1]["actions"][4]
        action["at"] = [13, 7]
        with self.assertRaisesRegex(
            ValueError, "matrix marker coverage differs"
        ):
            self.validate(campaign=changed)

    def test_rejects_glyph_specific_world_interaction(self) -> None:
        marker = self.game_source.index("game_event game_action(")
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "const chum_area_action *action;",
                "const chum_area_action *action;\n"
                "    if (world_tile(game, 0, 0) == 'N') return "
                "GAME_EVENT_NONE;",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "reintroduces glyph-specific action dispatch"
        ):
            self.validate(game_source=changed)

    def test_rejects_generic_dispatch_effect_removal(self) -> None:
        marker = self.game_source.index(
            "game_event execute_area_action("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "CHUM_AREA_EFFECT_EXTRACTION",
                "CHUM_AREA_EFFECT_MISSING",
                1,
            )
        )
        with self.assertRaisesRegex(
            ValueError, "generic action dispatcher evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_compiler_emission_removal(self) -> None:
        changed = self.compiler_source.replace(
            "CHUM_GENERATED_AREA_ACTIONS_",
            "CHUM_MISSING_AREA_ACTIONS_",
        )
        with self.assertRaisesRegex(
            ValueError, "content compiler evidence is missing"
        ):
            self.validate(compiler_source=changed)


if __name__ == "__main__":
    unittest.main()
