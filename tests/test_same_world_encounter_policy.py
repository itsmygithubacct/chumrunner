"""Contracts for authored-world encounters and physical retreat."""

from __future__ import annotations

import copy
import importlib.util
import json
import sys
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_PATH = ROOT / "packaging/same-world-encounter-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_same_world_encounter_policy",
    ROOT / "tools/check_same_world_encounter_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
ENCOUNTER_POLICY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ENCOUNTER_POLICY)


class SameWorldEncounterPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.sources = {
            "header": (ROOT / "src/game.h").read_text(encoding="utf-8"),
            "game_source": read_source(ROOT, "src/game.c"),
            "main_source": read_source(ROOT, "src/main.c"),
            "render_source": read_source(ROOT, "src/render.c"),
            "makefile": (ROOT / "Makefile").read_text(encoding="utf-8"),
            "readme": (ROOT / "README.md").read_text(encoding="utf-8"),
            "document": (
                ROOT / "docs/same-world-encounters.md"
            ).read_text(encoding="utf-8"),
            "save_policy": json.loads(
                (ROOT / "packaging/save-boundary-policy.json").read_text(
                    encoding="utf-8"
                )
            ),
            "provenance": json.loads(
                (ROOT / "packaging/release-provenance.json").read_text(
                    encoding="utf-8"
                )
            ),
            "package_source": (
                ROOT / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
        }

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return ENCOUNTER_POLICY.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_locks_runtime_and_release_evidence(self) -> None:
        self.assertEqual(
            self.validate(),
            {"rules": 18, "replay": 27, "support": 2},
        )

    def test_rejects_unknown_policy_fields(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["future"] = True
        with self.assertRaisesRegex(ValueError, "keys differ"):
            self.validate(changed)

    def test_rejects_a_disabled_same_world_rule(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["rules"]["retreat_requires_authored_exit"] = False
        with self.assertRaisesRegex(ValueError, "rule contract differs"):
            self.validate(changed)

    def test_rejects_missing_physical_retreat_evidence(self) -> None:
        changed = self.sources["game_source"].replace(
            "Retreat is physical: move to a visible district or interior exit.",
            "Leave the encounter.",
            1,
        )
        self.assertNotEqual(changed, self.sources["game_source"])
        with self.assertRaisesRegex(ValueError, "physical retreat"):
            self.validate(game_source=changed)

    def test_rejects_missing_landmark_render_evidence(self) -> None:
        changed = self.sources["render_source"].replace(
            "collect_null_market_depth_items(",
            "missing_null_market_depth_items(",
        )
        self.assertNotEqual(changed, self.sources["render_source"])
        with self.assertRaisesRegex(
            ValueError, "same-world encounter rendering"
        ):
            self.validate(render_source=changed)

    def test_rejects_a_forged_script_replay(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            script = Path(directory) / "chumrunner"
            script.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS same-world-encounter forged'\n",
                encoding="utf-8",
            )
            script.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "native ELF"):
                ENCOUNTER_POLICY.run_replay(script, "forged")


if __name__ == "__main__":
    unittest.main()
