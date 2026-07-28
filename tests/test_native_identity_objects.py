"""Deterministic generator checks for native identity/object atlases."""

from __future__ import annotations

import importlib.util
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
GENERATOR_SPEC = importlib.util.spec_from_file_location(
    "chumrunner_native_identity_objects",
    ROOT / "tools/generate_native_identity_objects.py",
)
assert GENERATOR_SPEC is not None and GENERATOR_SPEC.loader is not None
GENERATOR = importlib.util.module_from_spec(GENERATOR_SPEC)
GENERATOR_SPEC.loader.exec_module(GENERATOR)

CHECKER_SPEC = importlib.util.spec_from_file_location(
    "chumrunner_identity_object_checker",
    ROOT / "tools/check_identity_object_art_policy.py",
)
assert CHECKER_SPEC is not None and CHECKER_SPEC.loader is not None
CHECKER = importlib.util.module_from_spec(CHECKER_SPEC)
CHECKER_SPEC.loader.exec_module(CHECKER)


class NativeIdentityObjectGeneratorTests(unittest.TestCase):
    def test_checked_in_files_are_exact_generator_outputs(self) -> None:
        for filename, generated in GENERATOR.generated_files():
            self.assertEqual(
                generated,
                (ROOT / "assets/graphics/atlases" / filename).read_bytes(),
            )

    def test_portrait_inventory_is_complete_and_unique(self) -> None:
        pixels = GENERATOR.render_portraits()
        cells = CHECKER.atlas_cells(
            pixels,
            GENERATOR.PORTRAIT_WIDTH,
            GENERATOR.PORTRAIT_COLUMNS,
            GENERATOR.PORTRAIT_ROWS,
            GENERATOR.PORTRAIT_CELL_WIDTH,
            GENERATOR.PORTRAIT_CELL_HEIGHT,
        )
        self.assertEqual(len(cells), 40)
        self.assertEqual(len(set(cells)), 40)

    def test_each_identity_has_two_distinct_states(self) -> None:
        pixels = GENERATOR.render_portraits()
        cells = CHECKER.atlas_cells(
            pixels,
            GENERATOR.PORTRAIT_WIDTH,
            GENERATOR.PORTRAIT_COLUMNS,
            GENERATOR.PORTRAIT_ROWS,
            GENERATOR.PORTRAIT_CELL_WIDTH,
            GENERATOR.PORTRAIT_CELL_HEIGHT,
        )
        for column in range(GENERATOR.PORTRAIT_COLUMNS):
            self.assertNotEqual(
                cells[column],
                cells[GENERATOR.PORTRAIT_COLUMNS + column],
            )

    def test_object_inventory_matches_all_family_ranges(self) -> None:
        self.assertEqual(GENERATOR.ITEM_START, 0)
        self.assertEqual(GENERATOR.PROGRAM_START, 4)
        self.assertEqual(GENERATOR.EQUIPMENT_START, 16)
        self.assertEqual(GENERATOR.SPELL_START, 67)
        self.assertEqual(GENERATOR.STATUS_START, 85)
        self.assertEqual(GENERATOR.SYSTEM_START, 90)
        self.assertEqual(GENERATOR.OBJECT_CELL_COUNT, 96)

    def test_object_cells_are_nonempty_and_unique(self) -> None:
        pixels = GENERATOR.render_objects()
        cells = CHECKER.atlas_cells(
            pixels,
            GENERATOR.OBJECT_WIDTH,
            GENERATOR.OBJECT_COLUMNS,
            GENERATOR.OBJECT_ROWS,
            GENERATOR.OBJECT_CELL_WIDTH,
            GENERATOR.OBJECT_CELL_HEIGHT,
        )
        self.assertEqual(len(cells), 96)
        self.assertEqual(len(set(cells)), 96)
        self.assertTrue(
            all(
                any(cell[index] != 0 for index in range(3, len(cell), 4))
                for cell in cells
            )
        )


if __name__ == "__main__":
    unittest.main()
