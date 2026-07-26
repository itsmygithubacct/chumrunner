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
                "record_cases": 38,
                "relation_cases": 50,
            },
        )

    def test_relation_inventory_is_unique(self) -> None:
        identifiers = [
            case[0] for case in CONTENT_SCHEMA.RELATION_CASES
        ]
        self.assertEqual(len(identifiers), 50)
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


if __name__ == "__main__":
    unittest.main()
