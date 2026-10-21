#!/usr/bin/env python3
"""Validate world-cell materials against the collision each cell has."""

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
    "materials",
    "tiles",
    "acceptance",
}
TILE_KEYS = {"collision", "materials", "cells"}
ACCEPTANCE_KEYS = {
    "areas",
    "cells",
    "solid_cells",
    "door_cells",
    "walkable_cells",
    "mismatched_cells",
    "shared_materials",
}
# What each collision class may look like. Solid cells must read as a
# boundary; walkable cells must never wear a wall or a hazard.
SOLID_MATERIALS = {"frontage", "wall", "hazard"}
DOOR_MATERIALS = {"door"}
WALKABLE_FORBIDDEN = {"wall", "hazard"}
WALKABLE_FUNCTION = "static bool world_cell_walkable("
MATERIAL_FUNCTION = "static int district_environment_column("
DRAW_FUNCTION = "static bool draw_district_environment_tile("
MAP_TOKEN = "return area->world[y][x];"
TILE_TEST = re.compile(r"tile == '(.)'")
SUPPORT_PATHS = (
    "docs/collision-materials.md",
    "packaging/collision-material-policy.json",
)
MAKEFILE_TOKENS = (
    "COLLISION_MATERIAL_POLICY := packaging/collision-material-policy.json",
    "COLLISION_MATERIAL_CHECKER := tools/check_collision_material_policy.py",
    "test-collision-materials:",
    "collision-material-policy:",
)
DOCUMENT_TOKENS = (
    "CR-PRESENT-003",
    "make test-collision-materials",
    "world_cell_walkable",
    "district_environment_column",
    "frontage",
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


def collision_rule(game_source: str) -> tuple[set[str], set[str]]:
    """Return the always-solid tiles and the conditionally open doors."""
    body = function_body(game_source, WALKABLE_FUNCTION)
    if "world_tile(game, (int)cell.x, (int)cell.y)" not in body:
        fail("world collision no longer reads the authored map")
    solid = re.search(r"if \(([^;]*)\) return false;", body)
    if not solid:
        fail("world collision names no solid tiles")
    doors = set(re.findall(r"tile != '(.)'", body))
    return set(TILE_TEST.findall(solid.group(1))), doors


def material_rule(
    render_source: str, labels: tuple[str, ...]
) -> tuple[dict[str, set[str]], set[str]]:
    """Return the materials each tile may draw, and the default set."""
    body = function_body(render_source, MATERIAL_FUNCTION)
    draw = function_body(render_source, DRAW_FUNCTION)
    if "column = district_environment_column(area, x, y, tile);" not in draw:
        fail("world tiles are not drawn through the material rule")

    def named(columns: list[str]) -> set[str]:
        values = {int(column) for column in columns}
        if not values or max(values) >= len(labels):
            fail(f"material columns are unknown: {sorted(values)}")
        return {labels[value] for value in values}

    rules: dict[str, set[str]] = {}
    statement = re.compile(
        r"\n    if \(([^{;]*?)\)\s*(\{.*?\n    \}|return \d+;)", re.S)
    for condition, action in statement.findall(body):
        tiles = TILE_TEST.findall(condition)
        if not tiles:
            continue
        for tile in tiles:
            if tile in rules:
                fail(f"material rule tests tile {tile!r} twice")
            rules[tile] = named(re.findall(r"return (\d+);", action))
    default = re.search(
        r"\n    return [^;]*\? (\d+) : (\d+);\n\}\Z", body)
    if not rules or not default:
        fail("material rule could not be read")
    return rules, named(list(default.groups()))


def classify(
    areas: list[dict[str, Any]],
    solid: set[str],
    doors: set[str],
    rules: dict[str, set[str]],
    default: set[str],
) -> dict[str, dict[str, Any]]:
    tiles: dict[str, dict[str, Any]] = {}
    for area in areas:
        for row in area.get("map", []):
            for tile in row:
                entry = tiles.get(tile)
                if entry is None:
                    collision = (
                        "solid" if tile in solid else
                        "door" if tile in doors else "walkable"
                    )
                    entry = tiles[tile] = {
                        "collision": collision,
                        "materials": sorted(rules.get(tile, default)),
                        "cells": 0,
                    }
                entry["cells"] += 1
    return dict(sorted(tiles.items()))


def mismatched(entry: dict[str, Any]) -> bool:
    materials = set(entry["materials"])
    if entry["collision"] == "solid":
        return not materials <= SOLID_MATERIALS
    if entry["collision"] == "door":
        return materials != DOOR_MATERIALS
    return bool(materials & WALKABLE_FORBIDDEN)


def summarize(
    areas: list[dict[str, Any]], tiles: dict[str, dict[str, Any]]
) -> dict[str, Any]:
    def cells(collision: str) -> int:
        return sum(
            entry["cells"] for entry in tiles.values()
            if entry["collision"] == collision
        )

    solid = {
        material for entry in tiles.values()
        if entry["collision"] == "solid" for material in entry["materials"]
    }
    walkable = {
        material for entry in tiles.values()
        if entry["collision"] != "solid" for material in entry["materials"]
    }
    return {
        "areas": len(areas),
        "cells": sum(entry["cells"] for entry in tiles.values()),
        "solid_cells": cells("solid"),
        "door_cells": cells("door"),
        "walkable_cells": cells("walkable"),
        "mismatched_cells": sum(
            entry["cells"] for entry in tiles.values() if mismatched(entry)),
        "shared_materials": sorted(solid & walkable),
    }


def measure(
    sources: dict[str, Any], areas: list[dict[str, Any]]
) -> tuple[dict[str, dict[str, Any]], dict[str, Any]]:
    labels = generator_constant(
        sources["environment_generator"], "COLUMN_LABELS")
    if not isinstance(labels, tuple):
        fail("environment material labels are missing")
    for name, source in (
        ("world_tile", sources["game_source"]),
        ("visual_world_tile", sources["render_source"]),
    ):
        marker = f"char {name}("
        if MAP_TOKEN not in function_body(source, marker):
            fail(f"{name} no longer reads the authored map")
    solid, doors = collision_rule(sources["game_source"])
    rules, default = material_rule(sources["render_source"], labels)
    tiles = classify(areas, solid, doors, rules, default)
    return tiles, summarize(areas, tiles)


def validate(
    policy: object,
    *,
    game_source: str,
    render_source: str,
    environment_generator: str,
    campaign: dict[str, Any],
    makefile: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, Any]:
    root = exact_object(policy, ROOT_KEYS, "collision material policy")
    if root["schema_version"] != 1:
        fail("collision material schema must be 1")
    if root["requirement_id"] != "CR-PRESENT-003":
        fail("collision materials must serve CR-PRESENT-003")
    if root["document"] != "docs/collision-materials.md":
        fail("collision material document differs")
    sources = {
        "game_source": game_source,
        "render_source": render_source,
        "environment_generator": environment_generator,
    }
    labels = generator_constant(environment_generator, "COLUMN_LABELS")
    if root["materials"] != list(labels):
        fail("collision material labels differ from the atlas")
    tiles, acceptance = measure(sources, campaign.get("areas", []))
    if not isinstance(root["tiles"], dict):
        fail("collision material tiles must be an object")
    for tile, entry in root["tiles"].items():
        exact_object(entry, TILE_KEYS, f"tile {tile!r}")
    if root["tiles"] != tiles:
        fail("collision material tiles differ from the sources")
    exact_object(root["acceptance"], ACCEPTANCE_KEYS, "collision acceptance")
    if root["acceptance"] != acceptance:
        fail("collision material acceptance disagrees with its tiles")
    bad = [tile for tile, entry in tiles.items() if mismatched(entry)]
    if bad:
        fail(f"tiles draw a material their collision forbids: {bad}")

    missing = [token for token in MAKEFILE_TOKENS if token not in makefile]
    if missing:
        fail(f"collision material Makefile wiring is missing: {missing}")
    if makefile.count("$(COLLISION_MATERIAL_CHECKER)") < 3:
        fail(
            "collision material checker is not used by source, test and "
            "archive gates"
        )
    missing = [token for token in DOCUMENT_TOKENS if token not in document]
    if missing:
        fail(f"collision material documentation is missing: {missing}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict) else None
    )
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in package_source:
            fail(f"release package omits collision material support: {path}")
        if not isinstance(required, list) or path not in required:
            fail(
                f"release provenance omits collision material support: "
                f"{path}"
            )
    return root


def verify_archive(
    policy: dict[str, Any], sources: dict[str, Any], archive_path: Path
) -> None:
    """Reclassify the area maps the release archive actually ships."""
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
                fail(f"archive omits collision material input: {path}")
            return stream.read()

        read(SUPPORT_PATHS[0])
        if json.loads(read(SUPPORT_PATHS[1])) != policy:
            fail("archived collision material policy differs")
        campaign = json.loads(read("content/campaign.json"))
    tiles, acceptance = measure(sources, campaign.get("areas", []))
    if tiles != policy["tiles"] or acceptance != policy["acceptance"]:
        fail("archived area maps differ from the collision inventory")


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    return {
        "game_source": text("src/game.c"),
        "render_source": text("src/render.c"),
        "environment_generator": text(
            "tools/generate_native_environment.py"),
        "campaign": json.loads(text("content/campaign.json")),
        "makefile": text("Makefile"),
        "document": text("docs/collision-materials.md"),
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
        print(f"FAIL collision-material-policy: {error}", file=sys.stderr)
        return 1
    acceptance = checked["acceptance"]
    print(
        "PASS collision-material-policy "
        f"areas={acceptance['areas']} cells={acceptance['cells']} "
        f"solid={acceptance['solid_cells']} "
        f"doors={acceptance['door_cells']} "
        f"walkable={acceptance['walkable_cells']} "
        f"mismatched={acceptance['mismatched_cells']} "
        f"shared={','.join(acceptance['shared_materials']) or 'none'} "
        f"archive={archive}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
