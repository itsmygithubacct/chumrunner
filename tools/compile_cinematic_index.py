#!/usr/bin/env python3
"""Validate the game-owned cinematic index and emit deterministic C content."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import struct
import sys


MAX_SCENES = 32
MAX_CAPTIONS = 8
MAX_CAPTION_LINES = 2
CONTENT_ID = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*\Z")
TEXT_ID = re.compile(r"[a-z0-9]+(?:[._-][a-z0-9]+)*\Z")
SHA256 = re.compile(r"[0-9a-f]{64}\Z")
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
ROOT_FIELDS = frozenset({"schema_version", "canvas", "scenes"})
CANVAS_FIELDS = frozenset({"width", "height"})
SCENE_FIELDS = frozenset({
    "id", "order", "image", "width", "height", "sha256",
    "trigger_text_id", "journal_replay_key", "story_beat", "alt_text",
    "skippable", "display",
})
DISPLAY_FIELDS = frozenset({"title", "chapter", "captions"})
CAPTION_FIELDS = frozenset({"speaker", "lines"})


def fail(message: str) -> None:
    raise ValueError(message)


def check_object_fields(
    value: object,
    label: str,
    required: frozenset[str],
) -> dict[str, object]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    actual = set(value)
    missing = sorted(required - actual)
    unexpected = sorted(actual - required)
    if missing or unexpected:
        fail(
            f"{label} fields are invalid: "
            f"missing={missing} unexpected={unexpected}"
        )
    return value


def check_text(value: object, label: str, maximum: int) -> str:
    if (
        not isinstance(value, str)
        or not value
        or len(value) > maximum
        or any(ord(character) < 32 or ord(character) > 126 for character in value)
    ):
        fail(f"{label} must be 1-{maximum} printable ASCII characters")
    return value


def check_text_id(value: object, label: str) -> str:
    checked = check_text(value, label, 95)
    if TEXT_ID.fullmatch(checked) is None:
        fail(f"{label} must use lowercase dotted, underscored, or kebab-case text")
    return checked


def image_dimensions(path: Path) -> tuple[int, int]:
    try:
        header = path.read_bytes()[:24]
    except OSError as error:
        fail(f"cinematic image could not be read: {path}: {error}")
    if (
        len(header) != 24
        or header[:8] != PNG_SIGNATURE
        or header[12:16] != b"IHDR"
    ):
        fail(f"cinematic image is not a supported PNG: {path}")
    return struct.unpack(">II", header[16:24])


def validate(root: object, source: Path) -> dict[str, object]:
    if not isinstance(root, dict) or root.get("schema_version") != 1:
        fail("cinematic index schema_version must be 1")
    root_fields = set(root)
    if root_fields != ROOT_FIELDS:
        fail(
            "cinematic index fields are invalid: "
            f"missing={sorted(ROOT_FIELDS - root_fields)} "
            f"unexpected={sorted(root_fields - ROOT_FIELDS)}"
        )
    canvas = check_object_fields(
        root.get("canvas"),
        "cinematic index canvas",
        CANVAS_FIELDS,
    )
    width = canvas.get("width")
    height = canvas.get("height")
    if type(width) is not int or type(height) is not int or width != 1280 or height != 720:
        fail("cinematic index canvas must be exactly 1280x720")
    scenes = root.get("scenes")
    if not isinstance(scenes, list) or not 1 <= len(scenes) <= MAX_SCENES:
        fail(f"cinematic index scenes must contain 1-{MAX_SCENES} entries")

    asset_root = source.resolve().parent.parent
    seen: set[str] = set()
    for index, scene in enumerate(scenes):
        label = f"cinematic scene {index}"
        scene = check_object_fields(scene, label, SCENE_FIELDS)
        identifier = scene.get("id")
        if (
            not isinstance(identifier, str)
            or len(identifier) > 48
            or CONTENT_ID.fullmatch(identifier) is None
        ):
            fail(f"{label} requires a lowercase kebab-case id")
        if identifier in seen:
            fail(f"duplicate cinematic id: {identifier}")
        seen.add(identifier)
        if scene.get("order") != index + 1:
            fail("cinematic scene order must be consecutive and match array order")

        image = scene.get("image")
        if not isinstance(image, str):
            fail(f"{label} image must be a relative path")
        image_path = PurePosixPath(image)
        if (
            image_path.is_absolute()
            or not image_path.parts
            or any(part in {"", ".", ".."} for part in image_path.parts)
        ):
            fail(f"{label} image must stay within the graphics asset root")
        if scene.get("width") != width or scene.get("height") != height:
            fail(f"{label} dimensions must match the index canvas")
        resolved_image = asset_root.joinpath(*image_path.parts)
        try:
            resolved_image.resolve(strict=True).relative_to(asset_root)
        except (OSError, ValueError):
            fail(f"{label} image is missing or escapes the graphics asset root")
        if image_dimensions(resolved_image) != (width, height):
            fail(f"{label} image dimensions do not match 1280x720")
        checksum = scene.get("sha256")
        if not isinstance(checksum, str) or SHA256.fullmatch(checksum) is None:
            fail(f"{label} sha256 must be 64 lowercase hexadecimal digits")
        actual_checksum = hashlib.sha256(resolved_image.read_bytes()).hexdigest()
        if checksum != actual_checksum:
            fail(f"{label} sha256 does not match its image")

        check_text_id(scene.get("trigger_text_id"), f"{label} trigger_text_id")
        check_text_id(
            scene.get("journal_replay_key"),
            f"{label} journal_replay_key",
        )
        check_text(scene.get("story_beat"), f"{label} story_beat", 240)
        check_text(scene.get("alt_text"), f"{label} alt_text", 320)
        if type(scene.get("skippable")) is not bool:
            fail(f"{label} skippable must be a boolean")

        display = check_object_fields(
            scene.get("display"),
            f"{label} display",
            DISPLAY_FIELDS,
        )
        check_text(display.get("title"), f"{label} display title", 48)
        check_text(display.get("chapter"), f"{label} display chapter", 64)
        captions = display.get("captions")
        if (
            not isinstance(captions, list)
            or not 1 <= len(captions) <= MAX_CAPTIONS
        ):
            fail(f"{label} captions must contain 1-{MAX_CAPTIONS} entries")
        for caption_index, caption in enumerate(captions):
            caption_label = f"{label} caption {caption_index}"
            caption = check_object_fields(
                caption,
                caption_label,
                CAPTION_FIELDS,
            )
            check_text(caption.get("speaker"), f"{caption_label} speaker", 32)
            lines = caption.get("lines")
            if (
                not isinstance(lines, list)
                or not 1 <= len(lines) <= MAX_CAPTION_LINES
            ):
                fail(
                    f"{caption_label} lines must contain "
                    f"1-{MAX_CAPTION_LINES} entries"
                )
            for line_index, line in enumerate(lines):
                check_text(
                    line,
                    f"{caption_label} line {line_index}",
                    54,
                )
    return root


def c_string(value: str) -> str:
    return json.dumps(value, ensure_ascii=True)


def emit(root: dict[str, object], source: Path) -> str:
    asset_root = source.resolve().parent.parent
    project_root = asset_root.parent.parent
    scenes = root["scenes"]
    lines = [
        "/* Generated by tools/compile_cinematic_index.py; do not edit. */",
        "#ifndef CHUMRUNNER_CINEMATICS_GENERATED_H",
        "#define CHUMRUNNER_CINEMATICS_GENERATED_H",
        "",
        f"#define CHUM_GENERATED_CINEMATIC_COUNT {len(scenes)}",
        "",
    ]
    for index, scene in enumerate(scenes):
        lines.append(
            "static const chum_cinematic_caption "
            f"CHUM_GENERATED_CINEMATIC_CAPTIONS_{index}[] = {{"
        )
        for caption in scene["display"]["captions"]:
            encoded_lines = [c_string(line) for line in caption["lines"]]
            while len(encoded_lines) < MAX_CAPTION_LINES:
                encoded_lines.append("NULL")
            lines.append(
                f"    {{{c_string(caption['speaker'])}, "
                f"{{{', '.join(encoded_lines)}}}, "
                f"{len(caption['lines'])}u}},"
            )
        lines.extend(["};", ""])

    lines.append(
        "static const chum_cinematic "
        "CHUM_GENERATED_CINEMATICS[CHUM_GENERATED_CINEMATIC_COUNT] = {"
    )
    for index, scene in enumerate(scenes):
        runtime_path = (
            asset_root.joinpath(*PurePosixPath(scene["image"]).parts)
            .relative_to(project_root)
            .as_posix()
        )
        display = scene["display"]
        lines.append(
            "    {"
            f"{c_string(scene['id'])}, {c_string(runtime_path)}, "
            f"{c_string(scene['trigger_text_id'])}, "
            f"{c_string(scene['journal_replay_key'])}, "
            f"{c_string(display['title'])}, {c_string(display['chapter'])}, "
            f"{c_string(scene['story_beat'])}, {c_string(scene['alt_text'])}, "
            f"CHUM_GENERATED_CINEMATIC_CAPTIONS_{index}, "
            f"{len(display['captions'])}u, "
            f"{'true' if scene['skippable'] else 'false'}"
            "},"
        )
    lines.extend(["};", "", "#endif", ""])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    try:
        root = validate(
            json.loads(args.source.read_text(encoding="utf-8")),
            args.source,
        )
        generated = emit(root, args.source)
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"cinematic content error: {error}", file=sys.stderr)
        return 1
    if args.output is None:
        print(
            "PASS cinematic-content "
            f"schema=1 scenes={len(root['scenes'])} canvas=1280x720"
        )
        return 0
    if args.check:
        try:
            current = args.output.read_text(encoding="utf-8")
        except OSError as error:
            print(f"cinematic content error: {error}", file=sys.stderr)
            return 1
        if current != generated:
            print(
                f"cinematic content error: stale generated header: {args.output}",
                file=sys.stderr,
            )
            return 1
        print(f"PASS generated-cinematics fresh={args.output}")
        return 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temporary = args.output.with_suffix(args.output.suffix + ".tmp")
    temporary.write_text(generated, encoding="utf-8")
    temporary.replace(args.output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
