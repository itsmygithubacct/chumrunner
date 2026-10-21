"""Contracts for the three starter builds' shared story-run routes."""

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
MATRIX_PATH = ROOT / "packaging/archetype-route-matrix.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_archetype_route_matrix",
    ROOT / "tools/check_archetype_route_matrix.py",
)
assert SPEC is not None and SPEC.loader is not None
ROUTE_MATRIX = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ROUTE_MATRIX)


class ArchetypeRouteMatrixTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.matrix = json.loads(MATRIX_PATH.read_text(encoding="utf-8"))
        cls.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")

    def validate(
        self,
        matrix: object | None = None,
        *,
        game_source: str | None = None,
    ) -> dict[str, int]:
        return ROUTE_MATRIX.validate(
            self.matrix if matrix is None else matrix,
            campaign=self.campaign,
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            main_source=self.main_source,
            makefile=self.makefile,
        )

    def test_current_matrix_covers_three_distinct_shared_routes(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "archetypes": 3,
                "tutorials": 3,
                "shared_runs": 3,
                "distinct_routes": 3,
                "starter_driven_routes": 3,
                "roundtrips": 3,
            },
        )

    def test_every_route_is_unique_and_starter_driven(self) -> None:
        routes = self.matrix["routes"]
        self.assertEqual(
            len({route["archetype_id"] for route in routes}), 3
        )
        self.assertEqual(
            len({route["facility_route"] for route in routes}), 3
        )
        self.assertTrue(
            all(route["driver"] == "starter" for route in routes)
        )

    def test_rejects_a_duplicate_solution_route(self) -> None:
        changed = copy.deepcopy(self.matrix)
        changed["routes"][1]["facility_route"] = "tactical"
        with self.assertRaisesRegex(ValueError, "route 1 contract differs"):
            self.validate(changed)

    def test_rejects_shared_mission_drift(self) -> None:
        changed = copy.deepcopy(self.matrix)
        changed["shared_run"]["mission_id"] = "glass-ledger"
        with self.assertRaisesRegex(
            ValueError, "shared story-run contract differs"
        ):
            self.validate(changed)

    def test_rejects_a_route_without_save_round_trip(self) -> None:
        marker = self.game_source.index(
            "static bool finish_archetype_story_run("
        )
        changed = self.game_source[:marker] + self.game_source[marker:].replace(
            "game_save_decode(&restored, first, sizeof first)",
            "false",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "completion evidence is missing"
        ):
            self.validate(game_source=changed)


if __name__ == "__main__":
    unittest.main()
