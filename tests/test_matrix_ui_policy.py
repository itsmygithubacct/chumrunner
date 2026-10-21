"""Contracts for the complete Matrix UI and small-window input audit."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_matrix_ui_policy",
    ROOT / "tools/check_matrix_ui_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
MATRIX_UI = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MATRIX_UI)


class MatrixUiPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/matrix-ui-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = MATRIX_UI.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return MATRIX_UI.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "fields": 9,
                "cues": 7,
                "active": 5,
                "hot_load": 1,
                "costs": 3,
                "keyboard": 4,
                "controller": 21,
                "viewports": 2,
                "renders": 11,
                "art_cells": 56,
                "ice_states": 30,
                "travel": 4,
                "archive_support": 2,
            },
        )

    def test_rejects_missing_visible_field(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["visible_fields"].remove("exits")
        with self.assertRaisesRegex(ValueError, "visible field contract"):
            self.validate(changed)

    def test_rejects_color_only_current_node(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["topology_contract"][
            "current_node_is_color_independent"
        ] = False
        with self.assertRaisesRegex(ValueError, "topology contract"):
            self.validate(changed)

    def test_rejects_flat_default_view(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["presentation_contract"]["default_view"] = "flat-graph"
        with self.assertRaisesRegex(ValueError, "presentation contract"):
            self.validate(changed)

    def test_rejects_mandatory_topology_map(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["presentation_contract"]["topology_map"] = "always-visible"
        with self.assertRaisesRegex(ValueError, "presentation contract"):
            self.validate(changed)

    def test_render_records_are_the_header_locks(self) -> None:
        header = self.sources["header"]
        for macro, render in zip(
            MATRIX_UI.HASH_MACROS, MATRIX_UI.RENDERS, strict=True
        ):
            self.assertIn(
                f"#define {macro} UINT32_C(0x{render['crc32']})", header
            )
        token = f"UINT32_C(0x{MATRIX_UI.RENDERS[-1]['crc32']})"
        with self.assertRaisesRegex(ValueError, "Matrix UI hash macro differs"):
            self.validate(
                header=header.replace(token, "UINT32_C(0x00000000)", 1)
            )

    def test_rejects_render_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["render_contract"]["renders"][0]["crc32"] = "00000000"
        with self.assertRaisesRegex(ValueError, "render contract"):
            self.validate(changed)

    def test_rejects_native_art_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["native_art_contract"]["max_colors"] = 32
        with self.assertRaisesRegex(ValueError, "native art contract"):
            self.validate(changed)

    def test_rejects_native_atlas_digest_drift(self) -> None:
        with self.assertRaisesRegex(
            ValueError, "native Matrix atlas digest"
        ):
            self.validate(matrix_atlas_sha256="0" * 64)

    def test_rejects_unwired_native_persona(self) -> None:
        source = self.sources["render_source"].replace(
            "matrix_art_cell(art_column, art_row, &actor)",
            "matrix_art_cell(5, 1, &actor)",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "embodied Matrix persona"
        ):
            self.validate(render_source=source)

    def test_rejects_incomplete_ice_animation_vocabulary(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["animation_contract"]["ice_states"].remove("defeated")
        with self.assertRaisesRegex(ValueError, "animation contract"):
            self.validate(changed)

    def test_rejects_incomplete_ice_state_atlas(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["native_art_contract"]["ice_state_cells"] = 25
        with self.assertRaisesRegex(ValueError, "native art contract"):
            self.validate(changed)

    def test_rejects_unwired_matrix_travel(self) -> None:
        source = self.sources["game_source"].replace(
            "start_matrix_travel_feedback(game, dx, dy);",
            "(void)dx; (void)dy;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "Matrix movement cost"
        ):
            self.validate(game_source=source)

    def test_rejects_matrix_turn_without_event_result(self) -> None:
        source = self.sources["game_source"].replace(
            "game_event matrix_turn(",
            "void matrix_turn(",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "function is missing"
        ):
            self.validate(game_source=source)

    def test_rejects_static_ice_art_row(self) -> None:
        source = self.sources["render_source"].replace(
            "matrix_art_cell(column, row, &actor)",
            "matrix_art_cell(column, 1, &actor)",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "embodied Matrix ICE families"
        ):
            self.validate(render_source=source)

    def test_rejects_missing_active_program_list(self) -> None:
        source = self.sources["render_source"].replace(
            '"PROGRAMS"',
            '"SOFTWARE"',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "complete active-program rail"
        ):
            self.validate(render_source=source)

    def test_rejects_hidden_exit_coordinates(self) -> None:
        source = self.sources["render_source"].replace(
            " LINKS %s EXIT %d,%d",
            " LINKS %s",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "complete embodied Matrix renderer"
        ):
            self.validate(render_source=source)

    def test_rejects_missing_controller_hot_load_command(self) -> None:
        source = self.sources["input_source"].replace(
            '"LOAD PROGRAM"',
            '"PROGRAM"',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "controller command coverage"
        ):
            self.validate(input_source=source)

    def test_rejects_controller_workflow_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["input_contract"]["controller_presses"] = 20
        with self.assertRaisesRegex(ValueError, "input contract"):
            self.validate(changed)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/matrix-ui.md"
        )
        with self.assertRaisesRegex(
            ValueError, "provenance omits Matrix UI"
        ):
            self.validate(provenance=provenance)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS matrix-ui forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                MATRIX_UI.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
