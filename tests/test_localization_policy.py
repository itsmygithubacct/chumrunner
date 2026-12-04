"""Contracts for localization catalog, formatting, glyphs, and layout."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_localization_policy",
    ROOT / "tools/check_localization_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
LOCALIZATION = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LOCALIZATION)


class LocalizationPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (
                ROOT / "packaging/localization-policy.json"
            ).read_text(encoding="utf-8")
        )
        self.sources = LOCALIZATION.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return LOCALIZATION.validate(
            self.policy if policy is None else policy, **sources
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        report = self.validate()
        self.assertEqual(report["entries"], 3534)
        self.assertEqual(report["authored_ids"], 1083)
        self.assertEqual(report["formats"], 289)
        self.assertEqual(report["plurals"], 1)
        self.assertEqual(report["glyphs"], 95)
        self.assertEqual(report["required_controls"], 10)
        self.assertEqual(report["renders"], 39)
        self.assertGreaterEqual(report["expansion_percent"], 20)

    def test_rejects_stale_catalog(self) -> None:
        changed = copy.deepcopy(self.sources["catalog"])
        changed["entries"][0]["source"] += " CHANGED"
        with self.assertRaisesRegex(ValueError, "catalog is stale"):
            self.validate(catalog=changed)

    def test_rejects_unsupported_catalog_glyph(self) -> None:
        changed = copy.deepcopy(self.sources["catalog"])
        changed["entries"][0]["source"] += "\u00e9"
        with self.assertRaisesRegex(ValueError, "compiler validation"):
            self.validate(catalog=changed, expected_catalog=changed)

    def test_rejects_missing_plural_entry(self) -> None:
        changed = copy.deepcopy(self.sources["catalog"])
        changed["entries"] = [
            entry
            for entry in changed["entries"]
            if entry["id"] != "ui.terminal.record-count"
        ]
        with self.assertRaisesRegex(ValueError, "entry count"):
            self.validate(catalog=changed, expected_catalog=changed)

    def test_rejects_required_control_budget_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["layout_contract"]["required_controls"].pop()
        with self.assertRaisesRegex(ValueError, "layout contract"):
            self.validate(changed)

    def test_rejects_missing_runtime_integration(self) -> None:
        source = self.sources["render_source"].replace(
            "game_l10n_plural(", "removed_plural(", 1
        )
        with self.assertRaisesRegex(ValueError, "renderer"):
            self.validate(render_source=source)

    def test_rejects_missing_compound_pseudolocale_fixture(self) -> None:
        source = self.sources["main_source"].replace(
            "dialogue.dialogue_cursor = 2;",
            "dialogue.dialogue_cursor = 0;",
            1,
        )
        self.assertNotEqual(source, self.sources["main_source"])
        with self.assertRaisesRegex(ValueError, "native replay"):
            self.validate(main_source=source)

    def test_rejects_missing_safehouse_capture_variants(self) -> None:
        for capture in (
            "safehouse-callback-controller-medium",
            "safehouse-callback-archive-medium",
        ):
            with self.subTest(capture=capture):
                source = self.sources["main_source"].replace(
                    capture, "removed-safehouse-capture", 1
                )
                self.assertNotEqual(source, self.sources["main_source"])
                with self.assertRaisesRegex(ValueError, "native replay"):
                    self.validate(main_source=source)

    def test_rejects_unreachable_safehouse_archive_fixture(self) -> None:
        source = self.sources["main_source"].replace(
            "game_recruit_available(&safehouse_callback_archive, 9)",
            "false",
            1,
        )
        self.assertNotEqual(source, self.sources["main_source"])
        with self.assertRaisesRegex(ValueError, "native replay"):
            self.validate(main_source=source)

    def test_rejects_callback_wrapper_capacity_guard_removal(self) -> None:
        source = self.sources["render_source"].replace(
            "split + 1u >= minimum_take",
            "split >= 0u",
            1,
        )
        self.assertNotEqual(source, self.sources["render_source"])
        with self.assertRaisesRegex(ValueError, "renderer"):
            self.validate(render_source=source)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "locales/en-US.json"
        )
        with self.assertRaisesRegex(ValueError, "provenance"):
            self.validate(provenance=provenance)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS localization forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                LOCALIZATION.run_replay(
                    binary, Path(directory) / "capture"
                )


if __name__ == "__main__":
    unittest.main()
