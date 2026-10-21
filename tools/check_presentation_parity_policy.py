#!/usr/bin/env python3
"""Validate the presentation and feel parity ledger."""

from __future__ import annotations

import argparse
from collections import Counter
import fnmatch
from fractions import Fraction
import json
from pathlib import Path
import re
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "profile_id",
    "document",
    "companion_profile",
    "source_review",
    "status_vocabulary",
    "requirements",
    "measurable_thresholds",
    "acceptance",
}
ROW_KEYS = {
    "external_evidence",
    "id",
    "priority",
    "requirement",
    "required_evidence",
    "status",
    "evidence",
    "evidence_pointer",
    "make_targets",
    "thresholds",
    "blocker",
    "human_protocol",
    "note",
}
ACCEPTANCE_KEYS = {
    "policy_target",
    "complete_target",
    "complete_target_expected_red",
    "support_files",
}

PROFILE_ID = "chumrunner-presentation-parity"
DOCUMENT = "docs/presentation-parity.md"
POLICY_PATH = "packaging/presentation-parity-policy.json"
COMPANION_PROFILE = "packaging/full-parity-profile.json"
SOURCE_REVIEW = "GENESIS_LOOK_AND_FEEL_PARITY_REVIEW.md section 11"
SUPPORT_PATHS = (DOCUMENT, POLICY_PATH)
POLICY_TARGET = "presentation-parity-policy"
COMPLETE_TARGET = "presentation-parity-complete"
CHECKER_VARIABLE = "$(PRESENTATION_PARITY_CHECKER)"
COMPLETE_FLAG = "--require-complete"

VALID_STATUSES = ("DONE", "PARTIAL", "HUMAN-GATE", "FAIL")
VALID_PRIORITIES = ("P0", "P1")
STATUS_VOCABULARY = {
    "DONE": "Automated evidence exists in this tree and passes.",
    "PARTIAL": (
        "Implementation exists; the stated evidence is incomplete or a "
        "recorded threshold is not met."
    ),
    "HUMAN-GATE": (
        "Closure requires a human protocol that no automated test can "
        "satisfy."
    ),
    "FAIL": "Not satisfied; no qualifying evidence exists.",
}

# id, priority, requirement, required evidence. Transcribed verbatim from
# sections 11.1 and 11.2 so a row cannot be reworded into compliance.
EXPECTED_ROWS: tuple[tuple[str, str, str, str], ...] = (
    (
        "CR-PRESENT-001",
        "P0",
        "The canonical action frame gives at least 75% of its area to "
        "the physical world and no more than 25% to persistent HUD",
        "Layout unit test plus native capture",
    ),
    (
        "CR-PRESENT-002",
        "P0",
        "Major exterior and mission areas scroll for more than two "
        "viewport widths and heights with clamped integer camera "
        "tracking",
        "Deterministic camera route and capture",
    ),
    (
        "CR-PRESENT-003",
        "P0",
        "Shipping world rendering uses layered environment art aligned "
        "with collision",
        "Compiler coverage plus visual/collision fixture",
    ),
    (
        "CR-PRESENT-004",
        "P0",
        "No grid cells, semantic letters, authoring tokens, or debug "
        "markers appear in default play or release captures",
        "Pixel/command-state fixtures and capture review",
    ),
    (
        "CR-PRESENT-005",
        "P0",
        "The complete active party is represented by persistent world "
        "sprites in exploration and combat",
        "Actor draw-count/state test plus capture",
    ),
    (
        "CR-PRESENT-006",
        "P1",
        "All ten recruitable runners have distinct sprite and HUD "
        "identities",
        "Manifest/compiler coverage and silhouette review",
    ),
    (
        "CR-PRESENT-007",
        "P1",
        "All 36 enemy archetypes map to at least twelve readable "
        "visual families",
        "Manifest coverage and encounter contact sheet",
    ),
    (
        "CR-PRESENT-008",
        "P0",
        "The gameplay HUD uses the approved right-rail composition and "
        "contains no routine prose log",
        "Layout assertions and 30-second capture",
    ),
    (
        "CR-PRESENT-009",
        "P0",
        "Dialogue uses a full-screen portrait/text/choice composition "
        "readable at native 1×",
        "Keyboard/controller workflow and capture",
    ),
    (
        "CR-PRESENT-010",
        "P1",
        "Inventory, character, cyberware, hiring, travel, and deck "
        "services use icons, slots, and explicit hierarchy",
        "Workflow captures and native readability audit",
    ),
    (
        "CR-PRESENT-011",
        "P0",
        "Matrix default presentation is embodied, perspective-based, "
        "and visually distinct from the world; the 2D topology is "
        "secondary",
        "Blind classification and workflow capture",
    ),
    (
        "CR-PRESENT-012",
        "P1",
        "Direct-pixel art rules, palette files, and 1× review apply "
        "to tiles, sprites, icons, UI, and runtime cinematics",
        "Asset checker and signed art review",
    ),
    (
        "CR-PRESENT-013",
        "P1",
        "Every area, interaction, runner, enemy, item family, and "
        "Matrix entity resolves to a non-placeholder visual ID",
        "Content compiler and package scan",
    ),
    (
        "CR-PRESENT-014",
        "P1",
        "Cinematics and gameplay share character models, palette "
        "language, font, and material vocabulary",
        "Model-sheet review and transition captures",
    ),
    (
        "CR-PRESENT-015",
        "P0",
        "Store screenshots and trailer are captured from the "
        "qualifying presentation build and show no superseded grid UI",
        "Provenance manifest, revision lock, and capture audit",
    ),
    (
        "CR-FEEL-001",
        "P0",
        "Held directional input produces continuous deterministic "
        "world movement with immediate facing response",
        "DONE mechanically: locked movement policy, native "
        "keyboard/controller fixtures, paired process replay, save-v16 "
        "migration/round trip, and packaged replay; P2 human motion "
        "review remains",
    ),
    (
        "CR-FEEL-002",
        "P0",
        "Strict-profile physical combat begins, resolves, and permits "
        "retreat in the same map used for exploration",
        "End-to-end encounter replay and capture",
    ),
    (
        "CR-FEEL-003",
        "P0",
        "Active runners visibly follow, reposition, attack/support, "
        "react, and become incapacitated under deterministic AI",
        "Party-AI replay and no-HUD capture",
    ),
    (
        "CR-FEEL-004",
        "P0",
        "Attack/action input begins visible and audible feedback "
        "within two 30 Hz simulation ticks",
        "Instrumented latency test",
    ),
    (
        "CR-FEEL-005",
        "P1",
        "Cover, line of sight, doors, alarms, objectives, exits, "
        "terminals, and Matrix jacks are readable from scenery and "
        "animation",
        "No-marker navigation and encounter tests",
    ),
    (
        "CR-FEEL-006",
        "P0",
        "Matrix traversal and conflict use an embodied persona, staged "
        "links, visible ICE, and active program feedback",
        "Complete Matrix run capture",
    ),
    (
        "CR-FEEL-007",
        "P1",
        "Physical, combat, Matrix, dialogue, service, and cinematic "
        "states have distinct, event-synchronized audio signatures",
        "Human mix audit and event coverage",
    ),
    (
        "CR-FEEL-008",
        "P1",
        "Thirty seconds of ordinary play can be understood without "
        "explanatory prose or a visible log",
        "Reference-blind comprehension test",
    ),
    (
        "CR-FEEL-009",
        "P1",
        "Tactical pause, alternate AP mode, reduced motion, high "
        "contrast, and larger text preserve consequences and save "
        "compatibility",
        "Paired mode and accessibility tests",
    ),
    (
        "CR-FEEL-010",
        "P1",
        "At least 80% of a six-to-eight-person reference-aware panel "
        "rates the slice as the same broad design family while "
        "original",
        "Recorded questionnaire and threshold",
    ),
)
EXPECTED_IDS = tuple(row[0] for row in EXPECTED_ROWS)
EXPECTED_ROW_INDEX = {row[0]: row for row in EXPECTED_ROWS}
EXPECTED_THRESHOLD_IDS = (
    "world-hud-frame-split",
    "scroll-extent-viewports",
    "runner-identity-count",
    "enemy-visual-family-count",
    "input-to-feedback-ticks",
    "store-revision-lock",
    "world-layer-text-cells",
    "traversal-prose-lines",
    "identity-atlas-cells",
)

