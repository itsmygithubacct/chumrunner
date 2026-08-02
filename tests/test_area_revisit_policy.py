"""Contracts for reusable authored-area visits."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/area-revisit-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_area_revisit_policy",
    ROOT / "tools/check_area_revisit_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
AREA_REVISITS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AREA_REVISITS)


class AreaRevisitPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.inputs = AREA_REVISITS.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, int]:
        inputs = dict(self.inputs)
        inputs.update(changes)
        return AREA_REVISITS.validate(
            self.policy if policy is None else policy,
            **inputs,
        )

    def test_current_policy_locks_every_revisit_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "visits": 6,
                "aftermaths": 3,
                "actors": 2,
                "action_overrides": 3,
                "captures": 5,
                "durable_inputs": 3,
            },
        )

    def test_rejects_unknown_policy_field(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["future"] = True
        with self.assertRaisesRegex(ValueError, "keys differ"):
            self.validate(changed)

    def test_rejects_visit_schema_field_removal(self) -> None:
        changed = copy.deepcopy(self.policy)
        del changed["visits"][0]["population_mask"]
        with self.assertRaisesRegex(ValueError, "visit 0 keys differ"):
            self.validate(changed)

    def test_rejects_aftermath_choice_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["visits"][4]["required_choice"] = 2
        with self.assertRaisesRegex(ValueError, "visit contract differs"):
            self.validate(changed)

    def test_rejects_population_mask_collapse(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["visits"][3]["population_mask"] = 3
        with self.assertRaisesRegex(ValueError, "visit contract differs"):
            self.validate(changed)

    def test_rejects_capture_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["captures"]["crc32"][2] = "00000000"
        with self.assertRaisesRegex(ValueError, "capture contract differs"):
            self.validate(changed)

    def test_rejects_authored_map_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["campaign"])
        changed["areas"][3]["map"][1] = "#..N.....~~~.......#"
        with self.assertRaisesRegex(ValueError, "authored map changed"):
            self.validate(campaign=changed)

    def test_rejects_authored_visit_order_that_hides_specifics(self) -> None:
        changed = copy.deepcopy(self.inputs["campaign"])
        visits = changed["areas"][3]["visits"]
        baseline = next(
            visit for visit in visits if visit["id"] == "baseline"
        )
        visits.remove(baseline)
        visits.insert(0, baseline)
        with self.assertRaisesRegex(ValueError, "fallback visit must follow"):
            self.validate(campaign=changed)

    def test_rejects_unknown_aftermath_action(self) -> None:
        changed = copy.deepcopy(self.inputs["campaign"])
        visit = next(
            item
            for item in changed["areas"][3]["visits"]
            if item["id"] == "swarm-destroyed"
        )
        visit["action_messages"][0]["action"] = "missing-inspect"
        with self.assertRaisesRegex(ValueError, "authored visit differs"):
            self.validate(campaign=changed)

    def test_rejects_compiler_schema_support_removal(self) -> None:
        changed = self.inputs["compiler_source"].replace(
            "AREA_VISIT_ACTION_MESSAGE_FIELDS = frozenset",
            "MISSING_VISIT_MESSAGE_FIELDS = frozenset",
            1,
        )
        self.assertNotEqual(changed, self.inputs["compiler_source"])
        with self.assertRaisesRegex(ValueError, "content compiler"):
            self.validate(compiler_source=changed)

    def test_rejects_runtime_visit_limit_validation_removal(self) -> None:
        changed = self.inputs["content_source"].replace(
            "CHUM_AREA_VISIT_ACTION_MESSAGE_MAX",
            "CHUM_AREA_ACTION_COUNT",
            1,
        )
        self.assertNotEqual(changed, self.inputs["content_source"])
        with self.assertRaisesRegex(ValueError, "runtime validation"):
            self.validate(content_source=changed)

    def test_rejects_selector_stage_gate_removal(self) -> None:
        changed = self.inputs["game_source"].replace(
            "game->mission_stage > visit->maximum_stage",
            "game->mission_stage > CHUM_MISSION_COUNT",
            1,
        )
        self.assertNotEqual(changed, self.inputs["game_source"])
        with self.assertRaisesRegex(ValueError, "derived area visit selector"):
            self.validate(game_source=changed)

    def test_rejects_action_message_fallback_removal(self) -> None:
        changed = self.inputs["game_source"].replace(
            "return action->message;",
            "return NULL;",
            1,
        )
        self.assertNotEqual(changed, self.inputs["game_source"])
        with self.assertRaisesRegex(ValueError, "action-message routing"):
            self.validate(game_source=changed)

    def test_rejects_population_presentation_render_removal(self) -> None:
        changed = self.inputs["render_source"].replace(
            "visit->population_mask",
            "UINT32_C(0)",
        )
        self.assertNotEqual(changed, self.inputs["render_source"])
        with self.assertRaisesRegex(ValueError, "revisit presentation"):
            self.validate(render_source=changed)

    def test_rejects_native_capture_removal(self) -> None:
        changed = self.inputs["main_source"]
        marker = "static const char *const capture_names[5] = {"
        offset = changed.index(marker)
        changed = (
            changed[:offset]
            + changed[offset:].replace('"manual-control"', '"missing"', 1)
        )
        with self.assertRaisesRegex(ValueError, "native capture names"):
            self.validate(main_source=changed)

    def test_rejects_native_replay_count_drift(self) -> None:
        changed = AREA_REVISITS.EXPECTED_REPLAY_OUTPUT.replace(
            "roundtrips=6", "roundtrips=5"
        )
        with self.assertRaisesRegex(ValueError, "replay counts differ"):
            AREA_REVISITS.parse_replay_counts(changed)

    def test_rejects_save_version_change(self) -> None:
        changed = copy.deepcopy(self.inputs["save_policy"])
        changed["format"]["current_version"] = 18
        with self.assertRaisesRegex(ValueError, "version-17"):
            self.validate(save_policy=changed)

    def test_rejects_derived_visit_field_in_save_boundary(self) -> None:
        changed = copy.deepcopy(self.inputs["save_policy"])
        changed["state_categories"]["world_and_time"].append(
            "area_visit_id"
        )
        with self.assertRaisesRegex(ValueError, "entered the save boundary"):
            self.validate(save_policy=changed)


if __name__ == "__main__":
    unittest.main()
