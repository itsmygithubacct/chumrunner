"""Contracts for deterministic, privacy-bounded local telemetry."""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_PATH = ROOT / "packaging/local-telemetry-policy.json"
SCHEMA_PATH = ROOT / "packaging/local-telemetry-schema.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_local_telemetry_policy",
    ROOT / "tools/check_local_telemetry_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
TELEMETRY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(TELEMETRY)


class LocalTelemetryPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.schema = json.loads(SCHEMA_PATH.read_text(encoding="utf-8"))
        cls.telemetry_header = (ROOT / "src/telemetry.h").read_text(
            encoding="utf-8"
        )
        cls.telemetry_source = (ROOT / "src/telemetry.c").read_text(
            encoding="utf-8"
        )
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.document = (ROOT / "docs/local-telemetry.md").read_text(
            encoding="utf-8"
        )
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
        cls.package_source = (ROOT / "tools/package_release.py").read_text(
            encoding="utf-8"
        )

    def validate(
        self,
        policy: object | None = None,
        *,
        schema: object | None = None,
        telemetry_source: str | None = None,
        main_source: str | None = None,
        makefile: str | None = None,
        readme: str | None = None,
        document: str | None = None,
        profile: object | None = None,
        provenance: object | None = None,
        package_source: str | None = None,
    ) -> dict[str, int]:
        return TELEMETRY.validate(
            self.policy if policy is None else policy,
            schema=self.schema if schema is None else schema,
            telemetry_header=self.telemetry_header,
            telemetry_source=(
                self.telemetry_source
                if telemetry_source is None
                else telemetry_source
            ),
            main_source=(
                self.main_source if main_source is None else main_source
            ),
            makefile=self.makefile if makefile is None else makefile,
            readme=self.readme if readme is None else readme,
            document=self.document if document is None else document,
            profile=self.profile if profile is None else profile,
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
                "sections": 6,
                "fields": 52,
                "seeded_runs": 26144,
                "privacy_rules": 5,
                "replays": 2,
                "archive_support": 3,
            },
        )

    def test_native_export_is_reproducible_and_schema_valid(self) -> None:
        data = TELEMETRY.verify_binary_replays(
            ROOT / "chumrunner", self.schema, self.policy
        )
        self.assertEqual(
            hashlib.sha256(data).hexdigest(),
            TELEMETRY.EXPECTED_REPORT_SHA256,
        )

    def test_native_export_rejects_an_unwritable_destination(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "missing" / "report.json"
            completed = subprocess.run(
                [
                    str(ROOT / "chumrunner"),
                    "--telemetry-report",
                    str(path),
                ],
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(completed.returncode, 0)
            self.assertFalse(path.exists())
            self.assertFalse(path.with_name(path.name + ".tmp").exists())

    def test_rejects_seed_profile_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["fixed_seed"]["run_first"] = 2
        with self.assertRaisesRegex(ValueError, "fixed-seed contract differs"):
            self.validate(policy=changed)

    def test_rejects_section_field_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["sections"]["combat"].remove("resource_checks")
        with self.assertRaisesRegex(ValueError, "section contract differs"):
            self.validate(policy=changed)

    def test_rejects_privacy_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["privacy"]["environment_data"] = True
        with self.assertRaisesRegex(ValueError, "privacy contract differs"):
            self.validate(policy=changed)

    def test_rejects_schema_that_allows_unknown_fields(self) -> None:
        changed = copy.deepcopy(self.schema)
        changed["properties"]["failure"]["additionalProperties"] = True
        with self.assertRaisesRegex(ValueError, "must reject unknown fields"):
            self.validate(schema=changed)

    def test_rejects_schema_build_version_drift(self) -> None:
        changed = copy.deepcopy(self.schema)
        changed["properties"]["build_version"]["const"] = "future"
        with self.assertRaisesRegex(ValueError, "schema constants differ"):
            self.validate(schema=changed)

    def test_rejects_environment_collection_in_runtime(self) -> None:
        changed = self.telemetry_source + "\n/* getenv( */\n"
        with self.assertRaisesRegex(
            ValueError, "uses prohibited source call"
        ):
            self.validate(telemetry_source=changed)

    def test_rejects_export_after_interactive_environment_setup(self) -> None:
        branch = (
            '    if (argc == 3 && strcmp(argv[1], "--telemetry-report") == 0)\n'
            "        return telemetry_report(argv[2]);\n"
        )
        changed = self.main_source.replace(branch, "", 1)
        graphics = "    graphics_ready = game_graphics_init();\n"
        changed = changed.replace(graphics, graphics + branch, 1)
        with self.assertRaisesRegex(
            ValueError, "telemetry export must run before"
        ):
            self.validate(main_source=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        requirement = next(
            item
            for item in changed["requirements"]
            if item["id"] == "CR-PROD-008"
        )
        requirement["status"] = "MISSING"
        requirement["evidence"] = []
        with self.assertRaisesRegex(ValueError, "not sealed DONE"):
            self.validate(profile=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.provenance)
        changed["required_archive_paths"].remove(
            "packaging/local-telemetry-schema.json"
        )
        with self.assertRaisesRegex(
            ValueError, "omits telemetry support files"
        ):
            self.validate(provenance=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "docs/local-telemetry.md",\n', "", 1
        )
        with self.assertRaisesRegex(
            ValueError, "telemetry release package evidence is missing"
        ):
            self.validate(package_source=changed)

    def test_report_rejects_unknown_fields(self) -> None:
        changed = copy.deepcopy(TELEMETRY.EXPECTED_REPORT)
        changed["economy"]["player_name"] = "nobody"
        data = TELEMETRY.canonical_report_bytes(changed)
        with self.assertRaisesRegex(ValueError, "unknown fields"):
            TELEMETRY.verify_report_bytes(data, self.schema, self.policy)

    def test_report_rejects_personal_value_shapes(self) -> None:
        changed = copy.deepcopy(TELEMETRY.EXPECTED_REPORT)
        changed["run_generation"]["fingerprint"] = "user@example.test"
        data = TELEMETRY.canonical_report_bytes(changed)
        with self.assertRaisesRegex(ValueError, "prohibited value shape"):
            TELEMETRY.verify_report_bytes(data, self.schema, self.policy)

    def test_report_rejects_noncanonical_json(self) -> None:
        data = (
            json.dumps(TELEMETRY.EXPECTED_REPORT, separators=(",", ":"))
            + "\n"
        ).encode("utf-8")
        with self.assertRaisesRegex(ValueError, "not canonical JSON"):
            TELEMETRY.verify_report_bytes(data, self.schema, self.policy)

    def test_report_rejects_checksum_policy_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["acceptance"]["expected_sha256"] = "0" * 64
        data = TELEMETRY.canonical_report_bytes(TELEMETRY.EXPECTED_REPORT)
        with self.assertRaisesRegex(ValueError, "checksum differs"):
            TELEMETRY.verify_report_bytes(data, self.schema, changed)


if __name__ == "__main__":
    unittest.main()
