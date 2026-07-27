"""Contracts for the final-resolution eight-district environment atlas."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
GENERATOR_PATH = ROOT / "tools/generate_native_environment.py"
ATLAS_PATH = ROOT / "assets/graphics/atlases/null-market-native.png"
MANIFEST_PATH = ROOT / "assets/graphics/manifest.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_native_environment", GENERATOR_PATH
)
assert SPEC is not None and SPEC.loader is not None
GENERATOR = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GENERATOR)


class NativeEnvironmentTests(unittest.TestCase):
    def test_committed_atlas_is_byte_reproducible(self) -> None:
        expected = GENERATOR.png_bytes(GENERATOR.render())
        self.assertEqual(ATLAS_PATH.read_bytes(), expected)

    def test_atlas_is_final_resolution_and_palette_bounded(self) -> None:
        pixels = GENERATOR.render()
        self.assertEqual(
            len(pixels),
            GENERATOR.WIDTH * GENERATOR.HEIGHT * 3,
        )
        cells = []
        for row in range(GENERATOR.ROWS):
            row_pixels = b"".join(
                pixels[
                    y * GENERATOR.WIDTH * 3 :
                    (y + 1) * GENERATOR.WIDTH * 3
                ]
                for y in range(
                    row * GENERATOR.CELL,
                    (row + 1) * GENERATOR.CELL,
                )
            )
            colors = set(
                zip(
                    row_pixels[0::3],
                    row_pixels[1::3],
                    row_pixels[2::3],
                )
            )
            self.assertLessEqual(len(colors), 14)
            for column in range(GENERATOR.COLUMNS):
                cells.append(
                    b"".join(
                        pixels[
                            (
                                y * GENERATOR.WIDTH
                                + column * GENERATOR.CELL
                            ) * 3 :
                            (
                                y * GENERATOR.WIDTH
                                + (column + 1) * GENERATOR.CELL
                            ) * 3
                        ]
                        for y in range(
                            row * GENERATOR.CELL,
                            (row + 1) * GENERATOR.CELL,
                        )
                    )
                )
        self.assertEqual(
            len(cells), GENERATOR.COLUMNS * GENERATOR.ROWS
        )
        self.assertEqual(len(cells), len(set(cells)))

    def test_manifest_locks_native_geometry_source_and_hash(self) -> None:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
        atlas = next(
            item
            for item in manifest["atlases"]
            if item["id"] == "district-native"
        )
        self.assertEqual(
            atlas["source"], "tools/generate_native_environment.py"
        )
        self.assertEqual(
            atlas["grid"],
            {
                "columns": 8,
                "rows": 8,
                "width": 256,
                "height": 256,
                "cell_width": 32,
                "cell_height": 32,
            },
        )
        self.assertEqual(
            atlas["sha256"],
            hashlib.sha256(ATLAS_PATH.read_bytes()).hexdigest(),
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
