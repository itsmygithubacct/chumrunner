from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_NAME = "packaging/store-capture-0.66.0.json"
POLICY_PATH = ROOT / POLICY_NAME
CHECKER_PATH = ROOT / "tools/check_store_capture_policy.py"
BINARY = ROOT / "chumrunner"
SPEC = importlib.util.spec_from_file_location(
    "check_store_capture_policy", CHECKER_PATH
)
assert SPEC and SPEC.loader
STORE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(STORE)


class StoreCapturePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))

    def changed(self) -> dict[str, object]:
        return copy.deepcopy(self.policy)

    def validate(self, policy: dict[str, object]) -> dict[str, object]:
        return STORE.validate_policy(policy, ROOT, POLICY_NAME)

    def test_current_policy_is_valid_and_wired(self) -> None:
        checked = self.validate(self.policy)
        STORE.validate_wiring(ROOT, checked, POLICY_NAME)
        self.assertEqual(len(checked["screenshots"]), 6)
        self.assertEqual(len(checked["trailer"]["clips"]), 7)
        self.assertEqual(len(checked["trailer"]["stills"]), 1)

    def test_rejects_a_missing_screenshot(self) -> None:
        changed = self.changed()
        changed["screenshots"].pop()
        with self.assertRaisesRegex(ValueError, "needs 6 screenshots"):
            self.validate(changed)

    def test_rejects_a_frame_its_fixture_does_not_write(self) -> None:
        changed = self.changed()
        changed["screenshots"][0]["command"] = "--matrix-ui-test"
        with self.assertRaisesRegex(
            ValueError, "is not an output of --matrix-ui-test"
        ):
            self.validate(changed)

    def test_rejects_two_screenshots_of_one_frame(self) -> None:
        changed = self.changed()
        shots = changed["screenshots"]
        shots[1]["native_sha256"] = shots[0]["native_sha256"]
        with self.assertRaisesRegex(ValueError, "lock the same native frame"):
            self.validate(changed)

    def test_rejects_a_changed_clip_script(self) -> None:
        changed = self.changed()
        changed["trailer"]["clips"][0]["script_crc32"] = "0" * 8
        with self.assertRaisesRegex(ValueError, "script checksum differs"):
            self.validate(changed)

    def test_rejects_a_clip_that_skips_ticks(self) -> None:
        changed = self.changed()
        changed["trailer"]["clips"][0]["frames"] -= 1
        with self.assertRaisesRegex(
            ValueError, "does not capture every tick it spans"
        ):
            self.validate(changed)

    def test_rejects_an_interpolated_delivery(self) -> None:
        changed = self.changed()
        changed["delivery"]["filter"] = "lanczos"
        with self.assertRaisesRegex(ValueError, "scaled 2x with point"):
            self.validate(changed)

    def test_rejects_a_manifest_named_for_another_release(self) -> None:
        changed = self.changed()
        changed["release"] = "0.65.0"
        with self.assertRaisesRegex(ValueError, "not named for its release"):
            self.validate(changed)

    def test_rejects_a_trailer_without_gameplay(self) -> None:
        changed = self.changed()
        changed["trailer"]["clips"] = []
        with self.assertRaisesRegex(ValueError, "records no gameplay clip"):
            self.validate(changed)

    def test_rejects_support_left_out_of_the_release(self) -> None:
        checked = self.validate(self.policy)
        script = checked["trailer"]["clips"][-1]["script"]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name in (
                "Makefile",
                "tools/package_release.py",
                "packaging/release-provenance.json",
            ):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_bytes((ROOT / name).read_bytes())
            STORE.validate_wiring(root, checked, POLICY_NAME)
            package = root / "tools/package_release.py"
            package.write_text(
                package.read_text(encoding="utf-8").replace(
                    f'"{script}",\n', ""
                ),
                encoding="utf-8",
            )
            with self.assertRaisesRegex(
                ValueError, "release package omits store capture support"
            ):
                STORE.validate_wiring(root, checked, POLICY_NAME)

    def test_binary_rejects_media_the_build_no_longer_renders(self) -> None:
        # One screenshot and the shortest clip keep the render small.
        changed = self.changed()
        shot = changed["screenshots"][4]
        clip = min(
            changed["trailer"]["clips"], key=lambda entry: entry["frames"]
        )
        changed["screenshots"] = [shot]
        changed["trailer"]["clips"] = [clip]
        changed["trailer"]["stills"] = []
        self.assertEqual(STORE.verify(changed, ROOT, BINARY),
                         {"frames": 1, "clips": 1})
        moved = copy.deepcopy(changed)
        moved["screenshots"][0]["native_sha256"] = "0" * 64
        moved["trailer"]["clips"] = []
        with self.assertRaisesRegex(
            ValueError, f"{shot['file']} no longer matches the build"
        ):
            STORE.verify(moved, ROOT, BINARY)
        moved = copy.deepcopy(changed)
        moved["screenshots"] = []
        moved["trailer"]["clips"][0]["digest"] = "0" * 8
        with self.assertRaisesRegex(
            ValueError, "no longer matches the build: digest"
        ):
            STORE.verify(moved, ROOT, BINARY)


if __name__ == "__main__":
    unittest.main()
