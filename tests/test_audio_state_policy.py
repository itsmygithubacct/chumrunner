"""Contracts for persistent audio buses, transitions, and event traces."""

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
POLICY_PATH = ROOT / "packaging/audio-state-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_audio_state_policy",
    ROOT / "tools/check_audio_state_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
AUDIO_STATE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AUDIO_STATE)


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


class AudioStatePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.config_source = (ROOT / "audio.cfg").read_text(encoding="utf-8")
        cls.audio_header = (ROOT / "src/audio.h").read_text(encoding="utf-8")
        cls.audio_source = (ROOT / "src/audio.c").read_text(encoding="utf-8")
        cls.game_header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.profile_source = (ROOT / "src/profile.c").read_text(
            encoding="utf-8"
        )
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.checklist = (
            ROOT / "docs/audio-state-checklist.md"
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
        cls.manifests = {
            asset["manifest"]: json.loads(
                (ROOT / asset["manifest"]).read_text(encoding="utf-8")
            )
            for asset in AUDIO_STATE.EXPECTED_ASSETS
        }
        cls.asset_hashes = {
            asset["path"]: sha256_file(ROOT / asset["path"])
            for asset in AUDIO_STATE.EXPECTED_ASSETS
        }

    def validate(
        self,
        policy: object | None = None,
        *,
        config_source: str | None = None,
        audio_source: str | None = None,
        main_source: str | None = None,
        checklist: str | None = None,
        profile: object | None = None,
        provenance: object | None = None,
        package_source: str | None = None,
        manifests: dict[str, object] | None = None,
        asset_hashes: dict[str, str] | None = None,
    ) -> dict[str, int]:
        return AUDIO_STATE.validate(
            self.policy if policy is None else policy,
            config_source=(
                self.config_source
                if config_source is None
                else config_source
            ),
            audio_header=self.audio_header,
            audio_source=(
                self.audio_source if audio_source is None else audio_source
            ),
            game_header=self.game_header,
            profile_source=self.profile_source,
            main_source=(
                self.main_source if main_source is None else main_source
            ),
            makefile=self.makefile,
            readme=self.readme,
            checklist=(
                self.checklist if checklist is None else checklist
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
            manifests=(
                self.manifests if manifests is None else manifests
            ),
            asset_hashes=(
                self.asset_hashes
                if asset_hashes is None
                else asset_hashes
            ),
        )

    def run_config_check(self, source: str) -> subprocess.CompletedProcess[str]:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "audio.cfg"
            path.write_text(source, encoding="utf-8")
            return subprocess.run(
                [str(ROOT / "chumrunner"), "--audio-check", str(path)],
                check=False,
                capture_output=True,
                text=True,
            )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "settings": 6,
                "buses": 5,
                "contexts": 5,
                "scenes": 9,
                "districts": 8,
                "entries": 9,
                "exits": 8,
                "transitions": 10,
                "district_transitions": 9,
                "ambience": 8,
                "alarms": 2,
                "ducks": 1,
                "fades": 4,
                "assets": 17,
                "manual_scenarios": 11,
            },
        )

    def test_adaptive_assets_are_byte_reproducible(self) -> None:
        completed = subprocess.run(
            [
                "python3",
                str(ROOT / "tools/generate_adaptive_audio.py"),
                "--output",
                str(ROOT / "assets/audio/adaptive"),
                "--check",
            ],
            check=False,
            capture_output=True,
            text=True,
        )
        self.assertEqual(completed.returncode, 0, completed.stdout)

    def test_rejects_bus_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["buses"][3]["default"] = 50
        with self.assertRaisesRegex(ValueError, "audio bus contract differs"):
            self.validate(policy=changed)

    def test_rejects_transition_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["state"]["alarm"]["music_duck"] = 0.5
        with self.assertRaisesRegex(ValueError, "audio state contract differs"):
            self.validate(policy=changed)

    def test_rejects_asset_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["assets"][0]["sha256"] = "0" * 64
        with self.assertRaisesRegex(
            ValueError, "audio state asset contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_manifest_drift(self) -> None:
        changed = copy.deepcopy(self.manifests)
        path = AUDIO_STATE.EXPECTED_ASSETS[0]["manifest"]
        changed[path]["artifacts"][0]["loop"] = False
        with self.assertRaisesRegex(
            ValueError, "audio state manifest artifact differs"
        ):
            self.validate(manifests=changed)

    def test_rejects_asset_checksum_drift(self) -> None:
        changed = dict(self.asset_hashes)
        changed[AUDIO_STATE.EXPECTED_ASSETS[0]["path"]] = "0" * 64
        with self.assertRaisesRegex(
            ValueError, "audio state asset checksum differs"
        ):
            self.validate(asset_hashes=changed)

    def test_rejects_default_config_drift(self) -> None:
        changed = self.config_source.replace(
            "music-volume=70", "music-volume=71"
        )
        with self.assertRaisesRegex(ValueError, "audio.cfg defaults differ"):
            self.validate(config_source=changed)

    def test_native_parser_accepts_only_complete_schema(self) -> None:
        self.assertEqual(self.run_config_check(self.config_source).returncode, 0)
        missing = self.config_source.replace("ui-volume=90\n", "")
        self.assertNotEqual(self.run_config_check(missing).returncode, 0)

    def test_native_parser_rejects_duplicate_and_unknown_keys(self) -> None:
        duplicate = self.config_source + "music-volume=25\n"
        unknown = self.config_source + "voice-volume=80\n"
        self.assertNotEqual(self.run_config_check(duplicate).returncode, 0)
        self.assertNotEqual(self.run_config_check(unknown).returncode, 0)

    def test_native_parser_rejects_invalid_values(self) -> None:
        overflow = self.config_source.replace(
            "master-volume=100", "master-volume=101"
        )
        invalid_mute = self.config_source.replace(
            "mute=false", "mute=sometimes"
        )
        self.assertNotEqual(self.run_config_check(overflow).returncode, 0)
        self.assertNotEqual(self.run_config_check(invalid_mute).returncode, 0)

    def test_rejects_transactional_config_removal(self) -> None:
        changed = self.audio_source.replace(
            "*settings = candidate;", "*settings = *settings;"
        )
        with self.assertRaisesRegex(
            ValueError, "audio-state runtime evidence is missing"
        ):
            self.validate(audio_source=changed)

    def test_rejects_bus_fade_runtime_removal(self) -> None:
        changed = self.audio_source.replace(
            "kilix_game_audio_fade_bus(",
            "missing_audio_bus_fade(",
        )
        with self.assertRaisesRegex(
            ValueError, "audio-state runtime evidence is missing"
        ):
            self.validate(audio_source=changed)

    def test_rejects_interactive_sync_removal(self) -> None:
        changed = self.main_source.replace(
            "game_audio_sync(&session->audio, &menu_probe)",
            "missing_audio_sync(&session->audio, &menu_probe)",
        )
        with self.assertRaisesRegex(
            ValueError, "audio-state CLI acceptance evidence is missing"
        ):
            self.validate(main_source=changed)

    def test_rejects_manual_checklist_omission(self) -> None:
        changed = self.checklist.replace(
            "Physical listening remains release-blocking",
            "Listening remains useful",
        )
        with self.assertRaisesRegex(
            ValueError, "manual audio-state checklist evidence is missing"
        ):
            self.validate(checklist=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        requirement = next(
            record
            for record in changed["requirements"]
            if record["id"] == "CR-PROD-006"
        )
        requirement["status"] = "PARTIAL"
        with self.assertRaisesRegex(
            ValueError, "CR-PROD-006 is not sealed DONE"
        ):
            self.validate(profile=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.provenance)
        changed["required_archive_paths"].remove("audio.cfg")
        with self.assertRaisesRegex(
            ValueError, "release provenance omits audio-state artifacts"
        ):
            self.validate(provenance=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace('    "audio.cfg",\n', "")
        with self.assertRaisesRegex(
            ValueError, "release package omits audio-state artifact"
        ):
            self.validate(package_source=changed)


if __name__ == "__main__":
    unittest.main()