# Store media is claimed in the tree only through a capture manifest that
# make test-store-capture renders again with the build.
STORE_CAPTURE_GLOB = "packaging/store-capture-*.json"
SCAN_ROOTS = (
    "assets",
    "content",
    "docs",
    "locales",
    "packaging",
    "src",
    "tests",
    "tools",
)
# Context prose drawn inside the message bar, and the game predicate that
# limits it to a bounded hold during ordinary traversal.
CONTEXT_DRAWS = ("text_at", "draw_workstation_wrapped")
MESSAGE_GATE = "game_message_visible"
LOG_TOKENS = (
    "combat_log",
    "action_log",
    "message_log",
    "log_lines",
)
C_KEYWORDS = frozenset(
    {"if", "for", "while", "switch", "return", "sizeof", "do", "else",
     "case", "defined"}
)
FILL_RECT = re.compile(
    r"ki_td_soft_fill_rect\(\s*renderer,\s*view,\s*"
    r"([0-9]+)\.0f,\s*([0-9]+)\.0f,\s*([0-9]+)\.0f,\s*([0-9]+)\.0f,"
)
STATIC_DEFINITION = re.compile(
    r"^(?:static\s+)?(?:[A-Za-z_][A-Za-z0-9_]*\s+|\*)+"
    r"([A-Za-z_][A-Za-z0-9_]*)\s*\(",
    re.M,
)
# Declarations and definitions start in column 0 with only type words before
# the name; every call is indented or follows an expression.
DECLARATION_PREFIX = re.compile(r"(?:[A-Za-z_][A-Za-z0-9_]*\s+|\*)*")
CALL_NAME = re.compile(r"(?<![A-Za-z0-9_])([A-Za-z_][A-Za-z0-9_]*)\s*\(")
TUPLE_LITERAL = re.compile(r"^([A-Z_]+) = \(\n(.*?)\n\)", re.M | re.S)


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


def decimal_string(value: Fraction, places: int = 3) -> str:
    """Render an exact fraction half-up with a fixed decimal count."""
    scaled = value * (10 ** places)
    rounded = (
        scaled.numerator * 2 + scaled.denominator
    ) // (scaled.denominator * 2)
    whole, remainder = divmod(rounded, 10 ** places)
    return f"{whole}.{remainder:0{places}d}"


def ratio(numerator: int, denominator: int) -> tuple[list[int], str]:
    value = Fraction(numerator, denominator)
    return (
        [value.numerator, value.denominator],
        decimal_string(value * 100),
    )


def integer_macro(source: str, macro: str, label: str) -> int:
    match = re.search(
        rf"#define {re.escape(macro)} "
        rf"(?:UINT32_C\((\d+)\)|(\d+)\b)",
        source,
    )
    if not match:
        fail(f"{label} macro is missing: {macro}")
    return int(match.group(1) or match.group(2))


def function_body(source: str, name: str, label: str) -> str:
    match = re.search(
        r"^(?:static\s+)?(?:[A-Za-z_][A-Za-z0-9_]*\s+|\*)+"
        rf"{re.escape(name)}\s*\(",
        source,
        re.M,
    )
    if not match:
        fail(f"{label} function is missing: {name}")
    start = source.find("{", match.end())
    if start < 0:
        fail(f"{label} function body is missing: {name}")
    depth = 0
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"{label} function body is unterminated: {name}")
    return ""


