#!/usr/bin/env python3
"""Validate Chumrunner campaign JSON and emit a deterministic C header."""

from __future__ import annotations

import argparse
from collections import deque
import json
from pathlib import Path
import re
import sys


WORLD_W = 20
WORLD_H = 12
BATTLE_W = 10
BATTLE_H = 7
MATRIX_W = 7
MATRIX_H = 5
WORLD_TILES = set("#.P~NcJTDE<>")
BATTLE_TILES = set(".#c")
MATRIX_TILES = set(".#SIO")
CONTENT_ID = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*\Z")
CREW_SPAWNS = ((1, 1), (1, 3), (1, 5))
ENEMY_SPAWNS = ((8, 1), (8, 5), (6, 3))


def fail(message: str) -> None:
    raise ValueError(message)


def check_text(value: object, label: str, maximum: int) -> str:
    if (not isinstance(value, str) or not value or len(value) > maximum or
            any(ord(character) < 32 or ord(character) > 126 for character in value)):
        fail(f"{label} must be 1-{maximum} printable ASCII characters")
    return value


def check_integer(value: object, label: str, minimum: int, maximum: int) -> int:
    if type(value) is not int or not minimum <= value <= maximum:
        fail(f"{label} must be an integer from {minimum} to {maximum}")
    return value


def check_rows(rows: object, height: int, width: int, tiles: set[str], label: str) -> list[str]:
    if not isinstance(rows, list) or len(rows) != height:
        fail(f"{label} must contain exactly {height} rows")
    for number, row in enumerate(rows):
        if not isinstance(row, str) or len(row) != width:
            fail(f"{label} row {number} must be {width} characters")
        unknown = set(row) - tiles
        if unknown:
            fail(f"{label} row {number} has unknown tiles: {sorted(unknown)}")
    return rows


def positions(rows: list[str], wanted: str) -> set[tuple[int, int]]:
    return {(x, y) for y, row in enumerate(rows)
            for x, tile in enumerate(row) if tile == wanted}


def reachable(rows: list[str], start: tuple[int, int], doors_open: bool) -> set[tuple[int, int]]:
    blocked = set("#~") if doors_open else set("#~D")
    found = {start}
    pending = deque([start])
    while pending:
        x, y = pending.popleft()
        for dx, dy in ((1, 0), (0, 1), (0, -1), (-1, 0)):
            candidate = (x + dx, y + dy)
            if (candidate in found or not (0 <= candidate[0] < len(rows[0]) and
                                           0 <= candidate[1] < len(rows))):
                continue
            if rows[candidate[1]][candidate[0]] in blocked:
                continue
            found.add(candidate)
            pending.append(candidate)
    return found


def require_list(root: dict[str, object], key: str, count: int | None = None) -> list[object]:
    value = root.get(key)
    if not isinstance(value, list) or (count is not None and len(value) != count):
        suffix = f" with {count} entries" if count is not None else ""
        fail(f"{key} must be a list{suffix}")
    return value


