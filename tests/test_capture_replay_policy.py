from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
import zlib


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/capture-replay-policy.json"
CHECKER_PATH = ROOT / "tools/check_capture_replay_policy.py"
BINARY = ROOT / "chumrunner"
SPEC = importlib.util.spec_from_file_location(
    "check_capture_replay_policy", CHECKER_PATH
)
assert SPEC and SPEC.loader
CAPTURE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CAPTURE)


class CaptureReplayPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.manifest, cls.output = CAPTURE.run_capture(
            BINARY, ROOT / cls.policy["script"], "tests"
        )

    def changed(self) -> dict[str, object]:
        return copy.deepcopy(self.policy)

    def test_current_policy_matches_the_native_replay(self) -> None:
        measured = CAPTURE.validate(self.policy, ROOT, BINARY)
        self.assertEqual(measured["frames"], 30)
        self.assertEqual(
            set(measured["modes"]), {"new-game", "cinematic", "world"}
        )

    def test_rejects_a_changed_script(self) -> None:
        changed = self.changed()
        changed["script_crc32"] = "00000000"
        with self.assertRaisesRegex(
            ValueError, "script checksum differs"
        ):
            CAPTURE.validate_policy(changed, ROOT)

    def test_rejects_a_frame_count_that_ignores_the_interval(self) -> None:
        changed = self.changed()
        changed["frames"] = 31
        with self.assertRaisesRegex(ValueError, "frame count is not ticks"):
            CAPTURE.validate_policy(changed, ROOT)

    def test_rejects_a_script_that_does_not_drive_play(self) -> None:
        changed = self.changed()
        changed["distinct_frames"] = 2
        with self.assertRaisesRegex(ValueError, "most captures repeat"):
            CAPTURE.validate_policy(changed, ROOT)

    def test_rejects_a_dropped_required_mode(self) -> None:
        changed = self.changed()
        changed["modes"] = {"world": 30}
        with self.assertRaisesRegex(ValueError, "required mode: new-game"):
            CAPTURE.validate_policy(changed, ROOT)

    def test_rejects_a_flattered_digest(self) -> None:
        changed = self.changed()
        changed["digest"] = "0" * 8
        measured = CAPTURE.parse_manifest(self.manifest)
        with self.assertRaisesRegex(ValueError, "digest disagrees"):
            CAPTURE.compare(changed, measured)

    def test_rejects_a_manifest_frame_edited_after_capture(self) -> None:
        lines = self.manifest.split("\n")
        tick, checksum, name, mode = lines[4].split(" ")
        lines[4] = " ".join((tick, "0" * 8, name, mode))
        with self.assertRaisesRegex(
            ValueError, "digest does not cover its frames"
        ):
            CAPTURE.parse_manifest("\n".join(lines))

    def test_rejects_a_skipped_capture_tick(self) -> None:
        lines = self.manifest.split("\n")
        del lines[5]
        with self.assertRaisesRegex(ValueError, "frame tick differs"):
            CAPTURE.parse_manifest("\n".join(lines))

    def test_late_start_matches_the_full_capture(self) -> None:
        full = CAPTURE.parse_manifest(self.manifest)
        every = full["every"]
        first = every * (full["frames"] - 4)
        script = (ROOT / self.policy["script"]).read_text(encoding="utf-8")
        with tempfile.TemporaryDirectory() as directory:
            late = Path(directory) / "late.replay"
            late.write_text(f"from {first}\n{script}", encoding="utf-8")
            manifest, _ = CAPTURE.run_capture(BINARY, late, "tests")
        measured = CAPTURE.parse_manifest(manifest)
        self.assertEqual(measured["from"], first)
        self.assertEqual(measured["ticks_list"], full["ticks_list"][-5:])
        self.assertEqual(measured["checksums"], full["checksums"][-5:])

    def test_frame_checksum_covers_opaque_rgba(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            frame = Path(directory) / "capture-000060.ppm"
            frame.write_bytes(b"P6\n2 1\n255\n" + bytes(range(1, 7)))
            rgba = bytes((1, 2, 3, 255, 4, 5, 6, 255))
            self.assertEqual(
                CAPTURE.ppm_frame(frame), (2, 1, f"{zlib.crc32(rgba):08x}")
            )
            frame.write_bytes(b"P6\n2 1\n255\n" + bytes(range(1, 4)))
            with self.assertRaisesRegex(ValueError, "pixel data is truncated"):
                CAPTURE.ppm_frame(frame)

    def test_rejects_support_left_out_of_the_release(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name in (
                "Makefile",
                "tools/package_release.py",
                "packaging/release-provenance.json",
            ):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_bytes((ROOT / name).read_bytes())
            CAPTURE.validate_wiring(root)
            package = root / "tools/package_release.py"
            package.write_text(
                package.read_text(encoding="utf-8").replace(
                    '"packaging/capture/traversal.replay",\n', ""
                ),
                encoding="utf-8",
            )
            with self.assertRaisesRegex(
                ValueError, "release package omits capture replay support"
            ):
                CAPTURE.validate_wiring(root)

    def test_output_summarises_the_manifest(self) -> None:
        self.assertEqual(
            self.output,
            CAPTURE.expected_output(CAPTURE.parse_manifest(self.manifest)),
        )

    def test_binary_rejects_malformed_scripts(self) -> None:
        cases = {
            "unrecognized line": "ticks 60\nevery 30\nspeed 2\n",
            "unknown key action": "ticks 60\nevery 30\n10 hold enter\n",
            "event ticks decrease": (
                "ticks 60\nevery 30\n20 tap enter\n10 tap enter\n"
            ),
            "ticks and every are required": "every 30\n",
            "event falls after the last tick": (
                "ticks 60\nevery 30\n60 tap enter\n"
            ),
            "first capture falls after the last tick": (
                "ticks 60\nevery 30\nfrom 61\n"
            ),
            "too many captures": "ticks 5000\nevery 1\nfrom 1\n",
        }
        with tempfile.TemporaryDirectory() as directory:
            for reason, text in cases.items():
                with self.subTest(reason=reason):
                    script = Path(directory) / "case.replay"
                    script.write_text(text, encoding="utf-8")
                    completed = subprocess.run(
                        [str(BINARY), "--capture-replay", str(script),
                         str(Path(directory) / "out")],
                        cwd=ROOT,
                        check=False,
                        capture_output=True,
                        text=True,
                        timeout=60,
                    )
                    self.assertNotEqual(completed.returncode, 0)
                    self.assertIn(reason, completed.stderr)


if __name__ == "__main__":
    unittest.main()
