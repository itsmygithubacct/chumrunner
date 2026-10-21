"""Contracts for the gameplay-coherent cinematic presentation layer."""

from __future__ import annotations

from pathlib import Path
import re
import sys
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402


def function_body(source: str, marker: str) -> str:
    offset = source.find(marker)
    if offset < 0:
        raise AssertionError(f"missing function: {marker}")
    start = source.find("{", offset)
    if start < 0:
        raise AssertionError(f"missing body: {marker}")
    depth = 0
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    raise AssertionError(f"unterminated body: {marker}")


class CinematicRuntimePresentationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.source = read_source(ROOT, "src/render.c")

    def test_runtime_is_final_resolution_and_palette_bounded(self) -> None:
        self.assertIn("#define CINEMATIC_RUNTIME_WIDTH 320", self.source)
        self.assertIn("#define CINEMATIC_RUNTIME_HEIGHT 180", self.source)
        palette_match = re.search(
            r"static const uint32_t CINEMATIC_RUNTIME_PALETTE\[\] = "
            r"\{(.*?)\n\};",
            self.source,
            re.DOTALL,
        )
        self.assertIsNotNone(palette_match)
        assert palette_match is not None
        colors = re.findall(r"UINT32_C\(0x[0-9a-f]{6}\)", palette_match[1])
        self.assertEqual(len(colors), 32)
        self.assertEqual(len(set(colors)), 32)

    def test_master_is_adapted_without_mutating_source_assets(self) -> None:
        body = function_body(
            self.source, "static bool build_cinematic_runtime_image("
        )
        for token in (
            "source->width != 1280u",
            "source->height != 720u",
            "CINEMATIC_RUNTIME_WIDTH",
            "CINEMATIC_RUNTIME_HEIGHT",
            "cinematic_runtime_color(",
            "ordered_dither",
            "game_cinematic_runtime_pixels[index] = pixels",
        ):
            self.assertIn(token, body)
        shutdown = function_body(
            self.source, "void game_graphics_shutdown("
        )
        self.assertIn("free(game_cinematic_runtime_pixels[index])", shutdown)

    def test_cinematic_uses_runtime_pixels_and_gameplay_bridge(self) -> None:
        body = function_body(self.source, "void draw_cinematic(")
        for token in (
            "game_cinematic_runtime[game->cinematic_id]",
            "runtime_ready ? UINT32_C(12) : UINT32_C(48)",
            "runtime_ready ? UINT32_C(7) : UINT32_C(27)",
            "draw_cinematic_gameplay_bridge(renderer, view, game)",
        ):
            self.assertIn(token, body)
        bridge = function_body(
            self.source, "static void draw_cinematic_gameplay_bridge("
        )
        for token in (
            "game->cinematic_reduced_motion != 0",
            "elapsed >= CINEMATIC_BRIDGE_TICKS",
            "draw_world_party_rail(renderer, &bridge_view, game)",
        ):
            self.assertIn(token, bridge)

    def test_interludes_and_reused_backdrops_share_the_runtime_palette(
        self,
    ) -> None:
        interlude = function_body(
            self.source, "void draw_interlude("
        )
        backdrop = function_body(
            self.source, "void draw_backdrop("
        )
        self.assertIn("game_cinematic_runtime[0]", interlude)
        self.assertIn("ki_td_rgba8_is_valid(runtime)", backdrop)


if __name__ == "__main__":
    unittest.main()
