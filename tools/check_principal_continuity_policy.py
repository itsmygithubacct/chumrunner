#!/usr/bin/env python3
"""Validate the recurring-principal continuity inventory."""

from __future__ import annotations

import argparse
import ast
import json
from pathlib import Path, PurePosixPath
import re
import sys
import tarfile
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "document",
    "principals",
    "acceptance",
}
PRINCIPAL_KEYS = {
    "id",
    "speakers",
    "portrait_column",
    "world_sprite_row",
    "party_rail",
    "dialogues",
    "interlude_pages",
    "cinematic_lines",
    "cinematic_depictions",
}
ACCEPTANCE_KEYS = {
    "principals",
    "world_sprites",
    "party_rail",
    "in_story",
    "in_gameplay",
    "cross_medium",
    "story_only",
    "gameplay_only",
    "unresolved_speakers",
}
# Story media show a principal outside play; gameplay media are the
# runtime views a player controls or talks to.
STORY_MEDIA = ("cinematic_depictions", "cinematic_lines", "interlude_pages")
GAMEPLAY_MEDIA = ("world_sprite_row", "party_rail", "dialogues")
GENERIC_STORY_SPEAKERS = {"NARRATOR", "SYSTEM", "VOICE RECORD", "PASSENGER"}
SPEAKER_FUNCTION = "bool game_speaker_portrait_cell("
SPEAKER_TEST = re.compile(r'strcmp\(speaker, "([^"]+)"\) == 0')
SELECTED = re.compile(r"selected = (\d+);")
RAIL_FUNCTION = "void draw_world_party_rail("
RAIL_TOKENS = (
    "int runner_id = crew_runner_identity(game, index);",
    "portrait_cell(runner_id, 0, &portrait)",
)
RENDER_TOKENS = (
    "runner_id = crew_runner_identity(game, crew_index); "
    "return actor_cell( runner_id,",
    "actor_cell( CHUM_RECRUITABLE_RUNNER_COUNT, GAME_PLAYER_DOWN,",
    "#define PHYSICAL_RUNNER_ROWS 11",
)
SUPPORT_PATHS = (
    "docs/principal-continuity.md",
    "packaging/principal-continuity-policy.json",
)
MAKEFILE_TOKENS = (
    "PRINCIPAL_CONTINUITY_POLICY := "
    "packaging/principal-continuity-policy.json",
    "PRINCIPAL_CONTINUITY_CHECKER := "
    "tools/check_principal_continuity_policy.py",
    "test-principal-continuity:",
    "principal-continuity-policy:",
)
DOCUMENT_TOKENS = (
    "CR-PRESENT-014",
    "make test-principal-continuity",
    "portrait column",
    "sprite row",
    "alt text",
)


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    actual = set(value)
    if actual != keys:
        fail(
            f"{label} keys differ: "
            f"missing={sorted(keys - actual)} extra={sorted(actual - keys)}"
        )
    return value


def flat(source: str) -> str:
    return " ".join(source.split())


def function_body(source: str, marker: str) -> str:
    offset = source.find(marker)
    if offset < 0:
        fail(f"function is missing: {marker}")
    start = source.find("{", offset)
    depth = 0
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")
    return ""


def generator_constant(source: str, name: str) -> object:
    for node in ast.parse(source).body:
        if isinstance(node, ast.Assign) and any(
            isinstance(target, ast.Name) and target.id == name
            for target in node.targets
        ):
            return ast.literal_eval(node.value)
    fail(f"generator constant is missing: {name}")
    return None


def integer_macro(source: str, name: str) -> int:
    match = re.search(rf"^#define {name} (\d+)$", source, re.M)
    if not match:
        fail(f"macro is missing: {name}")
    return int(match.group(1))


def speaker_groups(game_source: str) -> list[list[str]]:
    """Return the speaker aliases for each portrait column, in order."""
    body = function_body(game_source, SPEAKER_FUNCTION)
    groups: dict[int, list[str]] = {}
    for branch in re.split(r"\belse if\b|\bif\b", body):
        speakers = SPEAKER_TEST.findall(branch)
        selected = SELECTED.search(branch)
        if speakers and selected:
            column = int(selected.group(1))
            if column in groups:
                fail(f"portrait column {column} is selected twice")
            groups[column] = speakers
    if sorted(groups) != list(range(len(groups))):
        fail("speaker portrait columns are not contiguous")
    return [groups[column] for column in range(len(groups))]


