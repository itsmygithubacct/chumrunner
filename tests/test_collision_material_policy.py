"""Contracts for the world-cell collision and material fixture."""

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
    "chumrunner_collision_material_policy",
    ROOT / "tools/check_collision_material_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
MATERIALS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MATERIALS)


class CollisionMaterialPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/collision-material-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = MATERIALS.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, object]:
        sources = dict(self.sources)
        sources.update(changes)
        return MATERIALS.validate(
            self.policy if policy is None else policy, **sources
        )

    def replaced(self, name: str, old: str, new: str) -> str:
        source = self.sources[name]
        self.assertIn(old, source)
        return source.replace(old, new, 1)

    def campaign_with(self, old: str, new: str) -> dict[str, object]:
        campaign = copy.deepcopy(self.sources["campaign"])
        for area in campaign["areas"]:
            for index, row in enumerate(area["map"]):
                if old in row:
                    area["map"][index] = row.replace(old, new, 1)
                    return campaign
        raise AssertionError(old)

    def archive(self, campaign: object | None = None) -> Path:
        temporary = tempfile.TemporaryDirectory(
            prefix="chumrunner-collision-")
        self.addCleanup(temporary.cleanup)
        files = {
            "docs/collision-materials.md": self.sources["document"],
            "packaging/collision-material-policy.json": json.dumps(
                self.policy),
            "content/campaign.json": json.dumps(
                self.sources["campaign"] if campaign is None else campaign),
        }
        path = Path(temporary.name) / "release.tar.gz"
        with tarfile.open(path, mode="w:gz") as archive:
            for name, text in files.items():
                data = text.encode("utf-8")
                member = tarfile.TarInfo(f"chumrunner-test/{name}")
                member.size = len(data)
                archive.addfile(member, io.BytesIO(data))
        return path

    def test_current_policy_matches_the_sources(self) -> None:
        acceptance = self.validate()["acceptance"]
        self.assertEqual(acceptance["areas"], 30)
        self.assertEqual(acceptance["cells"], 9600)
        self.assertEqual(acceptance["mismatched_cells"], 0)
        self.assertEqual(acceptance["shared_materials"], ["frontage"])

    def test_rejects_a_solid_tile_drawn_as_floor(self) -> None:
        render = self.replaced(
            "render_source",
            "if (tile == '~') return 5;",
            "if (tile == '~') return 0;",
        )
        with self.assertRaisesRegex(ValueError, "tiles differ"):
            self.validate(render_source=render)
        changed = copy.deepcopy(self.policy)
        tiles, acceptance = MATERIALS.measure(
            dict(self.sources, render_source=render),
            self.sources["campaign"]["areas"],
        )
        changed["tiles"] = tiles
        changed["acceptance"] = acceptance
        with self.assertRaisesRegex(
            ValueError, r"collision forbids: \['~'\]"
        ):
            self.validate(changed, render_source=render)

    def test_rejects_a_walkable_tile_drawn_as_wall(self) -> None:
        render = self.replaced(
            "render_source",
            "if (tile == 'c') return 4;",
            "if (tile == 'c') return 6;",
        )
        tiles, acceptance = MATERIALS.measure(
            dict(self.sources, render_source=render),
            self.sources["campaign"]["areas"],
        )
        changed = copy.deepcopy(self.policy)
        changed["tiles"] = tiles
        changed["acceptance"] = acceptance
        self.assertEqual(acceptance["mismatched_cells"], 58)
        with self.assertRaisesRegex(
            ValueError, r"collision forbids: \['c'\]"
        ):
            self.validate(changed, render_source=render)

    def test_rejects_collision_that_changes_under_the_art(self) -> None:
        game = self.replaced(
            "game_source",
            "if (tile == '#' || tile == '~') return false;",
            "if (tile == '#') return false;",
        )
        with self.assertRaisesRegex(ValueError, "tiles differ"):
            self.validate(game_source=game)

    def test_rejects_rendering_that_stops_using_the_rule(self) -> None:
        render = self.replaced(
            "render_source",
            "column = district_environment_column(area, x, y, tile);",
            "column = 0;",
        )
        with self.assertRaisesRegex(
            ValueError, "not drawn through the material rule"
        ):
            self.validate(render_source=render)

    def test_rejects_a_new_vendor_left_out(self) -> None:
        campaign = self.campaign_with(".", "V")
        with self.assertRaisesRegex(ValueError, "tiles differ"):
            self.validate(campaign=campaign)

    def test_rejects_a_flattered_acceptance(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["acceptance"]["shared_materials"] = []
        with self.assertRaisesRegex(
            ValueError, "acceptance disagrees"
        ):
            self.validate(changed)

    def test_rejects_relabelled_atlas_columns(self) -> None:
        generator = self.replaced(
            "environment_generator", '"frontage",', '"facade",'
        )
        with self.assertRaisesRegex(
            ValueError, "labels differ from the atlas"
        ):
            self.validate(environment_generator=generator)

    def test_rejects_support_left_out_of_the_release(self) -> None:
        package = self.replaced(
            "package_source", '"docs/collision-materials.md",\n', ""
        )
        with self.assertRaisesRegex(
            ValueError, "release package omits collision material"
        ):
            self.validate(package_source=package)

    def test_archive_maps_match_the_inventory(self) -> None:
        MATERIALS.verify_archive(
            self.validate(), self.sources, self.archive())

    def test_rejects_archived_maps_with_a_moved_wall(self) -> None:
        campaign = self.campaign_with(".", "#")
        with self.assertRaisesRegex(
            ValueError, "archived area maps differ"
        ):
            MATERIALS.verify_archive(
                self.validate(), self.sources, self.archive(campaign))


if __name__ == "__main__":
    unittest.main()