def validate(root: object) -> dict[str, object]:
    if (not isinstance(root, dict) or type(root.get("schema_version")) is not int or
            root.get("schema_version") != 1):
        fail("campaign schema_version must be 1")
    areas = require_list(root, "areas", 6)
    missions = require_list(root, "missions", 6)
    dialogues = require_list(root, "dialogues", 6)
    interludes = require_list(root, "interludes", 2)
    items = require_list(root, "items", 4)
    equipment = require_list(root, "equipment", 9)
    ammunition = require_list(root, "ammunition", 3)
    vendors = require_list(root, "vendors", 5)
    starter_archetypes = require_list(root, "starter_archetypes", 3)
    enemies = require_list(root, "enemies", 4)
    battlefields = require_list(root, "battlefields", 6)
    ids: set[str] = set()
    for group_name in (
            "areas", "missions", "dialogues", "interludes", "items",
            "equipment", "ammunition", "vendors", "starter_archetypes",
            "enemies"):
        for record in require_list(root, group_name):
            if not isinstance(record, dict):
                fail(f"{group_name} entries must be objects")
            identifier = record.get("id")
            if (not isinstance(identifier, str) or len(identifier) > 48 or
                    CONTENT_ID.fullmatch(identifier) is None):
                fail(f"{group_name} entries require lowercase kebab-case ids")
            if identifier in ids:
                fail(f"duplicate content id: {identifier}")
            ids.add(identifier)
    area_rows: list[list[str]] = []
    area_reachable: list[set[tuple[int, int]]] = []
    for index, area in enumerate(areas):
        if not isinstance(area, dict):
            fail(f"area {index} must be an object")
        check_text(area.get("name"), f"area {index} name", 48)
        rows = check_rows(area.get("map"), WORLD_H, WORLD_W,
                          WORLD_TILES, f"area {index}")
        entry = area.get("entry")
        if (not isinstance(entry, list) or len(entry) != 2 or
                not all(type(value) is int for value in entry)):
            fail(f"area {index} entry must be [x, y]")
        x, y = entry
        if not (0 <= x < WORLD_W and 0 <= y < WORLD_H) or rows[y][x] in "#~D":
            fail(f"area {index} entry is blocked")
        accessible = reachable(rows, (x, y), doors_open=False)
        required_tiles = {"N"}
        if index < len(areas) - 1:
            required_tiles.add(">")
        if index > 0:
            required_tiles.add("<")
        for tile in sorted(required_tiles):
            targets = positions(rows, tile)
            if not targets or not targets.intersection(accessible):
                fail(f"area {index} requires a reachable {tile} tile")
        area_rows.append(rows)
        area_reachable.append(accessible)
    for index, mission in enumerate(missions):
        if not isinstance(mission, dict):
            fail(f"mission {index} must be an object")
        check_text(mission.get("name"), f"mission {index} name", 48)
        check_text(mission.get("brief"), f"mission {index} brief", 160)
        check_text(mission.get("objective"), f"mission {index} objective", 160)
        check_text(
            mission.get("matrix_success"),
            f"mission {index} matrix_success",
            95,
        )
        if (type(mission.get("target_area")) is not int or
                mission["target_area"] not in range(len(areas))):
            fail(f"mission {index} target_area is invalid")
        check_integer(mission.get("reward"), f"mission {index} reward", 1, 9999)
        check_integer(
            mission.get("cinematic_id"),
            f"mission {index} cinematic_id",
            0,
            31,
        )
        if mission.get("cinematic_trigger") not in {
                "completion", "encounter", "matrix"}:
            fail(f"mission {index} cinematic_trigger is invalid")
        if type(mission.get("cinematic_requires_supportive")) is not bool:
            fail(
                f"mission {index} cinematic_requires_supportive must be a boolean"
            )
        target_area = mission["target_area"]
        rows = area_rows[target_area]
        accessible = area_reachable[target_area]
        jobs = positions(rows, "J").intersection(accessible)
        terminals = positions(rows, "T").intersection(accessible)
        if not jobs:
            fail(f"mission {index} has no reachable physical objective")
        if not terminals:
            fail(f"mission {index} has no reachable matrix terminal")
        extraction_tiles = positions(rows, "E") | positions(rows, "<") | positions(rows, ">")
        if not extraction_tiles:
            fail(f"mission {index} has no extraction route")
        if not any(extraction_tiles.intersection(reachable(rows, terminal, doors_open=True))
                   for terminal in terminals):
            fail(f"mission {index} extraction route is unreachable")
    for index, dialogue in enumerate(dialogues):
        if not isinstance(dialogue, dict):
            fail(f"dialogue {index} must be an object")
        for key in ("speaker", "prompt", "accept", "refuse"):
            check_text(dialogue.get(key), f"dialogue {index} {key}", 95)
        if (type(dialogue.get("loyalty_crew")) is not int or
                dialogue["loyalty_crew"] not in range(3)):
            fail(f"dialogue {index} loyalty_crew is invalid")
        check_integer(dialogue.get("loyalty_gain"),
                      f"dialogue {index} loyalty_gain", 1, 5)
        if (type(dialogue.get("consequence_bit")) is not int or
                dialogue["consequence_bit"] not in range(32)):
            fail(f"dialogue {index} consequence_bit is invalid")
    interlude_triggers: set[int] = set()
    for index, interlude in enumerate(interludes):
        if not isinstance(interlude, dict):
            fail(f"interlude {index} must be an object")
        check_text(interlude.get("title"), f"interlude {index} title", 48)
        trigger = interlude.get("trigger_after_mission")
        if type(trigger) is not int or trigger not in range(len(missions)):
            fail(f"interlude {index} trigger_after_mission is invalid")
        if trigger in interlude_triggers:
            fail(f"interlude {index} duplicates a mission trigger")
        interlude_triggers.add(trigger)
        check_integer(interlude.get("next_cinematic"),
                      f"interlude {index} next_cinematic", -1, 31)
        pages = interlude.get("pages")
        if not isinstance(pages, list) or not 1 <= len(pages) <= 8:
            fail(f"interlude {index} pages must contain 1-8 entries")
        for page_index, page in enumerate(pages):
            if not isinstance(page, dict):
                fail(f"interlude {index} page {page_index} must be an object")
            check_text(page.get("speaker"),
                       f"interlude {index} page {page_index} speaker", 32)
            lines = page.get("lines")
            if not isinstance(lines, list) or not 1 <= len(lines) <= 2:
                fail(
                    f"interlude {index} page {page_index} lines must contain 1-2 entries"
                )
            for line_index, line in enumerate(lines):
                check_text(
                    line,
                    f"interlude {index} page {page_index} line {line_index}",
                    48,
                )
    for index, item in enumerate(items):
        if not isinstance(item, dict) or item.get("kind") != "consumable":
            fail(f"item {index} must be a consumable object")
        check_text(item.get("name"), f"item {index} name", 48)
        check_integer(item.get("power"), f"item {index} power", 1, 99)
        check_integer(item.get("price"), f"item {index} price", 1, 9999)
    ammo_by_id: dict[str, int] = {}
    for index, ammo in enumerate(ammunition):
        if not isinstance(ammo, dict):
            fail(f"ammunition {index} must be an object")
        check_text(ammo.get("name"), f"ammunition {index} name", 48)
        check_integer(ammo.get("price"), f"ammunition {index} price", 1, 9999)
        check_integer(ammo.get("bundle"), f"ammunition {index} bundle", 1, 99)
        ammo_by_id[ammo["id"]] = index
    valid_slots = {"weapon", "armor", "cyberware"}
    for index, item in enumerate(equipment):
        if not isinstance(item, dict) or item.get("slot") not in valid_slots:
            fail(f"equipment {index} slot is invalid")
        check_text(item.get("name"), f"equipment {index} name", 48)
        check_integer(
            item.get("power"),
            f"equipment {index} power",
            1 if item["slot"] == "weapon" else 0,
            99,
        )
        check_integer(item.get("price"), f"equipment {index} price", 0, 9999)
        check_integer(
            item.get("accuracy"), f"equipment {index} accuracy", -9, 9)
        check_integer(
            item.get("magazine"), f"equipment {index} magazine", 0, 99)
        check_integer(item.get("noise"), f"equipment {index} noise", 0, 20)
        if item["slot"] == "weapon":
            check_integer(item.get("range"), f"equipment {index} range", 1, 20)
            if item.get("ammo") not in ammo_by_id:
                fail(f"equipment {index} weapon ammo reference is invalid")
            if item["magazine"] < 1:
                fail(f"equipment {index} weapon magazine must be positive")
        elif type(item.get("range")) is not int or item["range"] != 0:
            fail(f"equipment {index} non-weapon range must be zero")
        elif (item.get("ammo") is not None or item["accuracy"] != 0 or
              item["magazine"] != 0 or item["noise"] != 0):
            fail(f"equipment {index} non-weapon fields must be zero/null")
    equipment_by_id = {
        item["id"]: (index, item["slot"])
        for index, item in enumerate(equipment)
    }
    item_by_id = {item["id"]: index for index, item in enumerate(items)}
    valid_vendor_policies = {
        "general", "weapons", "technical", "magical", "restricted"
    }
    for index, vendor in enumerate(vendors):
        if (not isinstance(vendor, dict) or
                vendor.get("policy") not in valid_vendor_policies):
            fail(f"vendor {index} policy is invalid")
        check_text(vendor.get("name"), f"vendor {index} name", 48)
        check_integer(vendor.get("area"), f"vendor {index} area",
                      0, len(areas) - 1)
        check_integer(vendor.get("unlock_stage"),
                      f"vendor {index} unlock_stage", 0, len(missions))
        check_integer(vendor.get("markup"), f"vendor {index} markup", 50, 200)
        for key, references in (
                ("items", item_by_id),
                ("ammunition", ammo_by_id),
                ("equipment", equipment_by_id)):
            stock = vendor.get(key)
            if (not isinstance(stock, list) or len(stock) != len(set(stock)) or
                    any(record_id not in references for record_id in stock)):
                fail(f"vendor {index} {key} stock has an invalid reference")
    for index, archetype in enumerate(starter_archetypes):
        if not isinstance(archetype, dict):
            fail(f"starter archetype {index} must be an object")
        check_text(archetype.get("name"),
                   f"starter archetype {index} name", 32)
        check_text(archetype.get("specialty"),
                   f"starter archetype {index} specialty", 16)
        check_text(archetype.get("summary"),
                   f"starter archetype {index} summary", 95)
        attributes = archetype.get("attributes")
        skills = archetype.get("skills")
        if not isinstance(attributes, list) or len(attributes) != 6:
            fail(f"starter archetype {index} attributes require six entries")
        if not isinstance(skills, list) or len(skills) != 6:
            fail(f"starter archetype {index} skills require six entries")
        for value_index, value in enumerate(attributes):
            check_integer(
                value,
                f"starter archetype {index} attribute {value_index}",
                1,
                8,
            )
        for value_index, value in enumerate(skills):
            check_integer(
                value,
                f"starter archetype {index} skill {value_index}",
                0,
                8,
            )
        for key, slot in (
                ("weapon", "weapon"),
                ("armor", "armor"),
                ("cyberware", "cyberware")):
            equipment_id = archetype.get(key)
            if (not isinstance(equipment_id, str) or
                    equipment_by_id.get(equipment_id, (-1, ""))[1] != slot):
                fail(
                    f"starter archetype {index} {key} must reference {slot}"
                )
    valid_ai = {"assault", "ranged", "cover", "hunter"}
    for index, enemy in enumerate(enemies):
        if not isinstance(enemy, dict) or enemy.get("ai") not in valid_ai:
            fail(f"enemy {index} AI is invalid")
        check_text(enemy.get("name"), f"enemy {index} name", 48)
        check_integer(enemy.get("hp"), f"enemy {index} hp", 1, 999)
        check_integer(enemy.get("armor"), f"enemy {index} armor", 0, 99)
        check_integer(enemy.get("damage"), f"enemy {index} damage", 1, 99)
        check_integer(enemy.get("range"), f"enemy {index} range", 1, 20)
    for index, rows in enumerate(battlefields):
        checked = check_rows(rows, BATTLE_H, BATTLE_W,
                             BATTLE_TILES, f"battlefield {index}")
        for x, y in CREW_SPAWNS + ENEMY_SPAWNS:
            if checked[y][x] == "#":
                fail(f"battlefield {index} blocks a runtime spawn at {x},{y}")
    matrix = check_rows(root.get("matrix"), MATRIX_H, MATRIX_W, MATRIX_TILES, "matrix")
    if sum(row.count("S") for row in matrix) != 1 or sum(row.count("O") for row in matrix) != 1:
        fail("matrix requires exactly one start and one objective")
    matrix_start = next(iter(positions(matrix, "S")))
    if not positions(matrix, "O").intersection(
            reachable(matrix, matrix_start, doors_open=True)):
        fail("matrix objective is unreachable from its start")
    return root