def require_live_call(source: str, name: str) -> None:
    """A definition proves nothing if nothing calls it."""
    body = function_body(source, name, "call site")
    outside = source.replace(body, "", 1)
    live = [
        match
        for match in re.finditer(rf"(?<![A-Za-z0-9_]){name}\s*\(", outside)
        if not DECLARATION_PREFIX.fullmatch(
            outside, outside.rfind("\n", 0, match.start()) + 1, match.start()
        )
    ]
    if not live:
        fail(f"renderer function is never called: {name}")
    if f"if (0) {name}" in source:
        fail(f"renderer call is disabled: {name}")


def first_rect(body: str, name: str) -> tuple[int, int, int, int]:
    match = FILL_RECT.search(body)
    if not match:
        fail(f"{name} does not open with a whole-pixel rectangle")
    return (
        int(match.group(1)),
        int(match.group(2)),
        int(match.group(3)),
        int(match.group(4)),
    )


def call_arguments(body: str, name: str) -> list[str]:
    """Return the argument text of every call to name inside body."""
    arguments: list[str] = []
    for match in re.finditer(rf"(?<![A-Za-z0-9_]){name}\s*\(", body):
        start = body.index("(", match.end() - 1)
        depth = 0
        for index in range(start, len(body)):
            if body[index] == "(":
                depth += 1
            elif body[index] == ")":
                depth -= 1
                if depth == 0:
                    arguments.append(body[start + 1:index])
                    break
        else:
            fail(f"unterminated call to {name}")
    return arguments


def guarded_block(body: str, condition: str) -> str:
    """Return the braced block that `if (condition)` guards, or ""."""
    match = re.search(
        rf"if\s*\(\s*{re.escape(condition)}\s*\)\s*\{{", body)
    if not match:
        return ""
    start = match.end() - 1
    depth = 0
    for index in range(start, len(body)):
        if body[index] == "{":
            depth += 1
        elif body[index] == "}":
            depth -= 1
            if depth == 0:
                return body[start:index + 1]
    fail(f"guarded block is unterminated: {condition}")
    return ""


def context_draws(body: str) -> list[str]:
    return [
        call
        for name in CONTEXT_DRAWS
        for call in call_arguments(body, name)
    ]


def static_bodies(source: str) -> dict[str, str]:
    bodies: dict[str, str] = {}
    for match in STATIC_DEFINITION.finditer(source):
        name = match.group(1)
        if name in bodies:
            continue
        start = source.find("{", match.end())
        if start < 0 or ";" in source[match.end():start]:
            continue
        depth = 0
        for index in range(start, len(source)):
            if source[index] == "{":
                depth += 1
            elif source[index] == "}":
                depth -= 1
                if depth == 0:
                    bodies[name] = source[start:index + 1]
                    break
    return bodies


def call_closure(
    source: str, entry: str
) -> tuple[frozenset[str], tuple[str, ...]]:
    bodies = static_bodies(source)
    if entry not in bodies:
        fail(f"closure entry point is missing: {entry}")
    seen: set[str] = set()
    emitters: list[str] = []
    pending = [entry]
    while pending:
        name = pending.pop()
        if name in seen:
            continue
        seen.add(name)
        body = bodies[name]
        if re.search(r"(?<![A-Za-z0-9_])text_at\s*\(", body):
            emitters.append(name)
        for callee in sorted(set(CALL_NAME.findall(body))):
            if (
                callee not in C_KEYWORDS
                and callee in bodies
                and callee not in seen
            ):
                pending.append(callee)
    return frozenset(seen), tuple(sorted(emitters))


def tuple_literal(source: str, name: str) -> tuple[str, ...]:
    for match in TUPLE_LITERAL.finditer(source):
        if match.group(1) == name:
            return tuple(re.findall(r'"([^"]+)"', match.group(2)))
    fail(f"tuple literal is missing: {name}")
    return ()


def matches_glob(path: str, glob: str) -> bool:
    if glob.endswith("/**/*"):
        return path.startswith(glob[:-4])
    return fnmatch.fnmatchcase(path, glob)


def makefile_target(makefile: str, target: str) -> bool:
    return (
        re.search(rf"^{re.escape(target)}:", makefile, re.M) is not None
    )


def makefile_block(makefile: str, target: str, label: str) -> str:
    match = re.search(rf"^{re.escape(target)}:", makefile, re.M)
    if not match:
        fail(f"{label} target is missing: {target}")
    end = makefile.find("\n\n", match.start())
    return makefile[match.start():end if end >= 0 else len(makefile)]


