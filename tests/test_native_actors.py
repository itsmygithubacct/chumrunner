"""Contracts for final-resolution directional physical actor art."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
GENERATOR_PATH = ROOT / "tools/generate_native_actors.py"
ATLAS_DIR = ROOT / "assets/graphics/atlases"
RUNNER_PATH = ATLAS_DIR / "actors-native.png"
HOSTILE_PATH = ATLAS_DIR / "hostiles-native.png"
MANIFEST_PATH = ROOT / "assets/graphics/manifest.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_native_actors", GENERATOR_PATH
)
assert SPEC is not None and SPEC.loader is not None
GENERATOR = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GENERATOR)


def cells(pixels: bytes, rows: int) -> list[bytes]:
    result: list[bytes] = []
    for row in range(rows):
        for column in range(GENERATOR.COLUMNS):
            result.append(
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
    return result


class NativeActorTests(unittest.TestCase):
    def test_committed_atlases_are_byte_reproducible(self) -> None:
        generated = dict(GENERATOR.generated_files())
        self.assertEqual(
            RUNNER_PATH.read_bytes(), generated[RUNNER_PATH.name]
        )
        self.assertEqual(
            HOSTILE_PATH.read_bytes(), generated[HOSTILE_PATH.name]
        )

    def test_complete_direction_state_vocabulary(self) -> None:
        self.assertEqual(
            GENERATOR.DIRECTION_LABELS,
            ("down", "left", "right", "up"),
        )
        self.assertEqual(
            GENERATOR.STATE_LABELS,
            (
                "idle",
                "walk-a",
                "walk-b",
                "aim",
                "action",
                "support",
                "hit",
                "reload",
                "down",
            ),
        )
        self.assertEqual(len(GENERATOR.RUNNER_LABELS), 11)
        self.assertEqual(len(GENERATOR.HOSTILE_LABELS), 12)
        self.assertEqual(GENERATOR.COLUMNS, 36)

    def test_every_native_cell_is_nonempty_and_unique(self) -> None:
        for pixels, rows, expected in (
            (
                GENERATOR.render_runners(),
                GENERATOR.RUNNER_ROWS,
                396,
            ),
            (
                GENERATOR.render_hostiles(),
                GENERATOR.HOSTILE_ROWS,
                432,
            ),
        ):
            atlas_cells = cells(pixels, rows)
            self.assertEqual(len(atlas_cells), expected)
            self.assertEqual(len(atlas_cells), len(set(atlas_cells)))
            self.assertTrue(
                all(
                    any(
                        cell[index] != 0
                        for index in range(3, len(cell), 4)
                    )
                    for cell in atlas_cells
                )
            )

    def test_palette_and_alpha_are_hardware_profile_bounded(self) -> None:
        for pixels in (
            GENERATOR.render_runners(),
            GENERATOR.render_hostiles(),
        ):
            colors = set(
                zip(
                    pixels[0::4],
                    pixels[1::4],
                    pixels[2::4],
                    pixels[3::4],
                )
            )
            self.assertEqual({color[3] for color in colors}, {0, 255})
            # Authored likenesses cannot share one sheet-wide palette, so
            # the bound that means something is per cell.
            stride = GENERATOR.WIDTH * 4
            rows = len(pixels) // (stride * GENERATOR.CELL_HEIGHT)
            for row in range(rows):
                for column in range(GENERATOR.COLUMNS):
                    cell = set()
                    for y in range(GENERATOR.CELL_HEIGHT):
                        start = (
                            (row * GENERATOR.CELL_HEIGHT + y) * stride
                            + column * GENERATOR.CELL_WIDTH * 4
                        )
                        line = pixels[
                            start:start + GENERATOR.CELL_WIDTH * 4]
                        cell.update(
                            zip(line[0::4], line[1::4], line[2::4],
                                line[3::4])
                        )
                    self.assertLessEqual(len(cell), 24)

    def test_manifest_locks_both_native_atlases(self) -> None:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
        atlases = {
            item["id"]: item for item in manifest["atlases"]
        }
        expected = {
            "actors-native": (
                RUNNER_PATH,
                GENERATOR.RUNNER_ROWS,
                GENERATOR.RUNNER_HEIGHT,
                list(GENERATOR.RUNNER_LABELS),
            ),
            "hostiles-native": (
                HOSTILE_PATH,
                GENERATOR.HOSTILE_ROWS,
                GENERATOR.HOSTILE_HEIGHT,
                list(GENERATOR.HOSTILE_LABELS),
            ),
        }
        for atlas_id, (path, rows, height, labels) in expected.items():
            atlas = atlases[atlas_id]
            self.assertEqual(
                atlas["source"], "tools/generate_native_actors.py"
            )
            self.assertEqual(
                atlas["grid"],
                {
                    "columns": 36,
                    "rows": rows,
                    "width": GENERATOR.WIDTH,
                    "height": height,
                    "cell_width": GENERATOR.CELL_WIDTH,
                    "cell_height": GENERATOR.CELL_HEIGHT,
                },
            )
            self.assertEqual(atlas["row_labels"], labels)
            self.assertEqual(
                atlas["column_labels"],
                [
                    f"{direction}-{state}"
                    for direction in GENERATOR.DIRECTION_LABELS
                    for state in GENERATOR.STATE_LABELS
                ],
            )
            self.assertEqual(
                atlas["sha256"],
                hashlib.sha256(path.read_bytes()).hexdigest(),
            )

    def test_check_mode_rejects_byte_drift(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            for filename, generated in GENERATOR.generated_files():
                (output / filename).write_bytes(generated)
            (output / RUNNER_PATH.name).write_bytes(
                RUNNER_PATH.read_bytes() + b"drift"
            )
            result = subprocess.run(
                [
                    "python3",
                    str(GENERATOR_PATH),
                    "--output-dir",
                    str(output),
                    "--check",
                ],
                check=False,
                capture_output=True,
                text=True,
            )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("atlases are stale", result.stderr)


if __name__ == "__main__":
    unittest.main()
