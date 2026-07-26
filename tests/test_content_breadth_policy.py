"""Contracts for production-scale content breadth."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_content_breadth",
    ROOT / "tools/check_content_breadth_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
CONTENT_BREADTH = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CONTENT_BREADTH)


class ContentBreadthPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/content-breadth-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = CONTENT_BREADTH.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return CONTENT_BREADTH.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "spells": 18,
                "spell_roles": 6,
                "hostiles": 36,
                "hostile_roles": 12,
                "kinds": 6,
                "tactics": 3,
                "run_templates": 21,
                "run_families": 7,
                "run_approaches": 3,
                "contacts": 31,
                "contact_roles": 7,
                "contact_discoveries": 19,
                "recruitable_runners": 10,
                "recruit_routes": 4,
                "equipment": 51,
                "weapon_roles": 6,
                "armor_tradeoffs": 16,
                "cyberware_effects": 6,
                "equipment_suppliers": 51,
                "site_kits": 12,
                "site_route_types": 5,
                "site_security_tiers": 4,
                "support": 2,
            },
        )

    def test_rejects_missing_spell_variant(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["spells"].pop()
        with self.assertRaisesRegex(ValueError, "spell record count"):
            self.validate(campaign=campaign)

    def test_rejects_incomplete_hostile_tactic_matrix(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["enemies"][1]["tactic"] = "pressure"
        with self.assertRaisesRegex(ValueError, "full tactic matrix"):
            self.validate(campaign=campaign)

    def test_rejects_unknown_hostile_role(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["enemies"][0]["ai"] = "missing-role"
        with self.assertRaisesRegex(ValueError, "hostile role is invalid"):
            self.validate(campaign=campaign)

    def test_rejects_missing_run_template(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["run_templates"].pop()
        with self.assertRaisesRegex(ValueError, "run-template record count"):
            self.validate(campaign=campaign)

    def test_rejects_missing_contact(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["contacts"].pop()
        with self.assertRaisesRegex(ValueError, "contact record count"):
            self.validate(campaign=campaign)

    def test_rejects_incomplete_contact_role_coverage(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["contacts"][0]["role"] = "information"
        with self.assertRaisesRegex(ValueError, "role coverage"):
            self.validate(campaign=campaign)

    def test_rejects_incomplete_contact_discovery_coverage(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["contacts"][12]["discover_on_visit"] = False
        with self.assertRaisesRegex(ValueError, "discovery coverage"):
            self.validate(campaign=campaign)

    def test_rejects_non_boolean_contact_discovery_flag(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["contacts"][12]["discover_on_visit"] = 1
        with self.assertRaisesRegex(ValueError, "discovery flag"):
                self.validate(campaign=campaign)

    def test_rejects_missing_recruitable_runner(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["recruitable_runners"].pop()
        with self.assertRaisesRegex(ValueError, "recruitable-runner record count"):
            self.validate(campaign=campaign)

    def test_rejects_incomplete_recruit_route_coverage(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        for runner in campaign["recruitable_runners"]:
            if runner["route"] == "magic":
                runner["route"] = "physical"
        with self.assertRaisesRegex(ValueError, "route coverage"):
            self.validate(campaign=campaign)

    def test_rejects_duplicate_recruit_contact(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["recruitable_runners"][1]["contact"] = (
            campaign["recruitable_runners"][0]["contact"]
        )
        with self.assertRaisesRegex(ValueError, "contact is invalid or duplicated"):
            self.validate(campaign=campaign)

    def test_rejects_missing_equipment_record(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["equipment"].pop()
        with self.assertRaisesRegex(ValueError, "equipment record count"):
            self.validate(campaign=campaign)

    def test_rejects_duplicate_armor_tradeoff(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        source = campaign["equipment"][25]
        duplicate = campaign["equipment"][26]
        for field in ("power", "carry_bonus", "stealth_modifier"):
            duplicate[field] = source[field]
        with self.assertRaisesRegex(ValueError, "tradeoff is duplicated"):
            self.validate(campaign=campaign)

    def test_rejects_missing_supplier_route(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        identifier = campaign["equipment"][-1]["id"]
        for vendor in campaign["vendors"]:
            if identifier in vendor["equipment"]:
                vendor["equipment"].remove(identifier)
        with self.assertRaisesRegex(ValueError, "supplier coverage"):
            self.validate(campaign=campaign)

    def test_rejects_missing_site_kit(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["site_kits"].pop()
        with self.assertRaisesRegex(ValueError, "site-kit record count"):
            self.validate(campaign=campaign)

    def test_rejects_incomplete_site_route_matrix(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["site_kits"][0]["routes"].pop()
        with self.assertRaisesRegex(ValueError, "route coverage"):
            self.validate(campaign=campaign)

    def test_rejects_site_kit_mission_reordering(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["site_kits"][0]["mission"] = campaign["missions"][1]["id"]
        with self.assertRaisesRegex(ValueError, "mission coverage"):
            self.validate(campaign=campaign)

    def test_rejects_missing_site_battlefield_feature(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        campaign["battlefields"][0] = [
            row.replace("t", ".")
            for row in campaign["battlefields"][0]
        ]
        with self.assertRaisesRegex(ValueError, "battlefield feature"):
            self.validate(campaign=campaign)

    def test_rejects_non_string_run_template_dimensions(self) -> None:
        for field, message in (
            ("family", "family is invalid"),
            ("approach", "approach is invalid"),
        ):
            with self.subTest(field=field):
                campaign = copy.deepcopy(self.sources["campaign"])
                campaign["run_templates"][0][field] = []
                with self.assertRaisesRegex(ValueError, message):
                    self.validate(campaign=campaign)

    def test_rejects_duplicate_run_template_mechanics(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        source = campaign["run_templates"][0]
        duplicate = campaign["run_templates"][1]
        for field in CONTENT_BREADTH.RUN_MECHANIC_FIELDS:
            duplicate[field] = source[field]
        with self.assertRaisesRegex(ValueError, "mechanics"):
            self.validate(campaign=campaign)

    def test_rejects_removed_run_template_behavior(self) -> None:
        source = self.sources["contracts_source"].replace(
            "template->deadline_delta",
            "template->risk_delta",
            1,
        )
        with self.assertRaisesRegex(ValueError, "run-template behavior"):
            self.validate(contracts_source=source)

    def test_rejects_removed_runtime_behavior(self) -> None:
        source = self.sources["game_source"].replace(
            "if (archetype->ai == CHUM_AI_CONTROLLER) {",
            "if (archetype->ai == CHUM_AI_SUPPORT) {",
            1,
        )
        with self.assertRaisesRegex(ValueError, "hostile behavior breadth"):
            self.validate(game_source=source)

    def test_rejects_replay_after_graphics_initialization(self) -> None:
        source = self.sources["main_source"]
        branch = (
            '    if (argc == 2 && '
            'strcmp(argv[1], "--content-breadth-test") == 0)\n'
            "        return content_breadth_test();\n"
        )
        source = source.replace(branch, "")
        source += "\n" + branch
        with self.assertRaisesRegex(ValueError, "before graphics"):
            self.validate(main_source=source)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/content-breadth.md"
        )
        with self.assertRaisesRegex(ValueError, "provenance omits"):
            self.validate(provenance=provenance)

    def test_rejects_missing_package_support(self) -> None:
        source = self.sources["package_source"].replace(
            '    "packaging/content-breadth-policy.json",\n',
            "",
        )
        with self.assertRaisesRegex(ValueError, "release package omits"):
            self.validate(package_source=source)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS content-breadth forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                CONTENT_BREADTH.replay(binary)


if __name__ == "__main__":
    unittest.main()
