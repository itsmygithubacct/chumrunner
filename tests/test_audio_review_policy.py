"""Contracts for technical waveform review and the audition playlist."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/audio-review-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_audio_review",
    ROOT / "tools/check_audio_review.py",
)
assert SPEC is not None and SPEC.loader is not None
AUDIO_REVIEW = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AUDIO_REVIEW)


class AudioReviewPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy_source = json.loads(
            POLICY_PATH.read_text(encoding="utf-8")
        )
        cls.policy = AUDIO_REVIEW.validate_policy(cls.policy_source)
        cls.profile_source = (ROOT / "src/profile.c").read_text(
            encoding="utf-8"
        )
        cls.selected = AUDIO_REVIEW.runtime_paths(cls.profile_source, 40)
        cls.blobs = AUDIO_REVIEW.source_blobs(ROOT, cls.policy)
        cls.report, cls.playlist = AUDIO_REVIEW.inspect_inventory(
            cls.blobs, cls.policy, cls.selected
        )

    def test_current_review_covers_complete_bank(self) -> None:
        self.assertEqual(
            {
                key: self.report[key]
                for key in (
                    "wavs",
                    "runtime",
                    "library",
                    "loops",
                    "recording",
                    "procedural",
                    "inputs",
                    "max_dc_ppm",
                    "max_loop_step_ppm",
                    "report_sha256",
                )
            },
            {
                "wavs": 85,
                "runtime": 40,
                "library": 45,
                "loops": 21,
                "recording": 10,
                "procedural": 75,
                "inputs": 29,
                "max_dc_ppm": 3343,
                "max_loop_step_ppm": 106916,
                "report_sha256": (
                    "d9abfc969f49f375f0a551acc17823be"
                    "d74ca345ac83963d150ef0f9c180588b"
                ),
            },
        )

    def test_playlist_contains_every_entry_once(self) -> None:
        paths = [
            line[3:]
            for line in self.playlist.splitlines()
            if line.startswith("../assets/audio/")
        ]
        self.assertEqual(len(paths), 85)
        self.assertEqual(len(set(paths)), 85)
        self.assertEqual(self.playlist.count("[RUNTIME]"), 40)
        self.assertEqual(self.playlist.count("[LIBRARY]"), 45)
        self.assertEqual(self.playlist.count("[RECORDING]"), 10)
        self.assertEqual(self.playlist.count("[PROCEDURAL]"), 75)

    def test_rejects_acceptance_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy_source)
        changed["inventory"]["wav_files"] = 84
        with self.assertRaisesRegex(
            ValueError, "acceptance counts differ"
        ):
            AUDIO_REVIEW.validate_policy(changed)

    def test_rejects_threshold_drift(self) -> None:
        changed = copy.deepcopy(self.policy_source)
        changed["thresholds"]["maximum_clipped_samples"] = 1
        with self.assertRaisesRegex(ValueError, "thresholds differ"):
            AUDIO_REVIEW.validate_policy(changed)

    def test_rejects_runtime_selection_drift(self) -> None:
        changed = self.profile_source.replace(
            '"assets/audio/core/noir/interface/terminal_confirm.wav",',
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "runtime selection differs"
        ):
            AUDIO_REVIEW.runtime_paths(changed, 40)

    def test_rejects_stale_playlist(self) -> None:
        changed = dict(self.blobs)
        changed[self.policy["audition"]["playlist"]] = (
            b"#EXTM3U\n# stale\n"
        )
        with self.assertRaisesRegex(ValueError, "playlist is stale"):
            AUDIO_REVIEW.inspect_inventory(
                changed, self.policy, self.selected
            )

    def test_rejects_manifest_level_drift(self) -> None:
        changed = dict(self.blobs)
        manifest_path = self.policy["inventory"]["manifests"][0]
        manifest = json.loads(changed[manifest_path].decode("utf-8"))
        manifest["artifacts"][0]["rms_dbfs"] += 1.0
        changed[manifest_path] = (
            json.dumps(manifest, indent=2).encode("utf-8") + b"\n"
        )
        with self.assertRaisesRegex(
            ValueError, "manifest level metric differs"
        ):
            AUDIO_REVIEW.inspect_inventory(
                changed, self.policy, self.selected
            )

    def test_rejects_changed_wave_bytes(self) -> None:
        changed = dict(self.blobs)
        path = next(
            item for item in changed
            if item.endswith(".wav")
        )
        payload = bytearray(changed[path])
        payload[-1] ^= 1
        changed[path] = bytes(payload)
        with self.assertRaisesRegex(ValueError, "checksum differs"):
            AUDIO_REVIEW.inspect_inventory(
                changed, self.policy, self.selected
            )


if __name__ == "__main__":
    unittest.main()