def build_thresholds(
    *,
    game_header: str,
    game_source: str,
    render_source: str,
    content: dict[str, Any],
    actor_generator: str,
    world_scroll_policy: dict[str, Any],
    feedback_policy: dict[str, Any],
    identity_policy: dict[str, Any],
    actor_policy: dict[str, Any],
    store_captures: dict[str, Any],
    tree_files: frozenset[str],
) -> dict[str, dict[str, Any]]:
    logical_width = integer_macro(
        game_header, "GAME_LOGICAL_WIDTH", "frame")
    logical_height = integer_macro(
        game_header, "GAME_LOGICAL_HEIGHT", "frame")
    columns = integer_macro(game_header, "GAME_WORLD_COLUMNS", "world")
    rows = integer_macro(game_header, "GAME_WORLD_ROWS", "world")
    view_width = integer_macro(
        render_source, "WORLD_VIEW_WIDTH", "viewport")
    view_height = integer_macro(
        render_source, "WORLD_VIEW_HEIGHT", "viewport")
    tile = integer_macro(render_source, "WORLD_TILE_SIZE", "viewport")

    rail_body = function_body(
        render_source, "draw_world_party_rail", "party rail")
    bar_body = function_body(
        render_source, "draw_bottom_message_bar", "message bar")
    require_live_call(render_source, "draw_world_party_rail")
    require_live_call(render_source, "draw_bottom_message_bar")
    rail = first_rect(rail_body, "draw_world_party_rail")
    bar = first_rect(bar_body, "draw_bottom_message_bar")
    if rail[0] + rail[2] != logical_width:
        fail("party rail does not close the logical frame width")
    if bar[1] + bar[3] != logical_height:
        fail("message bar does not close the logical frame height")
    if rail[0] != view_width or rail[3] != view_height:
        fail("party rail does not sit beside the world viewport")
    if bar[2] != logical_width or bar[1] != view_height:
        fail("message bar does not span the frame below the world")

    frame_area = logical_width * logical_height
    world_area = view_width * view_height
    rail_area = rail[2] * rail[3]
    bar_area = bar[2] * bar[3]
    if world_area + rail_area + bar_area != frame_area:
        fail("canonical frame areas do not sum to the logical frame")
    action_area = frame_area - bar_area
    whole_world, whole_world_percent = ratio(world_area, frame_area)
    whole_hud, whole_hud_percent = ratio(rail_area + bar_area, frame_area)
    action_world, action_world_percent = ratio(world_area, action_area)
    action_hud, action_hud_percent = ratio(rail_area, action_area)
    judged = Fraction(world_area, frame_area) * 100
    shortfall = decimal_string(max(Fraction(75) - judged, Fraction(0)))

    world_width = columns * tile
    world_height = rows * tile
    extent_x = Fraction(world_width, view_width)
    extent_y = Fraction(world_height, view_height)
    extent = world_scroll_policy.get("extent")
    if not isinstance(extent, dict):
        fail("world scroll policy has no extent block")
    for key, value in (
        ("world_columns", columns),
        ("world_rows", rows),
        ("tile_size", tile),
        ("world_width", world_width),
        ("world_height", world_height),
        ("view_width", view_width),
        ("view_height", view_height),
    ):
        if extent.get(key) != value:
            fail(f"world scroll policy disagrees on {key}")

    runner_macro = integer_macro(
        game_header, "CHUM_RECRUITABLE_RUNNER_COUNT", "runner")
    runner_rows = integer_macro(
        render_source, "PHYSICAL_RUNNER_ROWS", "runner")
    runner_labels = tuple_literal(actor_generator, "RUNNER_LABELS")
    hostile_labels = tuple_literal(actor_generator, "HOSTILE_LABELS")
    runner_ids = [str(entry["id"]) for entry in content["recruitable_runners"]]
    if len(runner_labels) != runner_rows:
        fail("runner sprite rows disagree with the generator labels")
    expected_labels = [
        identifier[:-len("-recruit")]
        if identifier.endswith("-recruit") else identifier
        for identifier in runner_ids
    ]
    if list(runner_labels[:len(expected_labels)]) != expected_labels:
        fail("runner sprite rows are not the content runner order")
    if len(set(runner_labels)) != len(runner_labels):
        fail("runner sprite rows are not unique")
    if len(runner_ids) != runner_macro:
        fail("content runner count disagrees with the header macro")
    if identity_policy["coverage"]["recruitable_runners"] != runner_macro:
        fail("identity policy disagrees on the runner count")
    if actor_policy["coverage"]["recruitable_runners"] != runner_macro:
        fail("actor policy disagrees on the runner count")

    archetype_macro = integer_macro(
        game_header, "CHUM_ENEMY_ARCHETYPE_COUNT", "enemy")
    role_macro = integer_macro(
        game_header, "CHUM_ENEMY_ROLE_COUNT", "enemy")
    families = Counter(str(entry["ai"]) for entry in content["enemies"])
    if len(hostile_labels) != role_macro:
        fail("hostile sprite rows disagree with the role macro")
    if set(families) != set(hostile_labels):
        fail("enemy archetypes do not map onto the drawn families")
    if len(content["enemies"]) != archetype_macro:
        fail("content enemy count disagrees with the header macro")
    if actor_policy["coverage"]["hostile_roles"] != role_macro:
        fail("actor policy disagrees on the hostile role count")

    latency = integer_macro(
        game_header, "CHUM_FEEDBACK_LATENCY_TICKS", "latency")
    tick_hz = integer_macro(
        game_header, "CHUM_FIXED_UPDATE_HZ", "latency")
    budget = feedback_policy["budget"]
    if budget["ticks"] != latency or budget["tick_hz"] != tick_hz:
        fail("feedback latency policy disagrees with the header")

    manifests = sorted(
        path for path in tree_files if matches_glob(path, STORE_CAPTURE_GLOB)
    )
    if manifests != sorted(store_captures):
        fail("store capture manifests disagree with the tree")
    captures = 0
    trailers = 0
    for path in manifests:
        manifest = store_captures[path]
        if not isinstance(manifest, dict) or manifest.get(
            "requirement_id"
        ) != "CR-PRESENT-015":
            fail(f"store capture manifest does not serve the row: {path}")
        shots = manifest.get("screenshots")
        trailer = manifest.get("trailer")
        if not isinstance(shots, list) or not isinstance(trailer, dict):
            fail(f"store capture manifest is malformed: {path}")
        captures += len(shots)
        if trailer.get("master") and trailer.get("clips"):
            trailers += 1

    closure, emitters = call_closure(render_source, "draw_scrolling_world")

    bar_calls = context_draws(bar_body)
    context_lines = [call for call in bar_calls if "message" in call]
    legend_lines = [call for call in bar_calls if "message" not in call]
    if not context_lines:
        fail("message bar no longer renders the context line")
    gated_lines = [
        call
        for call in context_draws(
            guarded_block(bar_body, f"{MESSAGE_GATE}(game)"))
        if "message" in call
    ]
    persistent_lines = len(context_lines) - len(gated_lines)
    hold_ticks = integer_macro(
        game_header, "CHUM_MESSAGE_HOLD_TICKS", "message hold")
    hold_per_character = integer_macro(
        game_header, "CHUM_MESSAGE_HOLD_TICKS_PER_CHARACTER", "message hold")
    gate_body = function_body(game_source, MESSAGE_GATE, "message gate")
    for token in (
        "GAME_MODE_WORLD",
        "CHUM_MESSAGE_HOLD_TICKS",
        "CHUM_MESSAGE_HOLD_TICKS_PER_CHARACTER",
        "message_tick",
    ):
        if token not in gate_body:
            fail(f"message gate does not bound traversal prose: {token}")
    log_lines = sum(game_header.count(token) for token in LOG_TOKENS)

    portrait_columns = integer_macro(
        render_source, "PORTRAIT_COLUMNS", "portrait")
    portrait_rows = integer_macro(
        render_source, "PORTRAIT_ROWS", "portrait")
    object_columns = integer_macro(
        render_source, "OBJECT_ART_COLUMNS", "object")
    object_rows = integer_macro(render_source, "OBJECT_ART_ROWS", "object")
    statuses = integer_macro(
        render_source, "OBJECT_STATUS_COUNT", "object")
    system_cues = integer_macro(
        render_source, "OBJECT_SYSTEM_COUNT", "object")
    object_families = {
        "items": integer_macro(game_header, "CHUM_ITEM_COUNT", "object"),
        "programs": integer_macro(
            game_header, "CHUM_PROGRAM_COUNT", "object"),
        "equipment": integer_macro(
            game_header, "CHUM_EQUIPMENT_COUNT", "object"),
        "spells": integer_macro(game_header, "CHUM_SPELL_COUNT", "object"),
        "statuses": statuses,
        "system_cues": system_cues,
    }
    for key, field in (
        ("items", "items"),
        ("programs", "programs"),
        ("equipment", "equipment"),
        ("spells", "spells"),
    ):
        if len(content[field]) != object_families[key]:
            fail(f"content {field} count disagrees with the header macro")
    addressed = sum(object_families.values())
    object_grid = object_columns * object_rows
    if addressed != object_grid:
        fail("object atlas grid does not match the addressed families")
    coverage = identity_policy["coverage"]
    if coverage["object_cells"] != object_grid:
        fail("identity policy disagrees on the object cell count")
    if coverage["portrait_cells"] != portrait_columns * portrait_rows:
        fail("identity policy disagrees on the portrait cell count")

    return {
        "world-hud-frame-split": {
            "id": "world-hud-frame-split",
            "requirement_ids": ["CR-PRESENT-001", "CR-PRESENT-008"],
            "frame": {
                "width": logical_width,
                "height": logical_height,
                "area": frame_area,
            },
            "world": {
                "width": view_width,
                "height": view_height,
                "area": world_area,
            },
            "party_rail": {
                "x": rail[0],
                "y": rail[1],
                "width": rail[2],
                "height": rail[3],
                "area": rail_area,
                "function": "draw_world_party_rail",
            },
            "message_bar": {
                "x": bar[0],
                "y": bar[1],
                "width": bar[2],
                "height": bar[3],
                "area": bar_area,
                "function": "draw_bottom_message_bar",
            },
            "bases": [
                {
                    "id": "whole_frame",
                    "denominator_area": frame_area,
                    "includes_message_bar": True,
                    "world_fraction": whole_world,
                    "hud_fraction": whole_hud,
                    "world_percent": whole_world_percent,
                    "hud_percent": whole_hud_percent,
                    "meets_threshold": judged >= 75,
                },
                {
                    "id": "action_frame",
                    "denominator_area": action_area,
                    "includes_message_bar": False,
                    "world_fraction": action_world,
                    "hud_fraction": action_hud,
                    "world_percent": action_world_percent,
                    "hud_percent": action_hud_percent,
                    "meets_threshold": (
                        Fraction(world_area, action_area) * 100 >= 75
                    ),
                },
            ],
            "judged_basis": "whole_frame",
            "world_percent_required": "75.000",
            "hud_percent_maximum": "25.000",
            "shortfall_percentage_points": shortfall,
            "meets_threshold": judged >= 75,
        },
        "scroll-extent-viewports": {
            "id": "scroll-extent-viewports",
            "requirement_ids": ["CR-PRESENT-002"],
            "world": {
                "columns": columns,
                "rows": rows,
                "tile_size": tile,
                "width": world_width,
                "height": world_height,
            },
            "viewport": {"width": view_width, "height": view_height},
            "minimum_viewports": 2,
            "viewports_x_fraction": [
                extent_x.numerator, extent_x.denominator],
            "viewports_y_fraction": [
                extent_y.numerator, extent_y.denominator],
            "viewports_x": decimal_string(extent_x),
            "viewports_y": decimal_string(extent_y),
            "meets_threshold": extent_x > 2 and extent_y > 2,
        },
        "runner-identity-count": {
            "id": "runner-identity-count",
            "requirement_ids": ["CR-PRESENT-006"],
            "recruitable_runner_macro": runner_macro,
            "content_recruitable_runners": len(runner_ids),
            "sprite_rows_total": runner_rows,
            "recruitable_sprite_rows": runner_macro,
            "principal_sprite_rows": runner_rows - runner_macro,
            "portrait_identities": len(
                identity_policy["portrait_atlas"]["identities"]),
            "required": 10,
            "measured": runner_macro,
            "meets_threshold": runner_macro >= 10,
        },
        "enemy-visual-family-count": {
            "id": "enemy-visual-family-count",
            "requirement_ids": ["CR-PRESENT-007"],
            "archetype_macro": archetype_macro,
            "role_macro": role_macro,
            "content_archetype_records": len(content["enemies"]),
            "distinct_families": len(families),
            "minimum_families": 12,
            "unmapped_records": sum(
                count for name, count in families.items()
                if name not in hostile_labels
            ),
            "unused_families": len(
                set(hostile_labels) - set(families)),
            "records_per_family_minimum": min(families.values()),
            "records_per_family_maximum": max(families.values()),
            "meets_threshold": (
                len(families) >= 12
                and len(content["enemies"]) == archetype_macro
            ),
        },
        "input-to-feedback-ticks": {
            "id": "input-to-feedback-ticks",
            "requirement_ids": ["CR-FEEL-004"],
            "budget_ticks": latency,
            "tick_hz": tick_hz,
            "measured_visible_worst": budget["visible_worst"],
            "measured_audible_worst": budget["audible_worst"],
            "measured_cases": feedback_policy["matrix"]["cases"],
            "negative_controls": (
                feedback_policy["negative_control"]["controls"]),
            "meets_threshold": (
                budget["visible_worst"] <= latency
                and budget["audible_worst"] <= latency
            ),
        },
        "store-revision-lock": {
            "id": "store-revision-lock",
            "requirement_ids": ["CR-PRESENT-015"],
            "capture_manifest_globs": [STORE_CAPTURE_GLOB],
            "store_capture_manifests": len(manifests),
            "qualifying_captures_in_tree": captures,
            "required_captures": 6,
            "trailer_masters_in_tree": trailers,
            "required_trailers": 1,
            "meets_threshold": captures >= 6 and trailers >= 1,
        },
        "world-layer-text-cells": {
            "id": "world-layer-text-cells",
            "requirement_ids": ["CR-PRESENT-004"],
            "entry_function": "draw_scrolling_world",
            "text_function": "text_at",
            "closure_functions": len(closure),
            "text_emitters": len(emitters),
            "required_text_emitters": 0,
            "meets_threshold": not emitters,
        },
        "traversal-prose-lines": {
            "id": "traversal-prose-lines",
            "requirement_ids": ["CR-PRESENT-008"],
            "function": "draw_bottom_message_bar",
            "message_gate": MESSAGE_GATE,
            "context_draws": len(context_lines),
            "gated_context_draws": len(gated_lines),
            "persistent_prose_lines": persistent_lines,
            "traversal_hold_ticks": hold_ticks,
            "traversal_hold_ticks_per_character": hold_per_character,
            "tick_hz": tick_hz,
            "control_legend_lines": len(legend_lines),
            "routine_log_lines": log_lines,
            "required_prose_lines": 0,
            "required_log_lines": 0,
            "meets_threshold": persistent_lines == 0 and log_lines == 0,
        },
        "identity-atlas-cells": {
            "id": "identity-atlas-cells",
            "requirement_ids": [
                "CR-PRESENT-009",
                "CR-PRESENT-010",
                "CR-PRESENT-012",
                "CR-PRESENT-013",
            ],
            "portrait_columns": portrait_columns,
            "portrait_rows": portrait_rows,
            "portrait_cells": portrait_columns * portrait_rows,
            "object_columns": object_columns,
            "object_rows": object_rows,
            "object_grid_cells": object_grid,
            "object_addressed_cells": addressed,
            "object_families": object_families,
            "every_cell_nonempty": bool(coverage["every_cell_nonempty"]),
            "every_cell_unique": bool(coverage["every_cell_unique"]),
            "meets_threshold": (
                addressed == object_grid
                and bool(coverage["every_cell_nonempty"])
                and bool(coverage["every_cell_unique"])
            ),
        },
    }


