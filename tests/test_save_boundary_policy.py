"""Contracts for exhaustive save fields and state-machine boundaries."""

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
POLICY_PATH = ROOT / "packaging/save-boundary-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_save_boundary_policy",
    ROOT / "tools/check_save_boundary_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
SAVE_POLICY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SAVE_POLICY)


class SaveBoundaryPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        *,
        header: str | None = None,
        game_source: str | None = None,
    ) -> dict[str, int]:
        return SAVE_POLICY.validate(
            self.policy if policy is None else policy,
            header=self.header if header is None else header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            main_source=self.main_source,
            makefile=self.makefile,
        )

    def test_current_policy_classifies_every_field_and_boundary(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "format_version": 17,
                "state_fields": 156,
                "persistent_state_fields": 115,
                "transient_state_fields": 41,
                "state_categories": 8,
                "nested_fields": 72,
                "mode_boundaries": 13,
                "additional_boundaries": 23,
            },
        )

    def test_every_state_field_has_one_classification(self) -> None:
        persistent = [
            field
            for fields in self.policy["state_categories"].values()
            for field in fields
        ]
        transient = [
            entry["field"] for entry in self.policy["transient_state"]
        ]
        self.assertEqual(len(persistent), len(set(persistent)))
        self.assertEqual(len(transient), len(set(transient)))
        self.assertFalse(set(persistent) & set(transient))
        self.assertEqual(len(persistent) + len(transient), 147)

    def test_rejects_an_unclassified_game_state_field(self) -> None:
        changed = self.header.replace(
            "    bool quit;\n",
            "    int future_durable_state;\n    bool quit;\n",
            1,
        )
        self.assertNotEqual(changed, self.header)
        with self.assertRaisesRegex(
            ValueError, "game_state classification differs"
        ):
            self.validate(header=changed)

    def test_rejects_a_persisted_field_missing_from_encoder(self) -> None:
        changed = self.game_source.replace(
            "WRITE_STATE_INT(credits);",
            "write_int(payload, &offset, 0);",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "game_state field is not encoded: credits"
        ):
            self.validate(game_source=changed)

    def test_rejects_a_persistent_field_made_transient(self) -> None:
        policy = copy.deepcopy(self.policy)
        policy["state_categories"]["world_and_time"].remove("player_facing")
        policy["transient_state"].append(
            {
                "field": "player_facing",
                "reason": "invalid test classification",
            }
        )
        with self.assertRaisesRegex(
            ValueError, "transient game_state field is encoded: player_facing"
        ):
            self.validate(policy)

    def test_rejects_missing_matrix_map_reset(self) -> None:
        changed = self.game_source.replace(
            "    game->input_command_cursor = 0;\n"
            "    game->matrix_map_visible = 0;\n",
            "    game->input_command_cursor = 0;\n",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "Matrix topology overlay is not reset"
        ):
            self.validate(game_source=changed)

    def test_rejects_missing_held_movement_reset(self) -> None:
        changed = self.game_source.replace(
            "static void normalize_save_boundary_transients(game_state *game)\n"
            "{\n"
            "    int index;\n"
            "    if (!game) return;\n"
            "    game->movement_held = 0;\n",
            "static void normalize_save_boundary_transients(game_state *game)\n"
            "{\n"
            "    int index;\n"
            "    if (!game) return;\n",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "held physical movement is not reset"
        ):
            self.validate(game_source=changed)


if __name__ == "__main__":
    unittest.main()
