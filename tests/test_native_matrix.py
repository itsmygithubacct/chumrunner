"""Contracts for the final-resolution Matrix architecture/actor atlas."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
GENERATOR_PATH = ROOT / "tools/generate_native_matrix.py"
ATLAS_PATH = ROOT / "assets/graphics/atlases/matrix-native.png"
MANIFEST_PATH = ROOT / "assets/graphics/manifest.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_native_matrix", GENERATOR_PATH
)
assert SPEC is not None and SPEC.loader is not None
GENERATOR = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GENERATOR)


class NativeMatrixTests(unittest.TestCase):
    def test_committed_atlas_is_byte_reproducible(self) -> None:
        expected = GENERATOR.png_bytes(GENERATOR.render())
        self.assertEqual(ATLAS_PATH.read_bytes(), expected)

    def test_atlas_is_final_resolution_palette_bounded_and_unique(self) -> None:
        pixels = GENERATOR.render()
        self.assertEqual(
            len(pixels),
            GENERATOR.WIDTH * GENERATOR.HEIGHT * 4,
        )
        colors = set(
            zip(
                pixels[0::4],
                pixels[1::4],
                pixels[2::4],
                pixels[3::4],
            )
        )
        self.assertLessEqual(len(colors), 16)
        cells = []
        for row in range(GENERATOR.ROWS):
            for column in range(GENERATOR.COLUMNS):
                cells.append(
                    b"".join(
                        pixels[
                            (
                                y * GENERATOR.WIDTH
                                + column * GENERATOR.CELL_WIDTH
                            ) * 4 :
                            (
                                y * GENERATOR.WIDTH
                                + (column + 1) * GENERATOR.CELL_WIDTH
                            ) * 4
                        ]
                        for y in range(
                            row * GENERATOR.CELL_HEIGHT,
                            (row + 1) * GENERATOR.CELL_HEIGHT,
                        )
                    )
                )
        self.assertEqual(len(cells), 56)
        self.assertEqual(len(cells), len(set(cells)))
        self.assertTrue(
            all(
                any(cell[index] != 0 for index in range(3, len(cell), 4))
                for cell in cells
            )
        )

    def test_manifest_locks_native_source_geometry_and_hash(self) -> None:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
        atlas = next(
            item
            for item in manifest["atlases"]
            if item["id"] == "matrix-native"
        )
        self.assertEqual(
            atlas["source"], "tools/generate_native_matrix.py"
        )
        self.assertEqual(
            atlas["grid"],
            {
                "columns": 8,
                "rows": 7,
                "width": 384,
                "height": 448,
                "cell_width": 48,
                "cell_height": 64,
            },
        )
        self.assertEqual(
            atlas["sha256"],
            hashlib.sha256(ATLAS_PATH.read_bytes()).hexdigest(),
        )

    def test_every_ice_family_has_the_complete_motion_vocabulary(self) -> None:
        self.assertEqual(
            GENERATOR.ICE_STATE_LABELS,
            (
                "idle",
                "entrance",
                "attack",
                "block",
                "damage",
                "defeated",
            ),
        )
        self.assertEqual(len(GENERATOR.ICE_LABELS), 5)
        self.assertEqual(
            len(GENERATOR.ICE_LABELS) *
            len(GENERATOR.ICE_STATE_LABELS),
            30,
        )
        self.assertEqual(len(GENERATOR.SUPPORT_LABELS), 6)
        self.assertTrue(
            all(len(row) == 3 for row in GENERATOR.SUPPORT_LABELS)
        )

    def test_check_mode_rejects_byte_drift(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "atlas.png"
            path.write_bytes(ATLAS_PATH.read_bytes() + b"drift")
            result = subprocess.run(
                [
                    "python3",
                    str(GENERATOR_PATH),
                    "--output",
                    str(path),
                    "--check",
                ],
                check=False,
                capture_output=True,
                text=True,
            )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("atlas is stale", result.stderr)


if __name__ == "__main__":
    unittest.main()