def c_string(value: str) -> str:
    return json.dumps(value, ensure_ascii=True)


def emit(root: dict[str, object]) -> str:
    lines = [
        "/* Generated by tools/compile_game_content.py; do not edit. */",
        "#ifndef CHUMRUNNER_CONTENT_GENERATED_H",
        "#define CHUMRUNNER_CONTENT_GENERATED_H",
        "",
    ]
    lines.append("static const chum_area CHUM_GENERATED_AREAS[CHUM_AREA_COUNT] = {")
    for area in root["areas"]:
        rows = ", ".join(c_string(row) for row in area["map"])
        lines.append(f"    {{{c_string(area['id'])}, {c_string(area['name'])}, {{{rows}}}, {area['entry'][0]}, {area['entry'][1]}}},")
    lines.extend(["};", ""])
    lines.append("static const chum_mission CHUM_GENERATED_MISSIONS[CHUM_MISSION_COUNT] = {")
    trigger_ids = {
        "completion": "CHUM_STORY_TRIGGER_COMPLETION",
        "encounter": "CHUM_STORY_TRIGGER_ENCOUNTER",
        "matrix": "CHUM_STORY_TRIGGER_MATRIX",
    }
    for mission in root["missions"]:
        requires_supportive = (
            "true" if mission["cinematic_requires_supportive"] else "false"
        )
        lines.append(
            f"    {{{c_string(mission['id'])}, {c_string(mission['name'])}, "
            f"{c_string(mission['brief'])}, {c_string(mission['objective'])}, "
            f"{c_string(mission['matrix_success'])}, {mission['target_area']}, "
            f"{mission['reward']}, {mission['cinematic_id']}, "
            f"{trigger_ids[mission['cinematic_trigger']]}, "
            f"{requires_supportive}}},"
        )
    lines.extend(["};", ""])
    lines.append("static const chum_dialogue CHUM_GENERATED_DIALOGUES[CHUM_DIALOGUE_COUNT] = {")
    for dialogue in root["dialogues"]:
        lines.append(f"    {{{c_string(dialogue['id'])}, {c_string(dialogue['speaker'])}, {c_string(dialogue['prompt'])}, {c_string(dialogue['accept'])}, {c_string(dialogue['refuse'])}, {dialogue['loyalty_crew']}, {dialogue['loyalty_gain']}, UINT32_C(1) << {dialogue['consequence_bit']}}},")
    lines.extend(["};", ""])
    for index, interlude in enumerate(root["interludes"]):
        lines.append(
            f"static const chum_cinematic_caption CHUM_GENERATED_INTERLUDE_{index}_PAGES[] = {{"
        )
        for page in interlude["pages"]:
            encoded_lines = ", ".join(c_string(line) for line in page["lines"])
            lines.append(
                f"    {{{c_string(page['speaker'])}, {{{encoded_lines}}}, {len(page['lines'])}u}},"
            )
        lines.extend(["};", ""])
    lines.append(
        "static const chum_interlude CHUM_GENERATED_INTERLUDES[CHUM_INTERLUDE_COUNT] = {"
    )
    for index, interlude in enumerate(root["interludes"]):
        lines.append(
            f"    {{{c_string(interlude['id'])}, {c_string(interlude['title'])}, "
            f"{interlude['trigger_after_mission']}, {interlude['next_cinematic']}, "
            f"CHUM_GENERATED_INTERLUDE_{index}_PAGES, {len(interlude['pages'])}u}},"
        )
    lines.extend(["};", ""])
    lines.append("static const chum_item CHUM_GENERATED_ITEMS[CHUM_ITEM_COUNT] = {")
    for item in root["items"]:
        lines.append(
            f"    {{{c_string(item['id'])}, {c_string(item['name'])}, "
            f"{item['power']}, {item['price']}}},"
        )
    lines.extend(["};", ""])
    lines.append("static const chum_ammo CHUM_GENERATED_AMMO[CHUM_AMMO_COUNT] = {")
    for ammo in root["ammunition"]:
        lines.append(
            f"    {{{c_string(ammo['id'])}, {c_string(ammo['name'])}, "
            f"{ammo['price']}, {ammo['bundle']}}},"
        )
    lines.extend(["};", ""])
    slot_ids = {"weapon": "CHUM_SLOT_WEAPON", "armor": "CHUM_SLOT_ARMOR", "cyberware": "CHUM_SLOT_CYBERWARE"}
    ammo_index = {
        ammo["id"]: index
        for index, ammo in enumerate(root["ammunition"])
    }
    lines.append("static const chum_equipment CHUM_GENERATED_EQUIPMENT[CHUM_EQUIPMENT_COUNT] = {")
    for item in root["equipment"]:
        linked_ammo = (
            ammo_index[item["ammo"]] if item["slot"] == "weapon" else -1
        )
        lines.append(
            f"    {{{c_string(item['id'])}, {c_string(item['name'])}, "
            f"{slot_ids[item['slot']]}, {item['power']}, {item['range']}, "
            f"{item['price']}, {item['accuracy']}, {item['magazine']}, "
            f"{item['noise']}, {linked_ammo}}},"
        )
    lines.extend(["};", ""])
    equipment_index = {
        item["id"]: index
        for index, item in enumerate(root["equipment"])
    }
    item_index = {
        item["id"]: index
        for index, item in enumerate(root["items"])
    }
    vendor_policy_ids = {
        "general": "CHUM_VENDOR_GENERAL",
        "weapons": "CHUM_VENDOR_WEAPONS",
        "technical": "CHUM_VENDOR_TECHNICAL",
        "magical": "CHUM_VENDOR_MAGICAL",
        "restricted": "CHUM_VENDOR_RESTRICTED",
    }
    lines.append(
        "static const chum_vendor CHUM_GENERATED_VENDORS[CHUM_VENDOR_COUNT] = {"
    )
    for vendor in root["vendors"]:
        item_mask = sum(1 << item_index[value] for value in vendor["items"])
        ammo_mask = sum(1 << ammo_index[value] for value in vendor["ammunition"])
        equipment_mask = sum(
            1 << equipment_index[value] for value in vendor["equipment"]
        )
        lines.append(
            f"    {{{c_string(vendor['id'])}, {c_string(vendor['name'])}, "
            f"{vendor_policy_ids[vendor['policy']]}, {vendor['area']}, "
            f"{vendor['unlock_stage']}, {vendor['markup']}, "
            f"UINT32_C(0x{item_mask:08x}), UINT32_C(0x{ammo_mask:08x}), "
            f"UINT32_C(0x{equipment_mask:08x})}},"
        )
    lines.extend(["};", ""])
    lines.append(
        "static const chum_starter_archetype "
        "CHUM_GENERATED_STARTER_ARCHETYPES[CHUM_STARTER_ARCHETYPE_COUNT] = {"
    )
    for archetype in root["starter_archetypes"]:
        attributes = ", ".join(str(value) for value in archetype["attributes"])
        skills = ", ".join(str(value) for value in archetype["skills"])
        lines.append(
            f"    {{{c_string(archetype['id'])}, "
            f"{c_string(archetype['name'])}, "
            f"{c_string(archetype['specialty'])}, "
            f"{c_string(archetype['summary'])}, "
            f"{{{attributes}}}, {{{skills}}}, "
            f"{equipment_index[archetype['weapon']]}, "
            f"{equipment_index[archetype['armor']]}, "
            f"{equipment_index[archetype['cyberware']]}}},"
        )
    lines.extend(["};", ""])
    ai_ids = {"assault": "CHUM_AI_ASSAULT", "ranged": "CHUM_AI_RANGED", "cover": "CHUM_AI_COVER", "hunter": "CHUM_AI_HUNTER"}
    lines.append("static const chum_enemy_archetype CHUM_GENERATED_ENEMIES[CHUM_ENEMY_ARCHETYPE_COUNT] = {")
    for enemy in root["enemies"]:
        lines.append(f"    {{{c_string(enemy['id'])}, {c_string(enemy['name'])}, {enemy['hp']}, {enemy['armor']}, {enemy['damage']}, {enemy['range']}, {ai_ids[enemy['ai']]}}},")
    lines.extend(["};", ""])
    lines.append("static const chum_battlefield CHUM_GENERATED_BATTLEFIELDS[CHUM_BATTLEFIELD_COUNT] = {")
    for rows in root["battlefields"]:
        encoded = ", ".join(c_string(row) for row in rows)
        lines.append(f"    {{{{{encoded}}}}},")
    lines.extend(["};", ""])
    encoded = ", ".join(c_string(row) for row in root["matrix"])
    lines.append(f"static const chum_matrix_map CHUM_GENERATED_MATRIX = {{{{{encoded}}}}};")
    lines.extend(["", "#endif", ""])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    try:
        root = validate(json.loads(args.source.read_text(encoding="utf-8")))
        generated = emit(root)
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"content error: {error}", file=sys.stderr)
        return 1
    if args.output is None:
        print(
            "PASS game-content schema=1 "
            f"areas={len(root['areas'])} missions={len(root['missions'])} "
            f"archetypes={len(root['starter_archetypes'])}"
        )
        return 0
    if args.check:
        try:
            current = args.output.read_text(encoding="utf-8")
        except OSError as error:
            print(f"content error: {error}", file=sys.stderr)
            return 1
        if current != generated:
            print(f"content error: stale generated header: {args.output}", file=sys.stderr)
            return 1
        print(f"PASS generated-content fresh={args.output}")
        return 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temporary = args.output.with_suffix(args.output.suffix + ".tmp")
    temporary.write_text(generated, encoding="utf-8")
    temporary.replace(args.output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
