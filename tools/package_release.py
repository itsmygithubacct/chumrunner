#!/usr/bin/env python3
"""Create and audit the deterministic self-contained Chumrunner archive."""

from __future__ import annotations

import argparse
import gzip
import hashlib
import io
from pathlib import Path, PurePosixPath
import tarfile
import tempfile


STATIC_FILES = (
    "README.md",
    "LICENSE",
    "controls.cfg",
    "accessibility.cfg",
    "audio.cfg",
    "docs/controller-device-matrix.md",
    "docs/accessibility-checklist.md",
    "docs/audio-state-checklist.md",
    "docs/audio-provenance.md",
    "docs/audio-review.md",
    "docs/audio-review.m3u8",
    "docs/local-telemetry.md",
    "docs/campaign-route-replays.md",
    "docs/campaign-cadence.md",
    "docs/run-resolutions.md",
    "docs/runner-ai.md",
    "docs/character-sheet.md",
    "docs/special-feedback.md",
    "docs/matrix-ui.md",
    "docs/equipment-previews.md",
    "docs/conversation-ui.md",
    "docs/localization.md",
    "docs/release-readiness.md",
    "docs/mixed-mode-soak.md",
    "docs/save-corruption.md",
    "docs/content-breadth.md",
    "content/campaign.json",
    "locales/en-US.json",
    "packaging/kilix-content.json",
    "packaging/full-parity-profile.json",
    "packaging/compatibility-policy.json",
    "packaging/save-boundary-policy.json",
    "packaging/failure-recovery-matrix.json",
    "packaging/archetype-route-matrix.json",
    "packaging/advancement-policy.json",
    "packaging/world-topology-policy.json",
    "packaging/area-action-policy.json",
    "packaging/loyalty-policy.json",
    "packaging/roster-consequence-policy.json",
    "packaging/runner-loadout-policy.json",
    "packaging/combat-choice-policy.json",
    "packaging/recovery-economy-policy.json",
    "packaging/campaign-economy-policy.json",
    "packaging/acquisition-route-policy.json",
    "packaging/stash-lifecycle-policy.json",
    "packaging/controller-input-policy.json",
    "packaging/accessibility-policy.json",
    "packaging/audio-state-policy.json",
    "packaging/audio-provenance-policy.json",
    "packaging/audio-review-policy.json",
    "packaging/local-telemetry-policy.json",
    "packaging/local-telemetry-schema.json",
    "packaging/campaign-route-policy.json",
    "packaging/campaign-cadence-policy.json",
    "packaging/run-resolution-policy.json",
    "packaging/runner-ai-policy.json",
    "packaging/character-sheet-policy.json",
    "packaging/special-feedback-policy.json",
    "packaging/matrix-ui-policy.json",
    "packaging/equipment-preview-policy.json",
    "packaging/conversation-ui-policy.json",
    "packaging/localization-policy.json",
    "packaging/release-readiness-policy.json",
    "packaging/mixed-mode-soak-policy.json",
    "packaging/save-corruption-policy.json",
    "packaging/content-breadth-policy.json",
    "packaging/inventory-ownership-policy.json",
    "packaging/inventory-verbs-policy.json",
    "packaging/store-availability-policy.json",
    "packaging/release-provenance.json",
    "assets/audio/README.md",
    "assets/audio/source-provenance.json",
    "assets/audio/recording-source-lock.json",
    "assets/audio/foley-transformations.json",
    "assets/audio/core/noir/manifest.json",
    "assets/audio/state/world-ambience/manifest.json",
    "assets/audio/state/world-music/manifest.json",
    "assets/audio/state/combat-music/manifest.json",
    "assets/audio/state/matrix-music/manifest.json",
    "assets/audio/adaptive/manifest.json",
    "tools/generate_adaptive_audio.py",
    "assets/graphics/README.md",
    "assets/graphics/manifest.json",
)
LICENSE_FILES = (
    ("third_party/kilix-game-kit/LICENSE", "licenses/kilix-game-kit.txt"),
    ("third_party/kilix-top-down-engine/LICENSE", "licenses/kilix-top-down-engine.txt"),
    ("third_party/kilix-world/LICENSE", "licenses/kilix-world.txt"),
    ("third_party/kilix-assets/LICENSE", "licenses/kilix-assets.txt"),
    ("third_party/kilix-ui/LICENSE", "licenses/kilix-ui.txt"),
    ("third_party/kilix-story/LICENSE", "licenses/kilix-story.txt"),
    ("third_party/kilix-game-kit/third_party/kilix-state/LICENSE",
     "licenses/kilix-state.txt"),
    ("third_party/kilix-game-kit/third_party/pcm-mixer/LICENSE",
     "licenses/pcm-mixer.txt"),
    ("third_party/kilix-game-kit/third_party/soft-raster/LICENSE",
     "licenses/soft-raster.txt"),
    ("third_party/kilix-game-kit/third_party/kitty-terminal-session/LICENSE",
     "licenses/kitty-terminal-session.txt"),
    ("third_party/kilix-game-kit/third_party/kitty-terminal-session/"
     "third_party/kitty-framebuffer/LICENSE", "licenses/kitty-framebuffer.txt"),
    ("third_party/kilix-game-kit/third_party/kitty-terminal-session/"
     "third_party/kitty-input/LICENSE", "licenses/kitty-input.txt"),
    ("third_party/kilix-game-kit/third_party/kitty-terminal-session/"
     "third_party/kitty-input/third_party/kitty_keyboard/LICENSE",
     "licenses/kitty-keyboard.txt"),
)


