"""Contracts for the final-resolution mission-site landmark atlas."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
GENERATOR_PATH = ROOT / "tools/generate_native_mission_sites.py"
ATLAS_PATH = (
    ROOT / "assets/graphics/atlases/mission-sites-native.png"
)
MANIFEST_PATH = ROOT / "assets/graphics/manifest.json"
CAMPAIGN_PATH = ROOT / "content/campaign.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_native_mission_sites", GENERATOR_PATH
)
assert SPEC is not None and SPEC.loader is not None
GENERATOR = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GENERATOR)


def atlas_cells(pixels: bytes) -> list[bytes]:
    cells: list[bytes] = []
    for row in range(GENERATOR.ROWS):
        for column in range(GENERATOR.COLUMNS):
            cells.append(
                b"".join(
                    pixels[
                        (
                            y * GENERATOR.WIDTH
                            + column * GENERATOR.CELL
                        ) * 4 :
                        (
                            y * GENERATOR.WIDTH
                            + (column + 1) * GENERATOR.CELL
                        ) * 4
                    ]
                    for y in range(
                        row * GENERATOR.CELL,
                        (row + 1) * GENERATOR.CELL,
                    )
                )
            )
    return cells


class NativeMissionSiteTests(unittest.TestCase):
    def test_committed_atlas_is_byte_reproducible(self) -> None:
        expected = GENERATOR.png_bytes(GENERATOR.render())
        self.assertEqual(ATLAS_PATH.read_bytes(), expected)

    def test_vocabulary_matches_authored_campaign_order(self) -> None:
        campaign = json.loads(CAMPAIGN_PATH.read_text(encoding="utf-8"))
        self.assertEqual(
            list(GENERATOR.MISSION_IDS),
            [mission["id"] for mission in campaign["missions"]],
        )
        self.assertEqual(
            list(GENERATOR.SITE_IDS),
            [site["id"] for site in campaign["site_kits"]],
        )
        self.assertEqual(
            [
                site["mission"]
                for site in campaign["site_kits"]
            ],
            list(GENERATOR.MISSION_IDS),
        )
        self.assertEqual(GENERATOR.PARTS, (
            "objective", "security", "extraction"
        ))
        self.assertEqual(len(GENERATOR.CELL_LABELS), 36)

    def test_every_cell_is_nonempty_and_byte_unique(self) -> None:
        cells = atlas_cells(GENERATOR.render())
        self.assertEqual(len(cells), 36)
        self.assertEqual(len(cells), len(set(cells)))
        self.assertTrue(
            all(
                any(cell[index] != 0 for index in range(3, len(cell), 4))
                for cell in cells
            )
        )

    def test_palette_and_alpha_are_hardware_profile_bounded(self) -> None:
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
        self.assertEqual({color[3] for color in colors}, {0, 255})

    def test_manifest_locks_geometry_source_and_hash(self) -> None:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
        atlas = next(
            item
            for item in manifest["atlases"]
            if item["id"] == "mission-sites-native"
        )
        self.assertEqual(
            atlas["source"],
            "tools/generate_native_mission_sites.py",
        )
        self.assertEqual(
            atlas["grid"],
            {
                "columns": 6,
                "rows": 6,
                "width": 384,
                "height": 384,
                "cell_width": 64,
                "cell_height": 64,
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