def validate_makefile(makefile: str) -> None:
    for token in (
        f"PRESENTATION_PARITY_POLICY := {POLICY_PATH}",
        "PRESENTATION_PARITY_CHECKER := "
        "tools/check_presentation_parity_policy.py",
    ):
        if token not in makefile:
            fail(f"presentation parity Makefile wiring is missing: {token}")
    for target in (POLICY_TARGET, COMPLETE_TARGET):
        if not makefile_target(makefile, target):
            fail(f"presentation parity target is missing: {target}")
    # The shared flag text appears once per sibling checker, so it has to be
    # matched on this checker's own invocation rather than anywhere in the
    # file.
    invocations = [
        segment
        for segment in makefile.split("$(PYTHON) ")
        if segment.startswith(CHECKER_VARIABLE)
    ]
    if len(invocations) < 2:
        fail("presentation parity checker is not invoked by both targets")
    complete = [
        segment for segment in invocations if COMPLETE_FLAG in segment
    ]
    plain = [
        segment for segment in invocations if COMPLETE_FLAG not in segment
    ]
    if len(complete) != 1:
        fail(
            f"exactly one invocation of this checker must pass "
            f"{COMPLETE_FLAG}"
        )
    if not plain:
        fail("the reporting target must not pass " + COMPLETE_FLAG)
    complete_block = makefile_block(
        makefile, COMPLETE_TARGET, "presentation parity")
    if COMPLETE_FLAG not in complete_block:
        fail(f"{COMPLETE_TARGET} does not pass {COMPLETE_FLAG}")
    policy_block = makefile_block(
        makefile, POLICY_TARGET, "presentation parity")
    if COMPLETE_FLAG in policy_block:
        fail(f"{POLICY_TARGET} must not pass {COMPLETE_FLAG}")
    gate = makefile_block(makefile, "authoring-gate", "presentation parity")
    if POLICY_TARGET not in gate:
        fail(f"{POLICY_TARGET} is not aggregated by authoring-gate")
    if COMPLETE_TARGET in gate:
        fail(f"{COMPLETE_TARGET} must stay out of authoring-gate")
    phony = makefile[makefile.rfind(".PHONY:"):]
    for target in (POLICY_TARGET, COMPLETE_TARGET):
        if target not in phony:
            fail(f"presentation parity target is not phony: {target}")


