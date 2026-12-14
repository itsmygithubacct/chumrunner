#!/usr/bin/env python3
"""Create and audit the deterministic self-contained Chumrunner archive."""

from __future__ import annotations

import argparse
import gzip
import hashlib
import io
import os
from pathlib import Path, PurePosixPath
import re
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
    "docs/combat-cadence.md",
    "docs/encounter-awareness.md",
    "docs/physical-movement.md",
    "docs/physical-actors.md",
    "docs/district-landmarks.md",
    "docs/mission-site-landmarks.md",
    "docs/same-world-encounters.md",
    "docs/run-resolutions.md",
    "docs/runner-ai.md",
    "docs/character-sheet.md",
    "docs/special-feedback.md",
    "docs/feedback-latency.md",
    "docs/capture-replay.md",
    "docs/effect-inventory.md",
    "docs/store-capture.md",
    "docs/principal-continuity.md",
    "docs/collision-materials.md",
    "docs/world-scroll.md",
    "docs/area-revisits.md",
    "docs/matrix-ui.md",
    "docs/equipment-previews.md",
    "docs/conversation-ui.md",
    "docs/knowledge-threads.md",
    "docs/story-context-dialogue.md",
    "docs/story-goals.md",
    "docs/identity-object-art.md",
    "docs/localization.md",
    "docs/release-readiness.md",
    "docs/mixed-mode-soak.md",
    "docs/save-corruption.md",
    "docs/content-breadth.md",
    "docs/presentation-parity.md",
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
    "packaging/area-revisit-policy.json",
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
    "packaging/combat-cadence-policy.json",
    "packaging/encounter-awareness-policy.json",
    "packaging/physical-movement-policy.json",
    "packaging/physical-actor-policy.json",
    "packaging/district-landmark-policy.json",
    "packaging/mission-site-landmark-policy.json",
    "packaging/same-world-encounter-policy.json",
    "packaging/run-resolution-policy.json",
    "packaging/runner-ai-policy.json",
    "packaging/character-sheet-policy.json",
    "packaging/special-feedback-policy.json",
    "packaging/feedback-latency-policy.json",
    "packaging/capture-replay-policy.json",
    "packaging/capture/traversal.replay",
    "packaging/effect-inventory-policy.json",
    "packaging/store-capture-0.66.0.json",
    "packaging/capture/trailer/01-combat-cold-open.replay",
    "packaging/capture/trailer/02-district-exploration.replay",
    "packaging/capture/trailer/03-combat-targeting.replay",
    "packaging/capture/trailer/04-crew-services.replay",
    "packaging/capture/trailer/05-character-build.replay",
    "packaging/capture/trailer/06-loadout.replay",
    "packaging/capture/trailer/07-dialogue.replay",
    "packaging/principal-continuity-policy.json",
    "packaging/collision-material-policy.json",
    "packaging/world-scroll-policy.json",
    "packaging/matrix-ui-policy.json",
    "packaging/equipment-preview-policy.json",
    "packaging/conversation-ui-policy.json",
    "packaging/knowledge-thread-policy.json",
    "packaging/story-context-policy.json",
    "packaging/story-goal-policy.json",
    "packaging/identity-object-art-policy.json",
    "packaging/localization-policy.json",
    "packaging/release-readiness-policy.json",
    "packaging/mixed-mode-soak-policy.json",
    "packaging/save-corruption-policy.json",
    "packaging/content-breadth-policy.json",
    "packaging/presentation-parity-policy.json",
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
    "tools/painted_sheets.py",
    "tools/generate_native_actors.py",
    "tools/generate_native_landmarks.py",
    "tools/generate_native_mission_sites.py",
    "tools/generate_native_identity_objects.py",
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

