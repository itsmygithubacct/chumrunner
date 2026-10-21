"""Contracts for deterministic held physical world movement."""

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
POLICY_PATH = ROOT / "packaging/physical-movement-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_physical_movement_policy",
    ROOT / "tools/check_physical_movement_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
MOVEMENT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MOVEMENT)


class PhysicalMovementPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.render_source = read_source(ROOT, "src/render.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.document = (ROOT / "docs/physical-movement.md").read_text(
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
        **changes: object,
    ) -> dict[str, int]:
        arguments: dict[str, object] = {
            "header": self.header,
            "game_source": self.game_source,
            "main_source": self.main_source,
            "render_source": self.render_source,
            "makefile": self.makefile,
            "readme": self.readme,
            "document": self.document,
            "save_policy": self.save_policy,
            "provenance": self.provenance,
            "package_source": self.package_source,
        }
        arguments.update(changes)
        return MOVEMENT.validate(
            self.policy if policy is None else policy, **arguments
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "update_hz": 30,
                "cardinal_speed": 512,
                "diagonal_speed": 362,
                "rule_checks": 13,
                "replay_checks": 22,
                "archive_support": 2,
            },
        )

    def test_native_process_replays_are_identical(self) -> None:
        MOVEMENT.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_speed_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["clock"]["cardinal_speed"] = 511
        with self.assertRaisesRegex(ValueError, "clock contract differs"):
            self.validate(changed)

    def test_rejects_collision_footprint_removal(self) -> None:
        changed = self.game_source.replace(
            "foot_y - CHUM_WORLD_FOOTPRINT_HEIGHT",
            "foot_y",
        )
        with self.assertRaisesRegex(
            ValueError, "feet-based collision box evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_held_release_removal(self) -> None:
        changed = self.game_source.replace(
            "game->movement_held &= ~bit;",
            "game->movement_held |= bit;",
        )
        with self.assertRaisesRegex(
            ValueError, "held movement intent evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_render_position_disconnect(self) -> None:
        changed = self.render_source.replace(
            "game_player_world_position_x(game)",
            "game->player_x",
        )
        with self.assertRaisesRegex(
            ValueError, "subcell rendering evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_save_boundary_omission(self) -> None:
        changed = copy.deepcopy(self.save_policy)
        changed["transient_state"] = [
            entry
            for entry in changed["transient_state"]
            if entry["field"] != "movement_held"
        ]
        with self.assertRaisesRegex(
            ValueError, "save boundary policy omits movement state"
        ):
            self.validate(save_policy=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "packaging/physical-movement-policy.json",\n', "", 1
        )
        with self.assertRaisesRegex(
            ValueError, "release package evidence is missing"
        ):
            self.validate(package_source=changed)

    def test_rejects_public_documentation_omission(self) -> None:
        changed = self.readme.replace(
            "`./chumrunner --physical-movement-test`",
            "`./chumrunner --movement-test`",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "public documentation evidence is missing"
        ):
            self.validate(readme=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "fake-movement"
            binary.write_text(
                "#!/bin/sh\nprintf '%s\\n' 'PASS physical-movement forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                MOVEMENT.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
