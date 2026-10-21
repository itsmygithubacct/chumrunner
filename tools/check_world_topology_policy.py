#!/usr/bin/env python3
"""Validate the connected world-topology and traversal-gate contract."""

from __future__ import annotations

import argparse
from collections import deque
import json
from pathlib import Path
import re
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "root_area",
    "stable_prefix",
    "node_classes",
    "appended_nodes",
    "gate_classes",
    "graph",
    "native_test",
}
PREFIX_KEYS = {"kind", "count", "ids"}
NODE_CLASS_KEYS = {"kind", "count"}
APPENDED_KEYS = {"id", "kind", "district"}
GATE_CLASS_KEYS = {"kind", "early_rejection"}
GRAPH_KEYS = {
    "areas",
    "directed_links",
    "portal_tile",
    "bidirectional",
    "connected",
    "interior_travel_hours",
    "district_travel_hours",
}
NATIVE_KEYS = {
    "function",
    "command",
    "make_target",
    "visited_nodes",
    "directed_links",
    "gate_rejections",
    "roundtrips",
}
EXPECTED_PREFIX = {
    "kind": "exterior",
    "count": 8,
    "ids": [
        "null-market",
        "azure-transit",
        "kestrel-lab",
        "brine-ward",
        "sump-gardens",
        "cinder-steps",
        "pale-quarter",
        "glassbank",
    ],
}
EXPECTED_NODE_CLASSES = [
    {"kind": "exterior", "count": 8},
    {"kind": "public-interior", "count": 20},
    {"kind": "restricted-interior", "count": 1},
    {"kind": "mission-instance", "count": 1},
]
EXPECTED_APPENDED = [
    {
        "id": "mara-back-room",
        "kind": "public-interior",
        "district": "null-market",
    },
    {
        "id": "kestrel-quarantine",
        "kind": "restricted-interior",
        "district": "kestrel-lab",
    },
    {
        "id": "mercy-protocol-ward",
        "kind": "mission-instance",
        "district": "kestrel-lab",
    },
    {
        "id": "purl-exchange",
        "kind": "public-interior",
        "district": "null-market",
    },
    {
        "id": "ro-ferry-office",
        "kind": "public-interior",
        "district": "null-market",
    },
    {
        "id": "rook-ready-room",
        "kind": "public-interior",
        "district": "null-market",
    },
    {
        "id": "static-signal-booth",
        "kind": "public-interior",
        "district": "azure-transit",
    },
    {
        "id": "razor-counterroom",
        "kind": "public-interior",
        "district": "azure-transit",
    },
    {
        "id": "pale-clinic",
        "kind": "public-interior",
        "district": "kestrel-lab",
    },
    {
        "id": "nine-deck-workshop",
        "kind": "public-interior",
        "district": "kestrel-lab",
    },
    {
        "id": "nix-dispatch",
        "kind": "public-interior",
        "district": "brine-ward",
    },
    {
        "id": "sorrel-ferry-office",
        "kind": "public-interior",
        "district": "brine-ward",
    },
    {
        "id": "edda-coop-hall",
        "kind": "public-interior",
        "district": "sump-gardens",
    },
    {
        "id": "aven-listening-room",
        "kind": "public-interior",
        "district": "sump-gardens",
    },
    {
        "id": "finch-contract-office",
        "kind": "public-interior",
        "district": "cinder-steps",
    },
    {
        "id": "tess-armory",
        "kind": "public-interior",
        "district": "cinder-steps",
    },
    {
        "id": "anja-research-suite",
        "kind": "public-interior",
        "district": "pale-quarter",
    },
    {
        "id": "ibis-archive",
        "kind": "public-interior",
        "district": "pale-quarter",
    },
    {
        "id": "jori-clinic",
        "kind": "public-interior",
        "district": "pale-quarter",
    },
    {
        "id": "voss-liaison-office",
        "kind": "public-interior",
        "district": "glassbank",
    },
    {
        "id": "noma-augmentation-clinic",
        "kind": "public-interior",
        "district": "glassbank",
    },
    {
        "id": "sol-quay-terminal",
        "kind": "public-interior",
        "district": "glassbank",
    },
]
EXPECTED_GATES = [
    {"kind": "open", "early_rejection": False},
    {"kind": "mapped", "early_rejection": True},
    {"kind": "mission-stage", "early_rejection": True},
    {"kind": "active-mission", "early_rejection": True},
]
EXPECTED_GRAPH = {
    "areas": 30,
    "directed_links": 58,
    "portal_tile": "I",
    "bidirectional": True,
    "connected": True,
    "interior_travel_hours": 0,
    "district_travel_hours": 1,
}
EXPECTED_NATIVE = {
    "function": "game_world_topology_selftest",
    "command": "--world-topology-test",
    "make_target": "test-world-topology",
    "visited_nodes": 30,
    "directed_links": 58,
    "gate_rejections": 3,
    "roundtrips": 1,
}


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    if set(value) != keys:
        fail(
            f"{label} fields differ: "
            f"missing={sorted(keys - set(value))} "
            f"extra={sorted(set(value) - keys)}"
        )
    return value


