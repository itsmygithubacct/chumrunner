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

    def test_rejects_portal_without_authored_link(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["links"].pop()
        self.rejected(campaign, "portal tiles and authored links differ")

    def test_rejects_one_way_world_link(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][8]["links"][0]["destination"] = "azure-transit"
        campaign["areas"][8]["actions"][3]["target"] = "azure-transit"
        self.rejected(campaign, "has no return link")

    def test_rejects_unexpected_area_action_field(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["actions"][0]["unexpected"] = True
        self.rejected(campaign, "unexpected=['unexpected']")

    def test_rejects_non_boolean_contract_opportunity(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["actions"][0][
            "contract_opportunity"
        ] = "yes"
        self.rejected(
            campaign, "contract_opportunity must be a boolean"
        )

    def test_rejects_missing_district_contract_opportunity(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["actions"][0][
            "contract_opportunity"
        ] = False
        self.rejected(
            campaign, "contract opportunity coverage differs"
        )

    def test_rejects_invalid_area_action_verb(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["actions"][0]["verb"] = "look"
        self.rejected(campaign, "area 0 action 0 verb is invalid")

    def test_rejects_unknown_area_action_dialogue(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["actions"][1]["target"] = "missing-dialogue"
        self.rejected(campaign, "dialogue target is unknown")

    def test_rejects_area_action_dialogue_from_another_area(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["actions"][1]["target"] = "uncle-static"
        self.rejected(campaign, "dialogue target belongs to another area")

    def test_rejects_area_action_travel_without_matching_link(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][0]["actions"][4]["target"] = "kestrel-lab"
        self.rejected(campaign, "travel target has no matching link")

    def test_rejects_uncovered_area_action_marker(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][1]["actions"].pop(4)
        self.rejected(campaign, "T tiles and matrix actions differ")

    def test_rejects_unexpected_area_visit_field(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][3]["visits"][0]["unexpected"] = True
        self.rejected(campaign, "unexpected=['unexpected']")

    def test_rejects_unpaired_area_visit_choice(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        del campaign["areas"][3]["visits"][0]["required_choice"]
        self.rejected(
            campaign,
            "dialogue and choice requirements must be paired",
        )

    def test_rejects_invalid_area_visit_stage_range(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][3]["visits"][0]["minimum_stage"] = 10
        campaign["areas"][3]["visits"][0]["maximum_stage"] = 9
        self.rejected(campaign, "stage range is invalid")

    def test_rejects_unknown_area_visit_action(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][3]["visits"][0]["action_messages"][0][
            "action"
        ] = "missing-action"
        self.rejected(campaign, "action is unknown")

    def test_rejects_invalid_area_visit_presentation(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][3]["visits"][0]["presentation"] = "flooded"
        self.rejected(campaign, "presentation is invalid")

    def test_rejects_area_visit_population_outside_renderer_mask(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][3]["visits"][0]["population_mask"] = 16
        self.rejected(campaign, "population_mask")

    def test_rejects_area_visit_fallback_before_specific_visits(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        visits = campaign["areas"][3]["visits"]
        visits[0], visits[-1] = visits[-1], visits[0]
        self.rejected(campaign, "final visit must be the fallback")

    def test_rejects_mission_instance_gate_for_wrong_district(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["areas"][9]["links"][1]["gate_value"] = 3
        self.rejected(campaign, "mission does not target its district")

    def test_rejects_incomplete_campaign_scale(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"].pop()
        self.rejected(campaign, "missions must be a list with 12 entries")

    def test_rejects_incomplete_site_kit_scale(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["site_kits"].pop()
        self.rejected(campaign, "site_kits must be a list with 12 entries")

    def test_rejects_unknown_site_kit_mission(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["site_kits"][0]["mission"] = "missing-mission"
        self.rejected(campaign, "site kit 0 mission is unknown")

    def test_rejects_duplicate_site_kit_battlefield(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["site_kits"][0]["battlefield"] = 1
        self.rejected(campaign, "site kit 0 battlefield coverage differs")

    def test_rejects_incomplete_site_kit_routes(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["site_kits"][0]["routes"].pop()
        self.rejected(campaign, "site kit 0 must support all five routes")

    def test_rejects_incomplete_site_security_coverage(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["site_kits"][4]["security_tier"] = 3
        self.rejected(campaign, "site kits must cover four security tiers")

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
        campaign["dialogues"][0]["choices"][0]["loyalty_delta"] = 100
        self.rejected(campaign, "loyalty_delta must be an integer")

    def test_rejects_incomplete_dialogue_skill_gate(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][0]["choices"][0]["skill"] = "social"
        campaign["dialogues"][0]["choices"][0]["difficulty"] = 0
        self.rejected(campaign, "skill and difficulty must both be active")

    def test_rejects_incomplete_dialogue_attribute_gate(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][10]["choices"][2].pop("attribute_difficulty")
        self.rejected(
            campaign,
            "attribute and attribute_difficulty must both be active",
        )

    def test_rejects_invalid_dialogue_attribute(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][10]["choices"][2]["attribute"] = "luck"
        self.rejected(campaign, "attribute is invalid")

    def test_rejects_out_of_range_dialogue_attribute_difficulty(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][10]["choices"][2][
            "attribute_difficulty"
        ] = 9
        self.rejected(
            campaign,
            "attribute_difficulty must be an integer from 1 to 8",
        )

    def test_rejects_incomplete_dialogue_runner_gate(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][8]["choices"][2].pop("runner_state")
        self.rejected(
            campaign,
            "requires_runner and runner_state must both be active",
        )

    def test_rejects_unknown_dialogue_runner(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][8]["choices"][2][
            "requires_runner"
        ] = "missing-runner"
        self.rejected(campaign, "requires_runner is unknown")

    def test_rejects_invalid_dialogue_runner_state(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][8]["choices"][2]["runner_state"] = "trusted"
        self.rejected(campaign, "runner_state is invalid")

    def test_rejects_incomplete_dialogue_mission_gate(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][7]["choices"][2].pop("mission_outcome")
        self.rejected(
            campaign,
            "requires_mission and mission_outcome must both be active",
        )

    def test_rejects_unknown_dialogue_mission(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][7]["choices"][2][
            "requires_mission"
        ] = "missing-mission"
        self.rejected(campaign, "requires_mission is unknown")

    def test_rejects_forward_dialogue_mission_gate(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][7]["choices"][2][
            "requires_mission"
        ] = "all-our-names"
        self.rejected(
            campaign,
            "requires_mission must reference an earlier mission",
        )

    def test_rejects_invalid_dialogue_mission_outcome(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][7]["choices"][2][
            "mission_outcome"
        ] = "failed"
        self.rejected(campaign, "mission_outcome is invalid")

    def test_rejects_invalid_dialogue_route_requirement(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][8]["choices"][2][
            "requires_route"
        ] = "stealth"
        self.rejected(campaign, "requires_route is invalid")

    def test_rejects_incomplete_dialogue_faction_gate(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][9]["choices"][0].pop(
            "minimum_faction_reputation"
        )
        self.rejected(
            campaign,
            "minimum_faction and minimum_faction_reputation "
            "must both be active",
        )

    def test_rejects_unknown_dialogue_minimum_faction(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][9]["choices"][0][
            "minimum_faction"
        ] = "missing-faction"
        self.rejected(campaign, "minimum_faction is unknown")

    def test_rejects_out_of_range_dialogue_minimum_reputation(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][9]["choices"][0][
            "minimum_faction_reputation"
        ] = 11
        self.rejected(
            campaign,
            "minimum_faction_reputation must be an integer from -10 to 10",
        )

    def test_rejects_non_boolean_dialogue_context_gates(self) -> None:
        cases = (
            (7, 2, "requires_optional_objective"),
            (9, 2, "requires_alarm_history"),
            (7, 2, "hide_when_unavailable"),
        )
        for dialogue, choice, field in cases:
            with self.subTest(field=field):
                campaign = copy.deepcopy(self.campaign)
                campaign["dialogues"][dialogue]["choices"][choice][field] = 1
                self.rejected(campaign, f"{field} must be a boolean")

    def test_rejects_false_dialogue_context_gates(self) -> None:
        cases = (
            (7, 2, "requires_optional_objective"),
            (9, 2, "requires_alarm_history"),
            (7, 2, "hide_when_unavailable"),
        )
        for dialogue, choice, field in cases:
            with self.subTest(field=field):
                campaign = copy.deepcopy(self.campaign)
                campaign["dialogues"][dialogue]["choices"][choice][field] = False
                self.rejected(campaign, f"{field} must be true when authored")

    def test_rejects_non_string_dialogue_context_fields(self) -> None:
        cases = (
            (10, 2, "attribute", "attribute is invalid"),
            (8, 2, "requires_runner", "requires_runner is unknown"),
            (8, 2, "runner_state", "runner_state is invalid"),
            (7, 2, "requires_mission", "requires_mission is unknown"),
            (7, 2, "mission_outcome", "mission_outcome is invalid"),
            (8, 2, "requires_route", "requires_route is invalid"),
            (9, 0, "minimum_faction", "minimum_faction is unknown"),
        )
        for dialogue, choice, field, expected in cases:
            with self.subTest(field=field):
                campaign = copy.deepcopy(self.campaign)
                campaign["dialogues"][dialogue]["choices"][choice][field] = []
                self.rejected(campaign, expected)

    def test_rejects_null_dialogue_context_pair(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        choice = campaign["dialogues"][10]["choices"][2]
        choice["attribute"] = None
        choice["attribute_difficulty"] = None
        self.rejected(campaign, "attribute is invalid")

    def test_rejects_unknown_dialogue_contact(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][0]["choices"][0]["grant_contact"] = "missing"
        self.rejected(campaign, "grant_contact is unknown")

    def test_rejects_unknown_dialogue_area(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][-1]["area"] = len(campaign["areas"])
        self.rejected(campaign, "dialogue 11 area must be an integer")

    def test_rejects_forward_dialogue_callback(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        choice = campaign["dialogues"][0]["choices"][0]
        choice["requires_dialogue"] = campaign["dialogues"][1]["id"]
        choice["requires_choice"] = 0
        self.rejected(
            campaign,
            "requires_dialogue must reference an earlier dialogue",
        )

    def test_rejects_invalid_prior_choice_callback(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        choice = campaign["dialogues"][8]["choices"][2]
        choice["requires_choice"] = 2
        self.rejected(campaign, "requires_choice is invalid")

    def test_rejects_dialogue_without_fallback_route(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        for choice in campaign["dialogues"][0]["choices"]:
            choice["required_key_item"] = campaign["key_items"][0]["id"]
        self.rejected(campaign, "has no unconditional affordable route")

    def test_rejects_dialogue_without_visible_fallback_route(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        for choice in campaign["dialogues"][0]["choices"]:
            choice["required_key_item"] = campaign["key_items"][0]["id"]
            choice["hide_when_unavailable"] = True
        self.rejected(campaign, "has no unconditional affordable route")

    def test_rejects_hidden_choice_without_requirement(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][0]["choices"][1][
            "hide_when_unavailable"
        ] = True
        self.rejected(campaign, "cannot hide without a requirement")

    def test_rejects_fourth_choice_outside_finale(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        while len(campaign["dialogues"][0]["choices"]) < 4:
            campaign["dialogues"][0]["choices"].append(
                copy.deepcopy(campaign["dialogues"][0]["choices"][0])
            )
        self.rejected(campaign, "finale-only fourth choice")

    def test_rejects_missing_dialogue_condition_family(self) -> None:
        removals = {
            "attribute": ((10, 2, ("attribute", "attribute_difficulty")),),
            "runner": (
                (8, 2, ("requires_runner", "runner_state")),
                (11, 1, ("requires_runner", "runner_state")),
            ),
            "mission": (
                (7, 2, ("requires_mission", "mission_outcome")),
                (10, 2, ("requires_mission", "mission_outcome")),
            ),
            "route": (
                (8, 2, ("requires_route",)),
                (9, 0, ("requires_route",)),
            ),
            "faction-gate": (
                (9, 0, ("minimum_faction", "minimum_faction_reputation")),
            ),
            "optional-objective": (
                (7, 2, ("requires_optional_objective",)),
            ),
            "alarm-history": ((9, 2, ("requires_alarm_history",)),),
            "hidden": (
                (7, 1, ("hide_when_unavailable",)),
                (7, 2, ("hide_when_unavailable",)),
            ),
        }
        for family, targets in removals.items():
            with self.subTest(family=family):
                campaign = copy.deepcopy(self.campaign)
                for dialogue, choice, fields in targets:
                    for field in fields:
                        campaign["dialogues"][dialogue]["choices"][choice].pop(
                            field
                        )
                self.rejected(
                    campaign,
                    "dialogues do not cover every choice condition/effect family",
                )

    def test_rejects_unsupported_dialogue_outcome(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][5]["choices"][0]["outcome"] = "quiet"
        self.rejected(
            campaign,
            "quiet outcome is unsupported by its mission family",
        )

    def test_rejects_required_optional_objective(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["run_families"][0][
            "optional_objectives"
        ] = ["extract"]
        self.rejected(
            campaign, "optional objectives are invalid"
        )

    def test_rejects_missing_run_family_goal_text(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["run_families"][0]["goal_texts"].pop("protect")
        self.rejected(campaign, "run family 0 goal_texts are invalid")

    def test_rejects_mission_goal_trigger_drift(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][0]["goals"][1]["trigger"] = "matrix"
        self.rejected(campaign, "mission 0 goal 1 trigger is invalid")

    def test_rejects_broken_mission_goal_reveal_chain(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][0]["goals"][2]["reveal_after"] = None
        self.rejected(
            campaign,
            "mission 0 goal 2 reveal_after must reference the preceding goal",
        )

    def test_rejects_duplicate_mission_goal_id(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][1]["goals"][0]["id"] = (
            campaign["missions"][0]["goals"][0]["id"]
        )
        self.rejected(campaign, "duplicate content id")

    def test_rejects_incomplete_run_template_scale(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["run_templates"].pop()
        self.rejected(
            campaign, "run_templates must be a list with 21 entries"
        )

    def test_rejects_unknown_run_template_family(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["run_templates"][0]["family"] = "missing-family"
        self.rejected(campaign, "run template 0 family is unknown")

    def test_rejects_non_string_run_template_approach(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["run_templates"][0]["approach"] = []
        self.rejected(campaign, "run template 0 approach is invalid")

    def test_rejects_duplicate_run_template_terms(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        source = campaign["run_templates"][0]
        duplicate = campaign["run_templates"][1]
        for field in (
            "reward_delta",
            "risk_delta",
            "opposition_delta",
            "deadline_delta",
            "quiet_bonus_percent",
            "collateral_pay_percent",
            "optional_bonus_percent",
        ):
            duplicate[field] = source[field]
        self.rejected(
            campaign,
            "run family 0 templates duplicate mechanical terms",
        )

    def test_rejects_incomplete_run_template_approaches(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["run_templates"][1]["approach"] = "discreet"
        self.rejected(
            campaign,
            "run family templates must cover all three approaches",
        )

    def test_rejects_item_consumption_without_requirement(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        choice = campaign["dialogues"][0]["choices"][0]
        choice.pop("required_key_item", None)
        choice["consume_key_item"] = True
        self.rejected(campaign, "cannot consume an unspecified key item")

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

    def test_rejects_capacity_on_non_cyberware(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["equipment"][3]["capacity_cost"] = 1
        self.rejected(campaign, "non-cyberware capacity/effect")

    def test_rejects_cyberware_without_effect(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["equipment"][5]["cyberware_effect"] = "none"
        self.rejected(campaign, "capacity/effect must both be active")

    def test_rejects_missing_spell_role(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["spells"][1]["role"] = "offensive"
        campaign["spells"][1]["range"] = 4
        self.rejected(
            campaign,
            "provide three records for every functional role",
        )

    def test_rejects_targeted_spell_without_range(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["spells"][0]["range"] = 0
        self.rejected(campaign, "targeted role requires positive range")

    def test_rejects_non_boolean_spell_sustain(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["spells"][3]["sustained"] = "yes"
        self.rejected(campaign, "sustained must be a boolean")

    def test_rejects_missing_cyberdeck_tier(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["cyberdecks"][2]["tier"] = 2
        self.rejected(campaign, "cyberdecks must cover tiers one through three")

    def test_rejects_missing_program_role(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        for program in campaign["programs"]:
            if program["role"] == "attack":
                program["role"] = "utility"
        self.rejected(
            campaign,
            "programs must cover attack, defense, masking, sensing, and utility",
        )

    def test_rejects_duplicate_ice_family(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["matrix_ice"][4]["family"] = "attack"
        self.rejected(campaign, "matrix ICE must cover five behavior families")

    def test_rejects_unknown_matrix_objective_effect(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["matrix_objectives"][0]["required_effect"] = "missing-effect"
        self.rejected(campaign, "matrix objective 0 required_effect is invalid")

    def test_rejects_matrix_system_without_core(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["matrix_systems"][0]["rows"] = [
            row.replace("G", ".") for row in campaign["matrix_systems"][0]["rows"]
        ]
        self.rejected(campaign, "matrix system 0 requires a G node")

    def test_rejects_invalid_ammunition_bundle(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["ammunition"][1]["bundle"] = 0
        self.rejected(campaign, "ammunition 1 bundle must be an integer from 1")

    def test_rejects_unknown_weapon_ammunition(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["equipment"][0]["ammo"] = "missing-round"
        self.rejected(campaign, "weapon ammo reference is invalid")

    def test_rejects_weapon_optimal_range_past_maximum(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["equipment"][0]["optimal_range"] = 7
        self.rejected(campaign, "optimal_range must be an integer from 1 to 6")

    def test_rejects_zero_weapon_action_cost(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["equipment"][0]["action_cost"] = 0
        self.rejected(campaign, "action_cost must be an integer from 1 to 3")

    def test_rejects_invalid_enemy_perception(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["enemies"][4]["perception"] = 0
        self.rejected(campaign, "perception must be an integer from 1 to 30")

    def test_rejects_invalid_runner_ai_posture(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["runner_ai_profiles"][0]["posture"] = "reckless"
        self.rejected(campaign, "runner AI profile 0 posture is invalid")

    def test_rejects_invalid_runner_ai_risk_tolerance(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["runner_ai_profiles"][1]["risk_tolerance"] = 101
        self.rejected(
            campaign,
            "runner AI profile 1 risk_tolerance must be an integer",
        )

    def test_rejects_incomplete_runner_ai_rule_coverage(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["runner_ai_profiles"][2]["retreat_rule"] = "health"
        self.rejected(
            campaign,
            "runner AI profiles must cover every retreat rule",
        )

    def test_rejects_runner_contact_without_ai_profile(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][8]["ai_profile"] = None
        self.rejected(campaign, "contact 8 runner ai_profile is invalid")

    def test_rejects_invalid_contact_role(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][0]["role"] = "middleman"
        self.rejected(campaign, "contact 0 role is invalid")

    def test_rejects_runner_kind_role_mismatch(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][8]["role"] = "information"
        self.rejected(campaign, "contact 8 runner kind and role differ")

    def test_rejects_incomplete_contact_role_coverage(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][0]["role"] = "information"
        self.rejected(campaign, "contacts must cover every operational role")

    def test_rejects_non_boolean_contact_discovery_flag(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][12]["discover_on_visit"] = 1
        self.rejected(
            campaign,
            "contact 12 discover_on_visit must be a boolean",
        )

    def test_rejects_incomplete_contact_discovery_coverage(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][12]["discover_on_visit"] = False
        self.rejected(
            campaign,
            "contacts must provide exactly 19 visit discoveries",
        )

    def test_rejects_non_runner_contact_ai_profile(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][0]["ai_profile"] = (
            campaign["runner_ai_profiles"][0]["id"]
        )
        self.rejected(
            campaign, "contact 0 non-runner ai_profile must be null"
        )

    def test_rejects_starter_without_ai_profile(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["starter_archetypes"][0]["ai_profile"] = "missing"
        self.rejected(campaign, "starter archetype 0 ai_profile is invalid")

    def test_rejects_enemy_visual_row_outside_atlas(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["enemies"][5]["visual_row"] = 4
        self.rejected(campaign, "visual_row must be an integer from 0 to 3")

    def test_rejects_missing_facility_feature(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["battlefields"] = [
            [row.replace("d", ".") for row in battlefield]
            for battlefield in campaign["battlefields"]
        ]
        self.rejected(campaign, "requires exactly one d feature")

    def test_rejects_duplicate_site_objective_feature(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        row = campaign["battlefields"][0][0]
        campaign["battlefields"][0][0] = "o" + row[1:]
        self.rejected(campaign, "requires exactly one o feature")

    def test_rejects_invalid_vendor_policy(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][0]["policy"] = "free"
        self.rejected(campaign, "vendor 0 policy is invalid")

    def test_rejects_incomplete_vendor_policy_coverage(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][4]["policy"] = "general"
        campaign["vendors"][4]["faction_favor_cost"] = 0
        campaign["vendors"][4]["close_hour"] = (
            campaign["vendors"][4]["open_hour"]
        )
        self.rejected(
            campaign, "vendors must cover all five store policies exactly once"
        )

    def test_rejects_unknown_vendor_faction(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][0]["faction"] = "missing-faction"
        self.rejected(campaign, "vendor 0 faction is invalid")

    def test_rejects_unknown_vendor_contact(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][4]["required_contact"] = "missing-contact"
        self.rejected(campaign, "vendor 4 required_contact is invalid")

    def test_rejects_vendor_contact_from_another_faction(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][4]["faction"] = "free-runners"
        self.rejected(
            campaign, "vendor 4 required_contact must share its faction"
        )

    def test_rejects_unknown_vendor_stock(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][1]["ammunition"].append("missing-round")
        self.rejected(
            campaign, "vendor 1 ammunition stock has an invalid reference"
        )

    def test_rejects_invalid_vendor_fulfillment_time(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][2]["fulfillment_hours"] = 9
        self.rejected(
            campaign,
            "vendor 2 fulfillment_hours must be an integer from 0 to 8",
        )

    def test_rejects_invalid_vendor_open_hour(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][2]["open_hour"] = 24
        self.rejected(
            campaign,
            "vendor 2 open_hour must be an integer from 0 to 23",
        )

    def test_rejects_bounded_public_vendor_schedule(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][0]["close_hour"] = 23
        self.rejected(
            campaign,
            "vendor 0 public policy must remain available around the clock",
        )

    def test_rejects_unbounded_specialist_vendor_schedule(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][2]["close_hour"] = 6
        self.rejected(
            campaign,
            "vendor 2 specialist policy requires a bounded schedule",
        )

    def test_rejects_free_restricted_vendor_favor(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][4]["faction_favor_cost"] = 0
        self.rejected(
            campaign,
            "vendor 4 restricted policy requires a faction favor cost",
        )

    def test_rejects_public_vendor_favor_cost(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["vendors"][1]["faction_favor_cost"] = 1
        self.rejected(
            campaign,
            "vendor 1 non-restricted policy cannot spend faction favor",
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
        self.rejected(campaign, "position does not match its effect")

    def test_rejects_unreachable_matrix_objective(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["matrix"][1] = ".#I#.##"
        campaign["matrix"][2] = "G..U.#O"
        campaign["matrix"][3] = ".#.#I##"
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

    def test_rejects_invalid_faction_reputation_threshold(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["factions"][0]["hostile_below"] = 0
        self.rejected(
            campaign, "faction 0 hostile_below must be an integer from -10 to -1"
        )

    def test_rejects_invalid_run_family_objectives(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["run_families"][0]["objectives"].remove("arrive")
        self.rejected(campaign, "run family 0 objectives are invalid")

    def test_rejects_unknown_contact_faction(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][0]["faction"] = "missing-faction"
        self.rejected(campaign, "contact 0 faction is unknown")

    def test_rejects_incomplete_run_family_contact_coverage(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        for contact in campaign["contacts"]:
            if "matrix-run" in contact["run_families"]:
                contact["run_families"].remove("matrix-run")
        self.rejected(campaign, "contacts do not source every run family")

    def test_rejects_unknown_clue_contact(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["clues"][0]["contact"] = "missing-contact"
        self.rejected(campaign, "clue 0 contact is unknown")

    def test_rejects_unknown_clue_source_contact(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["clues"][0]["source_contact"] = "missing-contact"
        self.rejected(campaign, "clue 0 source_contact is unknown")

    def test_rejects_unknown_required_clue(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["dialogues"][6]["choices"][1][
            "required_clue"
        ] = "missing-clue"
        self.rejected(campaign, "required_clue is unknown")

    def test_rejects_unknown_mission_run_family(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][0]["family"] = "missing-family"
        self.rejected(campaign, "mission 0 family is unknown")

    def test_rejects_invalid_mission_deadline(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["missions"][0]["deadline_hours"] = 0
        self.rejected(
            campaign, "mission 0 deadline_hours must be an integer from 1 to 96"
        )

    def test_emits_all_family_template_and_site_records(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            generated = Path(directory) / "content.h"
            result = subprocess.run(
                [
                    sys.executable,
                    str(COMPILER),
                    str(SOURCE),
                    str(generated),
                ],
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            output = generated.read_text(encoding="utf-8")
        self.assertIn("CHUM_GENERATED_RUN_FAMILIES", output)
        self.assertIn("CHUM_GENERATED_RUN_TEMPLATES", output)
        self.assertIn("CHUM_GENERATED_SITE_KITS", output)
        self.assertIn("Use Finch's surviving order", output)
        self.assertIn("bodyguard-live-shadow", output)
        self.assertIn("extraction-data-double", output)
        self.assertIn("kestrel-ledger-annex", output)
        self.assertIn("tideglass-core-site", output)
        self.assertIn(
            "CHUM_MISSION_REQUIRE_COMPLETED, CHUM_ROUTE_REQUIRE_NONE, "
            "-1, 0, true, false, true",
            output,
        )
        self.assertIn(
            "2, CHUM_RUNNER_REQUIRE_ACTIVE, -1, "
            "CHUM_MISSION_REQUIRE_NONE, CHUM_ROUTE_REQUIRE_TECHNICAL",
            output,
        )
        self.assertIn(
            "CHUM_MISSION_REQUIRE_NONE, CHUM_ROUTE_REQUIRE_QUIET, 2, 2",
            output,
        )
        self.assertIn(
            "CHUM_ATTRIBUTE_LOGIC, 7, -1, CHUM_RUNNER_REQUIRE_NONE, 9, "
            "CHUM_MISSION_REQUIRE_MATRIX",
            output,
        )
        self.assertIn(
            "1, CHUM_RUNNER_REQUIRE_SURVIVING, -1, "
            "CHUM_MISSION_REQUIRE_NONE",
            output,
        )
        for objective in (
            "CHUM_OBJECTIVE_COMBAT",
            "CHUM_OBJECTIVE_MATRIX",
            "CHUM_OBJECTIVE_PACKAGE",
            "CHUM_OBJECTIVE_PROTECT",
            "CHUM_OBJECTIVE_EXTRACT",
        ):
            self.assertIn(objective, output)


if __name__ == "__main__":
    unittest.main()
