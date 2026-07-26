"""Safety and reproducibility contracts for the release packager."""

from __future__ import annotations

import importlib.util
from pathlib import Path
import shutil
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_package_release", ROOT / "tools/package_release.py"
)
assert SPEC is not None and SPEC.loader is not None
PACKAGE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PACKAGE)


class PackageReleaseTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.base = Path(self.temporary.name)
        self.root = self.base / "source"
        self.root.mkdir()
        for name in PACKAGE.STATIC_FILES:
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("fixture\n", encoding="utf-8")
        for source, _ in PACKAGE.LICENSE_FILES:
            path = self.root / source
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("fixture license\n", encoding="utf-8")
        audio = self.root / "assets/audio/core/noir"
        for index in range(10):
            (audio / f"cue-{index}.wav").write_bytes(bytes([index]))
        atlases = self.root / "assets/graphics/atlases"
        atlases.mkdir(parents=True)
        for name in (
            "backdrops", "characters", "enemies", "environment", "interface",
            "items-effects", "portraits",
        ):
            (atlases / f"{name}.png").write_bytes(b"fixture png\n")
        backdrops = self.root / "assets/graphics/bitmaps/backdrops"
        backdrops.mkdir(parents=True)
        for name in ("null-market", "azure-transit", "kestrel-lab", "hostile-matrix"):
            (backdrops / f"{name}.png").write_bytes(b"fixture png\n")
            (backdrops / f"{name}.ppm").write_bytes(b"fixture ppm\n")
        cinematics = self.root / "assets/graphics/cinematics"
        cinematics.mkdir(parents=True)
        (cinematics / "index.json").write_text("fixture index\n", encoding="utf-8")
        (cinematics / "00-the-missed-call.png").write_bytes(b"fixture cinema png\n")
        self.binary = self.root / "chumrunner"
        self.binary.write_bytes(b"fixture executable\n")

    def tearDown(self) -> None:
        self.temporary.cleanup()

    def test_archive_is_reproducible_and_auditable(self) -> None:
        files = PACKAGE.package_files(self.root.resolve(), self.binary.resolve())
        first = self.base / "chumrunner-test.tar.gz"
        second_dir = self.base / "comparison"
        second_dir.mkdir()
        second = second_dir / first.name
        prefix = PACKAGE.archive_prefix(first)
        PACKAGE.create_archive(first, files, prefix)
        PACKAGE.create_archive(second, files, prefix)
        self.assertEqual(first.read_bytes(), second.read_bytes())
        expected = {
            (prefix / relative).as_posix()
            for _, relative, _ in files
        }
        self.assertIn(
            (
                prefix
                / "assets/graphics/cinematics/00-the-missed-call.png"
            ).as_posix(),
            expected,
        )
        self.assertIn(
            (prefix / "assets/graphics/cinematics/index.json").as_posix(),
            expected,
        )
        PACKAGE.audit_archive(first, expected, prefix)

    def test_archive_prefix_follows_output_version(self) -> None:
        output = self.base / "chumrunner-0.18.0.tar.gz"
        self.assertEqual(
            PACKAGE.archive_prefix(output).as_posix(),
            "chumrunner-0.18.0",
        )

    def test_rejects_input_through_external_parent_symlink(self) -> None:
        outside = self.base / "outside"
        outside.mkdir()
        (outside / "campaign.json").write_text("external\n", encoding="utf-8")
        shutil.rmtree(self.root / "content")
        (self.root / "content").symlink_to(outside, target_is_directory=True)
        with self.assertRaisesRegex(ValueError, "escapes the source root"):
            PACKAGE.package_files(self.root.resolve(), self.binary.resolve())

    def test_rejects_private_path_in_release_binary(self) -> None:
        self.binary.write_bytes(
            b"\x7fELF fixture\x00/"
            b"home/build-user/project/src/main.c\x00"
        )
        with self.assertRaisesRegex(ValueError, "private filesystem path"):
            PACKAGE.package_files(self.root.resolve(), self.binary.resolve())

    def test_rejects_debug_or_static_symbol_sections(self) -> None:
        for marker in (b".debug_info", b".symtab", b".strtab"):
            with self.subTest(marker=marker):
                self.binary.write_bytes(b"\x7fELF fixture\x00" + marker + b"\x00")
                with self.assertRaisesRegex(
                    ValueError, "debug or static-symbol sections"
                ):
                    PACKAGE.package_files(
                        self.root.resolve(), self.binary.resolve()
                    )

    def test_rejects_credential_marker_in_release_binary(self) -> None:
        self.binary.write_bytes(
            b"\x7fELF fixture\x00oauth" b"_token\x00"
        )
        with self.assertRaisesRegex(ValueError, "credential marker"):
            PACKAGE.package_files(self.root.resolve(), self.binary.resolve())


if __name__ == "__main__":
    unittest.main()