PRINTABLE_STRING = re.compile(rb"[\x20-\x7e]{4,}")
PRIVATE_PATH = re.compile(
    rb"(?:^|[^A-Za-z0-9])(?:"
    rb"/" rb"home/[A-Za-z0-9._-]+|"
    rb"/" rb"Users/[A-Za-z0-9._-]+|"
    rb"[A-Za-z]:\\" rb"Users\\[A-Za-z0-9._-]+"
    rb")",
    re.IGNORECASE,
)
SECRET_MARKER = re.compile(
    rb"(?:"
    rb"gh" rb"p_|"
    rb"gh" rb"o_|"
    rb"oauth" rb"_token|"
    rb"BEGIN [A-Z ]*PRIVATE" rb" KEY"
    rb")",
    re.IGNORECASE,
)
DEBUG_SECTION_MARKERS = (
    b".debug_abbrev",
    b".debug_aranges",
    b".debug_info",
    b".debug_line",
    b".debug_loclists",
    b".debug_rnglists",
    b".debug_str",
    b".strtab",
    b".symtab",
)
DEPENDENCY_ROOT_ENVIRONMENT = {
    "third_party/kilix-game-kit": "KILIX_GAME_KIT_DIR",
    "third_party/kilix-top-down-engine": "KILIX_TOP_DOWN_DIR",
    "third_party/kilix-world": "KILIX_WORLD_DIR",
    "third_party/kilix-assets": "KILIX_ASSETS_DIR",
    "third_party/kilix-ui": "KILIX_UI_DIR",
    "third_party/kilix-story": "KILIX_STORY_DIR",
}


def archive_prefix(output: Path) -> PurePosixPath:
    suffix = ".tar.gz"
    if not output.name.endswith(suffix):
        raise ValueError("release archive name must end in .tar.gz")
    name = output.name[:-len(suffix)]
    prefix = PurePosixPath(name)
    if not name or len(prefix.parts) != 1 or prefix.name != name:
        raise ValueError("release archive name does not define a safe prefix")
    return prefix


def audit_public_binary(data: bytes, source_root: Path | None = None) -> None:
    strings = b"\n".join(PRINTABLE_STRING.findall(data))
    if source_root is not None:
        root = source_root.resolve().as_posix().encode("utf-8")
        if root in strings:
            raise ValueError("release binary contains its private source root")
    if PRIVATE_PATH.search(strings):
        raise ValueError("release binary contains a private filesystem path")
    if SECRET_MARKER.search(strings):
        raise ValueError("release binary contains a credential marker")
    if data.startswith(b"\x7fELF") and any(
        marker in strings for marker in DEBUG_SECTION_MARKERS
    ):
        raise ValueError("release ELF contains debug or static-symbol sections")


def source_dependency_path(root: Path, value: str) -> Path:
    if root.resolve() == Path.cwd().resolve():
        for prefix, variable in DEPENDENCY_ROOT_ENVIRONMENT.items():
            if value == prefix or value.startswith(prefix + "/"):
                configured = os.environ.get(variable)
                if configured:
                    suffix = value[len(prefix):].lstrip("/")
                    return Path(configured) / suffix
    return root / value


def source_path_is_allowed(root: Path, source: Path) -> bool:
    allowed_roots = [root.resolve()]
    if root.resolve() == Path.cwd().resolve():
        for variable in DEPENDENCY_ROOT_ENVIRONMENT.values():
            configured = os.environ.get(variable)
            if configured:
                allowed_roots.append(Path(configured).resolve(strict=True))
    resolved = source.resolve(strict=True)
    return any(resolved.is_relative_to(allowed) for allowed in allowed_roots)


def package_files(root: Path, binary: Path) -> list[tuple[Path, PurePosixPath, int]]:
    files = [(binary, PurePosixPath("chumrunner"), 0o755)]
    files.extend((root / name, PurePosixPath(name), 0o644) for name in STATIC_FILES)
    files.extend(
        (source_dependency_path(root, source), PurePosixPath(destination), 0o644)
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
        root / "assets/graphics/source/painted",
        root / "assets/graphics/source/portraits",
        root / "assets/graphics/atlases",
        root / "assets/graphics/bitmaps",
        root / "assets/graphics/cinematics",
        root / "assets/graphics/title",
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
            allowed = source_path_is_allowed(root, source)
        except (OSError, RuntimeError) as error:
            raise ValueError(
                f"release input cannot be resolved safely: {source}"
            ) from error
        if not allowed:
            raise ValueError(f"release input escapes the source root: {source}")
    if sum(archive.suffix == ".wav" for _, archive, _ in files) < 10:
        raise ValueError("release must contain the reviewed runtime WAV bank")
    if sum(archive.suffix == ".png" for _, archive, _ in files) < 11:
        raise ValueError("release must contain the reviewed graphics pack")
    audit_public_binary(binary.read_bytes(), root)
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
        extracted = archive.extractfile(executable)
        if extracted is None:
            raise ValueError("packaged game binary is unreadable")
        audit_public_binary(extracted.read())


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