def exact_list(
    value: object,
    expected: list[dict[str, object]],
    keys: set[str],
    label: str,
) -> list[dict[str, Any]]:
    if not isinstance(value, list) or len(value) != len(expected):
        fail(f"{label} count differs")
    checked = [
        exact_object(record, keys, f"{label} {index}")
        for index, record in enumerate(value)
    ]
    if checked != expected:
        fail(f"{label} contract differs")
    return checked


def function_body(source: str, marker: str) -> str:
    offset = source.find(marker)
    if offset < 0:
        fail(f"function is missing: {marker}")
    start = source.find("{", offset)
    if start < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    quote = ""
    escaped = False
    for index in range(start, len(source)):
        char = source[index]
        if quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = ""
        elif char in {'"', "'"}:
            quote = char
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def validate(
    policy: object,
    campaign: object,
    *,
    header: str,
    game_source: str,
    main_source: str,
    makefile: str,
    readme: str,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "world topology policy")
    if checked["schema_version"] != 1:
        fail("schema_version must be 1")
    if checked["requirement_id"] != "CR-WORLD-001":
        fail("requirement_id must be CR-WORLD-001")
    if checked["root_area"] != "null-market":
        fail("root_area must be null-market")

    prefix = exact_object(
        checked["stable_prefix"], PREFIX_KEYS, "stable_prefix"
    )
    if prefix != EXPECTED_PREFIX:
        fail("stable exterior prefix differs")
    exact_list(
        checked["node_classes"],
        EXPECTED_NODE_CLASSES,
        NODE_CLASS_KEYS,
        "node_classes",
    )
    exact_list(
        checked["appended_nodes"],
        EXPECTED_APPENDED,
        APPENDED_KEYS,
        "appended_nodes",
    )
    exact_list(
        checked["gate_classes"],
        EXPECTED_GATES,
        GATE_CLASS_KEYS,
        "gate_classes",
    )
    graph = exact_object(checked["graph"], GRAPH_KEYS, "graph")
    if graph != EXPECTED_GRAPH:
        fail("graph contract differs")
    native = exact_object(
        checked["native_test"], NATIVE_KEYS, "native_test"
    )
    if native != EXPECTED_NATIVE:
        fail("native traversal contract differs")

    if not isinstance(campaign, dict):
        fail("campaign must be an object")
    areas = campaign.get("areas")
    if not isinstance(areas, list) or len(areas) != graph["areas"]:
        fail("campaign area count differs")
    if [area.get("id") for area in areas[:8]] != prefix["ids"]:
        fail("campaign stable exterior prefix differs")
    if [
        {
            "id": area.get("id"),
            "kind": area.get("kind"),
            "district": area.get("district"),
        }
        for area in areas[8:]
    ] != EXPECTED_APPENDED:
        fail("campaign appended topology nodes differ")
    identifiers = [area.get("id") for area in areas]
    if not all(isinstance(identifier, str) for identifier in identifiers):
        fail("campaign areas require IDs")
    area_index = {
        identifier: index
        for index, identifier in enumerate(identifiers)
    }
    if len(area_index) != len(areas):
        fail("campaign area IDs are not unique")

    kind_counts = {
        node["kind"]: 0
        for node in EXPECTED_NODE_CLASSES
    }
    gates: set[str] = set()
    edges: set[tuple[int, int]] = set()
    directed_links = 0
    for source_id, area in enumerate(areas):
        if not isinstance(area, dict):
            fail(f"campaign area {source_id} must be an object")
        kind = area.get("kind")
        if kind not in kind_counts:
            fail(f"campaign area {source_id} kind is invalid")
        kind_counts[kind] += 1
        rows = area.get("map")
        links = area.get("links")
        if not isinstance(rows, list) or not isinstance(links, list):
            fail(f"campaign area {source_id} omits map or links")
        portal_positions = {
            (x, y)
            for y, row in enumerate(rows)
            if isinstance(row, str)
            for x, tile in enumerate(row)
            if tile in "<>I"
        }
        linked_positions: set[tuple[int, int]] = set()
        for link in links:
            if not isinstance(link, dict):
                fail(f"campaign area {source_id} link is invalid")
            source = link.get("at")
            destination = link.get("destination")
            gate = link.get("gate")
            if (
                not isinstance(source, list)
                or len(source) != 2
                or not all(type(value) is int for value in source)
                or destination not in area_index
                or gate not in {entry["kind"] for entry in EXPECTED_GATES}
            ):
                fail(f"campaign area {source_id} link metadata is invalid")
            linked_positions.add((source[0], source[1]))
            destination_id = area_index[destination]
            edges.add((source_id, destination_id))
            gates.add(gate)
            directed_links += 1
        if portal_positions != linked_positions:
            fail(f"campaign area {source_id} portal/link positions differ")
    if kind_counts != {
        node["kind"]: node["count"]
        for node in EXPECTED_NODE_CLASSES
    }:
        fail("campaign node-class counts differ")
    if gates != {entry["kind"] for entry in EXPECTED_GATES}:
        fail("campaign gate-class coverage differs")
    if directed_links != graph["directed_links"]:
        fail("campaign directed-link count differs")
    if any((destination, source) not in edges for source, destination in edges):
        fail("campaign links are not bidirectional")

    reached = {area_index[checked["root_area"]]}
    pending = deque(reached)
    while pending:
        source = pending.popleft()
        for edge_source, destination in edges:
            if edge_source != source or destination in reached:
                continue
            reached.add(destination)
            pending.append(destination)
    if len(reached) != len(areas):
        fail("campaign topology is disconnected")

    for token in (
        "#define CHUM_DISTRICT_COUNT 8",
        "#define CHUM_AREA_COUNT 30",
        "#define CHUM_AREA_LINK_COUNT 58",
        "typedef enum chum_area_kind",
        "typedef enum chum_area_gate",
        "typedef struct chum_area_link",
        "typedef struct chum_world_topology_report",
        "game_world_topology_selftest(",
    ):
        if token not in header:
            fail(f"runtime topology API is missing: {token}")
    transition = function_body(
        game_source, "static game_event transition_area_link("
    )
    for token in (
        "area_link_allowed(",
        "district_crossing",
        "game_advance_campaign_time(game, 1)",
        "game->map_mask |=",
        "link->destination_area",
    ):
        if token not in transition:
            fail(f"runtime transition evidence is missing: {token}")
    gate_body = function_body(
        game_source, "static bool area_link_allowed("
    )
    for token in (
        "CHUM_AREA_GATE_OPEN",
        "CHUM_AREA_GATE_MAPPED",
        "CHUM_AREA_GATE_MISSION_STAGE",
        "CHUM_AREA_GATE_ACTIVE_MISSION",
    ):
        if token not in gate_body:
            fail(f"runtime gate evidence is missing: {token}")
    selftest = function_body(
        game_source, "bool game_world_topology_selftest("
    )
    for token in (
        "reject_area_link_for_test(",
        "traverse_area_link_for_test(",
        "CHUM_PUBLIC_INTERIOR_AREA",
        "CHUM_RESTRICTED_INTERIOR_AREA",
        "CHUM_MISSION_INSTANCE_AREA",
        "game_save_encode(",
        "game_save_decode(",
        "memcmp(",
    ):
        if token not in selftest:
            fail(f"native traversal evidence is missing: {token}")
    if "int world_topology_test(void)" not in main_source or \
            'strcmp(argv[1], "--world-topology-test")' not in main_source:
        fail("world-topology command is missing")
    if re.search(
        r"^test-world-topology:\s*\$\(BIN\)",
        makefile,
        flags=re.MULTILINE,
    ) is None or "./$(BIN) --world-topology-test" not in makefile:
        fail("world-topology Make target is missing")
    if "$(WORLD_TOPOLOGY_CHECKER)" not in makefile:
        fail("world-topology policy checker is not wired into Make")
    if "public interiors, restricted interiors, and mission instances" not in \
            readme:
        fail("README does not describe the complete world topology")

    return {
        "areas": len(areas),
        "directed_links": directed_links,
        "node_classes": len(kind_counts),
        "gate_classes": len(gates),
        "early_rejections": sum(
            bool(entry["early_rejection"])
            for entry in EXPECTED_GATES
        ),
        "roundtrips": native["roundtrips"],
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    args = parser.parse_args()
    root = args.project_root.resolve()
    policy_path = args.policy
    if not policy_path.is_absolute():
        policy_path = root / policy_path
    try:
        report = validate(
            json.loads(policy_path.read_text(encoding="utf-8")),
            json.loads(
                (root / "content/campaign.json").read_text(
                    encoding="utf-8"
                )
            ),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            main_source=read_source(root, "src/main.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
        )
    except (OSError, UnicodeError, json.JSONDecodeError, ValueError) as error:
        print(f"world topology policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS world-topology-policy "
        f"areas={report['areas']} links={report['directed_links']} "
        f"nodes={report['node_classes']} gates={report['gate_classes']} "
        f"early-rejections={report['early_rejections']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
