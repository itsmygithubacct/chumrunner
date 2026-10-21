"""Contracts for deterministic corrupted-save recovery qualification."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_save_corruption",
    ROOT / "tools/check_save_corruption_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
CORRUPTION = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CORRUPTION)


class SaveCorruptionPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (
                ROOT / "packaging/save-corruption-policy.json"
            ).read_text(encoding="utf-8")
        )
        self.sources = CORRUPTION.load_inputs(ROOT)

    def validate(
        self, policy: object | None = None, **changes: object
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return CORRUPTION.validate(
            self.policy if policy is None else policy, **sources
        )

    def test_current_policy_locks_full_mutation_space(self) -> None:
        report = self.validate()
        self.assertEqual(report["mutations"], 65536)
        self.assertEqual(report["accepted"], 21456)
        self.assertEqual(report["rejected"], 44080)
        self.assertEqual(report["bits"], 32896)
        self.assertEqual(report["truncations"], 4112)

    def test_rejects_payload_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["payload"]["mutations"] -= 1
        with self.assertRaisesRegex(ValueError, "payload contract"):
            self.validate(changed)

    def test_rejects_transactionality_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["transactionality"][
            "rejected_record_preserves_destination"
        ] = False
        with self.assertRaisesRegex(ValueError, "transactionality"):
            self.validate(changed)

    def test_rejects_missing_canonical_validation(self) -> None:
        source = self.sources["source"].replace(
            "!canonical_state(&destination, &checksum)",
            "!removed_canonical_state(&destination, &checksum)",
        )
        with self.assertRaisesRegex(ValueError, "implementation"):
            self.validate(source=source)

    def test_rejects_missing_archive_support(self) -> None:
        packager = self.sources["packager"].replace(
            '    "docs/save-corruption.md",\n', ""
        )
        with self.assertRaisesRegex(ValueError, "packager omits"):
            self.validate(packager=packager)

    def test_rejects_missing_provenance_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "packaging/save-corruption-policy.json"
        )
        with self.assertRaisesRegex(ValueError, "provenance omits"):
            self.validate(provenance=provenance)

    def test_rejects_forged_native_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary = root / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS save-corruption forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                CORRUPTION.run_replay(
                    self.policy, binary, root / "state"
                )

    def test_replay_stops_at_its_timeout(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary = root / "stalled"
            binary.write_text("#!/bin/sh\nexec sleep 30\n", encoding="utf-8")
            binary.chmod(0o755)
            with self.assertRaises(subprocess.TimeoutExpired):
                CORRUPTION.run_replay(
                    self.policy, binary, root / "state", timeout=0.5
                )

    def test_rejects_public_state_permissions(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            state = Path(directory) / "state"
            state.mkdir(mode=0o755)
            state.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "state root mode"):
                CORRUPTION.validate_state(self.policy, state)


if __name__ == "__main__":
    unittest.main()
