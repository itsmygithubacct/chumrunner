#!/usr/bin/env python3
"""Validate clue provenance, dialogue gates, terminal state, and replay."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "catalog_contract",
    "choice_contract",
    "terminal_contract",
    "compatibility_contract",
    "native_test",
}
CATALOG = {
    "clues": 14,
    "stable_ids": True,
    "source_contacts": 14,
    "related_contacts": 14,
    "destination_districts": 7,
    "authored_uses": 14,
}
ROUTES = [
    {
        "dialogue": "darrow-senn",
        "choice": "LEVERAGE SENN",
        "clue": "last-good-order",
        "compound_with": ["key-item", "prior-choice"],
    },
    {
        "dialogue": "static-passenger-loop",
        "choice": "RESTORE SELECTIVELY",
        "clue": "passenger-zero",
        "compound_with": ["skill", "prior-choice"],
    },
    {
        "dialogue": "patch-swarm-plan",
        "choice": "BUILD MANUAL CONTROL",
        "clue": "relay-debt",
        "compound_with": ["skill", "credits", "prior-choice"],
    },
    {
        "dialogue": "choir-nine-locks",
        "choice": "ACCEPT KESTREL ACCESS",
        "clue": "fabricated-evacuation-order",
        "compound_with": ["key-item"],
    },
    {
        "dialogue": "cipher-release-graph",
        "choice": "REDACT PROOF",
        "clue": "three-lock-chorus",
        "compound_with": ["skill", "credits", "key-item"],
    },
    {
        "dialogue": "voss-core-settlement",
        "choice": "REBUILD OPT-IN",
        "clue": "low-tide-hour",
        "compound_with": ["skill", "key-item"],
    },
]
CHOICE = {
    "clue_gated_choices": 6,
    "critical_routes_gated": 0,
    "knowledge_is_permanent": True,
    "readable_rejection": "CLUE MISSING",
    "routes": ROUTES,
}
TERMINAL = {
    "section": "CLUES",
    "visible_states": ["OPEN", "USED"],
    "fields": ["source", "related-contact", "destination", "use"],
    "visible_rows": 8,
    "scrolls": True,
    "inspect_repeats_summary": True,
    "resolution_source": "saved-dialogue-choice-history",
}
COMPATIBILITY = {
    "save_version": 17,
    "new_persistent_fields": 0,
    "legacy_open_threads_remain_playable": True,
    "unconditional_route_per_dialogue": True,
}
NATIVE = {
    "function": "game_dialogue_selftest",
    "command": "--dialogue-test",
    "make_target": "test-knowledge-threads",
    "source_contacts": 14,
    "gated_choices": 6,
    "compound_routes": 6,
    "open_states": 1,
    "used_states": 5,
    "roundtrips": 1,
}
EXPECTED_OUTPUT = (
    "PASS dialogue story-routes=12 finale-routes=4 conditions=13 "
    "callbacks=8 safehouse=10 compound=reported hidden=transactional "
    "save=v17\n"
)
SUPPORT_PATHS = (
    "docs/knowledge-threads.md",
    "packaging/knowledge-thread-policy.json",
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
    if start < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    missing = [token for token in tokens if token not in source]
    if missing:
        fail(f"{label} evidence is missing: {missing}")


def choice_features(choice: dict[str, Any]) -> list[str]:
    features: list[str] = []
    if choice.get("skill") is not None:
        features.append("skill")
    if isinstance(choice.get("credit_delta"), int) and choice["credit_delta"] < 0:
        features.append("credits")
    if choice.get("required_key_item") is not None:
        features.append("key-item")
    if choice.get("requires_dialogue") is not None:
        features.append("prior-choice")
    return features


def choice_is_unconditional(choice: dict[str, Any]) -> bool:
    return (
        choice.get("skill") is None
        and choice.get("required_clue") is None
        and choice.get("required_key_item") is None
        and choice.get("requires_dialogue") is None
        and choice.get("credit_delta", 0) >= 0
    )


def validate(
    policy: object,
    *,
    content: object,
    header: str,
    game_source: str,
    contract_source: str,
    render_source: str,
    main_source: str,
    compiler_source: str,
    makefile: str,
    readme: str,
    document: str,
    package_source: str,
    provenance: object,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "knowledge-thread policy")
    if root["schema_version"] != 1:
        fail("schema version must be 1")
    if root["requirement_id"] != "CR-DIALOG-003":
        fail("requirement id must be CR-DIALOG-003")
    if root["catalog_contract"] != CATALOG:
        fail("catalog contract differs")
    if root["choice_contract"] != CHOICE:
        fail("choice contract differs")
    if root["terminal_contract"] != TERMINAL:
        fail("terminal contract differs")
    if root["compatibility_contract"] != COMPATIBILITY:
        fail("compatibility contract differs")
    if root["native_test"] != NATIVE:
        fail("native-test contract differs")

    if not isinstance(content, dict):
        fail("campaign content must be an object")
    contacts = content.get("contacts")
    clues = content.get("clues")
    dialogues = content.get("dialogues")
    if not isinstance(contacts, list) or not isinstance(clues, list):
        fail("knowledge catalogs are missing")
    if not isinstance(dialogues, list):
        fail("dialogue catalog is missing")
    contact_ids = {
        contact.get("id")
        for contact in contacts
        if isinstance(contact, dict)
    }
    if len(clues) != CATALOG["clues"]:
        fail("clue catalog count differs")
    clue_ids: set[str] = set()
    destinations: set[int] = set()
    clue_fields = {
        "id", "title", "summary", "use", "source_contact", "contact",
        "unlock_area",
    }
    for index, clue in enumerate(clues):
        if not isinstance(clue, dict) or set(clue) != clue_fields:
            fail(f"clue {index} provenance fields differ")
        if not all(
            isinstance(clue.get(field), str) and clue[field]
            for field in ("id", "title", "summary", "use")
        ):
            fail(f"clue {index} authored text is incomplete")
        if clue["id"] in clue_ids:
            fail("clue IDs are not stable and unique")
        clue_ids.add(clue["id"])
        if clue.get("source_contact") not in contact_ids:
            fail(f"clue {index} source contact is unknown")
        if clue.get("contact") not in contact_ids:
            fail(f"clue {index} related contact is unknown")
        if type(clue.get("unlock_area")) is not int:
            fail(f"clue {index} destination is invalid")
        destinations.add(clue["unlock_area"])
    if len(destinations) != CATALOG["destination_districts"]:
        fail("clue destination coverage differs")

    dialogue_by_id = {
        dialogue.get("id"): dialogue
        for dialogue in dialogues
        if isinstance(dialogue, dict)
    }
    gated: list[tuple[str, str, str, list[str]]] = []
    for dialogue in dialogues:
        if not isinstance(dialogue, dict) or not isinstance(
            dialogue.get("choices"), list
        ):
            fail("dialogue choices are invalid")
        if not any(
            isinstance(choice, dict) and choice_is_unconditional(choice)
            for choice in dialogue["choices"]
        ):
            fail(f"dialogue {dialogue.get('id')} has no recovery route")
        for choice in dialogue["choices"]:
            if not isinstance(choice, dict):
                fail("dialogue choice must be an object")
            if "consume_clue" in choice:
                fail("knowledge must remain permanent")
            required = choice.get("required_clue")
            if required is not None:
                if required not in clue_ids:
                    fail("dialogue choice references an unknown clue")
                gated.append(
                    (
                        dialogue["id"],
                        choice.get("label"),
                        required,
                        choice_features(choice),
                    )
                )
    expected_gated = [
        (
            route["dialogue"], route["choice"], route["clue"],
            route["compound_with"],
        )
        for route in ROUTES
    ]
    if gated != expected_gated:
        fail("knowledge-gated route inventory differs")
    if any(route["dialogue"] not in dialogue_by_id for route in ROUTES):
        fail("knowledge route dialogue is missing")

    clue_struct = function_body(header, "typedef struct chum_clue {")
    require_tokens(
        clue_struct,
        ("const char *use;", "int source_contact_id;", "int contact_id;"),
        "compiled clue provenance",
    )
    choice_struct = function_body(
        header, "typedef struct chum_dialogue_choice {"
    )
    require_tokens(choice_struct, ("int required_clue;",), "choice schema")
    state_struct = function_body(header, "typedef struct game_state {")
    if "clue_resolved" in state_struct or "knowledge_thread" in state_struct:
        fail("knowledge threads added persistent state")

    require_tokens(
        compiler_source,
        (
            '"source_contact"', '"required_clue"',
            "clue.get(\"source_contact\") not in contact_index",
            "required_clue not in clue_index",
            'dialogue_features.add("knowledge")',
        ),
        "content compiler",
    )
    resolved = function_body(
        game_source, "int game_clue_resolved_dialogue("
    )
    require_tokens(
        resolved,
        (
            "game_dialogue_recorded_choice(game, dialogue_id)",
            "dialogue->choices[choice_id].required_clue == clue_id",
            "return dialogue_id;",
        ),
        "derived clue resolution",
    )
    requirements = function_body(
        game_source, "bool game_dialogue_choice_requirements("
    )
    require_tokens(
        requirements,
        (
            "choice->required_clue", "CHUM_DIALOGUE_REQUIRE_CLUE",
            "game->clue_mask",
        ),
        "knowledge availability gate",
    )
    available = function_body(
        game_source, "bool game_dialogue_choice_available("
    )
    require_tokens(
        available,
        (
            "game_dialogue_choice_requirements(",
            "CHUM_DIALOGUE_REQUIRE_CLUE", 'message = "CLUE MISSING";',
        ),
        "knowledge availability feedback",
    )
    replay = function_body(game_source, "bool game_dialogue_selftest(")
    require_tokens(
        replay,
        (
            '"learned clue did not gate its dialogue route"',
            '"used clue did not derive from restored dialogue history"',
            '"terminal clue inspection did not expose resolved provenance"',
            "game_save_encode(&passenger, payload)",
            "game_clue_resolved_dialogue(",
        ),
        "knowledge native replay",
    )
    terminal_action = function_body(
        contract_source, "game_event game_terminal_action("
    )
    require_tokens(
        terminal_action,
        (
            "CHUM_TERMINAL_CLUES", "clue->summary", '"USED"',
            '"OPEN LEAD"',
        ),
        "terminal clue inspection",
    )
    terminal_render = function_body(
        render_source, "void draw_terminal("
    )
    require_tokens(
        terminal_render,
        (
            "clue->source_contact_id", "clue->contact_id",
            "clue->unlock_area", "game_clue_resolved_dialogue(game, index)",
            "first + 8", '"USED"', '"OPEN"', "clue->use",
        ),
        "terminal knowledge presentation",
    )
    require_tokens(
        main_source,
        (
            "int dialogue_test(void)",
            'strcmp(argv[1], "--dialogue-test")',
            "callbacks=8 safehouse=10 compound=reported hidden=transactional",
        ),
        "knowledge replay CLI",
    )
    require_tokens(
        makefile,
        (
            "KNOWLEDGE_THREAD_POLICY :=",
            "KNOWLEDGE_THREAD_CHECKER :=",
            "test-knowledge-threads:",
            "knowledge-thread-policy:",
            "tests/test_knowledge_thread_policy.py",
        ),
        "knowledge build wiring",
    )
    require_tokens(
        document,
        (
            "# Knowledge Threads",
            "source contact",
            "related contact",
            "`OPEN` or",
            "`USED`",
            "CLUE MISSING",
            "No persistent field was added",
            "make test-knowledge-threads",
        ),
        "knowledge-thread guide",
    )
    require_tokens(
        readme,
        (
            "source, related contact, destination, intended",
            "use, and whether",
            "make test-knowledge-threads",
        ),
        "README knowledge summary",
    )
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if not isinstance(archive_paths, list) or not set(SUPPORT_PATHS).issubset(
        set(archive_paths)
    ):
        fail("release provenance omits knowledge-thread support files")
    require_tokens(
        package_source,
        tuple(f'"{path}"' for path in SUPPORT_PATHS),
        "knowledge-thread release package",
    )
    return {
        "clues": len(clues),
        "sources": len(clues),
        "routes": len(gated),
        "compound": sum(1 for route in gated if route[3]),
        "states": len(TERMINAL["visible_states"]),
        "persistent_fields": 0,
        "archive_support": len(SUPPORT_PATHS),
    }


def load_inputs(root: Path) -> dict[str, Any]:
    def text(path: str) -> str:
        return read_source(root, path)

    def data(path: str) -> object:
        return json.loads(text(path))

    return {
        "content": data("content/campaign.json"),
        "header": text("src/game.h"),
        "game_source": text("src/game.c"),
        "contract_source": text("src/contracts.c"),
        "render_source": text("src/render.c"),
        "main_source": text("src/main.c"),
        "compiler_source": text("tools/compile_game_content.py"),
        "makefile": text("Makefile"),
        "readme": text("README.md"),
        "document": text("docs/knowledge-threads.md"),
        "package_source": text("tools/package_release.py"),
        "provenance": data("packaging/release-provenance.json"),
    }


def run_replay(binary: Path, environment_label: str) -> str:
    executable = binary.resolve()
    if not executable.is_file():
        fail(f"knowledge-thread binary does not exist: {binary}")
    environment = os.environ.copy()
    environment.update(
        {
            "USER": f"knowledge-{environment_label}",
            "LOGNAME": f"knowledge-{environment_label}",
            "HOSTNAME": f"knowledge-{environment_label}",
            "CHUMRUNNER_ASSET_ROOT": f"/unused/{environment_label}",
        }
    )
    with tempfile.TemporaryDirectory(
        prefix=f"chumrunner-knowledge-{environment_label}-"
    ) as directory:
        completed = subprocess.run(
            [str(executable), "--dialogue-test"],
            cwd=directory,
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            timeout=30,
        )
    if completed.returncode != 0:
        fail(
            "knowledge-thread replay failed: "
            f"{completed.stderr.strip() or completed.stdout.strip()}"
        )
    if completed.stderr:
        fail("knowledge-thread replay wrote unexpected stderr")
    if completed.stdout != EXPECTED_OUTPUT:
        fail("knowledge-thread replay output differs")
    return completed.stdout


def verify_binary_replays(binary: Path) -> None:
    first = run_replay(binary, "alpha")
    second = run_replay(binary, "beta")
    if first != second:
        fail("knowledge-thread process replays are not byte-identical")


def load_json(path: Path, label: str) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        fail(f"cannot read {label}: {error}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    parser.add_argument("--binary", type=Path)
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        counts = validate(
            load_json(args.policy, "knowledge-thread policy"),
            **load_inputs(root),
        )
        if args.binary is not None:
            verify_binary_replays(args.binary)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"FAIL knowledge-thread-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS knowledge-thread-policy "
        f"clues={counts['clues']} sources={counts['sources']} "
        f"routes={counts['routes']} compound={counts['compound']} "
        f"states={counts['states']} persistent={counts['persistent_fields']} "
        f"archive-support={counts['archive_support']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
