"""Contracts for the recurring-principal continuity inventory."""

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
    "chumrunner_principal_continuity_policy",
    ROOT / "tools/check_principal_continuity_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
CONTINUITY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CONTINUITY)


class PrincipalContinuityPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/principal-continuity-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.sources = CONTINUITY.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, object]:
        sources = dict(self.sources)
        sources.update(changes)
        return CONTINUITY.validate(
            self.policy if policy is None else policy, **sources
        )

    def replaced(self, name: str, old: str, new: str) -> str:
        source = self.sources[name]
        self.assertIn(old, source)
        return source.replace(old, new, 1)

    def archive(self, campaign: object | None = None) -> Path:
        temporary = tempfile.TemporaryDirectory(
            prefix="chumrunner-principals-")
        self.addCleanup(temporary.cleanup)
        directory = Path(temporary.name)
        files = {
            "docs/principal-continuity.md": self.sources["document"],
            "packaging/principal-continuity-policy.json": json.dumps(
                self.policy),
            "content/campaign.json": json.dumps(
                self.sources["campaign"] if campaign is None else campaign),
            "assets/graphics/cinematics/index.json": json.dumps(
                self.sources["cinematics"]),
        }
        path = directory / "release.tar.gz"
        with tarfile.open(path, mode="w:gz") as archive:
            for name, text in files.items():
                data = text.encode("utf-8")
                member = tarfile.TarInfo(f"chumrunner-test/{name}")
                member.size = len(data)
                archive.addfile(member, io.BytesIO(data))
        return path

    def test_current_policy_matches_the_sources(self) -> None:
        checked = self.validate()
        acceptance = checked["acceptance"]
        self.assertEqual(acceptance["principals"], 20)
        self.assertEqual(acceptance["world_sprites"], 11)
        self.assertEqual(acceptance["party_rail"], 10)
        self.assertEqual(acceptance["cross_medium"], 9)
        self.assertEqual(
            acceptance["story_only"], ["anja-lo", "morrow-finch"])

    def test_rejects_a_reordered_sprite_row(self) -> None:
        generator = self.replaced(
            "actor_generator",
            '    "cipher",\n    "patch",\n',
            '    "patch",\n    "cipher",\n',
        )
        with self.assertRaisesRegex(
            ValueError, "world sprite rows and portrait columns"
        ):
            self.validate(actor_generator=generator)

    def test_rejects_a_speaker_mapped_to_the_wrong_face(self) -> None:
        source = self.replaced(
            "game_source", '"EDDA MOSS"', '"DARROW SENN"'
        )
        source = source.replace(
            'strcmp(speaker, "DARROW SENN") == 0)\n        selected = 16',
            'strcmp(speaker, "EDDA MOSS") == 0)\n        selected = 16',
            1,
        )
        with self.assertRaisesRegex(ValueError, "portrait column 14"):
            self.validate(game_source=source)

    def test_rejects_the_rail_drawing_another_face(self) -> None:
        render = self.replaced(
            "render_source",
            "portrait_cell(runner_id, 0, &portrait)",
            "portrait_cell(index, 0, &portrait)",
        )
        with self.assertRaisesRegex(
            ValueError, "principal render wiring is missing"
        ):
            self.validate(render_source=render)

    def test_rejects_a_cinematic_speaker_with_no_face(self) -> None:
        cinematics = copy.deepcopy(self.sources["cinematics"])
        cinematics["scenes"][0]["display"]["captions"].append(
            {"speaker": "KESTREL", "lines": ["Listening."]}
        )
        with self.assertRaisesRegex(
            ValueError, "story speakers have no principal"
        ):
            self.validate(cinematics=cinematics)

    def test_rejects_a_new_depiction_left_out(self) -> None:
        cinematics = copy.deepcopy(self.sources["cinematics"])
        cinematics["scenes"][0]["alt_text"] += " Uncle Static waits outside."
        with self.assertRaisesRegex(
            ValueError, "principal uncle-static differs"
        ):
            self.validate(cinematics=cinematics)

    def test_rejects_a_dropped_principal(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["principals"].pop()
        with self.assertRaisesRegex(
            ValueError, "one per portrait column"
        ):
            self.validate(changed)

    def test_rejects_a_flattered_cross_medium_count(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["acceptance"]["cross_medium"] = 11
        changed["acceptance"]["story_only"] = []
        with self.assertRaisesRegex(
            ValueError, "acceptance disagrees"
        ):
            self.validate(changed)

    def test_rejects_a_stale_document_row(self) -> None:
        document = self.replaced(
            "document",
            "| Anja Lo | 12 | - | 5 | 4 | 6 | 0 |",
            "| Anja Lo | 12 | - | 5 | 4 | 6 | 1 |",
        )
        with self.assertRaisesRegex(
            ValueError, "table differs for anja-lo"
        ):
            self.validate(document=document)

    def test_rejects_support_left_out_of_the_release(self) -> None:
        package = self.replaced(
            "package_source", '"docs/principal-continuity.md",\n', ""
        )
        with self.assertRaisesRegex(
            ValueError, "release package omits principal continuity"
        ):
            self.validate(package_source=package)

    def test_archive_content_matches_the_inventory(self) -> None:
        CONTINUITY.verify_archive(
            self.validate(), self.sources, self.archive())

    def test_rejects_archived_content_that_moved_a_speaker(self) -> None:
        campaign = copy.deepcopy(self.sources["campaign"])
        dialogue = next(
            record for record in campaign["dialogues"]
            if record["speaker"] == "MARA VELLE"
        )
        dialogue["speaker"] = "NIX BELL"
        with self.assertRaisesRegex(
            ValueError, "archived content differs"
        ):
            CONTINUITY.verify_archive(
                self.validate(), self.sources, self.archive(campaign))


if __name__ == "__main__":
    unittest.main()
