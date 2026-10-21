#!/usr/bin/env python3
"""Validate reusable authored-area visits and their runtime evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
from pathlib import PurePosixPath
import re
import subprocess
import sys
import tarfile
import tempfile
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "document",
    "area",
    "selection",
    "visits",
    "persistence",
    "captures",
    "native_test",
}
AREA_KEYS = {"id", "index", "columns", "rows", "map_sha256"}
SELECTION_KEYS = {
    "precedence",
    "durable_inputs",
    "dialogue_id",
    "first_aftermath_stage",
}
VISIT_KEYS = {
    "id",
    "minimum_stage",
    "maximum_stage",
    "required_dialogue",
    "required_choice",
    "actor_dialogue",
    "presentation",
    "population_mask",
    "inspect_message",
    "render_capture",
}
PERSISTENCE_KEYS = {
    "save_version",
    "new_save_fields",
    "save_version_change",
    "visit_state_is_derived",
    "leave_reenter_invariant",
    "save_load_invariant",
}
CAPTURE_KEYS = {
    "width",
    "height",
    "visit_ids",
    "crc32",
    "all_distinct",
    "nix_logic_only",
}
NATIVE_KEYS = {
    "command",
    "visits",
    "active_visits",
    "aftermath_visits",
    "rejection_checks",
    "actor_checks",
    "message_checks",
    "transition_checks",
    "save_roundtrips",
    "render_captures",
    "save_version",
    "deterministic_process_pairs",
    "archive_support_files",
    "invalid_schema_rejection",
}

BASELINE_MESSAGE = (
    "Relay condensers hum beneath hand-painted warding knots."
)
DESTROYED_MESSAGE = (
    "Dead pumps sit under emergency braces while crews work the "
    "terraces by hand."
)
REWRITTEN_MESSAGE = (
    "Live pumps carry warning lamps for the swarm's isolated local "
    "channel."
)
MANUAL_MESSAGE = (
    "A hand-built switchboard runs the pumps without relationship "
    "telemetry."
)
EXPECTED_AREA = {
    "id": "brine-ward",
    "index": 3,
    "columns": 20,
    "rows": 16,
    "map_sha256": (
        "175d5b12cdd09c8be0536f1b9f77cf2e45b016c7d8c43447b793134f61674647"
    ),
}
EXPECTED_SELECTION = {
    "precedence": ["stage-and-dialogue", "stage", "fallback"],
    "durable_inputs": [
        "mission_stage",
        "dialogue_flags",
        "dialogue_choice_history",
    ],
    "dialogue_id": 8,
    "first_aftermath_stage": 9,
}
EXPECTED_VISITS = [
    {
        "id": "baseline",
        "minimum_stage": 0,
        "maximum_stage": 12,
        "required_dialogue": -1,
        "required_choice": -1,
        "actor_dialogue": -1,
        "presentation": "baseline",
        "population_mask": 0,
        "inspect_message": BASELINE_MESSAGE,
        "render_capture": True,
    },
    {
        "id": "nix-on-deck",
        "minimum_stage": 3,
        "maximum_stage": 3,
        "required_dialogue": -1,
        "required_choice": -1,
        "actor_dialogue": 3,
        "presentation": "active",
        "population_mask": 1,
        "inspect_message": BASELINE_MESSAGE,
        "render_capture": False,
    },
    {
        "id": "patch-on-deck",
        "minimum_stage": 8,
        "maximum_stage": 8,
        "required_dialogue": -1,
        "required_choice": -1,
        "actor_dialogue": 8,
        "presentation": "active",
        "population_mask": 3,
        "inspect_message": BASELINE_MESSAGE,
        "render_capture": True,
    },
    {
        "id": "swarm-destroyed",
        "minimum_stage": 9,
        "maximum_stage": 12,
        "required_dialogue": 8,
        "required_choice": 0,
        "actor_dialogue": -1,
        "presentation": "disrupted",
        "population_mask": 5,
        "inspect_message": DESTROYED_MESSAGE,
        "render_capture": True,
    },
    {
        "id": "swarm-rewritten",
        "minimum_stage": 9,
        "maximum_stage": 12,
        "required_dialogue": 8,
        "required_choice": 1,
        "actor_dialogue": -1,
        "presentation": "monitored",
        "population_mask": 10,
        "inspect_message": REWRITTEN_MESSAGE,
        "render_capture": True,
    },
    {
        "id": "manual-control",
        "minimum_stage": 9,
        "maximum_stage": 12,
        "required_dialogue": 8,
        "required_choice": 2,
        "actor_dialogue": -1,
        "presentation": "manual",
        "population_mask": 15,
        "inspect_message": MANUAL_MESSAGE,
        "render_capture": True,
    },
]
EXPECTED_PERSISTENCE = {
    "save_version": 17,
    "new_save_fields": 0,
    "save_version_change": False,
    "visit_state_is_derived": True,
    "leave_reenter_invariant": True,
    "save_load_invariant": True,
}
EXPECTED_CAPTURES = {
    "width": 960,
    "height": 540,
    "visit_ids": [
        "baseline",
        "patch-on-deck",
        "swarm-destroyed",
        "swarm-rewritten",
        "manual-control",
    ],
    "crc32": [
        "41e04f35",
        "716dcee1",
        "dab3c43d",
        "11a8936c",
        "b129fe65",
    ],
    "all_distinct": True,
    "nix_logic_only": True,
}
EXPECTED_NATIVE = {
    "command": "--area-revisit-test FILE",
    "visits": 6,
    "active_visits": 2,
    "aftermath_visits": 3,
    "rejection_checks": 2,
    "actor_checks": 6,
    "message_checks": 6,
    "transition_checks": 6,
    "save_roundtrips": 6,
    "render_captures": 5,
    "save_version": 17,
    "deterministic_process_pairs": 2,
    "archive_support_files": 2,
    "invalid_schema_rejection": True,
}
SUPPORT_PATHS = (
    "docs/area-revisits.md",
    "packaging/area-revisit-policy.json",
)
EXPECTED_REPLAY_OUTPUT = (
    "PASS area-revisit visits=6 active=2 aftermath=3 rejections=2 "
    "actors=6 messages=6 transitions=6 roundtrips=6 renders=5 "
    "hashes=41e04f35,716dcee1,dab3c43d,11a8936c,b129fe65 "
    "save=v17\n"
)
PRESENTATION_CONSTANTS = {
    "baseline": "CHUM_AREA_VISIT_PRESENTATION_BASELINE",
    "active": "CHUM_AREA_VISIT_PRESENTATION_ACTIVE",
    "disrupted": "CHUM_AREA_VISIT_PRESENTATION_DISRUPTED",
    "monitored": "CHUM_AREA_VISIT_PRESENTATION_MONITORED",
    "manual": "CHUM_AREA_VISIT_PRESENTATION_MANUAL",
}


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
            f"{label} keys differ: missing={sorted(keys - actual)} "
            f"extra={sorted(actual - keys)}"
        )
    return value


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing[0]}")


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
        character = source[index]
        if quote:
            if escaped:
                escaped = False
            elif character == "\\":
                escaped = True
            elif character == quote:
                quote = ""
        elif character in {'"', "'"}:
            quote = character
        elif character == "{":
            depth += 1
        elif character == "}":
            depth -= 1
            if depth == 0:
                return source[offset:index + 1]
    fail(f"function body is unterminated: {marker}")


def authored_visit(expected: dict[str, Any]) -> dict[str, Any]:
    result: dict[str, Any] = {
        "id": expected["id"],
        "minimum_stage": expected["minimum_stage"],
        "maximum_stage": expected["maximum_stage"],
        "presentation": expected["presentation"],
        "population_mask": expected["population_mask"],
        "action_messages": [],
    }
    if expected["required_dialogue"] >= 0:
        result["required_dialogue"] = "patch-swarm-plan"
        result["required_choice"] = expected["required_choice"]
    if expected["inspect_message"] != BASELINE_MESSAGE:
        result["action_messages"] = [
            {
                "action": "brine-ward-inspect",
                "message": expected["inspect_message"],
            }
        ]
    return result


def validate_campaign(campaign: object) -> None:
    if not isinstance(campaign, dict):
        fail("campaign must be an object")
    areas = campaign.get("areas")
    dialogues = campaign.get("dialogues")
    missions = campaign.get("missions")
    if not isinstance(areas, list) or len(areas) <= EXPECTED_AREA["index"]:
        fail("campaign area inventory differs")
    area = areas[EXPECTED_AREA["index"]]
    if not isinstance(area, dict) or area.get("id") != EXPECTED_AREA["id"]:
        fail("Brine Ward stable area index differs")
    rows = area.get("map")
    if (
        not isinstance(rows, list)
        or len(rows) != EXPECTED_AREA["rows"]
        or any(
            not isinstance(row, str)
            or len(row) != EXPECTED_AREA["columns"]
            for row in rows
        )
    ):
        fail("Brine Ward authored map geometry differs")
    digest = hashlib.sha256("\n".join(rows).encode("utf-8")).hexdigest()
    if digest != EXPECTED_AREA["map_sha256"]:
        fail("Brine Ward authored map changed across the revisit contract")

    actions = area.get("actions")
    if not isinstance(actions, list):
        fail("Brine Ward actions must be an array")
    by_action = {
        action.get("id"): action
        for action in actions
        if isinstance(action, dict)
    }
    inspect = by_action.get("brine-ward-inspect")
    if not isinstance(inspect, dict) or inspect.get("message") != (
        BASELINE_MESSAGE
    ):
        fail("Brine Ward baseline inspect message differs")

    visits = area.get("visits")
    if not isinstance(visits, list) or len(visits) != len(EXPECTED_VISITS):
        fail("Brine Ward authored visit inventory differs")
    visit_ids = [
        visit.get("id") if isinstance(visit, dict) else None
        for visit in visits
    ]
    if len(set(visit_ids)) != len(visit_ids):
        fail("Brine Ward authored visit IDs are not unique")
    if visit_ids[-1] != "baseline":
        fail("Brine Ward fallback visit must follow specific visits")
    by_visit = {
        visit["id"]: visit
        for visit in visits
        if isinstance(visit, dict) and isinstance(visit.get("id"), str)
    }
    for expected in EXPECTED_VISITS:
        actual = by_visit.get(expected["id"])
        if actual != authored_visit(expected):
            fail(f"authored visit differs: {expected['id']}")

    if not isinstance(dialogues, list) or len(dialogues) <= 8:
        fail("campaign dialogue inventory differs")
    expected_dialogues = (
        (3, "nix-bell", "NIX BELL"),
        (8, "patch-swarm-plan", "PATCH"),
    )
    for index, identifier, speaker in expected_dialogues:
        dialogue = dialogues[index]
        if (
            not isinstance(dialogue, dict)
            or dialogue.get("id") != identifier
            or dialogue.get("speaker") != speaker
            or dialogue.get("area") != EXPECTED_AREA["index"]
        ):
            fail(f"Brine Ward actor dialogue differs: {identifier}")
    choices = dialogues[8].get("choices")
    if not isinstance(choices, list) or len(choices) != 3:
        fail("Brine Ward aftermath choice inventory differs")

    if not isinstance(missions, list) or len(missions) <= 8:
        fail("campaign mission inventory differs")
    for index in (3, 8):
        mission = missions[index]
        if (
            not isinstance(mission, dict)
            or mission.get("target_area") != EXPECTED_AREA["index"]
        ):
            fail(f"mission {index} no longer revisits Brine Ward")


def validate(
    policy: object,
    campaign: object,
    *,
    compiler_source: str,
    header: str,
    content_source: str,
    game_source: str,
    render_source: str,
    main_source: str,
    document: str,
    save_policy: object,
) -> dict[str, int]:
    checked = exact_object(policy, ROOT_KEYS, "area revisit policy")
    if checked["schema_version"] != 1:
        fail("area revisit policy schema must be 1")
    if checked["requirement_id"] != "CR-WORLD-005":
        fail("area revisit requirement ID differs")
    if checked["document"] != "docs/area-revisits.md":
        fail("area revisit document path differs")

    area = exact_object(checked["area"], AREA_KEYS, "area contract")
    selection = exact_object(
        checked["selection"], SELECTION_KEYS, "selection contract"
    )
    persistence = exact_object(
        checked["persistence"], PERSISTENCE_KEYS, "persistence contract"
    )
    captures = exact_object(
        checked["captures"], CAPTURE_KEYS, "capture contract"
    )
    native = exact_object(
        checked["native_test"], NATIVE_KEYS, "native-test contract"
    )
    if area != EXPECTED_AREA:
        fail("area revisit geometry contract differs")
    if selection != EXPECTED_SELECTION:
        fail("area revisit selection contract differs")
    if persistence != EXPECTED_PERSISTENCE:
        fail("area revisit persistence contract differs")
    if captures != EXPECTED_CAPTURES:
        fail("area revisit capture contract differs")
    if native != EXPECTED_NATIVE:
        fail("area revisit native-test contract differs")

    raw_visits = checked["visits"]
    if not isinstance(raw_visits, list) or len(raw_visits) != 6:
        fail("area revisit policy must contain six visits")
    visits = [
        exact_object(value, VISIT_KEYS, f"visit {index}")
        for index, value in enumerate(raw_visits)
    ]
    if visits != EXPECTED_VISITS:
        fail("area revisit visit contract differs")
    if len({visit["population_mask"] for visit in visits}) != 6:
        fail("area revisit population masks must be distinct")
    aftermath_messages = {
        visit["inspect_message"]
        for visit in visits
        if visit["required_dialogue"] == 8
    }
    if len(aftermath_messages) != 3:
        fail("area revisit aftermath messages must be distinct")

    validate_campaign(campaign)

    require_tokens(
        compiler_source,
        (
            "AREA_VISIT_COUNT = 6",
            "AREA_VISIT_MAX_PER_AREA = 8",
            "AREA_VISIT_ACTION_MESSAGE_MAX = 4",
            "AREA_VISIT_REQUIRED_FIELDS",
            "AREA_VISIT_OPTIONAL_FIELDS",
            "AREA_VISIT_ACTION_MESSAGE_FIELDS = frozenset",
            '"required_dialogue", "required_choice"',
            "CHUM_GENERATED_AREA_VISITS_",
        ),
        "area visit content compiler",
    )
    require_tokens(
        header,
        (
            "#define CHUM_AREA_VISIT_COUNT 6",
            "#define CHUM_AREA_VISIT_MAX_PER_AREA 8",
            "#define CHUM_AREA_VISIT_ACTION_MESSAGE_MAX 4",
            "#define GAME_EXPECTED_AREA_REVISIT_BASELINE_CRC "
            "UINT32_C(0x41e04f35)",
            "#define GAME_EXPECTED_AREA_REVISIT_PATCH_CRC "
            "UINT32_C(0x716dcee1)",
            "#define GAME_EXPECTED_AREA_REVISIT_DESTROYED_CRC "
            "UINT32_C(0xdab3c43d)",
            "#define GAME_EXPECTED_AREA_REVISIT_REWRITTEN_CRC "
            "UINT32_C(0x11a8936c)",
            "#define GAME_EXPECTED_AREA_REVISIT_MANUAL_CRC "
            "UINT32_C(0xb129fe65)",
            "typedef enum chum_area_visit_presentation",
            "CHUM_AREA_VISIT_PRESENTATION_COUNT = 5",
            "typedef struct chum_area_visit_action_message",
            "typedef struct chum_area_visit",
            "const chum_area_visit *visits;",
            "size_t visit_count;",
            "game_area_visit(",
            "game_area_action_message(",
            "game_area_actor_visible(",
        ),
        "area visit public API",
    )
    for constant in PRESENTATION_CONSTANTS.values():
        if constant not in header:
            fail(f"area visit presentation is missing: {constant}")

    require_tokens(
        content_source,
        (
            "CHUM_AREA_VISIT_MAX_PER_AREA",
            "CHUM_AREA_VISIT_ACTION_MESSAGE_MAX",
            "CHUM_AREA_VISIT_POPULATION_MAX",
            "area_visit_count != (size_t)CHUM_AREA_VISIT_COUNT",
            '"compiled area visit fallback invalid"',
        ),
        "area visit runtime validation",
    )

    selector = function_body(game_source, "game_area_visit(")
    require_tokens(
        selector,
        (
            "area->visit_count",
            "game->mission_stage < visit->minimum_stage",
            "game->mission_stage > visit->maximum_stage",
            "game_dialogue_recorded_choice(",
            "visit->required_choice",
            "return visit;",
        ),
        "derived area visit selector",
    )
    if re.search(r"game->\w+\s*=(?!=)", selector):
        fail("derived area visit selector mutates durable state")

    action_message = function_body(
        game_source, "game_area_action_message("
    )
    require_tokens(
        action_message,
        (
            "game_area_visit(game, game->area_id)",
            "visit->action_message_count",
            "visit->action_messages[message_index].action_index",
            "return action->message;",
        ),
        "area visit action-message routing",
    )
    if action_message.count("return action->message;") != 4:
        fail("area visit action-message routing lost a baseline fallback")
    actor_visible = function_body(
        game_source, "game_area_actor_visible("
    )
    require_tokens(
        actor_visible,
        (
            "CHUM_AREA_EFFECT_CONTACT",
            "CHUM_AREA_EFFECT_DIALOGUE",
            "action->target_id == game->mission_stage",
        ),
        "area visit actor visibility",
    )
    require_tokens(
        game_source,
        (
            "set_message(game, game_area_action_message(game, action))",
            "game_dialogue_recorded_choice",
            "#define GAME_SAVE_VERSION UINT32_C(17)",
        ),
        "area visit runtime integration",
    )

    require_tokens(
        render_source,
        (
            "game_area_visit(",
            "game_area_actor_visible(",
            "visit->presentation",
            "visit->population_mask",
            "CHUM_AREA_VISIT_PRESENTATION_DISRUPTED",
            "CHUM_AREA_VISIT_PRESENTATION_MONITORED",
            "CHUM_AREA_VISIT_PRESENTATION_MANUAL",
        ),
        "area revisit presentation",
    )

    replay = function_body(main_source, "int area_revisit_test(")
    require_tokens(
        replay,
        (
            "game_area_visit(",
            "game_area_action_message(",
            "game_area_actor_visible(",
            "area_revisit_roundtrip(",
            "game_move(",
            "accessibility_capture(",
            "accessibility_render_hash(",
            "hashes[index] != repeated",
            "hashes[index] == hashes[other]",
            '"PASS area-revisit visits=6 active=2 aftermath=3 rejections=2 "',
        ) + tuple(EXPECTED_CAPTURES["visit_ids"]),
        "area revisit native replay",
    )
    capture_match = re.search(
        r"static const char \*const capture_names\[5\] = \{"
        r"(.*?)\};",
        replay,
        re.DOTALL,
    )
    if capture_match is None or re.findall(
        r'"([^"\\]+)"', capture_match.group(1)
    ) != EXPECTED_CAPTURES["visit_ids"]:
        fail("area revisit native capture names differ")
    roundtrip = function_body(
        main_source, "static bool area_revisit_roundtrip("
    )
    require_tokens(
        roundtrip,
        (
            "game_save_encode(",
            "game_save_decode(",
            "memcmp(first, second, sizeof first)",
            "before->presentation == after->presentation",
            "before->population_mask == after->population_mask",
        ),
        "area revisit save/load replay",
    )
    require_tokens(
        main_source,
        (
            "AREA_REVISIT_FIXTURE_COUNT = 6",
            'strcmp(argv[1], "--area-revisit-test") == 0',
            "return area_revisit_test(argv[2]);",
        ),
        "area revisit command routing",
    )

    if not isinstance(save_policy, dict):
        fail("save boundary policy must be an object")
    save = save_policy
    save_format = save.get("format")
    if not isinstance(save_format, dict) or save_format.get(
        "current_version"
    ) != 17:
        fail("area revisits require the unchanged version-17 save boundary")
    categories = save.get("state_categories")
    if not isinstance(categories, dict):
        fail("save state categories must be an object")
    durable = {
        field
        for fields in categories.values()
        if isinstance(fields, list)
        for field in fields
        if isinstance(field, str)
    }
    missing_inputs = set(EXPECTED_SELECTION["durable_inputs"]) - durable
    if missing_inputs:
        fail(f"save boundary omits visit inputs: {sorted(missing_inputs)}")
    forbidden = {
        "area_visit",
        "area_visit_id",
        "area_visit_presentation",
        "area_visit_population_mask",
        "visit_id",
        "visit_presentation",
        "population_mask",
    }
    if durable & forbidden:
        fail("derived area visit state entered the save boundary")

    require_tokens(
        document,
        (
            "20 by 16",
            "version-17",
            "adds no save field",
            "--area-revisit-test FILE",
            "leave-and-re-enter invariance",
            "save-and-load invariance",
        ) + tuple(visit["id"] for visit in visits),
        "area revisit guide",
    )
    require_tokens(
        document,
        tuple(EXPECTED_CAPTURES["crc32"]),
        "area revisit capture hashes",
    )

    return {
        "visits": len(visits),
        "aftermaths": 3,
        "actors": 2,
        "action_overrides": 3,
        "captures": len(captures["visit_ids"]),
        "durable_inputs": len(selection["durable_inputs"]),
    }


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        fail(f"cannot read {label}: {error}")


def parse_replay_counts(output: str) -> dict[str, int]:
    prefix = "PASS area-revisit "
    if not output.startswith(prefix) or not output.endswith("\n"):
        fail("area revisit replay output shape differs")
    fields = output[len(prefix):-1].split()
    values: dict[str, str] = {}
    for field in fields:
        if field.count("=") != 1:
            fail("area revisit replay output field differs")
        name, raw_value = field.split("=", 1)
        if not name or name in values:
            fail("area revisit replay output field differs")
        values[name] = raw_value
    expected = {
        "visits": str(EXPECTED_NATIVE["visits"]),
        "active": str(EXPECTED_NATIVE["active_visits"]),
        "aftermath": str(EXPECTED_NATIVE["aftermath_visits"]),
        "rejections": str(EXPECTED_NATIVE["rejection_checks"]),
        "actors": str(EXPECTED_NATIVE["actor_checks"]),
        "messages": str(EXPECTED_NATIVE["message_checks"]),
        "transitions": str(EXPECTED_NATIVE["transition_checks"]),
        "roundtrips": str(EXPECTED_NATIVE["save_roundtrips"]),
        "renders": str(EXPECTED_NATIVE["render_captures"]),
        "hashes": ",".join(EXPECTED_CAPTURES["crc32"]),
        "save": f"v{EXPECTED_NATIVE['save_version']}",
    }
    if values != expected:
        fail(
            "area revisit replay counts differ: "
            f"expected={expected} actual={values}"
        )
    if output != EXPECTED_REPLAY_OUTPUT:
        fail("area revisit replay output field order differs")
    return {
        name: int(value)
        for name, value in values.items()
        if value.isdecimal()
    }


def replay_capture_inventory(base_path: Path) -> dict[str, str]:
    expected_paths = {
        visit_id: Path(f"{base_path}.{visit_id}.ppm")
        for visit_id in EXPECTED_CAPTURES["visit_ids"]
    }
    actual_paths = set(base_path.parent.glob(f"{base_path.name}.*.ppm"))
    if actual_paths != set(expected_paths.values()):
        fail("area revisit capture inventory differs")
    digests: dict[str, str] = {}
    expected_header = (
        f"P6\n{EXPECTED_CAPTURES['width']} "
        f"{EXPECTED_CAPTURES['height']}\n255\n"
    ).encode("ascii")
    for visit_id, path in expected_paths.items():
        try:
            payload = path.read_bytes()
        except OSError as error:
            fail(f"cannot read area revisit capture {visit_id}: {error}")
        if not payload.startswith(expected_header):
            fail(f"area revisit capture geometry differs: {visit_id}")
        digests[visit_id] = hashlib.sha256(payload).hexdigest()
    if len(set(digests.values())) != len(digests):
        fail("area revisit render captures are not all distinct")
    return digests


def run_replay(
    binary: Path, environment_label: str
) -> tuple[str, dict[str, str]]:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"area revisit binary does not exist: {binary}")
    try:
        if executable.read_bytes()[:4] != b"\x7fELF":
            fail("area revisit replay requires a native ELF binary")
    except OSError as error:
        fail(f"cannot read area revisit binary: {error}")
    environment = os.environ.copy()
    asset_root = next(
        (
            candidate
            for candidate in (executable.parent, executable.parent.parent)
            if (candidate / "assets/graphics/manifest.json").is_file()
        ),
        None,
    )
    if asset_root is None:
        fail("area revisit replay cannot locate packaged graphics")
    environment.update(
        {
            "USER": f"revisit-{environment_label}",
            "LOGNAME": f"revisit-{environment_label}",
            "HOSTNAME": f"revisit-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": str(asset_root.resolve()),
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-area-revisit-{environment_label}-"
    ) as directory:
        base_path = Path(directory) / "area-revisits"
        completed = subprocess.run(
            [str(executable), "--area-revisit-test", str(base_path)],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
        if completed.returncode != 0:
            fail(
                "area revisit replay failed: "
                f"{completed.stderr.strip() or completed.stdout.strip()}"
            )
        if completed.stderr:
            fail("area revisit replay wrote unexpected stderr")
        parse_replay_counts(completed.stdout)
        captures = replay_capture_inventory(base_path)
    return completed.stdout, captures


def verify_binary_replays(binary: Path) -> None:
    first_output, first_captures = run_replay(binary, "alpha")
    second_output, second_captures = run_replay(binary, "beta")
    if first_output != second_output or first_captures != second_captures:
        fail("area revisit process replays are not byte-identical")


def verify_archive(
    archive_path: Path, root: Path, binary: Path | None
) -> int:
    try:
        archive = tarfile.open(archive_path, mode="r:gz")
    except (OSError, tarfile.TarError) as error:
        fail(f"cannot read area revisit release archive: {error}")
    with archive:
        files = [member for member in archive.getmembers() if member.isfile()]
        prefixes = {
            PurePosixPath(member.name).parts[0]
            for member in files
            if PurePosixPath(member.name).parts
        }
        if len(prefixes) != 1:
            fail("release archive does not have one area revisit prefix")
        prefix = next(iter(prefixes))
        members = {member.name: member for member in files}
        for relative in SUPPORT_PATHS:
            name = (PurePosixPath(prefix) / relative).as_posix()
            member = members.get(name)
            if member is None:
                fail(f"release archive omits area revisit support: {relative}")
            stream = archive.extractfile(member)
            if stream is None or stream.read() != (root / relative).read_bytes():
                fail(f"release area revisit support differs: {relative}")

        binary_name = (PurePosixPath(prefix) / "chumrunner").as_posix()
        packaged = members.get(binary_name)
        if packaged is None or packaged.mode & 0o111 == 0:
            fail("release archive omits executable area revisit binary")
        stream = archive.extractfile(packaged)
        if stream is None:
            fail("release area revisit binary cannot be read")
        packaged_bytes = stream.read()
        if binary is not None and packaged_bytes != binary.resolve().read_bytes():
            fail("release area revisit binary differs from the gated binary")

    return len(SUPPORT_PATHS)


def load_inputs(root: Path) -> dict[str, object]:
    return {
        "campaign": load_json(
            root / "content/campaign.json", "campaign content"
        ),
        "compiler_source": (
            root / "tools/compile_game_content.py"
        ).read_text(encoding="utf-8"),
        "header": (root / "src/game.h").read_text(encoding="utf-8"),
        "content_source": (root / "src/content.c").read_text(
            encoding="utf-8"
        ),
        "game_source": read_source(root, "src/game.c"),
        "render_source": read_source(root, "src/render.c"),
        "main_source": read_source(root, "src/main.c"),
        "document": (
            root / "docs/area-revisits.md"
        ).read_text(encoding="utf-8"),
        "save_policy": load_json(
            root / "packaging/save-boundary-policy.json",
            "save boundary policy",
        ),
    }


def main() -> int:
    default_root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", nargs="?", type=Path)
    parser.add_argument(
        "--root", "--project-root", dest="root", type=Path,
        default=default_root,
    )
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.root.resolve()
    policy_path = (
        args.policy
        if args.policy is not None
        else root / "packaging/area-revisit-policy.json"
    )
    try:
        counts = validate(
            load_json(policy_path, "area revisit policy"),
            **load_inputs(root),
        )
        if args.binary is not None:
            verify_binary_replays(args.binary)
        archive_support = 0
        if args.archive is not None:
            archive_support = verify_archive(
                args.archive, root, args.binary
            )
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL area-revisit-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS area-revisit-policy "
        f"visits={counts['visits']} aftermaths={counts['aftermaths']} "
        f"actors={counts['actors']} overrides={counts['action_overrides']} "
        f"captures={counts['captures']} "
        f"durable-inputs={counts['durable_inputs']} "
        f"archive={archive_support}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