def label_of(speaker: str) -> str:
    return speaker.lower().replace(". ", "-").replace(" ", "-")


def display_name(speaker: str) -> str:
    return " ".join(word.capitalize() for word in speaker.split())


def identities(
    game_source: str,
    game_header: str,
    render_source: str,
    actor_generator: str,
    identity_generator: str,
    campaign: dict[str, Any],
) -> list[list[str]]:
    """Check that every gameplay view indexes principals the same way."""
    groups = speaker_groups(game_source)
    portraits = generator_constant(identity_generator, "PORTRAIT_LABELS")
    sprites = generator_constant(actor_generator, "RUNNER_LABELS")
    if not isinstance(portraits, tuple) or len(portraits) != len(groups):
        fail("portrait atlas columns differ from the speaker map")
    for column, (label, speakers) in enumerate(zip(portraits, groups)):
        if label not in {label_of(speaker) for speaker in speakers}:
            fail(f"portrait column {column} ({label}) is not {speakers}")
    recruitable = integer_macro(game_header, "CHUM_RECRUITABLE_RUNNER_COUNT")
    if (
        not isinstance(sprites, tuple)
        or len(sprites) != recruitable + 1
        or sprites != portraits[:len(sprites)]
    ):
        fail("world sprite rows and portrait columns name different people")
    runners = [
        runner.get("id") for runner in campaign.get("recruitable_runners", [])
    ]
    if runners != [f"{label}-recruit" for label in sprites[:recruitable]]:
        fail("recruitable runners differ from the sprite rows")
    rail = flat(function_body(render_source, RAIL_FUNCTION))
    missing = [
        token for token in RENDER_TOKENS if token not in flat(render_source)
    ] + [token for token in RAIL_TOKENS if token not in rail]
    if missing:
        fail(f"principal render wiring is missing: {missing}")
    return groups


def media(
    groups: list[list[str]],
    campaign: dict[str, Any],
    cinematics: dict[str, Any],
) -> tuple[dict[str, list[str]], ...]:
    """Map each principal to the story and dialogue records naming them."""
    columns = {
        speaker: column
        for column, speakers in enumerate(groups)
        for speaker in speakers
    }
    unresolved: list[str] = []

    def resolve(speaker: object, where: str) -> int | None:
        if speaker in GENERIC_STORY_SPEAKERS:
            return None
        if speaker not in columns:
            unresolved.append(f"{where}:{speaker}")
            return None
        return columns[speaker]

    count = len(groups)
    dialogues: list[list[str]] = [[] for _ in range(count)]
    interludes: list[list[str]] = [[] for _ in range(count)]
    lines: list[list[str]] = [[] for _ in range(count)]
    depictions: list[list[str]] = [[] for _ in range(count)]
    for dialogue in campaign.get("dialogues", []):
        column = resolve(dialogue.get("speaker"), str(dialogue.get("id")))
        if column is not None:
            dialogues[column].append(dialogue["id"])
    for interlude in campaign.get("interludes", []):
        for page, record in enumerate(interlude.get("pages", []), 1):
            where = f"{interlude.get('id')}/{page}"
            column = resolve(record.get("speaker"), where)
            if column is not None:
                interludes[column].append(where)
    patterns = [
        re.compile(
            "|".join(
                rf"(?<![A-Za-z]){re.escape(display_name(speaker))}"
                rf"(?![A-Za-z])"
                for speaker in sorted(speakers, key=len, reverse=True)
            )
        )
        for speakers in groups
    ]
    scenes = sorted(
        cinematics.get("scenes", []), key=lambda scene: scene.get("order")
    )
    for scene in scenes:
        scene_id = scene.get("id")
        for caption in scene.get("display", {}).get("captions", []):
            column = resolve(caption.get("speaker"), str(scene_id))
            if column is not None and scene_id not in lines[column]:
                lines[column].append(scene_id)
        for column, pattern in enumerate(patterns):
            if pattern.search(scene.get("alt_text", "")):
                depictions[column].append(scene_id)
    if unresolved:
        fail(f"story speakers have no principal: {unresolved}")
    return dialogues, interludes, lines, depictions


