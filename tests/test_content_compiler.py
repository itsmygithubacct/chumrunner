"""Negative contracts for the authored campaign compiler."""

from __future__ import annotations

import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "content/campaign.json"
COMPILER = ROOT / "tools/compile_game_content.py"


class CampaignCompilerTests(unittest.TestCase):
    def setUp(self) -> None:
        self.campaign = json.loads(SOURCE.read_text(encoding="utf-8"))

    def rejected(self, campaign: dict[str, object], expected: str) -> None:
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "invalid.json"
            source.write_text(json.dumps(campaign), encoding="utf-8")
            result = subprocess.run(
                [sys.executable, str(COMPILER), str(source)],
                check=False,
                capture_output=True,
                text=True,
            )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(expected, result.stderr)

    def test_rejects_malformed_map_dimensions(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["map"][3] = "short"
        self.rejected(campaign, "must be 20 characters")

    def test_rejects_incomplete_campaign_scale(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"].pop()
        self.rejected(campaign, "missions must be a list with 6 entries")

    def test_rejects_duplicate_content_ids(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["items"][0]["id"] = campaign["areas"][0]["id"]
        self.rejected(campaign, "duplicate content id")

    def test_rejects_bad_mission_reference(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][1]["target_area"] = 99
        self.rejected(campaign, "target_area is invalid")

    def test_rejects_invalid_dialogue_effect(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][0]["loyalty_gain"] = 100
        self.rejected(campaign, "loyalty_gain must be an integer")

    def test_rejects_boolean_numeric_field(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][0]["reward"] = True
        self.rejected(campaign, "reward must be an integer")

    def test_rejects_invalid_cinematic_trigger(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][0]["cinematic_trigger"] = "placeholder"
        self.rejected(campaign, "cinematic_trigger is invalid")

    def test_rejects_string_cinematic_outcome_policy(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][0]["cinematic_requires_supportive"] = "no"
        self.rejected(campaign, "cinematic_requires_supportive must be a boolean")

    def test_rejects_zero_hp_enemy(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["enemies"][0]["hp"] = 0
        self.rejected(campaign, "hp must be an integer from 1")

    def test_rejects_nonzero_armor_range(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["equipment"][3]["range"] = 4
        self.rejected(campaign, "non-weapon range must be zero")

    def test_rejects_invalid_ammunition_bundle(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["ammunition"][1]["bundle"] = 0
        self.rejected(campaign, "ammunition 1 bundle must be an integer from 1")

    def test_rejects_unknown_weapon_ammunition(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["equipment"][0]["ammo"] = "missing-round"
        self.rejected(campaign, "weapon ammo reference is invalid")

    def test_rejects_invalid_vendor_policy(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][0]["policy"] = "free"
        self.rejected(campaign, "vendor 0 policy is invalid")

    def test_rejects_unknown_vendor_stock(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][1]["ammunition"].append("missing-round")
        self.rejected(
            campaign, "vendor 1 ammunition stock has an invalid reference"
        )

    def test_rejects_invalid_starter_attribute(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["starter_archetypes"][0]["attributes"][0] = 9
        self.rejected(campaign, "attribute 0 must be an integer from 1 to 8")

    def test_rejects_starter_loadout_slot_mismatch(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["starter_archetypes"][2]["cyberware"] = "predator"
        self.rejected(campaign, "cyberware must reference cyberware")

    def test_rejects_unreachable_physical_objective(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][2]["map"][4] = campaign["areas"][2]["map"][4].replace("J", ".")
        self.rejected(campaign, "no reachable physical objective")

    def test_rejects_unreachable_matrix_objective(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["matrix"][1] = ".##.###"
        campaign["matrix"][2] = "S..I.#O"
        campaign["matrix"][3] = ".##.###"
        self.rejected(campaign, "matrix objective is unreachable")

    def test_rejects_blocked_runtime_spawn(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        row = campaign["battlefields"][0][1]
        campaign["battlefields"][0][1] = row[:8] + "#" + row[9:]
        self.rejected(campaign, "blocks a runtime spawn")

    def test_rejects_control_characters_in_text(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][0]["name"] = "BROKEN\x00NAME"
        self.rejected(campaign, "printable ASCII")

    def test_rejects_bad_interlude_mission_reference(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["interludes"][0]["trigger_after_mission"] = 99
        self.rejected(campaign, "trigger_after_mission is invalid")

    def test_rejects_wide_interlude_caption(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["interludes"][0]["pages"][0]["lines"][0] = "x" * 49
        self.rejected(campaign, "must be 1-48 printable ASCII")


if __name__ == "__main__":
    unittest.main()
