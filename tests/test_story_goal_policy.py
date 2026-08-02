"""Contracts for authored and generated story-goal lifecycle evidence."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_story_goal_policy",
    ROOT / "tools/check_story_goal_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
GOALS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GOALS)


class StoryGoalPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/story-goal-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = GOALS.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return GOALS.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_covers_every_goal_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "missions": 12,
                "authored": 52,
                "families": 7,
                "generated": 28,
                "states": 4,
                "persistent_fields": 0,
            },
        )

    def test_rejects_missing_authored_goal(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        content["missions"][0]["goals"].pop()
        with self.assertRaisesRegex(ValueError, "goal coverage"):
            self.validate(content=content)

    def test_rejects_broken_reveal_dependency(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        content["missions"][0]["goals"][1]["reveal_after"] = None
        with self.assertRaisesRegex(ValueError, "reveal_after chain"):
            self.validate(content=content)

    def test_rejects_authored_goal_text_drift(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        content["missions"][0]["goals"][0]["text"] += " changed"
        with self.assertRaisesRegex(ValueError, "authored goal text lock"):
            self.validate(content=content)

    def test_rejects_duplicate_global_goal_id(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        duplicate = content["missions"][0]["goals"][0]["id"]
        content["missions"][1]["goals"][0]["id"] = duplicate
        content["missions"][1]["goals"][1]["reveal_after"] = duplicate
        with self.assertRaisesRegex(ValueError, "globally unique"):
            self.validate(content=content)

    def test_rejects_missing_generated_family_goal(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        del content["run_families"][0]["goal_texts"]["opportunity"]
        with self.assertRaisesRegex(ValueError, "goal-text coverage"):
            self.validate(content=content)

    def test_rejects_hidden_goal_text_leak(self) -> None:
        render = str(self.sources["render_source"]).replace(
            "goal.status == CHUM_GOAL_HIDDEN",
            "goal.status == CHUM_GOAL_STARTED",
        )
        with self.assertRaisesRegex(ValueError, "hidden-goal omission"):
            self.validate(render_source=render)

    def test_rejects_color_only_terminal_status(self) -> None:
        render = str(self.sources["render_source"]).replace(
            "game_goal_status_name(goal.status)",
            '""',
        )
        with self.assertRaisesRegex(ValueError, "terminal goal presentation"):
            self.validate(render_source=render)

    def test_rejects_terminal_goal_truncation(self) -> None:
        render = str(self.sources["render_source"]).replace(
            "goal.text, 56u, 2, 8.0f, color",
            "goal.text, 27u, 1, 8.0f, color",
            1,
        )
        with self.assertRaisesRegex(ValueError, "terminal goal presentation"):
            self.validate(render_source=render)

    def test_rejects_unordered_durable_writer(self) -> None:
        contracts = str(self.sources["contract_source"]).replace(
            "!contract_objective_order_valid(contract, candidate)",
            "false",
            1,
        )
        with self.assertRaisesRegex(ValueError, "ordered objective writer"):
            self.validate(contract_source=contracts)

    def test_rejects_missing_district_arrival_record(self) -> None:
        game = str(self.sources["game_source"]).replace(
            "record_generated_arrival(game, destination_district);",
            "skip_generated_arrival(game, destination_district);",
            1,
        )
        with self.assertRaisesRegex(ValueError, "district-link arrival"):
            self.validate(game_source=game)

    def test_rejects_raw_area_activation(self) -> None:
        contracts = str(self.sources["contract_source"]).replace(
            "contract->target_area == area->district_id",
            "contract->target_area == game->area_id",
            1,
        )
        with self.assertRaisesRegex(ValueError, "target-district activation"):
            self.validate(contract_source=contracts)

    def test_rejects_unordered_partial_resolution(self) -> None:
        contracts = str(self.sources["contract_source"]).replace(
            "!contract_objective_order_valid(\n"
            "             contract, contract->completed_mask) ||",
            "false ||",
            1,
        )
        with self.assertRaisesRegex(ValueError, "partial objective ordering"):
            self.validate(contract_source=contracts)

    def test_rejects_synthetic_story_settlement(self) -> None:
        contracts = str(self.sources["contract_source"]).replace(
            "if ((contract->objective_mask & CHUM_OBJECTIVE_EXTRACT) != 0u &&",
            "contract->completed_mask = contract->objective_mask;\n"
            "    if ((contract->objective_mask & CHUM_OBJECTIVE_EXTRACT) != 0u &&",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "story settlement synthesizes"
        ):
            self.validate(contract_source=contracts)

    def test_rejects_story_settlement_fallback_pay(self) -> None:
        game = str(self.sources["game_source"]).replace(
            'set_message(\n            game,\n'
            '            "Extraction remains blocked until every required goal is complete.");',
            "game->credits += reward;",
            1,
        )
        with self.assertRaisesRegex(ValueError, "fallback credits"):
            self.validate(game_source=game)

    def test_rejects_missing_ordering_roundtrip_replay(self) -> None:
        contracts = str(self.sources["contract_source"]).replace(
            '"out-of-order generated extraction was accepted"',
            '"generated objective ordering was not checked"',
            1,
        )
        with self.assertRaisesRegex(ValueError, "native replay"):
            self.validate(contract_source=contracts)

    def test_rejects_missing_skipped_optional_failure_semantics(self) -> None:
        contracts = str(self.sources["contract_source"]).replace(
            '"skipped optional goal did not fail explicitly"',
            '"optional goal result was not checked"',
            1,
        )
        with self.assertRaisesRegex(ValueError, "native replay"):
            self.validate(contract_source=contracts)

    def test_rejects_missing_partial_failure_semantics(self) -> None:
        contracts = str(self.sources["contract_source"]).replace(
            '"unresolved partial goal did not fail explicitly"',
            '"partial goal result was not checked"',
            1,
        )
        with self.assertRaisesRegex(ValueError, "native replay"):
            self.validate(contract_source=contracts)

    def test_rejects_removed_v17_persistence_evidence(self) -> None:
        game = str(self.sources["game_source"]).replace(
            "#define GAME_SAVE_VERSION UINT32_C(17)",
            "#define GAME_SAVE_VERSION UINT32_C(18)",
            1,
        )
        with self.assertRaisesRegex(ValueError, "version-17 persistence"):
            self.validate(game_source=game)

    def test_rejects_parallel_goal_state_field(self) -> None:
        header = str(self.sources["header"]).replace(
            "typedef struct game_state {",
            "typedef struct game_state {\n    uint32_t goal_state_mask;",
            1,
        )
        with self.assertRaisesRegex(ValueError, "parallel goal state"):
            self.validate(header=header)

    def test_rejects_native_count_or_hash_drift(self) -> None:
        for field, value in (("authored", 47), ("hash", "00000000")):
            with self.subTest(field=field):
                policy = copy.deepcopy(self.policy)
                policy["native_test"][field] = value
                with self.assertRaisesRegex(
                    ValueError, "native-test contract"
                ):
                    self.validate(policy)

    def test_rejects_native_command_format_drift(self) -> None:
        main = str(self.sources["main_source"]).replace(
            '"roundtrips=%d save=v17 hash=%08x\\n"',
            '"roundtrips=%d save=v17 hash=%08X\\n"',
            1,
        )
        with self.assertRaisesRegex(ValueError, "goal lifecycle command"):
            self.validate(main_source=main)

    def test_rejects_world_hud_mask_regression(self) -> None:
        render = str(self.sources["render_source"]).replace(
            'header, sizeof header, "%s %.16s %-6s %d/%d"',
            'header, sizeof header, "%s %.16s REQ %02x"',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "world active-goal presentation|objective masks"
        ):
            self.validate(render_source=render)

    def test_rejects_dead_world_hud_call(self) -> None:
        render = str(self.sources["render_source"]).replace(
            "draw_active_goal_bar(renderer, view, game);",
            "unused_goal_bar(renderer, view, game);",
            1,
        )
        with self.assertRaisesRegex(ValueError, "live world goal-HUD call"):
            self.validate(render_source=render)


if __name__ == "__main__":
    unittest.main()