def inventory(
    groups: list[list[str]],
    portraits: tuple[str, ...],
    sprites: int,
    recruitable: int,
    campaign: dict[str, Any],
    cinematics: dict[str, Any],
) -> list[dict[str, Any]]:
    dialogues, interludes, lines, depictions = media(
        groups, campaign, cinematics)
    return [
        {
            "id": portraits[column],
            "speakers": groups[column],
            "portrait_column": column,
            "world_sprite_row": column if column < sprites else None,
            "party_rail": column < recruitable,
            "dialogues": dialogues[column],
            "interlude_pages": interludes[column],
            "cinematic_lines": lines[column],
            "cinematic_depictions": depictions[column],
        }
        for column in range(len(groups))
    ]


def present(principal: dict[str, Any], fields: tuple[str, ...]) -> bool:
    return any(
        principal[field] not in (None, False, []) for field in fields
    )


def summarize(principals: list[dict[str, Any]]) -> dict[str, Any]:
    story = [p["id"] for p in principals if present(p, STORY_MEDIA)]
    gameplay = [p["id"] for p in principals if present(p, GAMEPLAY_MEDIA)]
    return {
        "principals": len(principals),
        "world_sprites": sum(
            p["world_sprite_row"] is not None for p in principals),
        "party_rail": sum(p["party_rail"] for p in principals),
        "in_story": len(story),
        "in_gameplay": len(gameplay),
        "cross_medium": sum(name in gameplay for name in story),
        "story_only": [name for name in story if name not in gameplay],
        "gameplay_only": [name for name in gameplay if name not in story],
        "unresolved_speakers": 0,
    }


def table_row(principal: dict[str, Any]) -> str:
    name = next(
        display_name(speaker)
        for speaker in principal["speakers"]
        if label_of(speaker) == principal["id"]
    )
    row = principal["world_sprite_row"]
    return (
        f"| {name} | {principal['portrait_column']} | "
        f"{'-' if row is None else row} | "
        f"{len(principal['cinematic_depictions'])} | "
        f"{len(principal['cinematic_lines'])} | "
        f"{len(principal['interlude_pages'])} | "
        f"{len(principal['dialogues'])} |"
    )


def validate(
    policy: object,
    *,
    game_source: str,
    game_header: str,
    render_source: str,
    actor_generator: str,
    identity_generator: str,
    campaign: dict[str, Any],
    cinematics: dict[str, Any],
    makefile: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, Any]:
    root = exact_object(policy, ROOT_KEYS, "principal continuity policy")
    if root["schema_version"] != 1:
        fail("principal continuity schema must be 1")
    if root["requirement_id"] != "CR-PRESENT-014":
        fail("principal continuity must serve CR-PRESENT-014")
    if root["document"] != "docs/principal-continuity.md":
        fail("principal continuity document differs")
    groups = identities(
        game_source, game_header, render_source,
        actor_generator, identity_generator, campaign)
    portraits = generator_constant(identity_generator, "PORTRAIT_LABELS")
    sprites = len(generator_constant(actor_generator, "RUNNER_LABELS"))
    recruitable = integer_macro(game_header, "CHUM_RECRUITABLE_RUNNER_COUNT")
    principals = root["principals"]
    if not isinstance(principals, list):
        fail("principal continuity names no principals")
    for index, principal in enumerate(principals):
        exact_object(principal, PRINCIPAL_KEYS, f"principal {index}")
    measured = inventory(
        groups, portraits, sprites, recruitable, campaign, cinematics)
    for recorded, actual in zip(principals, measured):
        if recorded != actual:
            fail(f"principal {actual['id']} differs from its sources")
    if len(principals) != len(measured):
        fail("principals are not inventoried one per portrait column")
    acceptance = exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "principal acceptance")
    if acceptance != summarize(measured):
        fail("principal acceptance disagrees with its principals")

    missing = [token for token in MAKEFILE_TOKENS if token not in makefile]
    if missing:
        fail(f"principal continuity Makefile wiring is missing: {missing}")
    if makefile.count("$(PRINCIPAL_CONTINUITY_CHECKER)") < 3:
        fail(
            "principal continuity checker is not used by source, test and "
            "archive gates"
        )
    missing = [token for token in DOCUMENT_TOKENS if token not in document]
    if missing:
        fail(f"principal continuity documentation is missing: {missing}")
    for principal in measured:
        if present(principal, STORY_MEDIA) and (
            table_row(principal) not in document
        ):
            fail(f"principal continuity table differs for {principal['id']}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict) else None
    )
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in package_source:
            fail(f"release package omits principal continuity support: {path}")
        if not isinstance(required, list) or path not in required:
            fail(
                f"release provenance omits principal continuity support: "
                f"{path}"
            )
    return root


