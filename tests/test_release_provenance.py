"""Release provenance and forbidden-artifact contracts."""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
from pathlib import Path, PurePosixPath
import tarfile
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "packaging/release-provenance.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_release_provenance",
    ROOT / "tools/check_release_provenance.py",
)
assert SPEC is not None and SPEC.loader is not None
PROVENANCE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PROVENANCE)


class ReleaseProvenanceTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = PROVENANCE.validate_policy(
            json.loads(SOURCE.read_text(encoding="utf-8"))
        )

    def test_current_source_has_complete_provenance(self) -> None:
        report = PROVENANCE.check_source(ROOT, self.policy)
        self.assertGreater(report["files"], 100)
        self.assertEqual(report["licenses"], 14)
        self.assertEqual(report["records"], 3)

    def test_rejects_forbidden_documentation_phrase(self) -> None:
        with self.assertRaisesRegex(ValueError, "public documentation phrase"):
            PROVENANCE.scan_blob(
                PurePosixPath("README.md"),
                b"Instructions for reverse-engineering a binary.\n",
                self.policy["forbidden"],
            )

    def test_rejects_forbidden_extension_and_signature(self) -> None:
        with self.assertRaisesRegex(ValueError, "file extension"):
            PROVENANCE.scan_blob(
                PurePosixPath("assets/unknown.sfc"),
                b"fixture",
                self.policy["forbidden"],
            )
        data = bytearray(260)
        data[256:260] = b"SEGA"
        with self.assertRaisesRegex(ValueError, "cartridge image"):
            PROVENANCE.scan_blob(
                PurePosixPath("assets/unknown.dat"),
                bytes(data),
                self.policy["forbidden"],
            )

    def test_rejects_forbidden_hash(self) -> None:
        policy = copy.deepcopy(self.policy["forbidden"])
        payload = b"known forbidden fixture"
        policy["sha256"] = [hashlib.sha256(payload).hexdigest()]
        with self.assertRaisesRegex(ValueError, "file hash"):
            PROVENANCE.scan_blob(
                PurePosixPath("assets/unknown.dat"),
                payload,
                policy,
            )

    def test_archive_requires_exact_license_inventory(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            archive_path = Path(directory) / "fixture.tar.gz"
            with tarfile.open(archive_path, mode="w:gz") as archive:
                fixture = Path(directory) / "fixture"
                fixture.write_bytes(b"fixture")
                archive.add(fixture, arcname="chumrunner-test/README.md")
            with self.assertRaisesRegex(
                ValueError, "required provenance files"
            ):
                PROVENANCE.check_archive(
                    archive_path,
                    SOURCE,
                    self.policy,
                )


if __name__ == "__main__":
    unittest.main()
