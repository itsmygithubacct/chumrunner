"""Contracts for the deterministic 24-hour mixed-mode soak."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_mixed_mode_soak",
    ROOT / "tools/check_mixed_mode_soak_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
SOAK = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SOAK)


class MixedModeSoakPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (
                ROOT / "packaging/mixed-mode-soak-policy.json"
            ).read_text(encoding="utf-8")
        )
        self.sources = SOAK.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return SOAK.validate(
            self.policy if policy is None else policy, **sources
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        report = self.validate()
        self.assertEqual(report["updates"], 2592000)
        self.assertEqual(report["seconds"], 86400)
        self.assertEqual(report["samples"], 86400)
        self.assertEqual(report["modes"], 13)
        self.assertEqual(report["transitions"], 96)
        self.assertEqual(report["roundtrips"], 96)
        self.assertEqual(report["durable"], 24)

    def test_rejects_duration_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["duration"]["updates"] -= 1
        with self.assertRaisesRegex(ValueError, "duration contract"):
            self.validate(changed)

    def test_rejects_missing_per_second_validation(self) -> None:
        source = self.sources["game_source"].replace(
            "report->updates % GAME_MIXED_SOAK_UPDATE_HZ",
            "report->updates % UINT32_C(31)",
            1,
        )
        with self.assertRaisesRegex(ValueError, "simulation"):
            self.validate(game_source=source)

    def test_rejects_unscoped_escape_pressure(self) -> None:
        source = self.sources["game_source"].replace(
            "if (facility_active(game))\n        game->escape_pressure++;",
            "game->escape_pressure++;",
            1,
        )
        with self.assertRaisesRegex(ValueError, "simulation"):
            self.validate(game_source=source)

    def test_rejects_missing_archive_support(self) -> None:
        packager = self.sources["packager"].replace(
            '    "docs/mixed-mode-soak.md",\n', ""
        )
        with self.assertRaisesRegex(ValueError, "packager omits"):
            self.validate(packager=packager)

    def test_rejects_forged_replay_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary = root / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS mixed-mode-soak forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                SOAK.run_replay(
                    self.policy,
                    binary,
                    root / "state",
                    marker="forged",
                )

    def test_rejects_public_state_permissions(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            state = Path(directory) / "state"
            state.mkdir(mode=0o755)
            state.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "state root mode"):
                SOAK.validate_state(self.policy, state)


if __name__ == "__main__":
    unittest.main()
