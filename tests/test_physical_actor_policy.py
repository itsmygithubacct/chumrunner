"""Contracts for native directional physical actor presentation."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/physical-actor-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_physical_actor_policy",
    ROOT / "tools/check_physical_actor_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
ACTORS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ACTORS)


class PhysicalActorPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.inputs = ACTORS.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        arguments = dict(self.inputs)
        arguments.update(changes)
        return ACTORS.validate(
            self.policy if policy is None else policy, **arguments
        )

    def test_current_policy_covers_complete_native_actor_contract(
        self,
    ) -> None:
        self.assertEqual(
            self.validate(),
            {
                "runner_cells": 396,
                "hostile_cells": 432,
                "directions": 4,
                "states": 9,
                "renders": 13,
                "support": 3,
            },
        )

    def test_native_render_process_replays_are_identical(self) -> None:
        ACTORS.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_direction_or_state_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["cell"]["directions"][1] = "west"
        with self.assertRaisesRegex(
            ValueError, "direction/state contract differs"
        ):
            self.validate(changed)

    def test_rejects_atlas_digest_drift(self) -> None:
        changed = dict(self.inputs["atlas_bytes"])
        path = "assets/graphics/atlases/actors-native.png"
        changed[path] += b"drift"
        with self.assertRaisesRegex(ValueError, "native atlas digest differs"):
            self.validate(atlas_bytes=changed)

    def test_rejects_manifest_role_coverage_drift(self) -> None:
        changed = copy.deepcopy(self.inputs["manifest"])
        hostile = next(
            item
            for item in changed["atlases"]
            if item["id"] == "hostiles-native"
        )
        hostile["row_labels"][-1] = "generic"
        with self.assertRaisesRegex(
            ValueError, "hostiles-native contract differs"
        ):
            self.validate(manifest=changed)

    def test_rejects_runtime_hostile_row_regression(self) -> None:
        changed = self.inputs["render_source"].replace(
            "int visual_row = archetype ? (int)archetype->ai : 0;",
            "int visual_row = archetype ? archetype->visual_row : 0;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "tactical actor mapping evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_removed_authoritative_reaction_state(self) -> None:
        changed = self.inputs["render_source"].replace(
            "if (hurt) return PHYSICAL_ACTOR_HIT;",
            "if (hurt) return PHYSICAL_ACTOR_IDLE;",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "runner state mapping evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_capture_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["captures"][0]["crc32"] = "00000000"
        with self.assertRaisesRegex(ValueError, "capture contract differs"):
            self.validate(changed)

    def test_rejects_generator_identity_coverage_drift(self) -> None:
        changed = self.inputs["generator_source"].replace(
            '"mara-velle",',
            '"generic-principal",',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "generator evidence is missing"
        ):
            self.validate(generator_source=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.inputs["package_source"].replace(
            '    "packaging/physical-actor-policy.json",\n',
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "release package omits physical actor support"
        ):
            self.validate(package_source=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix=".physical-actor-fake-", dir=ROOT
        ) as directory:
            binary = Path(directory) / "fake-actors"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS physical-actors forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "capture inventory differs"
            ):
                ACTORS.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
