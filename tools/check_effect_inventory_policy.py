#!/usr/bin/env python3
"""Validate the enumerated combat and Matrix effect-family inventory."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path, PurePosixPath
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
    "command",
    "document",
    "frame",
    "families",
    "acceptance",
}
FAMILY_KEYS = {"id", "function", "trigger", "measure", "reduced"}
MEASURE_KEYS = {"world", "hud", "split", "colors", "text", "box"}
REDUCED_KEYS = {"world", "hud", "split", "text"}
ACCEPTANCE_KEYS = {
    "families",
    "visible_in_world",
    "on_logical_grid",
    "reduced_motion_cues",
    "reduced_motion_blank",
    "ui_tagged",
    "fractional_seams",
}
COMMAND = "--effect-inventory-test"
EXPECTED_FRAME = {
    "canvas_width": 960,
    "canvas_height": 540,
    "logical_width": 320,
    "logical_height": 240,
    "world_width": 258,
    "matrix_width": 256,
    "world_height": 224,
}
MATRIX_FAMILIES = {"cooldown", "matrix-travel", "matrix-ice"}
# Effect families drawn outside the special-feedback banner, with the
# function that owns each one.
STATE_FAMILIES = {
    "ranged-attack": "draw_tactical",
    "melee-attack": "draw_tactical",
    "enemy-attack": "draw_enemy_attack",
    "downed": "encounter_crew_state",
    "defeated": "encounter_enemy_state",
}
FEEDBACK_FUNCTION = "draw_special_feedback"
# Coverage-blended SDK shapes fall between logical pixels; effect art
# draws through the grid primitives instead.
OFF_GRID_CALLS = (
    "ki_td_soft_line(",
    "ki_td_soft_fill_circle(",
    "ki_td_soft_fill_ellipse(",
)
FEEDBACK_ENUM = "chum_special_feedback_kind"
SUPPORT_PATHS = (
    "docs/effect-inventory.md",
    "packaging/effect-inventory-policy.json",
)
MAKEFILE_TOKENS = (
    "EFFECT_INVENTORY_POLICY := packaging/effect-inventory-policy.json",
    "EFFECT_INVENTORY_CHECKER := tools/check_effect_inventory_policy.py",
    "test-effect-inventory: $(BIN)",
    f"./$(BIN) {COMMAND}",
    "effect-inventory-policy:",
    "src/main_effect_tests.c",
)
DOCUMENT_TOKENS = (
    COMMAND,
    "CR-PRESENT-012",
    "split",
    "reduced motion",
    "logical pixel",
)
LINE = re.compile(
    r"effect ([a-z-]+) world=(\d+) hud=(\d+) split=(\d+) colors=(\d+) "
    r"text=(\d+) box=(-?\d+),(-?\d+),(-?\d+),(-?\d+) "
    r"reduced-world=(\d+) reduced-hud=(\d+) reduced-split=(\d+) "
    r"reduced-text=(\d+)\Z"
)
SUMMARY = re.compile(
    r"PASS effect-inventory families=(\d+) on-grid=(\d+) "
    r"reduced-cues=(\d+) fractional-seams=(\d+)\Z"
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


def count(value: object, label: str) -> int:
    if not isinstance(value, int) or isinstance(value, bool) or value < 0:
        fail(f"{label} must be a non-negative integer")
    return value


def function_body(source: str, name: str) -> str:
    match = re.search(
        rf"^(?:static[ \t]+)?[A-Za-z_][\w \t\*]*?\b{re.escape(name)}\(",
        source,
        re.M,
    )
    if not match:
        fail(f"effect function is missing: {name}")
    start = source.find("{", match.end())
    if start < 0:
        fail(f"effect function body is missing: {name}")
    depth = 0
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"effect function body is unterminated: {name}")
    return ""


def feedback_kinds(header: str) -> list[str]:
    match = re.search(
        rf"typedef enum {FEEDBACK_ENUM} \{{(.*?)\}} {FEEDBACK_ENUM};",
        header,
        re.S,
    )
    if not match:
        fail(f"{FEEDBACK_ENUM} is missing from src/game.h")
    kinds = re.findall(r"(CHUM_SPECIAL_FEEDBACK_[A-Z_]+)\s*=", match.group(1))
    return [kind for kind in kinds if kind != "CHUM_SPECIAL_FEEDBACK_NONE"]


def summarize(
    families: list[dict[str, Any]], seams: int = 0
) -> dict[str, Any]:
    blank = [
        family["id"] for family in families
        if family["reduced"]["world"] + family["reduced"]["hud"] == 0
    ]
    return {
        "families": len(families),
        "visible_in_world": sum(
            1 for family in families if family["measure"]["world"] > 0
        ),
        "on_logical_grid": sum(
            1 for family in families
            if family["measure"]["split"] == 0
            and family["reduced"]["split"] == 0
        ),
        "reduced_motion_cues": len(families) - len(blank),
        "reduced_motion_blank": blank,
        "ui_tagged": sum(
            1 for family in families if family["measure"]["text"] > 0
        ),
        "fractional_seams": seams,
    }


def validate(
    policy: object,
    *,
    header: str,
    render_source: str,
    main_source: str,
    effect_source: str,
    makefile: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, Any]:
    root = exact_object(policy, ROOT_KEYS, "effect inventory policy")
    if root["schema_version"] != 1:
        fail("effect inventory schema must be 1")
    if root["requirement_id"] != "CR-PRESENT-012":
        fail("effect inventory must serve CR-PRESENT-012")
    if root["command"] != COMMAND:
        fail("effect inventory command differs")
    if root["document"] != "docs/effect-inventory.md":
        fail("effect inventory document differs")
    if root["frame"] != EXPECTED_FRAME:
        fail("effect inventory frame differs")
    families = root["families"]
    if not isinstance(families, list) or not families:
        fail("effect inventory names no families")

    kinds = feedback_kinds(header)
    feedback_body = function_body(render_source, FEEDBACK_FUNCTION)
    seen_ids: list[str] = []
    seen_kinds: list[str] = []
    for index, family in enumerate(families):
        checked = exact_object(family, FAMILY_KEYS, f"effect family {index}")
        family_id = checked["id"]
        if not isinstance(family_id, str) or not re.fullmatch(
            r"[a-z]+(?:-[a-z]+)*", family_id
        ):
            fail(f"effect family {index} has an invalid id")
        if family_id in seen_ids:
            fail(f"effect family is listed twice: {family_id}")
        seen_ids.append(family_id)
        trigger = checked["trigger"]
        if not isinstance(trigger, str) or not trigger:
            fail(f"effect family {family_id} names no trigger")
        if trigger.startswith("CHUM_SPECIAL_FEEDBACK_"):
            if checked["function"] != FEEDBACK_FUNCTION:
                fail(f"special feedback family is misattributed: {family_id}")
            if trigger not in kinds:
                fail(f"effect family names an unknown kind: {trigger}")
            seen_kinds.append(trigger)
        elif STATE_FAMILIES.get(family_id) != checked["function"]:
            fail(f"effect family function differs: {family_id}")
        body = function_body(render_source, checked["function"])
        if trigger not in body and not trigger.startswith(
            "CHUM_SPECIAL_FEEDBACK_"
        ):
            fail(f"effect function never tests its trigger: {family_id}")
        off_grid = [call for call in OFF_GRID_CALLS if call in body]
        if off_grid:
            fail(f"effect function draws off the logical grid: {off_grid}")
        measure = exact_object(
            checked["measure"], MEASURE_KEYS, f"{family_id} measure"
        )
        for key in ("world", "hud", "split", "colors", "text"):
            count(measure[key], f"{family_id} {key}")
        if measure["world"] == 0:
            fail(f"effect family is not drawn in the world: {family_id}")
        if measure["split"] != 0:
            fail(f"effect family leaves the logical grid: {family_id}")
        width = EXPECTED_FRAME[
            "matrix_width" if family_id in MATRIX_FAMILIES else "world_width"
        ]
        box = measure["box"]
        if (
            not isinstance(box, list)
            or len(box) != 4
            or not all(isinstance(value, int) for value in box)
            or not 0 <= box[0] <= box[2] < width
            or not 0 <= box[1] <= box[3] < EXPECTED_FRAME["world_height"]
        ):
            fail(f"effect family box leaves the world view: {family_id}")
        reduced = exact_object(
            checked["reduced"], REDUCED_KEYS, f"{family_id} reduced motion"
        )
        for key in REDUCED_KEYS:
            count(reduced[key], f"{family_id} reduced {key}")
        if reduced["split"] != 0:
            fail(
                f"effect family leaves the logical grid in reduced motion: "
                f"{family_id}"
            )
        if reduced["world"] + reduced["hud"] == 0:
            fail(f"effect family vanishes in reduced motion: {family_id}")

    missing_kinds = [kind for kind in kinds if kind not in seen_kinds]
    if missing_kinds:
        fail(f"special feedback kinds are not inventoried: {missing_kinds}")
    # The banner tests every kind but one, which takes its final else.
    untested = [kind for kind in kinds if kind not in feedback_body]
    if len(untested) > 1 or (
        untested and "\n    } else {\n" not in feedback_body
    ):
        fail(f"special feedback banner never tests: {untested}")
    missing_states = [
        family for family in STATE_FAMILIES if family not in seen_ids
    ]
    if missing_states:
        fail(f"effect families are not inventoried: {missing_states}")
    table = re.findall(
        r'\{"([a-z-]+)", setup_[a-z_]+\}', effect_source
    )
    if table != seen_ids:
        fail("native effect fixtures differ from the inventory")
    if root["acceptance"] != summarize(families):
        fail("effect inventory acceptance disagrees with its families")
    exact_object(root["acceptance"], ACCEPTANCE_KEYS, "effect acceptance")
    if "game_render_grid_seams()" not in effect_source:
        fail("native effect fixture never checks fractional seams")

    if f'strcmp(argv[1], "{COMMAND}")' not in main_source:
        fail("effect inventory command is not dispatched")
    missing = [token for token in MAKEFILE_TOKENS if token not in makefile]
    if missing:
        fail(f"effect inventory Makefile wiring is missing: {missing}")
    if makefile.count("$(EFFECT_INVENTORY_CHECKER)") < 3:
        fail(
            "effect inventory checker is not used by source, test and "
            "archive gates"
        )
    missing = [token for token in DOCUMENT_TOKENS if token not in document]
    if missing:
        fail(f"effect inventory documentation is missing: {missing}")
    required = (
        provenance.get("required_archive_paths")
        if isinstance(provenance, dict) else None
    )
    for path in SUPPORT_PATHS:
        if f'"{path}"' not in package_source:
            fail(f"release package omits effect inventory support: {path}")
        if not isinstance(required, list) or path not in required:
            fail(f"release provenance omits effect inventory support: {path}")
    return root


def expected_output(policy: dict[str, Any]) -> str:
    lines = []
    for family in policy["families"]:
        measure = family["measure"]
        reduced = family["reduced"]
        box = ",".join(str(value) for value in measure["box"])
        lines.append(
            f"effect {family['id']} world={measure['world']} "
            f"hud={measure['hud']} split={measure['split']} "
            f"colors={measure['colors']} text={measure['text']} "
            f"box={box} "
            f"reduced-world={reduced['world']} "
            f"reduced-hud={reduced['hud']} "
            f"reduced-split={reduced['split']} "
            f"reduced-text={reduced['text']}\n"
        )
    acceptance = policy["acceptance"]
    lines.append(
        f"PASS effect-inventory families={acceptance['families']} "
        f"on-grid={acceptance['on_logical_grid']} "
        f"reduced-cues={acceptance['reduced_motion_cues']} "
        f"fractional-seams={acceptance['fractional_seams']}\n"
    )
    return "".join(lines)


def parse_output(text: str) -> list[dict[str, Any]]:
    lines = text.split("\n")
    if lines[-1] != "":
        fail("effect inventory output does not end with a newline")
    families = []
    for line in lines[:-2]:
        match = LINE.fullmatch(line)
        if not match:
            fail(f"effect inventory line differs: {line!r}")
        values = [int(value) for value in match.groups()[1:]]
        families.append({
            "id": match.group(1),
            "measure": {
                "world": values[0],
                "hud": values[1],
                "split": values[2],
                "colors": values[3],
                "text": values[4],
                "box": values[5:9],
            },
            "reduced": {
                "world": values[9],
                "hud": values[10],
                "split": values[11],
                "text": values[12],
            },
        })
    summary = SUMMARY.fullmatch(lines[-2])
    if not summary:
        fail("effect inventory summary differs")
    expected = summarize(families)
    if (
        int(summary.group(1)) != expected["families"]
        or int(summary.group(2)) != expected["on_logical_grid"]
        or int(summary.group(3)) != expected["reduced_motion_cues"]
    ):
        fail("effect inventory summary disagrees with its lines")
    if int(summary.group(4)) != 0:
        fail("effect grid primitives seam at a fractional scale")
    return families


def run_replay(binary: Path, marker: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"effect inventory binary does not exist: {binary}")
    environment = os.environ.copy()
    for candidate in (executable.parent, executable.parent.parent):
        if (candidate / "assets/graphics/manifest.json").is_file():
            environment["CHUMRUNNER_ASSET_ROOT"] = str(candidate)
            break
    else:
        fail("effect inventory cannot locate packaged graphics")
    environment.update({"USER": marker, "LOGNAME": marker})
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-effects-{marker}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), COMMAND],
            cwd=directory,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=120,
        )
    if completed.returncode != 0:
        fail(
            "effect inventory replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("effect inventory replay wrote diagnostics")
    return completed.stdout


def verify_binary(policy: dict[str, Any], binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("effect inventory replays are not byte-identical")
    measured = parse_output(first)
    recorded = [
        {key: family[key] for key in ("id", "measure", "reduced")}
        for family in policy["families"]
    ]
    if measured != recorded:
        fail("effect inventory disagrees with the native measurement")
    if first != expected_output(policy):
        fail("effect inventory output differs")


def verify_archive(policy: dict[str, Any], archive_path: Path) -> None:
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-effects-archive-"
    ) as directory:
        destination = Path(directory)
        with tarfile.open(archive_path, mode="r:gz") as archive:
            members = archive.getmembers()
            roots: set[str] = set()
            for member in members:
                path = PurePosixPath(member.name)
                if (
                    path.is_absolute()
                    or ".." in path.parts
                    or len(path.parts) < 2
                    or not member.isfile()
                ):
                    fail(f"unsafe archive member: {member.name}")
                roots.add(path.parts[0])
            if len(roots) != 1:
                fail("archive must have one release root")
            root_name = next(iter(roots))
            names = {member.name for member in members}
            required = {
                f"{root_name}/chumrunner",
                *(f"{root_name}/{path}" for path in SUPPORT_PATHS),
            }
            if not required.issubset(names):
                fail("archive omits effect inventory runtime or support")
            for member in members:
                output = destination / member.name
                output.parent.mkdir(parents=True, exist_ok=True)
                stream = archive.extractfile(member)
                if stream is None:
                    fail(f"archive member cannot be read: {member.name}")
                output.write_bytes(stream.read())
                output.chmod(member.mode & 0o777)
        verify_binary(policy, destination / root_name / "chumrunner")


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    return {
        "header": text("src/game.h"),
        "render_source": text("src/render.c"),
        "main_source": text("src/main.c"),
        "effect_source": (root / "src/main_effect_tests.c").read_text(
            encoding="utf-8"
        ),
        "makefile": text("Makefile"),
        "document": text("docs/effect-inventory.md"),
        "package_source": text("tools/package_release.py"),
        "provenance": json.loads(
            text("packaging/release-provenance.json")
        ),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    replays = 0
    try:
        policy = json.loads(args.policy.read_text(encoding="utf-8"))
        checked = validate(policy, **load_inputs(root))
        if args.binary:
            verify_binary(checked, args.binary)
            replays += 2
        if args.archive:
            verify_archive(checked, args.archive)
            replays += 2
    except (
        OSError,
        ValueError,
        json.JSONDecodeError,
        subprocess.SubprocessError,
        tarfile.TarError,
    ) as error:
        print(f"FAIL effect-inventory-policy: {error}", file=sys.stderr)
        return 1
    acceptance = checked["acceptance"]
    print(
        "PASS effect-inventory-policy "
        f"families={acceptance['families']} "
        f"world={acceptance['visible_in_world']} "
        f"on-grid={acceptance['on_logical_grid']} "
        f"reduced-cues={acceptance['reduced_motion_cues']} "
        f"seams={acceptance['fractional_seams']} "
        f"replays={replays}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
