"""Exhaustive authored-content schema and cross-reference contracts."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
CAMPAIGN = ROOT / "content/campaign.json"
CINEMATICS = ROOT / "assets/graphics/cinematics/index.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_content_schema",
    ROOT / "tools/check_content_schema.py",
)
assert SPEC is not None and SPEC.loader is not None
CONTENT_SCHEMA = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CONTENT_SCHEMA)


class ContentSchemaTests(unittest.TestCase):
    def test_current_contract_executes_every_negative_case(self) -> None:
        report = CONTENT_SCHEMA.check(CAMPAIGN, CINEMATICS, ROOT)
        self.assertEqual(
            report,
            {
                "campaign_records": 33,
                "cinematic_records": 5,
                "record_cases": 39,
                "relation_cases": 56,
            },
        )

    def test_relation_inventory_is_unique(self) -> None:
        identifiers = [
            case[0] for case in CONTENT_SCHEMA.RELATION_CASES
        ]
        self.assertEqual(len(identifiers), 56)
        self.assertEqual(len(identifiers), len(set(identifiers)))

    def test_cross_validation_rejects_unindexed_cinematic(self) -> None:
        campaign = json.loads(CAMPAIGN.read_text(encoding="utf-8"))
        cinematics = json.loads(CINEMATICS.read_text(encoding="utf-8"))
        campaign = copy.deepcopy(campaign)
        campaign["missions"][0]["cinematic_id"] = len(cinematics["scenes"])
        with self.assertRaisesRegex(
            ValueError,
            "cinematic_id does not reference a scene",
        ):
            CONTENT_SCHEMA.cross_validate(campaign, cinematics)

    def test_scene_aware_dialogue_gates_are_authored(self) -> None:
        campaign = json.loads(CAMPAIGN.read_text(encoding="utf-8"))
        choices = {
            choice["label"]: choice
            for dialogue in campaign["dialogues"]
            for choice in dialogue["choices"]
        }
        expected = {
            "RESTORE SELECTIVELY": {"hide_when_unavailable": True},
            "PRIVATE EXTRACTION": {
                "requires_mission": "ghost-carriage",
                "mission_outcome": "completed",
                "requires_optional_objective": True,
                "hide_when_unavailable": True,
            },
            "BUILD MANUAL CONTROL": {
                "requires_runner": "patch-recruit",
                "runner_state": "active",
                "requires_route": "technical",
            },
            "CALL IN THE CHOIR": {
                "requires_route": "quiet",
                "minimum_faction": "signal-union",
                "minimum_faction_reputation": 2,
            },
            "ACCEPT KESTREL ACCESS": {"requires_alarm_history": True},
            "REDACT PROOF": {
                "attribute": "logic",
                "attribute_difficulty": 7,
                "requires_mission": "choir-of-locks",
                "mission_outcome": "matrix",
            },
            "REBUILD OPT-IN": {
                "requires_runner": "cipher-recruit",
                "runner_state": "surviving",
            },
        }
        for label, fields in expected.items():
            with self.subTest(label=label):
                self.assertIn(label, choices)
                self.assertEqual(
                    {field: choices[label].get(field) for field in fields},
                    fields,
                )


if __name__ == "__main__":
    unittest.main()
