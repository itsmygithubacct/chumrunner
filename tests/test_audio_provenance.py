"""Contracts for exact audio recipes, Foley sources, and release inventory."""

from __future__ import annotations

import copy
import importlib.util
import io
import json
from pathlib import Path, PurePosixPath
import subprocess
import tarfile
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/audio-provenance-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_audio_provenance",
    ROOT / "tools/check_audio_provenance.py",
)
assert SPEC is not None and SPEC.loader is not None
AUDIO = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AUDIO)


class AudioProvenanceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy_source = json.loads(
            POLICY_PATH.read_text(encoding="utf-8")
        )
        cls.policy = AUDIO.validate_policy(cls.policy_source)
        cls.inventory = AUDIO.check_source(ROOT, cls.policy)
        cls.manifests = {
            recipe["id"]: json.loads(
                (ROOT / recipe["manifest"]).read_text(encoding="utf-8")
            )
            for recipe in cls.policy["recipes"]
        }
        cls.transformations = json.loads(
            (
                ROOT / cls.policy["licensed_sources"]["transformations"]
            ).read_text(encoding="utf-8")
        )
        cls.ledger = json.loads(
            (
                ROOT / cls.policy["licensed_sources"]["ledger"]
            ).read_text(encoding="utf-8")
        )
        cls.source_lock = json.loads(
            (
                ROOT / cls.policy["licensed_sources"]["source_lock"]
            ).read_text(encoding="utf-8")
        )

    def test_release_gate_uses_the_audited_generator(self):
        workflow = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        revision = self.policy_source["generator_checkout"]["revision"]
        self.assertRegex(
            workflow,
            rf"repository: itsmygithubacct/python-sound-generator\s+ref: {revision}\s",
        )

    def write_audio_archive(
        self, path: Path, *, extra: tuple[str, bytes] | None = None
    ) -> None:
        support = {
            *self.inventory.manifests,
            self.policy["licensed_sources"]["ledger"],
            self.policy["licensed_sources"]["source_lock"],
            self.policy["licensed_sources"]["transformations"],
            self.policy["release"]["document"],
            POLICY_PATH.relative_to(ROOT).as_posix(),
            "assets/audio/README.md",
            "tools/generate_adaptive_audio.py",
        }
        entries = {
            relative: (ROOT / relative).read_bytes()
            for relative in {*self.inventory.assets, *support}
        }
        if extra is not None:
            entries[extra[0]] = extra[1]
        with tarfile.open(path, mode="w:gz") as archive:
            for relative, payload in sorted(entries.items()):
                info = tarfile.TarInfo(
                    (PurePosixPath("chumrunner-test") / relative).as_posix()
                )
                info.size = len(payload)
                info.mode = 0o644
                archive.addfile(info, io.BytesIO(payload))

    def test_current_policy_accounts_for_every_shipped_wav(self) -> None:
        self.assertEqual(len(self.inventory.assets), 85)
        self.assertEqual(self.inventory.recipe_only, 75)
        self.assertEqual(self.inventory.with_foley, 10)
        self.assertEqual(self.inventory.used_sources, 29)
        self.assertEqual(self.inventory.provider_groups, 6)
        self.assertEqual(self.inventory.source_collections, 8)
        self.assertEqual(len(self.inventory.manifests), 6)

    def test_rejects_recipe_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy_source)
        changed["recipes"][0]["generator_version"] = "0.3.0"
        with self.assertRaisesRegex(ValueError, "generator identity differs"):
            AUDIO.validate_policy(changed)

    def test_rejects_generator_revision_drift(self) -> None:
        changed = copy.deepcopy(self.policy_source)
        changed["generator_checkout"]["revision"] = "0" * 40
        with self.assertRaisesRegex(
            ValueError, "generator checkout contract differs"
        ):
            AUDIO.validate_policy(changed)

    def test_generator_revision_requires_exact_tracked_checkout(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            subprocess.run(
                ("git", "init", "-q", "-b", "main", str(root)),
                check=True,
            )
            (root / "source.txt").write_text("locked\n", encoding="utf-8")
            subprocess.run(
                ("git", "-C", str(root), "add", "source.txt"),
                check=True,
            )
            subprocess.run(
                (
                    "git",
                    "-C",
                    str(root),
                    "-c",
                    "user.name=itsmygithubacct",
                    "-c",
                    "user.email=itsmygithubacct@users.noreply.github.com",
                    "commit",
                    "-q",
                    "-m",
                    "test fixture",
                ),
                check=True,
            )
            revision = subprocess.run(
                ("git", "-C", str(root), "rev-parse", "HEAD"),
                check=True,
                capture_output=True,
                text=True,
            ).stdout.strip()
            self.assertEqual(
                AUDIO.validate_generator_revision(root, revision),
                revision,
            )
            (root / "source.txt").write_text("changed\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "tracked checkout differs"):
                AUDIO.validate_generator_revision(root, revision)

    def test_rejects_recipe_invocation_drift(self) -> None:
        changed = copy.deepcopy(self.policy_source)
        changed["recipes"][0]["invocation"][6] = "0.5"
        with self.assertRaisesRegex(ValueError, "audio recipe differs"):
            AUDIO.validate_policy(changed)

    def test_rejects_manifest_artifact_count_drift(self) -> None:
        recipe = self.policy["recipes"][0]
        changed = copy.deepcopy(self.manifests["core-noir"])
        changed["artifacts"].pop()
        with self.assertRaisesRegex(ValueError, "artifact count differs"):
            AUDIO.inspect_manifest(changed, recipe)

    def test_rejects_manifest_recipe_metadata_drift(self) -> None:
        recipe = self.policy["recipes"][0]
        changed = copy.deepcopy(self.manifests["core-noir"])
        changed["seed_scheme"] = "unstable"
        with self.assertRaisesRegex(ValueError, "recipe metadata differs"):
            AUDIO.inspect_manifest(changed, recipe)

    def test_rejects_duplicate_manifest_path(self) -> None:
        recipe = self.policy["recipes"][0]
        changed = copy.deepcopy(self.manifests["core-noir"])
        changed["artifacts"][1]["file"] = changed["artifacts"][0]["file"]
        with self.assertRaisesRegex(ValueError, "duplicate audio artifact"):
            AUDIO.inspect_manifest(changed, recipe)

    def test_rejects_unknown_manifest_foley_source(self) -> None:
        changed_sources = copy.deepcopy(self.inventory.artifact_sources)
        changed_sources[
            "assets/audio/core/noir/interface/terminal_key.wav"
        ] = ["unknown_provider/sources/unknown.wav"]
        with self.assertRaisesRegex(ValueError, "source chain differs"):
            AUDIO.validate_source_chain(
                ROOT,
                self.policy,
                self.inventory.assets,
                changed_sources,
            )

    def test_rejects_foley_transformation_drift(self) -> None:
        changed = copy.deepcopy(self.transformations)
        changed["sources"][0]["transformation"]["operations"].remove(
            "strip-metadata"
        )
        with self.assertRaisesRegex(ValueError, "transformation differs"):
            AUDIO.inspect_transformations(changed)

    def test_rejects_foley_original_hash_drift(self) -> None:
        changed = copy.deepcopy(self.transformations)
        changed["sources"][1]["original"]["sha256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "transformation differs"):
            AUDIO.inspect_transformations(changed)

    def test_rejects_source_license_drift(self) -> None:
        changed = copy.deepcopy(self.ledger)
        changed["collections"][0]["license"] = "unknown"
        with self.assertRaisesRegex(ValueError, "collection 0 is incomplete"):
            AUDIO.ledger_source_paths(changed)

    def test_rejects_source_inventory_duplicates(self) -> None:
        changed = copy.deepcopy(self.ledger)
        changed["inventory"][1] = changed["inventory"][0]
        with self.assertRaisesRegex(ValueError, "ledger inventory differs"):
            AUDIO.ledger_source_paths(changed)

    def test_rejects_recording_source_lock_duplicates(self) -> None:
        changed = copy.deepcopy(self.source_lock)
        changed["collections"][1]["files"][0]["logical_path"] = (
            changed["collections"][0]["files"][0]["logical_path"]
        )
        with self.assertRaisesRegex(ValueError, "identity differs"):
            AUDIO.inspect_source_lock(
                changed,
                self.policy["licensed_sources"]["allowed_licenses"],
            )

    def test_rejects_recording_source_lock_license_drift(self) -> None:
        changed = copy.deepcopy(self.source_lock)
        changed["collections"][0]["license"] = "unknown"
        with self.assertRaisesRegex(ValueError, "collection 0 differs"):
            AUDIO.inspect_source_lock(
                changed,
                self.policy["licensed_sources"]["allowed_licenses"],
            )

    def test_rejects_recording_source_lock_policy_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy_source)
        changed["licensed_sources"]["source_lock_sha256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "source contract differs"):
            AUDIO.validate_policy(changed)

    def test_rejects_untracked_source_audio(self) -> None:
        expected = set(self.inventory.assets)
        with self.assertRaisesRegex(ValueError, "source audio inventory mismatch"):
            AUDIO.compare_audio_inventory(
                expected,
                expected | {"assets/audio/untracked.ogg"},
                "source",
            )

    def test_rejects_missing_source_audio(self) -> None:
        expected = set(self.inventory.assets)
        missing = set(expected)
        missing.remove(next(iter(missing)))
        with self.assertRaisesRegex(ValueError, "source audio inventory mismatch"):
            AUDIO.compare_audio_inventory(expected, missing, "source")

    def test_rejects_invalid_wav_header(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "invalid.wav"
            path.write_bytes(b"not a wave")
            with self.assertRaisesRegex(ValueError, "not readable PCM WAV"):
                AUDIO.validate_wav(path, "invalid.wav")

    def test_archive_accepts_exact_audio_inventory(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "audio.tar.gz"
            self.write_audio_archive(path)
            report = AUDIO.check_archive(
                path,
                ROOT,
                POLICY_PATH,
                self.policy,
                self.inventory,
            )
            self.assertEqual(report["audio"], 85)
            self.assertEqual(report["support"], 13)

    def test_archive_rejects_untracked_audio(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "audio-extra.tar.gz"
            self.write_audio_archive(
                path,
                extra=("assets/audio/untracked.mp3", b"untracked"),
            )
            with self.assertRaisesRegex(
                ValueError, "archive audio inventory mismatch"
            ):
                AUDIO.check_archive(
                    path,
                    ROOT,
                    POLICY_PATH,
                    self.policy,
                    self.inventory,
                )


if __name__ == "__main__":
    unittest.main()