def verify_archive(
    policy: dict[str, Any], sources: dict[str, Any], archive_path: Path
) -> None:
    """Recompute the story and dialogue media from the shipped content."""
    with tarfile.open(archive_path, mode="r:gz") as archive:
        members = {member.name: member for member in archive.getmembers()}
        roots = {PurePosixPath(name).parts[0] for name in members}
        if len(roots) != 1:
            fail("archive must have one release root")
        root_name = next(iter(roots))

        def read(path: str) -> bytes:
            member = members.get(f"{root_name}/{path}")
            stream = archive.extractfile(member) if member else None
            if stream is None:
                fail(f"archive omits principal continuity input: {path}")
            return stream.read()

        for path in SUPPORT_PATHS:
            read(path)
        if json.loads(read(SUPPORT_PATHS[1])) != policy:
            fail("archived principal continuity policy differs")
        campaign = json.loads(read("content/campaign.json"))
        cinematics = json.loads(
            read("assets/graphics/cinematics/index.json"))
    groups = speaker_groups(sources["game_source"])
    portraits = generator_constant(
        sources["identity_generator"], "PORTRAIT_LABELS")
    sprites = len(
        generator_constant(sources["actor_generator"], "RUNNER_LABELS"))
    recruitable = integer_macro(
        sources["game_header"], "CHUM_RECRUITABLE_RUNNER_COUNT")
    if inventory(
        groups, portraits, sprites, recruitable, campaign, cinematics
    ) != policy["principals"]:
        fail("archived content differs from the principal inventory")


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    return {
        "game_source": text("src/game.c"),
        "game_header": text("src/game.h"),
        "render_source": text("src/render.c"),
        "actor_generator": text("tools/generate_native_actors.py"),
        "identity_generator": text(
            "tools/generate_native_identity_objects.py"),
        "campaign": json.loads(text("content/campaign.json")),
        "cinematics": json.loads(
            text("assets/graphics/cinematics/index.json")),
        "makefile": text("Makefile"),
        "document": text("docs/principal-continuity.md"),
        "package_source": text("tools/package_release.py"),
        "provenance": json.loads(
            text("packaging/release-provenance.json")),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    archive = 0
    try:
        policy = json.loads(args.policy.read_text(encoding="utf-8"))
        sources = load_inputs(root)
        checked = validate(policy, **sources)
        if args.archive:
            verify_archive(checked, sources, args.archive)
            archive = 1
    except (
        OSError,
        ValueError,
        SyntaxError,
        json.JSONDecodeError,
        tarfile.TarError,
    ) as error:
        print(f"FAIL principal-continuity-policy: {error}", file=sys.stderr)
        return 1
    acceptance = checked["acceptance"]
    print(
        "PASS principal-continuity-policy "
        f"principals={acceptance['principals']} "
        f"sprites={acceptance['world_sprites']} "
        f"rail={acceptance['party_rail']} "
        f"story={acceptance['in_story']} "
        f"gameplay={acceptance['in_gameplay']} "
        f"cross-medium={acceptance['cross_medium']} "
        f"archive={archive}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