def archive_prefix(output: Path) -> PurePosixPath:
    suffix = ".tar.gz"
    if not output.name.endswith(suffix):
        raise ValueError("release archive name must end in .tar.gz")
    name = output.name[:-len(suffix)]
    prefix = PurePosixPath(name)
    if not name or len(prefix.parts) != 1 or prefix.name != name:
        raise ValueError("release archive name does not define a safe prefix")
    return prefix


def package_files(root: Path, binary: Path) -> list[tuple[Path, PurePosixPath, int]]:
    files = [(binary, PurePosixPath("chumrunner"), 0o755)]
    files.extend((root / name, PurePosixPath(name), 0o644) for name in STATIC_FILES)
    files.extend(
        (root / source, PurePosixPath(destination), 0o644)
        for source, destination in LICENSE_FILES
    )
    audio_roots = (
        root / "assets/audio/core/noir",
        root / "assets/audio/state",
        root / "assets/audio/adaptive",
    )
    files.extend(
        (path, PurePosixPath(path.relative_to(root).as_posix()), 0o644)
        for audio_root in audio_roots
        for path in sorted(audio_root.rglob("*.wav"))
    )
    graphics_roots = (
        root / "assets/graphics/atlases",
        root / "assets/graphics/bitmaps",
        root / "assets/graphics/cinematics",
    )
    files.extend(
        (path, PurePosixPath(path.relative_to(root).as_posix()), 0o644)
        for graphics_root in graphics_roots
        for path in sorted(graphics_root.rglob("*"))
        if path.is_file()
    )
    for source, _, _ in files:
        if not source.is_file() or source.is_symlink():
            raise ValueError(f"release input is missing, non-regular, or a link: {source}")
        try:
            source.resolve(strict=True).relative_to(root)
        except ValueError as error:
            raise ValueError(f"release input escapes the source root: {source}") from error
    if sum(archive.suffix == ".wav" for _, archive, _ in files) < 10:
        raise ValueError("release must contain the reviewed runtime WAV bank")
    if sum(archive.suffix == ".png" for _, archive, _ in files) < 11:
        raise ValueError("release must contain the reviewed graphics pack")
    return sorted(files, key=lambda item: item[1].as_posix())


def create_archive(
    output: Path,
    files: list[tuple[Path, PurePosixPath, int]],
    prefix: PurePosixPath,
) -> None:
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = output.with_suffix(output.suffix + ".tmp")
    with temporary.open("wb") as raw:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=0) as compressed:
            with tarfile.open(fileobj=compressed, mode="w", format=tarfile.PAX_FORMAT) as archive:
                for source, relative, mode in files:
                    data = source.read_bytes()
                    info = tarfile.TarInfo((prefix / relative).as_posix())
                    info.size = len(data)
                    info.mode = mode
                    info.uid = 0
                    info.gid = 0
                    info.uname = "root"
                    info.gname = "root"
                    info.mtime = 0
                    archive.addfile(info, io.BytesIO(data))
    temporary.replace(output)


def audit_archive(
    output: Path,
    expected: set[str],
    prefix: PurePosixPath,
) -> None:
    with tarfile.open(output, mode="r:gz") as archive:
        members = archive.getmembers()
        names = {member.name for member in members}
        for member in members:
            path = PurePosixPath(member.name)
            if path.is_absolute() or ".." in path.parts or not member.isfile():
                raise ValueError(f"unsafe release member: {member.name}")
            if member.uid != 0 or member.gid != 0 or member.mtime != 0:
                raise ValueError(f"nondeterministic metadata: {member.name}")
        if names != expected:
            missing = sorted(expected - names)
            extra = sorted(names - expected)
            raise ValueError(f"release inventory mismatch missing={missing} extra={extra}")
        executable = archive.getmember((prefix / "chumrunner").as_posix())
        if executable.mode & 0o111 == 0:
            raise ValueError("packaged game binary is not executable")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--source-root", type=Path, required=True)
    args = parser.parse_args()
    root = args.source_root.resolve()
    binary = args.binary.resolve()
    prefix = archive_prefix(args.output)
    files = package_files(root, binary)
    expected = {(prefix / relative).as_posix() for _, relative, _ in files}
    create_archive(args.output, files, prefix)
    audit_archive(args.output, expected, prefix)
    archive_bytes = args.output.read_bytes()
    with tempfile.TemporaryDirectory(prefix="chumrunner-repro-",
                                     dir=args.output.parent) as directory:
        comparison = Path(directory) / args.output.name
        create_archive(comparison, files, prefix)
        if comparison.read_bytes() != archive_bytes:
            raise ValueError("release archive is not byte-for-byte reproducible")
    digest = hashlib.sha256(archive_bytes).hexdigest()
    checksum = args.output.with_suffix(args.output.suffix + ".sha256")
    checksum_temporary = checksum.with_suffix(checksum.suffix + ".tmp")
    checksum_temporary.write_text(f"{digest}  {args.output.name}\n",
                                  encoding="ascii")
    checksum_temporary.replace(checksum)
    print(f"PASS package files={len(files)} reproducible=yes sha256={digest} "
          f"archive={args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
