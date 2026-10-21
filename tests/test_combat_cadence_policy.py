"""Contracts for deterministic live physical-combat cadence."""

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
POLICY_PATH = ROOT / "packaging/combat-cadence-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_combat_cadence_policy",
    ROOT / "tools/check_combat_cadence_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
CADENCE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CADENCE)


class CombatCadencePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.render_source = read_source(ROOT, "src/render.c")
        cls.input_source = (ROOT / "src/input.c").read_text(
            encoding="utf-8"
        )
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.document = (ROOT / "docs/combat-cadence.md").read_text(
            encoding="utf-8"
        )
        cls.save_policy = json.loads(
            (ROOT / "packaging/save-boundary-policy.json").read_text(
                encoding="utf-8"
            )
        )
        cls.provenance = json.loads(
            (ROOT / "packaging/release-provenance.json").read_text(
                encoding="utf-8"
            )
        )
        cls.package_source = (
            ROOT / "tools/package_release.py"
        ).read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        *,
        header: str | None = None,
        game_source: str | None = None,
        main_source: str | None = None,
        render_source: str | None = None,
        input_source: str | None = None,
        makefile: str | None = None,
        readme: str | None = None,
        document: str | None = None,
        save_policy: object | None = None,
        provenance: object | None = None,
        package_source: str | None = None,
    ) -> dict[str, int]:
        return CADENCE.validate(
            self.policy if policy is None else policy,
            header=self.header if header is None else header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            main_source=(
                self.main_source if main_source is None else main_source
            ),
            render_source=(
                self.render_source
                if render_source is None
                else render_source
            ),
            input_source=(
                self.input_source if input_source is None else input_source
            ),
            makefile=self.makefile if makefile is None else makefile,
            readme=self.readme if readme is None else readme,
            document=self.document if document is None else document,
            save_policy=(
                self.save_policy if save_policy is None else save_policy
            ),
            provenance=(
                self.provenance if provenance is None else provenance
            ),
            package_source=(
                self.package_source
                if package_source is None
                else package_source
            ),
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "update_hz": 30,
                "phase_ticks": 24,
                "phase_milliseconds": 800,
                "rule_checks": 21,
                "replay_checks": 26,
                "archive_support": 2,
            },
        )

    def test_native_process_replays_are_identical(self) -> None:
        CADENCE.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_clock_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["clock"]["phase_ticks"] = 30
        with self.assertRaisesRegex(ValueError, "clock contract differs"):
            self.validate(changed)

    def test_rejects_removed_idle_pressure(self) -> None:
        changed = self.game_source.replace(
            "!game->combat_paused && enemies_alive(game)",
            "!game->combat_paused && false",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "live combat update evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_removed_tactical_pause(self) -> None:
        changed = self.game_source.replace(
            "game->combat_paused = !game->combat_paused;",
            "game->combat_paused = 0;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "tactical pause evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_removed_ap_bridge(self) -> None:
        changed = self.game_source.replace(
            "game->action_points = 0;",
            "game->action_points = CHUM_MAX_ACTION_POINTS;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "action-point cadence bridge evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_removed_matrix_host_bridge(self) -> None:
        changed = self.game_source.replace(
            "host_event = matrix_host_pressure(game);",
            "host_event = GAME_EVENT_NONE;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "Matrix AP-cycle physical bridge evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_fixed_slot_matrix_target(self) -> None:
        changed = self.game_source.replace(
            "game->matrix_operator : CHUM_ROLE_DECKER",
            "CHUM_ROLE_DECKER : CHUM_ROLE_DECKER",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "shared hostile and companion phase evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_transferred_matrix_host_cover(self) -> None:
        changed = self.game_source.replace(
            "game->movement_held = 0;\n    game->cover = 0;",
            "game->movement_held = 0;\n    game->cover = game->cover;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "combat-linked Matrix host phase evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_lost_final_ap_objective(self) -> None:
        changed = self.game_source.replace(
            "if (physical_cinematic) {",
            "if (false) {",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "physical-victory Matrix objective commit evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_unsynchronized_host_trace_stage(self) -> None:
        changed = self.game_source.replace(
            "    matrix_update_trace_stage(game);\n    phase_mode = game->mode;",
            "    phase_mode = game->mode;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "combat-linked Matrix host phase evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_stale_trace_completion_predicate(self) -> None:
        changed = self.game_source.replace(
            "bool traced = game->matrix_trace_stage == CHUM_TRACE_LOCKED ||\n"
            "                  game->trace >= 75 ||\n"
            "                  game->matrix_trace_consequence != 0;",
            "bool traced = game->matrix_trace_stage == CHUM_TRACE_LOCKED;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "physical-victory Matrix objective commit evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_discarded_dumpshock_event(self) -> None:
        changed = self.game_source.replace(
            "if (cycle_event != GAME_EVENT_NONE)\n            return cycle_event;",
            "if (cycle_event != GAME_EVENT_NONE)\n            return GAME_EVENT_MATRIX;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "Matrix movement dumpshock propagation evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_available_matrix_operator(self) -> None:
        changed = self.game_source.replace(
            "if (index == unavailable_crew || !member_conscious(member))",
            "if (index == game->active_crew || !member_conscious(member))",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "Matrix operator companion exclusion evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_jacked_in_operator_overwatch(self) -> None:
        changed = self.game_source.replace(
            "if (index == unavailable_crew ||\n"
            "            !member_conscious(member) || member->overwatch <= 0)",
            "if (false ||\n"
            "            !member_conscious(member) || member->overwatch <= 0)",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "Matrix operator overwatch exclusion evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_preserved_overwatch_on_matrix_entry(self) -> None:
        changed = self.game_source.replace(
            "operator->overwatch = 0;",
            "operator->overwatch = operator->overwatch;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "combat-linked Matrix entry evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_ordinary_overwatch_suppression(self) -> None:
        changed = self.game_source.replace(
            "unavailable_crew : -1;",
            "unavailable_crew : unavailable_crew;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError,
            "shared hostile and companion phase evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_removed_matrix_host_dumpshock(self) -> None:
        changed = self.game_source.replace(
            "game_matrix_disconnect(game, true);",
            "game_matrix_disconnect(game, false);",
        )
        with self.assertRaisesRegex(
            ValueError,
            "Matrix host dumpshock boundary evidence is missing",
        ):
            self.validate(game_source=changed)

    def test_rejects_hidden_matrix_host_status(self) -> None:
        changed = self.render_source.replace(
            '"HOST EXPOSED %.8s %d/%d TRACE %d%%"',
            '"TRACE %d%%"',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "presentation evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_runtime_clock_drift(self) -> None:
        changed = self.main_source.replace(
            "(int64_t)CHUM_FIXED_UPDATE_HZ",
            "INT64_C(60)",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "30 Hz interactive runtime evidence is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_nonsemantic_pause_display(self) -> None:
        changed = self.render_source.replace(
            'game->combat_paused ? "PAUSE" : "LIVE"',
            'game->combat_paused ? "HOLD" : "RUN"',
        )
        with self.assertRaisesRegex(
            ValueError, "presentation evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_save_boundary_omission(self) -> None:
        changed = copy.deepcopy(self.save_policy)
        changed["transient_state"] = [
            entry
            for entry in changed["transient_state"]
            if entry["field"] != "combat_paused"
        ]
        with self.assertRaisesRegex(
            ValueError, "omits combat cadence transients"
        ):
            self.validate(save_policy=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "packaging/combat-cadence-policy.json",\n', "", 1
        )
        with self.assertRaisesRegex(
            ValueError, "release package evidence is missing"
        ):
            self.validate(package_source=changed)

    def test_rejects_public_documentation_omission(self) -> None:
        changed = self.readme.replace(
            "`./chumrunner --combat-cadence-test`",
            "`./chumrunner --cadence-test`",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "public documentation evidence is missing"
        ):
            self.validate(readme=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "fake-combat-cadence"
            binary.write_text(
                "#!/bin/sh\nprintf '%s\\n' 'PASS combat-cadence forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                CADENCE.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
