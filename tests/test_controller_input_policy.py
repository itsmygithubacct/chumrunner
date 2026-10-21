"""Contracts for keyboard and controller navigation behavior."""

from __future__ import annotations

import copy
import importlib.util
import json
import os
import sys
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_PATH = ROOT / "packaging/controller-input-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_controller_input_policy",
    ROOT / "tools/check_controller_input_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
CONTROLLER_INPUT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CONTROLLER_INPUT)


class ControllerInputPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.input_header = (ROOT / "src/input.h").read_text(encoding="utf-8")
        cls.input_source = (ROOT / "src/input.c").read_text(encoding="utf-8")
        cls.game_header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.render_source = read_source(ROOT, "src/render.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.controls_source = (ROOT / "controls.cfg").read_text(
            encoding="utf-8"
        )
        cls.manual_document = (
            ROOT / "docs/controller-device-matrix.md"
        ).read_text(encoding="utf-8")
        cls.profile = json.loads(
            (ROOT / "packaging/full-parity-profile.json").read_text(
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
        cls.link_script = (
            ROOT / "tools/verify_shared_link.sh"
        ).read_text(encoding="utf-8")
        cls.gitmodules = (ROOT / ".gitmodules").read_text(encoding="utf-8")
        game_kit = Path(
            os.environ.get(
                "KILIX_GAME_KIT_DIR",
                str(ROOT / "third_party/kilix-game-kit"),
            )
        )
        shared = (
            game_kit
            / "third_party/kitty-terminal-session/third_party/kitty-input"
        )
        cls.shared_input_header = (
            shared / "include/kitty_input.h"
        ).read_text(encoding="utf-8")
        cls.shared_posix_source = (
            shared / "src/kitty_input_posix.c"
        ).read_text(encoding="utf-8")
        cls.revisions = CONTROLLER_INPUT.checked_out_revisions(ROOT)

    def validate(
        self,
        policy: object | None = None,
        *,
        input_source: str | None = None,
        main_source: str | None = None,
        render_source: str | None = None,
        controls_source: str | None = None,
        manual_document: str | None = None,
        profile: object | None = None,
        provenance: object | None = None,
        package_source: str | None = None,
        link_script: str | None = None,
        revisions: dict[str, str] | None = None,
    ) -> dict[str, int]:
        return CONTROLLER_INPUT.validate(
            self.policy if policy is None else policy,
            input_header=self.input_header,
            input_source=(
                self.input_source if input_source is None else input_source
            ),
            game_header=self.game_header,
            game_source=self.game_source,
            main_source=(
                self.main_source if main_source is None else main_source
            ),
            render_source=(
                self.render_source if render_source is None else render_source
            ),
            makefile=self.makefile,
            readme=self.readme,
            controls_source=(
                self.controls_source
                if controls_source is None
                else controls_source
            ),
            manual_document=(
                self.manual_document
                if manual_document is None
                else manual_document
            ),
            profile=self.profile if profile is None else profile,
            provenance=(
                self.provenance if provenance is None else provenance
            ),
            package_source=(
                self.package_source
                if package_source is None
                else package_source
            ),
            link_script=(
                self.link_script if link_script is None else link_script
            ),
            gitmodules=self.gitmodules,
            revisions=self.revisions if revisions is None else revisions,
            shared_input_header=self.shared_input_header,
            shared_posix_source=self.shared_posix_source,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "actions": 43,
                "modes": 13,
                "devices": 2,
                "walks": 26,
                "prompts": 13,
                "hotplug": 1,
                "remaps": 2,
                "dead_zone": 2,
                "repeats": 1,
                "modal_gates": 2,
                "bindings": 59,
                "layouts": 4,
                "scenarios": 8,
            },
        )

    def test_rejects_semantic_action_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["actions"][4] = "accept"
        with self.assertRaisesRegex(
            ValueError, "semantic action contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_mode_coverage_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["modes"][12]["value"] = 13
        with self.assertRaisesRegex(
            ValueError, "mode coverage contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_control_default_drift(self) -> None:
        changed = self.controls_source.replace(
            "dead-zone=12000", "dead-zone=9000"
        )
        with self.assertRaisesRegex(
            ValueError, "controls.cfg default map differs"
        ):
            self.validate(controls_source=changed)

    def test_rejects_runtime_hotplug_poll_removal(self) -> None:
        changed = self.input_source.replace(
            "kittyin_gamepads_poll(&input->gamepads, now_ms);",
            "missing_gamepad_poll(&input->gamepads, now_ms);",
        )
        with self.assertRaisesRegex(
            ValueError, "semantic input runtime evidence is missing"
        ):
            self.validate(input_source=changed)

    def test_rejects_transactional_remap_removal(self) -> None:
        changed = self.input_source.replace(
            "input->actions = candidate;",
            "input->missing_actions = candidate;",
        )
        with self.assertRaisesRegex(
            ValueError, "semantic input runtime evidence is missing"
        ):
            self.validate(input_source=changed)

    def test_rejects_rendered_prompt_walk_removal(self) -> None:
        changed = self.main_source.replace(
            "input_walk_prompts_differ(&keyboard, &controller)",
            "missing_prompt_comparison(&keyboard, &controller)",
        )
        with self.assertRaisesRegex(
            ValueError, "controller input CLI evidence is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_a_missing_mode_prompt_branch(self) -> None:
        changed = self.render_source.replace(
            "controller_prompts(game)", "missing_controller_prompt(game)", 1
        )
        with self.assertRaisesRegex(
            ValueError, "prompt branches do not cover all 13 modes"
        ):
            self.validate(render_source=changed)

    def test_rejects_missing_safehouse_callback_prompts(self) -> None:
        changed = self.render_source.replace(
            "A/B/D-PAD CONTINUE // SERVICES REMAIN OPEN",
            "A/B CONTINUE",
        )
        with self.assertRaisesRegex(
            ValueError, "controller prompt rendering evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_callback_command_gate_removal(self) -> None:
        changed = self.input_source.replace(
            "game_safehouse_callback_pending_runner(game) >= 0",
            "false",
            1,
        )
        self.assertNotEqual(changed, self.input_source)
        with self.assertRaisesRegex(
            ValueError, "semantic input runtime evidence is missing"
        ):
            self.validate(input_source=changed)

    def test_rejects_checked_out_revision_drift(self) -> None:
        changed = copy.deepcopy(self.revisions)
        changed["input_revision"] = "0" * 40
        with self.assertRaisesRegex(
            ValueError, "checked-out shared input revisions differ"
        ):
            self.validate(revisions=changed)

    def test_rejects_manual_matrix_omission(self) -> None:
        changed = self.manual_document.replace(
            "Hot-plug disconnect", "Disconnect"
        )
        with self.assertRaisesRegex(
            ValueError, "manual device matrix evidence is missing"
        ):
            self.validate(manual_document=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        requirement = next(
            record
            for record in changed["requirements"]
            if record["id"] == "CR-PROD-004"
        )
        requirement["status"] = "PARTIAL"
        with self.assertRaisesRegex(
            ValueError, "CR-PROD-004 is not sealed DONE"
        ):
            self.validate(profile=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.provenance)
        changed["required_archive_paths"].remove("controls.cfg")
        with self.assertRaisesRegex(
            ValueError, "release provenance omits controller input artifacts"
        ):
            self.validate(provenance=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace('    "controls.cfg",\n', "")
        with self.assertRaisesRegex(
            ValueError, "release package omits controller input artifact"
        ):
            self.validate(package_source=changed)

    def test_rejects_shared_link_audit_omission(self) -> None:
        changed = self.link_script.replace(
            "check_one kittyin_gamepads_poll\n", ""
        )
        with self.assertRaisesRegex(
            ValueError, "shared-link audit evidence is missing"
        ):
            self.validate(link_script=changed)


if __name__ == "__main__":
    unittest.main()
