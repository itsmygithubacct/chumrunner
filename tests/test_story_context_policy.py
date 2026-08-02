"""Fail-closed contracts for scene-context dialogue authoring and replay."""

from __future__ import annotations

import copy
import importlib.util
import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_story_context_policy",
    ROOT / "tools/check_story_context_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
STORY_CONTEXT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(STORY_CONTEXT)


class StoryContextPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/story-context-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = STORY_CONTEXT.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return STORY_CONTEXT.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    @staticmethod
    def choice(
        content: dict[str, object], dialogue_id: str, choice_label: str
    ) -> dict[str, object]:
        dialogues = content["dialogues"]
        assert isinstance(dialogues, list)
        for dialogue in dialogues:
            if isinstance(dialogue, dict) and dialogue.get("id") == dialogue_id:
                choices = dialogue["choices"]
                assert isinstance(choices, list)
                for choice in choices:
                    if isinstance(choice, dict) and choice.get("label") == choice_label:
                        return choice
        raise AssertionError(f"missing fixture {dialogue_id}::{choice_label}")

    def test_current_policy_covers_every_context_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "fields": 12,
                "routes": 7,
                "categories": 11,
                "callbacks": 8,
                "conditions": 13,
                "compound": 7,
                "hidden": 2,
                "safehouse_callbacks": 10,
                "archive_support": 2,
            },
        )

    def test_rejects_mutation_of_every_top_level_policy_section(self) -> None:
        for section in sorted(STORY_CONTEXT.ROOT_KEYS):
            with self.subTest(section=section):
                changed = copy.deepcopy(self.policy)
                del changed[section]
                with self.assertRaises(ValueError):
                    self.validate(changed)

    def test_rejects_mutation_of_every_condition_schema_category(self) -> None:
        mutators = {
            "fields": lambda value: value.pop(),
            "paired_fields": lambda value: value.pop(),
            "enum_values": lambda value: value["runner_state"].append("nearby"),
            "numeric_ranges": lambda value: value["attribute_difficulty"].__setitem__(1, 9),
            "boolean_fields": lambda value: value.pop(),
            "identifier_sources": lambda value: value.__setitem__(
                "requires_runner", "contacts.id"
            ),
        }
        for category, mutate in mutators.items():
            with self.subTest(category=category):
                changed = copy.deepcopy(self.policy)
                mutate(changed["condition_schema"][category])
                with self.assertRaisesRegex(ValueError, "condition schema"):
                    self.validate(changed)

    def test_rejects_mutation_of_every_authored_coverage_category(self) -> None:
        categories = self.policy["authored_coverage"]["categories"]
        for category in categories:
            with self.subTest(category=category):
                changed = copy.deepcopy(self.policy)
                changed["authored_coverage"]["categories"][category].append(
                    "forged::ROUTE"
                )
                with self.assertRaisesRegex(
                    ValueError, "authored coverage categories"
                ):
                    self.validate(changed)

    def test_rejects_mutation_of_every_callback_category(self) -> None:
        categories = self.policy["callback_contract"]["categories"]
        for category in categories:
            with self.subTest(category=category):
                changed = copy.deepcopy(self.policy)
                changed["callback_contract"]["categories"][category].append(
                    "forged::CALLBACK"
                )
                with self.assertRaisesRegex(ValueError, "callback categories"):
                    self.validate(changed)

    def test_rejects_mutation_of_each_authored_route_policy(self) -> None:
        routes = self.policy["authored_coverage"]["routes"]
        for index, route in enumerate(routes):
            with self.subTest(route=f"{route['dialogue']}::{route['choice']}"):
                changed = copy.deepcopy(self.policy)
                changed["authored_coverage"]["routes"][index][
                    "compound_with"
                ] = []
                with self.assertRaisesRegex(ValueError, "route policy"):
                    self.validate(changed)

    def test_rejects_mutation_of_remaining_policy_contracts(self) -> None:
        mutations = (
            ("presentation_contract", "compound_operator", "any"),
            ("persistence_contract", "save_version", 18),
            ("safehouse_callback_contract", "ordering", "random"),
            ("native_test", "callbacks", 7),
        )
        for section, field, value in mutations:
            with self.subTest(section=section, field=field):
                changed = copy.deepcopy(self.policy)
                changed[section][field] = value
                with self.assertRaisesRegex(ValueError, "contract differs"):
                    self.validate(changed)
        changed = copy.deepcopy(self.policy)
        changed["release_support"].pop()
        with self.assertRaisesRegex(ValueError, "release-support"):
            self.validate(changed)

    def test_campaign_mutations_cover_every_authored_category(self) -> None:
        mutations = {
            "attribute": (
                "cipher-release-graph", "REDACT PROOF",
                ("attribute", "attribute_difficulty"),
            ),
            "runner-presence": (
                "patch-swarm-plan", "BUILD MANUAL CONTROL",
                ("requires_runner", "runner_state"),
            ),
            "runner-survival": (
                "voss-core-settlement", "REBUILD OPT-IN",
                ("requires_runner", "runner_state"),
            ),
            "mission-completed": (
                "static-passenger-loop", "PRIVATE EXTRACTION",
                ("requires_mission", "mission_outcome"),
            ),
            "matrix-outcome": (
                "cipher-release-graph", "REDACT PROOF",
                ("requires_mission", "mission_outcome"),
            ),
            "route-history": (
                "choir-nine-locks", "CALL IN THE CHOIR",
                ("requires_route",),
            ),
            "faction": (
                "choir-nine-locks", "CALL IN THE CHOIR",
                ("minimum_faction", "minimum_faction_reputation"),
            ),
            "optional-objective-history": (
                "static-passenger-loop", "PRIVATE EXTRACTION",
                ("requires_optional_objective",),
            ),
            "alarm-history": (
                "choir-nine-locks", "ACCEPT KESTREL ACCESS",
                ("requires_alarm_history",),
            ),
            "hidden-choice": (
                "static-passenger-loop", "PRIVATE EXTRACTION",
                ("hide_when_unavailable",),
            ),
            "compound-requirements": (
                "choir-nine-locks", "ACCEPT KESTREL ACCESS",
                ("required_clue", "required_key_item"),
            ),
        }
        for category, (dialogue, choice, fields) in mutations.items():
            with self.subTest(category=category):
                content = copy.deepcopy(self.sources["content"])
                record = self.choice(content, dialogue, choice)
                for field in fields:
                    record.pop(field, None)
                with self.assertRaisesRegex(
                    ValueError, "route inventory|coverage categories"
                ):
                    self.validate(content=content)

    def test_campaign_mutations_cover_every_callback_category(self) -> None:
        mutations = {
            "prior-choice": (
                "darrow-senn", "LEVERAGE SENN",
                ("requires_dialogue", "requires_choice"),
            ),
            "runner-active": (
                "patch-swarm-plan", "BUILD MANUAL CONTROL",
                ("requires_runner", "runner_state"),
            ),
            "runner-surviving": (
                "voss-core-settlement", "REBUILD OPT-IN",
                ("requires_runner", "runner_state"),
            ),
            "mission-completed": (
                "static-passenger-loop", "PRIVATE EXTRACTION",
                ("requires_mission", "mission_outcome"),
            ),
            "mission-matrix": (
                "cipher-release-graph", "REDACT PROOF",
                ("requires_mission", "mission_outcome"),
            ),
            "route-history": (
                "patch-swarm-plan", "BUILD MANUAL CONTROL",
                ("requires_route",),
            ),
            "optional-objective": (
                "static-passenger-loop", "PRIVATE EXTRACTION",
                ("requires_optional_objective",),
            ),
            "alarm-history": (
                "choir-nine-locks", "ACCEPT KESTREL ACCESS",
                ("requires_alarm_history",),
            ),
        }
        for category, (dialogue, choice, fields) in mutations.items():
            with self.subTest(category=category):
                content = copy.deepcopy(self.sources["content"])
                record = self.choice(content, dialogue, choice)
                for field in fields:
                    record.pop(field, None)
                with self.assertRaisesRegex(
                    ValueError, "route inventory|callback categories"
                ):
                    self.validate(content=content)

    def test_rejects_each_authored_context_value_drift(self) -> None:
        routes = self.policy["authored_coverage"]["routes"]
        for route in routes:
            for field, value in route["conditions"].items():
                with self.subTest(
                    route=f"{route['dialogue']}::{route['choice']}",
                    field=field,
                ):
                    content = copy.deepcopy(self.sources["content"])
                    record = self.choice(
                        content, route["dialogue"], route["choice"]
                    )
                    if type(value) is bool:
                        record[field] = False
                    elif type(value) is int:
                        record[field] = value + 1
                    else:
                        record[field] = f"forged-{value}"
                    with self.assertRaises(ValueError):
                        self.validate(content=content)

    def test_rejects_missing_authored_safehouse_callback(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        content["recruitable_runners"][9]["low_tide_callback"] = ""
        with self.assertRaisesRegex(ValueError, "LOW TIDE callback"):
            self.validate(content=content)

    def test_rejects_safehouse_callback_trigger_or_location_drift(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        content["interludes"][0]["next_cinematic"] = 8
        with self.assertRaisesRegex(ValueError, "trigger differs"):
            self.validate(content=content)
        content = copy.deepcopy(self.sources["content"])
        content["areas"][8]["actions"][2]["effect"] = "service"
        with self.assertRaisesRegex(ValueError, "action inventory"):
            self.validate(content=content)

    def test_rejects_safehouse_callback_runtime_bridge_drift(self) -> None:
        source = self.sources["game_source"].replace(
            "queue_safehouse_callback(game);",
            "/* callback queue removed */",
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "services bridge"):
            self.validate(game_source=source)

    def test_rejects_safehouse_callback_modal_gate_drift(self) -> None:
        source = self.sources["game_source"]
        function = source.index("game_event game_economy_move(")
        gate = source.index(
            "game_safehouse_callback_pending_runner(game)", function
        )
        source = source[:gate] + "removed_callback_gate(game)" + source[
            gate + len("game_safehouse_callback_pending_runner(game)"):
        ]
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "modal input gate"):
            self.validate(game_source=source)

    def test_rejects_seen_callback_reveal_validation_drift(self) -> None:
        source = self.sources["game_source"].replace(
            "seen_callback_flags != 0u &&",
            "seen_callback_flags == UINT32_MAX &&",
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "state validation"):
            self.validate(game_source=source)

    def test_rejects_future_runner_callback_validation_drift(self) -> None:
        source = self.sources["game_source"].replace(
            '"safehouse callback history precedes runner unlock"',
            '"future callback accepted"',
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "state validation"):
            self.validate(game_source=source)

    def test_rejects_future_runner_callback_selector_drift(self) -> None:
        marker = self.sources["game_source"].index(
            "static int next_safehouse_callback_runner("
        )
        source = (
            self.sources["game_source"][:marker]
            + self.sources["game_source"][marker:].replace(
                "game->mission_stage < runner->unlock_stage",
                "game->mission_stage < 0",
                1,
            )
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "stable active-runner"):
            self.validate(game_source=source)

    def test_rejects_rook_archive_selection_drift(self) -> None:
        source = self.sources["game_source"].replace(
            "selected + direction + CHUM_RECRUITABLE_RUNNER_COUNT",
            "selected - 1 + direction + CHUM_RECRUITABLE_RUNNER_COUNT",
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "all-runner archive"):
            self.validate(game_source=source)

    def test_rejects_rook_archive_action_guard_removal(self) -> None:
        source = self.sources["game_source"].replace(
            "if (player_contract_selected) {",
            "if (false) {",
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "Rook archive action guard"):
            self.validate(game_source=source)

    def test_rejects_rook_archive_render_fallback(self) -> None:
        marker = self.sources["render_source"].index(
            "static void draw_services("
        )
        source = (
            self.sources["render_source"][:marker]
            + self.sources["render_source"][marker:].replace(
                "game->service_option >= 0",
                "game->service_option > 0",
                1,
            )
        )
        self.assertNotEqual(source, self.sources["render_source"])
        with self.assertRaisesRegex(ValueError, "consistently read-only"):
            self.validate(render_source=source)

    def test_rejects_safehouse_callback_presentation_drift(self) -> None:
        source = self.sources["render_source"].replace(
            '"CREW CHANNEL // LOW TIDE RESPONSE"',
            '"CREW CHANNEL"',
            1,
        )
        self.assertNotEqual(source, self.sources["render_source"])
        with self.assertRaisesRegex(ValueError, "modal presentation"):
            self.validate(render_source=source)

    def test_rejects_safehouse_callback_archive_budget_drift(self) -> None:
        source = self.sources["render_source"].replace(
            "runner->low_tide_callback, 35u, 3, 10.0f",
            "runner->low_tide_callback, 49u, 2, 11.0f",
            1,
        )
        self.assertNotEqual(source, self.sources["render_source"])
        with self.assertRaisesRegex(
            ValueError, "services and archive presentation"
        ):
            self.validate(render_source=source)

    def test_rejects_safehouse_callback_overflow_guard_removal(self) -> None:
        source = self.sources["render_source"].replace(
            "split + 1u >= minimum_take",
            "split >= 0u",
            1,
        )
        self.assertNotEqual(source, self.sources["render_source"])
        with self.assertRaisesRegex(ValueError, "single-pass localized"):
            self.validate(render_source=source)

    def test_rejects_safehouse_callback_double_localization(self) -> None:
        source = self.sources["render_source"].replace(
            "localized_text_at(\n"
            "            canvas, view, x, y + (float)line_index * line_step,",
            "text_at(\n"
            "            canvas, view, x, y + (float)line_index * line_step,",
            1,
        )
        self.assertNotEqual(source, self.sources["render_source"])
        with self.assertRaisesRegex(ValueError, "single-pass localized"):
            self.validate(render_source=source)

    def test_rejects_uncatalogued_safehouse_callbacks(self) -> None:
        source = self.sources["locale_generator_source"].replace(
            '    "low_tide_callback",\n', "", 1
        )
        self.assertNotEqual(
            source, self.sources["locale_generator_source"]
        )
        with self.assertRaisesRegex(ValueError, "localization catalog"):
            self.validate(locale_generator_source=source)

    def test_rejects_safehouse_callback_translation_budget_drift(self) -> None:
        source = self.sources["locale_generator_source"].replace(
            'entry["max_columns"] = 105',
            'entry["max_columns"] = 141',
            1,
        )
        self.assertNotEqual(
            source, self.sources["locale_generator_source"]
        )
        with self.assertRaisesRegex(ValueError, "localization catalog"):
            self.validate(locale_generator_source=source)

    def test_rejects_invalid_callback_history_replay_fixture(self) -> None:
        source = self.sources["game_source"].replace(
            "    dialogue.cinematic_seen_mask |=\n"
            "        cinematic_bit(interlude->next_cinematic);\n",
            "",
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "native replay"):
            self.validate(game_source=source)

    def test_rejects_unpaired_context_fields(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        record = self.choice(
            content, "cipher-release-graph", "REDACT PROOF"
        )
        del record["attribute_difficulty"]
        with self.assertRaisesRegex(ValueError, "unpaired"):
            self.validate(content=content)

    def test_rejects_false_boolean_context_field(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        record = self.choice(
            content, "static-passenger-loop", "PRIVATE EXTRACTION"
        )
        record["hide_when_unavailable"] = False
        with self.assertRaisesRegex(ValueError, "must be true"):
            self.validate(content=content)

    def test_rejects_unknown_context_reference(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        record = self.choice(
            content, "patch-swarm-plan", "BUILD MANUAL CONTROL"
        )
        record["requires_runner"] = "forged-runner"
        with self.assertRaisesRegex(ValueError, "unknown requires_runner"):
            self.validate(content=content)

    def test_rejects_context_field_alias(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        record = self.choice(
            content, "patch-swarm-plan", "BUILD MANUAL CONTROL"
        )
        record["runner_status"] = record.pop("runner_state")
        with self.assertRaisesRegex(ValueError, "unknown story-context"):
            self.validate(content=content)

    def test_rejects_missing_requirement_evaluator(self) -> None:
        source = self.sources["game_source"].replace(
            "choice->requires_alarm_history",
            "choice->forged_alarm_history",
            1,
        )
        with self.assertRaisesRegex(ValueError, "requirement evaluator"):
            self.validate(game_source=source)

    def test_rejects_mission_callback_without_completion_stage(self) -> None:
        source = self.sources["game_source"].replace(
            "game->mission_stage <= choice->required_mission",
            "game->mission_stage < choice->required_mission",
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "mission callback"):
            self.validate(game_source=source)

    def test_rejects_legacy_overlapping_matrix_marker(self) -> None:
        source = self.sources["game_source"] + (
            "\n/* forged */ game->mission_id + 8\n"
        )
        with self.assertRaisesRegex(ValueError, "legacy Matrix markers"):
            self.validate(game_source=source)

    def test_rejects_missing_legacy_matrix_history_migration(self) -> None:
        source = self.sources["game_source"].replace(
            "legacy_shift >= CHUM_MISSION_COUNT",
            "legacy_shift > CHUM_MISSION_COUNT",
            1,
        )
        self.assertNotEqual(source, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "history migration"):
            self.validate(game_source=source)

    def test_rejects_missing_hidden_choice_projection(self) -> None:
        source = self.sources["render_source"].replace(
            "game_dialogue_choice_visible(game, choice)",
            "game_dialogue_choice_available(game, choice, NULL, 0u)",
            1,
        )
        with self.assertRaisesRegex(ValueError, "context presentation"):
            self.validate(render_source=source)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/story-context-dialogue.md"
        )
        with self.assertRaisesRegex(ValueError, "provenance omits"):
            self.validate(provenance=provenance)

    def test_rejects_missing_release_package_entry(self) -> None:
        source = self.sources["package_source"].replace(
            '    "packaging/story-context-policy.json",\n', "", 1
        )
        self.assertNotEqual(source, self.sources["package_source"])
        with self.assertRaisesRegex(ValueError, "release package"):
            self.validate(package_source=source)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\nprintf '%s\\n' 'PASS dialogue forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                STORY_CONTEXT.run_replay(binary, "forged")

    def test_archive_rejects_missing_support(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            archive_path = Path(directory) / "forged.tar.gz"
            payload = b"not a binary"
            info = tarfile.TarInfo("chumrunner-test/chumrunner")
            info.size = len(payload)
            with tarfile.open(archive_path, "w:gz") as archive:
                archive.addfile(info, io.BytesIO(payload))
            with self.assertRaisesRegex(ValueError, "omits story-context"):
                STORY_CONTEXT.verify_archive(archive_path)


if __name__ == "__main__":
    unittest.main()
