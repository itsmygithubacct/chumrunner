"""Contracts for clean-machine startup and platform release packaging."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_release_readiness",
    ROOT / "tools/check_release_readiness.py",
)
assert SPEC is not None and SPEC.loader is not None
READINESS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(READINESS)


class ReleaseReadinessTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (
                ROOT / "packaging/release-readiness-policy.json"
            ).read_text(encoding="utf-8")
        )
        self.sources = READINESS.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return READINESS.validate(
            self.policy if policy is None else policy, **sources
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        report = self.validate()
        self.assertEqual(report["commands"], 6)
        self.assertEqual(report["updates"], 36000)
        self.assertEqual(report["checks"], 0x3F)
        self.assertEqual(report["state_files"], 2)
        self.assertEqual(report["log_bytes"], 16384)

    def test_rejects_declared_platform_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["platform"]["architecture"] = "aarch64"
        with self.assertRaisesRegex(ValueError, "platform contract"):
            self.validate(changed)

    def test_rejects_unstripped_platform_contract(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["platform"]["require_stripped"] = False
        with self.assertRaisesRegex(ValueError, "platform contract"):
            self.validate(changed)

    def test_rejects_writable_install_contract(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["runtime"]["read_only_install"] = False
        with self.assertRaisesRegex(ValueError, "read_only_install"):
            self.validate(changed)

    def test_rejects_runtime_log_privacy_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["runtime"]["runtime_log"]["forbidden_fields"].pop()
        with self.assertRaisesRegex(ValueError, "runtime log contract"):
            self.validate(changed)

    def test_rejects_clean_install_command_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["runtime"]["clean_install_commands"][2][
            "arguments"
        ] = ["--selftest"]
        with self.assertRaisesRegex(ValueError, "command 2 differs"):
            self.validate(changed)

    def test_rejects_missing_runtime_log_integration(self) -> None:
        source = self.sources["main_source"].replace(
            "CHUM_RUNTIME_EVENT_TERMINAL",
            "REMOVED_RUNTIME_EVENT_TERMINAL",
        )
        with self.assertRaisesRegex(ValueError, "interactive runtime"):
            self.validate(main_source=source)

    def test_rejects_missing_atomic_state_contract(self) -> None:
        source = self.sources["state_source"].replace(
            "fsync(temporary_fd)", "removed_sync(temporary_fd)"
        )
        with self.assertRaisesRegex(ValueError, "atomic state dependency"):
            self.validate(state_source=source)

    def test_rejects_missing_packager_support(self) -> None:
        source = self.sources["packager_source"].replace(
            '    "docs/release-readiness.md",\n', ""
        )
        with self.assertRaisesRegex(ValueError, "release packager"):
            self.validate(packager_source=source)

    def test_rejects_missing_packager_binary_audit(self) -> None:
        source = self.sources["packager_source"].replace(
            "def audit_public_binary(", "def removed_binary_audit("
        )
        with self.assertRaisesRegex(ValueError, "release packager"):
            self.validate(packager_source=source)

    def test_rejects_missing_provenance_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "packaging/release-readiness-policy.json"
        )
        with self.assertRaisesRegex(ValueError, "provenance omits"):
            self.validate(provenance=provenance)

    def test_rejects_incomplete_public_checklist(self) -> None:
        documentation = self.sources["documentation"].replace(
            "36,000", "thirty-six thousand"
        )
        with self.assertRaisesRegex(ValueError, "release checklist"):
            self.validate(documentation=documentation)

    def test_native_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary = root / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS release-readiness forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                READINESS.run_native(
                    self.policy, binary, root / "state"
                )

    def test_runtime_state_rejects_unstructured_log(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            app = root / "chumrunner"
            app.mkdir(mode=0o700)
            save = app / "release-recovery.save"
            save.write_bytes(b"save")
            save.chmod(0o600)
            log = app / "runtime.log"
            log.write_text("free-form log\n", encoding="ascii")
            log.chmod(0o600)
            with self.assertRaisesRegex(ValueError, "log grammar"):
                READINESS.validate_runtime_state(self.policy, root)


if __name__ == "__main__":
    unittest.main()
