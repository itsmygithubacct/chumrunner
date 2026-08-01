"""Contracts for deterministic physical-encounter awareness."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/encounter-awareness-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_encounter_awareness_policy",
    ROOT / "tools/check_encounter_awareness_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
AWARENESS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AWARENESS)


class EncounterAwarenessPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.sources = {
            "header": (ROOT / "src/game.h").read_text(encoding="utf-8"),
            "game_source": (ROOT / "src/game.c").read_text(
                encoding="utf-8"
            ),
            "main_source": (ROOT / "src/main.c").read_text(
                encoding="utf-8"
            ),
            "makefile": (ROOT / "Makefile").read_text(encoding="utf-8"),
            "document": (ROOT / "docs/encounter-awareness.md").read_text(
                encoding="utf-8"
            ),
            "combat_document": (ROOT / "docs/combat-cadence.md").read_text(
                encoding="utf-8"
            ),
            "runner_document": (ROOT / "docs/runner-ai.md").read_text(
                encoding="utf-8"
            ),
            "package_source": (ROOT / "tools/package_release.py").read_text(
                encoding="utf-8"
            ),
            "provenance": json.loads(
                (ROOT / "packaging/release-provenance.json").read_text(
                    encoding="utf-8"
                )
            ),
        }

    def validate(
        self, policy: object | None = None, **changes: str
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return AWARENESS.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_locks_all_mechanics_and_replay_evidence(
        self,
    ) -> None:
        self.assertEqual(
            self.validate(),
            {
                "tuning_constants": 8,
                "rules": 12,
                "replay_checks": 13,
                "rng_calls": 6,
                "archive_support": 2,
            },
        )

    def test_native_process_replays_are_identical(self) -> None:
        AWARENESS.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_ambush_multiplier_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["tuning"]["ambush_multiplier"]["numerator"] = 4
        with self.assertRaisesRegex(ValueError, "tuning differs"):
            self.validate(changed)

    def test_rejects_wake_divisor_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["tuning"]["wake_bubble"]["noise_divisor"] = 5
        with self.assertRaisesRegex(ValueError, "tuning differs"):
            self.validate(changed)

    def test_rejects_panic_divisor_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["tuning"]["panic_fire"]["morale_divisor"] = 5
        with self.assertRaisesRegex(ValueError, "tuning differs"):
            self.validate(changed)

    def test_rejects_killzone_threshold_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["tuning"]["killzone"]["defeat_threshold"] = 3
        with self.assertRaisesRegex(ValueError, "tuning differs"):
            self.validate(changed)

    def test_rejects_unaware_preview_omission(self) -> None:
        changed = self.sources["game_source"].replace(
            "if (target->alert == 0) {",
            "if (false) {",
            1,
        )
        self.assertNotEqual(changed, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "shot preview"):
            self.validate(game_source=changed)

    def test_rejects_burning_on_the_crew_damage_path(self) -> None:
        changed = self.sources["game_source"].replace(
            "damage_enemy(game, index, 6, true)",
            "damage_enemy_from_crew(game, index, 6, true)",
            1,
        )
        self.assertNotEqual(changed, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "burning damage"):
            self.validate(game_source=changed)

    def test_rejects_an_added_awareness_rng_draw(self) -> None:
        changed = self.sources["game_source"].replace(
            "int radius = maximum_int(1, noise / CHUM_WAKE_NOISE_DIVISOR);",
            "int radius = maximum_int(1, noise / CHUM_WAKE_NOISE_DIVISOR);\n"
            "    radius += (int)(next_random(game) % UINT32_C(1));",
            1,
        )
        self.assertNotEqual(changed, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "RNG call inventory"):
            self.validate(game_source=changed)

    def test_rejects_killzones_on_retreat(self) -> None:
        changed = self.sources["game_source"].replace(
            "static bool move_enemy_away(game_state *game, int enemy_index,",
            "static bool move_enemy_away(game_state *game, int enemy_index,",
            1,
        )
        marker = "static bool move_enemy_away(game_state *game, int enemy_index,"
        start = changed.find(marker)
        brace = changed.find("{", start)
        changed = (
            changed[: brace + 1]
            + "\n    (void)battle_cell_killzone(game, 0, 0);"
            + changed[brace + 1 :]
        )
        with self.assertRaisesRegex(ValueError, "retreat movement"):
            self.validate(game_source=changed)

    def test_rejects_replay_after_graphics_initialization(self) -> None:
        changed = self.sources["main_source"]
        branch = (
            "    if (argc == 2 &&\n"
            "        strcmp(argv[1], \"--encounter-awareness-test\") == 0)\n"
            "        return encounter_awareness_test();\n"
        )
        self.assertIn(branch, changed)
        changed = changed.replace(branch, "", 1) + "\n" + branch
        with self.assertRaisesRegex(ValueError, "before graphics"):
            self.validate(main_source=changed)

    def test_rejects_replay_digest_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["native_test"]["replay_digest"] = "00000000"
        with self.assertRaisesRegex(ValueError, "native-test contract"):
            self.validate(changed)

    def test_rejects_missing_encounter_documentation(self) -> None:
        changed = self.sources["document"].replace(
            "adds no random draws and no persistent fields",
            "remains stable",
            1,
        )
        with self.assertRaisesRegex(ValueError, "guide"):
            self.validate(document=changed)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/encounter-awareness.md"
        )
        with self.assertRaisesRegex(ValueError, "provenance omits"):
            self.validate(provenance=provenance)

    def test_rejects_missing_release_package_entry(self) -> None:
        changed = self.sources["package_source"].replace(
            '    "packaging/encounter-awareness-policy.json",\n',
            "",
            1,
        )
        self.assertNotEqual(changed, self.sources["package_source"])
        with self.assertRaisesRegex(ValueError, "release package"):
            self.validate(package_source=changed)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\nprintf '%s\\n' "
                "'PASS encounter-awareness forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                AWARENESS.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
