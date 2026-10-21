"""Contracts for exhaustive gameplay failure and recovery paths."""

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
MATRIX_PATH = ROOT / "packaging/failure-recovery-matrix.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_failure_recovery_matrix",
    ROOT / "tools/check_failure_recovery_matrix.py",
)
assert SPEC is not None and SPEC.loader is not None
FAILURE_MATRIX = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(FAILURE_MATRIX)


class FailureRecoveryMatrixTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.matrix = json.loads(MATRIX_PATH.read_text(encoding="utf-8"))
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
        return FAILURE_MATRIX.validate(
            self.matrix if matrix is None else matrix,
            header=self.header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            main_source=self.main_source,
            makefile=self.makefile,
        )

    def test_current_matrix_covers_every_failure_family(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "cases": 10,
                "combat_losses": 6,
                "run_failures": 3,
                "travel_exhaustion": 1,
                "zero_credit_routes": 7,
                "roundtrips": 16,
            },
        )

    def test_every_case_records_all_cost_dimensions(self) -> None:
        identifiers = {
            entry["id"] for entry in self.matrix["cases"]
        }
        self.assertEqual(len(identifiers), 10)
        for entry in self.matrix["cases"]:
            self.assertEqual(
                set(entry["expected_costs"]),
                FAILURE_MATRIX.COST_KEYS,
            )

    def test_rejects_a_missing_failure_case(self) -> None:
        changed = copy.deepcopy(self.matrix)
        changed["cases"].pop()
        with self.assertRaisesRegex(ValueError, "exactly 10"):
            self.validate(changed)

    def test_rejects_cost_drift(self) -> None:
        changed = copy.deepcopy(self.matrix)
        changed["cases"][0]["expected_costs"]["credits"] = -20
        with self.assertRaisesRegex(ValueError, "case contract differs"):
            self.validate(changed)

    def test_rejects_a_total_loss_path_without_recovery(self) -> None:
        changed = self.game_source.replace(
            "restore_crew_after_failure(game);\n"
            "        set_message(\n"
            "            game,\n"
            "            \"Spell drain drops the last runner.",
            "set_message(\n"
            "            game,\n"
            "            \"Spell drain drops the last runner.",
            1,
        )
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "total-loss recovery is missing"
        ):
            self.validate(game_source=changed)


if __name__ == "__main__":
    unittest.main()