def validate(
    policy: object,
    *,
    game_header: str,
    game_source: str,
    render_source: str,
    makefile: str,
    document: str,
    package_source: str,
    provenance: dict[str, Any],
    content: dict[str, Any],
    actor_generator: str,
    world_scroll_policy: dict[str, Any],
    feedback_policy: dict[str, Any],
    identity_policy: dict[str, Any],
    actor_policy: dict[str, Any],
    store_captures: dict[str, Any],
    tree_files: frozenset[str],
) -> dict[str, Any]:
    root = exact_object(policy, ROOT_KEYS, "presentation parity policy")
    if root["schema_version"] != 1:
        fail("presentation parity schema must be 1")
    if root["profile_id"] != PROFILE_ID:
        fail("presentation parity profile id differs")
    if root["document"] != DOCUMENT:
        fail("presentation parity document differs")
    if root["companion_profile"] != COMPANION_PROFILE:
        fail("presentation parity companion profile differs")
    if root["source_review"] != SOURCE_REVIEW:
        fail("presentation parity source review differs")
    if root["status_vocabulary"] != STATUS_VOCABULARY:
        fail("presentation parity status vocabulary differs")

    expected = build_thresholds(
        game_header=game_header,
        game_source=game_source,
        render_source=render_source,
        content=content,
        actor_generator=actor_generator,
        world_scroll_policy=world_scroll_policy,
        feedback_policy=feedback_policy,
        identity_policy=identity_policy,
        actor_policy=actor_policy,
        store_captures=store_captures,
        tree_files=tree_files,
    )
    recorded = root["measurable_thresholds"]
    if not isinstance(recorded, list):
        fail("measurable_thresholds must be a list")
    if [entry.get("id") for entry in recorded] != list(
        EXPECTED_THRESHOLD_IDS
    ):
        fail("measurable threshold ids differ from the required set")
    thresholds: dict[str, dict[str, Any]] = {}
    for entry in recorded:
        identifier = str(entry["id"])
        for key in ("threshold", "measurement_basis", "sources"):
            if not entry.get(key):
                fail(f"{identifier} does not state its {key}")
        if not isinstance(entry["sources"], list) or any(
            path not in tree_files for path in entry["sources"]
        ):
            fail(f"{identifier} names a source that is not in the tree")
        measured = {
            key: value
            for key, value in entry.items()
            if key not in ("threshold", "measurement_basis", "sources")
        }
        if measured != expected[identifier]:
            differing = sorted(
                key
                for key in set(measured) | set(expected[identifier])
                if measured.get(key) != expected[identifier].get(key)
            )
            fail(
                f"{identifier} disagrees with the source measurement: "
                f"{differing}"
            )
        thresholds[identifier] = expected[identifier]

    requirements = root["requirements"]
    if not isinstance(requirements, list):
        fail("requirements must be a list")
    if [entry.get("id") for entry in requirements] != list(EXPECTED_IDS):
        fail(
            "requirement ids differ from the 25 section 11 rows: "
            f"expected {len(EXPECTED_IDS)} in order"
        )
    priorities: Counter[str] = Counter()
    statuses: Counter[str] = Counter()
    by_priority: dict[str, Counter[str]] = {
        priority: Counter() for priority in VALID_PRIORITIES
    }
    outstanding: list[dict[str, str]] = []
    for entry in requirements:
        identifier = str(entry.get("id"))
        row = exact_object(entry, ROW_KEYS, f"requirement {identifier}")
        _, priority, requirement, required_evidence = EXPECTED_ROW_INDEX[
            identifier
        ]
        if row["priority"] != priority:
            fail(f"{identifier} priority differs from section 11")
        if row["requirement"] != requirement:
            fail(f"{identifier} requirement text differs from section 11")
        if row["required_evidence"] != required_evidence:
            fail(f"{identifier} required evidence differs from section 11")
        status = row["status"]
        if status not in VALID_STATUSES:
            fail(f"{identifier} status is not in the vocabulary: {status}")
        if not isinstance(row["evidence"], list) or any(
            not isinstance(item, str) for item in row["evidence"]
        ):
            fail(f"{identifier} evidence must be a string list")
        if len(set(row["evidence"])) != len(row["evidence"]):
            fail(f"{identifier} evidence contains duplicates")
        if not isinstance(row["evidence_pointer"], str) or not row[
            "evidence_pointer"
        ].strip():
            fail(f"{identifier} has no evidence pointer")
        if not isinstance(row["make_targets"], list):
            fail(f"{identifier} make targets must be a list")
        if not isinstance(row["thresholds"], list):
            fail(f"{identifier} thresholds must be a list")
        for path in row["evidence"]:
            if path.startswith("/") or ".." in path.split("/"):
                fail(f"{identifier} evidence path is unsafe: {path}")
            if path not in tree_files:
                fail(f"{identifier} evidence file is missing: {path}")
        for target in row["make_targets"]:
            if not makefile_target(makefile, str(target)):
                fail(f"{identifier} names a missing make target: {target}")
        for name in row["thresholds"]:
            if name not in thresholds:
                fail(f"{identifier} references an unknown threshold: {name}")
        if status == "DONE":
            if not row["evidence"]:
                fail(f"{identifier} claims DONE with no evidence")
            if not row["make_targets"]:
                fail(f"{identifier} claims DONE with no make target")
            if row["blocker"] is not None:
                fail(f"{identifier} claims DONE while recording a blocker")
            if row["human_protocol"] is not None:
                fail(f"{identifier} claims DONE behind a human protocol")
            unmet = [
                name
                for name in row["thresholds"]
                if not thresholds[name]["meets_threshold"]
            ]
            if unmet:
                fail(
                    f"{identifier} claims DONE while these thresholds are "
                    f"unmet: {unmet}"
                )
        else:
            if not isinstance(row["blocker"], str) or not row[
                "blocker"
            ].strip():
                fail(f"{identifier} is {status} without a blocker")
            if (
                status == "PARTIAL"
                and not row["evidence"]
                and not row.get("external_evidence")
            ):
                fail(f"{identifier} claims PARTIAL with no evidence")
            outstanding.append(
                {
                    "id": identifier,
                    "priority": priority,
                    "status": status,
                    "reason": row["blocker"],
                }
            )
        if status == "HUMAN-GATE":
            if not isinstance(row["human_protocol"], str) or not row[
                "human_protocol"
            ].strip():
                fail(f"{identifier} is HUMAN-GATE without a protocol")
        elif status != "DONE" and row["human_protocol"] is not None:
            fail(f"{identifier} records a human protocol while {status}")
        if status == "FAIL":
            if row["evidence"] or row["make_targets"]:
                fail(f"{identifier} claims evidence while FAIL")
        priorities[priority] += 1
        statuses[status] += 1
        by_priority[priority][status] += 1

    acceptance = exact_object(
        root["acceptance"], ACCEPTANCE_KEYS, "presentation parity acceptance"
    )
    if acceptance["policy_target"] != POLICY_TARGET:
        fail("presentation parity policy target differs")
    if acceptance["complete_target"] != COMPLETE_TARGET:
        fail("presentation parity complete target differs")
    if acceptance["support_files"] != list(SUPPORT_PATHS):
        fail("presentation parity support files differ")
    complete = statuses["DONE"] == len(EXPECTED_IDS)
    if acceptance["complete_target_expected_red"] is complete:
        fail(
            "complete_target_expected_red disagrees with the ledger: "
            f"done={statuses['DONE']} of {len(EXPECTED_IDS)}"
        )

    validate_makefile(makefile)
    for token in (
        "# Presentation parity",
        "DONE",
        "PARTIAL",
        "HUMAN-GATE",
        "FAIL",
        "make presentation-parity-policy",
        "make presentation-parity-complete",
        "74.667",
        "80.000",
        "## What remains, and why automation cannot close it",
    ):
        if token not in document:
            fail(f"presentation parity documentation is missing: {token}")
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in package_source:
            fail(f"release package omits presentation parity: {path}")
    required = provenance.get("required_archive_paths")
    if not isinstance(required, list) or any(
        path not in required for path in SUPPORT_PATHS
    ):
        fail("release provenance omits presentation parity support")

    return {
        "rows": len(requirements),
        "priorities": dict(priorities),
        "statuses": {status: statuses[status] for status in VALID_STATUSES},
        "by_priority": {
            priority: {
                status: by_priority[priority][status]
                for status in VALID_STATUSES
            }
            for priority in VALID_PRIORITIES
        },
        "thresholds": len(thresholds),
        "thresholds_met": sum(
            1 for entry in thresholds.values() if entry["meets_threshold"]
        ),
        "outstanding": outstanding,
        "complete": complete,
    }


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    def document(path: str) -> dict[str, Any]:
        return json.loads(text(path))

    files: set[str] = set()
    for name in SCAN_ROOTS:
        base = root / name
        if not base.is_dir():
            continue
        for path in base.rglob("*"):
            if path.is_file():
                files.add(path.relative_to(root).as_posix())
    for path in root.iterdir():
        if path.is_file():
            files.add(path.name)

    return {
        "game_header": text("src/game.h"),
        "game_source": text("src/game.c"),
        "render_source": text("src/render.c"),
        "makefile": text("Makefile"),
        "document": text(DOCUMENT),
        "package_source": text("tools/package_release.py"),
        "provenance": document("packaging/release-provenance.json"),
        "content": document("content/campaign.json"),
        "actor_generator": text("tools/generate_native_actors.py"),
        "world_scroll_policy": document("packaging/world-scroll-policy.json"),
        "feedback_policy": document(
            "packaging/feedback-latency-policy.json"),
        "identity_policy": document(
            "packaging/identity-object-art-policy.json"),
        "actor_policy": document("packaging/physical-actor-policy.json"),
        "store_captures": {
            path: document(path)
            for path in sorted(files)
            if matches_glob(path, STORE_CAPTURE_GLOB)
        },
        "tree_files": frozenset(files),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--details", action="store_true")
    parser.add_argument(COMPLETE_FLAG, action="store_true")
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        policy = json.loads(args.policy.read_text(encoding="utf-8"))
        report = validate(policy, **load_inputs(root))
    except (OSError, json.JSONDecodeError, KeyError, ValueError) as error:
        print(f"FAIL presentation-parity-policy: {error}", file=sys.stderr)
        return 1
    if args.details:
        for entry in report["outstanding"]:
            print(
                f"OPEN {entry['id']} {entry['priority']} "
                f"{entry['status']}: {entry['reason']}"
            )
    statuses = report["statuses"]
    priority = report["by_priority"]
    summary = (
        f"rows={report['rows']} "
        f"done={statuses['DONE']} partial={statuses['PARTIAL']} "
        f"human-gate={statuses['HUMAN-GATE']} fail={statuses['FAIL']} "
        f"p0-done={priority['P0']['DONE']}/{report['priorities']['P0']} "
        f"p1-done={priority['P1']['DONE']}/{report['priorities']['P1']} "
        f"thresholds={report['thresholds_met']}/{report['thresholds']}"
    )
    if args.require_complete and not report["complete"]:
        print(
            f"FAIL presentation-parity-complete {summary}\n"
            "presentation parity ledger incomplete: "
            f"{statuses['PARTIAL']} partial, "
            f"{statuses['HUMAN-GATE']} human-gate, "
            f"{statuses['FAIL']} fail",
            file=sys.stderr,
        )
        return 1
    print(f"PASS presentation-parity-policy {summary}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
