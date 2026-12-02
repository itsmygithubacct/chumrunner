#!/usr/bin/env python3
"""Validate Chumrunner's persistent audio-state contract and evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "config",
    "buses",
    "state",
    "assets",
    "automated_test",
    "manual_checklist",
}
CONFIG_KEYS = {
    "path",
    "version",
    "format",
    "transactional",
    "required_keys",
}
STATE_KEYS = {
    "contexts",
    "district_ambience",
    "music_scenes",
    "selection",
    "ui_cues",
    "alarm",
    "enter_exit_traced",
    "settings_persistence",
}
AUTOMATED_KEYS = {
    "function",
    "command",
    "config_command",
    "reproducibility_command",
    "make_target",
    "settings",
    "buses",
    "contexts",
    "scenes",
    "districts",
    "entries",
    "exits",
    "music_transitions",
    "ambience_starts",
    "ambience_stops",
    "district_transitions",
    "alarm_entries",
    "alarm_exits",
    "ducks",
    "fades",
    "persistence_roundtrips",
}
MANUAL_KEYS = {"document", "scenarios"}

EXPECTED_CONFIG = {
    "path": "audio.cfg",
    "version": 1,
    "format": "exact-key-value",
    "transactional": True,
    "required_keys": [
        "version",
        "master-volume",
        "sfx-volume",
        "ui-volume",
        "ambience-volume",
        "music-volume",
        "mute",
    ],
}
EXPECTED_BUSES = [
    {"id": "master", "default": 100, "persistent": True},
    {"id": "sfx", "default": 90, "persistent": True},
    {"id": "ui", "default": 90, "persistent": True},
    {"id": "ambience", "default": 65, "persistent": True},
    {"id": "music", "default": 70, "persistent": True},
]
EXPECTED_STATE = {
    "contexts": ["world", "combat", "matrix", "cinematic", "menu"],
    "district_ambience": [
        {
            "district": district,
            "cue": f"{district}-ambience",
            "bus": "ambience",
            "loop": True,
        }
        for district in (
            "null-market",
            "azure-transit",
            "kestrel-lab",
            "brine-ward",
            "sump-gardens",
            "cinder-steps",
            "pale-quarter",
            "glassbank",
        )
    ],
    "music_scenes": [
        {"scene": "menu", "cue": "chumrunner-theme", "loop": True},
        {"scene": "world-act-one", "cue": "missed-call", "loop": True},
        {"scene": "world-act-two", "cue": "low-tide", "loop": True},
        {
            "scene": "world-act-three",
            "cue": "borrowed-names",
            "loop": True,
        },
        {"scene": "world-act-four", "cue": "tideglass", "loop": True},
        {"scene": "combat", "cue": "red-water", "loop": True},
        {"scene": "matrix", "cue": "choir-of-locks", "loop": True},
        {
            "scene": "cinematic",
            "cue": "names-in-glass",
            "loop": True,
        },
        {"scene": "finale", "cue": "breakwater", "loop": True},
    ],
    "selection": {
        "missions_per_world_act": 3,
        "finale_mission": 11,
        "cinematic_modes": ["cinematic", "interlude"],
        "menu_modes": ["new-game"],
        "ambience_stops_outside_world": True,
    },
    "ui_cues": ["confirm", "dialogue"],
    "alarm": {
        "enter_cue": "alarm-raise",
        "exit_cue": "alarm-clear",
        "ambience_duck": 0.35,
        "music_duck": 0.45,
        "fade_seconds": 0.5,
    },
    "enter_exit_traced": True,
    "settings_persistence": "versioned-config-and-second-init",
}
ADAPTIVE_MANIFEST = "assets/audio/adaptive/manifest.json"
ADAPTIVE_ASSET_DATA = (
    (
        "null-market-ambience",
        "ambience/null_market.wav",
        "f57cb8bed57e6a4d1bb412fe9369c9211587ac959ed734e18539b4a640ada5e4",
    ),
    (
        "azure-transit-ambience",
        "ambience/azure_transit.wav",
        "541edcc9601b56a62ef81861f8ed8967b7af87abffe20fb80fe5d1f60a44678f",
    ),
    (
        "kestrel-lab-ambience",
        "ambience/kestrel_lab.wav",
        "affab7852b4bf561c3f4d1f6b9d502f6a15d186cf84af3a6520947c9fc42de47",
    ),
    (
        "brine-ward-ambience",
        "ambience/brine_ward.wav",
        "0f885a70c086051196c7c17c1203a66b2e112060fe28794f9d54ae60193c8ab5",
    ),
    (
        "sump-gardens-ambience",
        "ambience/sump_gardens.wav",
        "a026d00467d128c428b5a7db2c01fcb8e44b5d12b90289baddec09aa9d8dc728",
    ),
    (
        "cinder-steps-ambience",
        "ambience/cinder_steps.wav",
        "a3098ff3915d116aeb8738c94c7b531a49df0adc3c164fe38b34f382032d6e11",
    ),
    (
        "pale-quarter-ambience",
        "ambience/pale_quarter.wav",
        "802640826b8e38b0d32efcfcdda3221e6292989c5c272e0a07f404d4d2d8943f",
    ),
    (
        "glassbank-ambience",
        "ambience/glassbank.wav",
        "88da010de5580e833e9eddd5b7f513a2238fe98468d4ca916da1c0f8760aa31b",
    ),
    (
        "chumrunner-theme",
        "score/chumrunner_theme.wav",
        "9fbab52e6710b5bc66a860ebae98a3e8cfa2a25769f0d0720d091a11a4ba31f1",
    ),
    (
        "missed-call",
        "score/missed_call.wav",
        "484bb83acfe9dc0185d78dfa1b5c044398a41689d7ff2157f550854e480d39c8",
    ),
    (
        "low-tide",
        "score/low_tide.wav",
        "dee601a45f2a0377216ddb93e136104b175b38f7218b37d68d18eb3adb5ddb8c",
    ),
    (
        "borrowed-names",
        "score/borrowed_names.wav",
        "738254af705889b2450c1d6d7605239ff0f3753de3126693b0ac983ef840bd18",
    ),
    (
        "tideglass",
        "score/tideglass.wav",
        "ae03abddfe9027583ac47a9f9f85f1f887abb1736ddb8ce9ed9424771a1f6b9f",
    ),
    (
        "red-water",
        "score/red_water.wav",
        "f406553d3aca915cb6f2920e40692ecb59ccd504940eddf89e334d75efa72fed",
    ),
    (
        "choir-of-locks",
        "score/choir_of_locks.wav",
        "0c7f5c6f146fbc84b6ac35aed06650e10f7e895415abbbe36b77ce65105d9763",
    ),
    (
        "names-in-glass",
        "score/names_in_glass.wav",
        "de026bbc1f952ad5f62452266073d02ca2c92e21c0b384d995187fcd9ea4e72e",
    ),
    (
        "breakwater",
        "score/breakwater.wav",
        "602e968ef6aa8ee08dfe12cf868bdcf09f738396d1e53868a940cf905dac5171",
    ),
)
EXPECTED_ASSETS = [
    {
        "id": cue,
        "path": f"assets/audio/adaptive/{relative}",
        "manifest": ADAPTIVE_MANIFEST,
        "generator": "chumrunner_adaptive_audio_generator",
        "source_cue": cue,
        "loop": True,
        "sha256": digest,
    }
    for cue, relative, digest in ADAPTIVE_ASSET_DATA
]
EXPECTED_AUTOMATED = {
    "function": "game_audio_state_selftest",
    "command": "--audio-state-test audio.cfg",
    "config_command": "--audio-check audio.cfg",
    "reproducibility_command": (
        "python3 tools/generate_adaptive_audio.py "
        "--output assets/audio/adaptive --check"
    ),
    "make_target": "test-audio-state",
    "settings": 6,
    "buses": 5,
    "contexts": 5,
    "scenes": 9,
    "districts": 8,
    "entries": 9,
    "exits": 8,
    "music_transitions": 10,
    "ambience_starts": 9,
    "ambience_stops": 8,
    "district_transitions": 9,
    "alarm_entries": 1,
    "alarm_exits": 1,
    "ducks": 1,
    "fades": 4,
    "persistence_roundtrips": 1,
}
EXPECTED_MANUAL = {
    "document": "docs/audio-state-checklist.md",
    "scenarios": [
        "new-game-theme",
        "district-ambience-routing",
        "world-act-score-progression",
        "combat-matrix-cinematic-transitions",
        "finale-override",
        "ui-and-sfx-routing",
        "alarm-enter-duck-and-clear",
        "independent-volume-buses",
        "mute-and-session-persistence",
        "loop-seams-and-crossfades",
        "missing-output-device-silence",
    ],
}
EXPECTED_CFG = {
    "version": "1",
    "master-volume": "100",
    "sfx-volume": "90",
    "ui-volume": "90",
    "ambience-volume": "65",
    "music-volume": "70",
    "mute": "false",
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


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def parse_config(source: str) -> dict[str, str]:
    entries: dict[str, str] = {}
    for line_number, raw in enumerate(source.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.count("=") != 1:
            fail(f"audio line {line_number} is not key=value")
        key, value = (part.strip() for part in line.split("=", 1))
        if not key or not value or key in entries:
            fail(f"audio line {line_number} is invalid or duplicate")
        entries[key] = value
    return entries


def profile_requirement(profile: object, identifier: str) -> dict[str, Any]:
    if not isinstance(profile, dict):
        fail("parity profile must be an object")
    requirements = profile.get("requirements")
    if not isinstance(requirements, list):
        fail("parity profile requirements must be a list")
    matches = [
        item
        for item in requirements
        if isinstance(item, dict) and item.get("id") == identifier
    ]
    if len(matches) != 1:
        fail(f"parity profile must contain one {identifier} record")
    return matches[0]


def validate(
    policy: object,
    *,
    config_source: str,
    audio_header: str,
    audio_source: str,
    game_header: str,
    profile_source: str,
    main_source: str,
    makefile: str,
    readme: str,
    checklist: str,
    profile: object,
    provenance: object,
    package_source: str,
    manifests: dict[str, object],
    asset_hashes: dict[str, str],
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "audio-state policy")
    if root["schema_version"] != 1:
        fail("unsupported audio-state policy schema")
    if root["requirement_id"] != "CR-PROD-006":
        fail("audio-state requirement ID differs")
    exact_object(root["config"], CONFIG_KEYS, "audio config")
    if root["config"] != EXPECTED_CONFIG:
        fail("audio config contract differs")
    if root["buses"] != EXPECTED_BUSES:
        fail("audio bus contract differs")
    exact_object(root["state"], STATE_KEYS, "audio state")
    if root["state"] != EXPECTED_STATE:
        fail("audio state contract differs")
    if root["assets"] != EXPECTED_ASSETS:
        fail("audio state asset contract differs")
    exact_object(
        root["automated_test"], AUTOMATED_KEYS, "automated acceptance"
    )
    if root["automated_test"] != EXPECTED_AUTOMATED:
        fail("automated audio-state contract differs")
    exact_object(root["manual_checklist"], MANUAL_KEYS, "manual checklist")
    if root["manual_checklist"] != EXPECTED_MANUAL:
        fail("manual audio-state checklist contract differs")
    if parse_config(config_source) != EXPECTED_CFG:
        fail("audio.cfg defaults differ")

    require_tokens(
        audio_header,
        (
            "#define GAME_AUDIO_CONFIG_VERSION 1",
            "typedef struct game_audio_settings",
            "typedef struct game_audio_trace",
            "GAME_AUDIO_CONTEXT_WORLD = 0",
            "GAME_AUDIO_CONTEXT_COMBAT = 1",
            "GAME_AUDIO_CONTEXT_MATRIX = 2",
            "GAME_AUDIO_CONTEXT_CINEMATIC = 3",
            "GAME_AUDIO_CONTEXT_MENU = 4",
            "GAME_AUDIO_SCENE_COUNT = 9",
            "game_audio_load_config(",
            "game_audio_sync(",
            "game_audio_state_selftest(",
        ),
        "audio-state API",
    )
    require_tokens(
        audio_source,
        (
            "game_audio_settings candidate",
            "*settings = candidate",
            "AUDIO_FIELD_COUNT = 7",
            "KILIX_GAME_AUDIO_BUS_MASTER",
            "KILIX_GAME_AUDIO_BUS_SFX",
            "KILIX_GAME_AUDIO_BUS_UI",
            "KILIX_GAME_AUDIO_BUS_AMBIENCE",
            "KILIX_GAME_AUDIO_BUS_MUSIC",
            "kilix_game_audio_loop(",
            "kilix_game_audio_set_scene(",
            "kilix_game_audio_fade_bus(",
            "GAME_AUDIO_ALARM_RAISE",
            "GAME_AUDIO_ALARM_CLEAR",
            "GAME_AUDIO_AMBIENCE_NULL_MARKET",
            "GAME_AUDIO_MUSIC_BREAKWATER",
            "district_for_game(",
            "scene_for_game(",
            "ambience *= 0.35f",
            "music *= 0.45f",
            "game_audio_state_selftest(",
            "trace.persistence_roundtrips = 1",
        ),
        "audio-state runtime",
    )
    require_tokens(
        game_header,
        (
            "#define GAME_AUDIO_CUE_COUNT 40u",
            "GAME_AUDIO_ALARM_RAISE = 10",
            "GAME_AUDIO_ALARM_CLEAR = 11",
            "GAME_AUDIO_AMBIENCE_WORLD = 12",
            "GAME_AUDIO_MUSIC_WORLD = 13",
            "GAME_AUDIO_MUSIC_COMBAT = 14",
            "GAME_AUDIO_MUSIC_MATRIX = 15",
            "GAME_AUDIO_MELEE = 16",
            "GAME_AUDIO_MAGIC_CAST = 17",
            "GAME_AUDIO_MAGIC_IMPACT = 18",
            "GAME_AUDIO_MAGIC_RESIST = 19",
            "GAME_AUDIO_MAGIC_DRAIN = 20",
            "GAME_AUDIO_CYBERWARE_ACTIVATE = 21",
            "GAME_AUDIO_COOLDOWN = 22",
            "GAME_AUDIO_AMBIENCE_NULL_MARKET = 23",
            "GAME_AUDIO_AMBIENCE_GLASSBANK = 30",
            "GAME_AUDIO_MUSIC_THEME = 31",
            "GAME_AUDIO_MUSIC_BREAKWATER = 39",
        ),
        "audio cue state",
    )
    require_tokens(
        profile_source,
        tuple(asset["path"] for asset in EXPECTED_ASSETS),
        "audio profile",
    )
    require_tokens(
        main_source,
        (
            "int audio_config_check(",
            "int audio_state_test(",
            "game_audio_sync(&session->audio, &menu_probe)",
            "--audio-state-test",
            "--audio-check",
            "--audio",
            "PASS audio-state settings=6 buses=5 contexts=5",
            "scenes=9 districts=8",
            "0.66.0",
        ),
        "audio-state CLI acceptance",
    )
    require_tokens(
        makefile,
        (
            "AUDIO_STATE_POLICY :=",
            "AUDIO_STATE_CHECKER :=",
            "test-audio-state:",
            "audio-state-policy:",
            "$(AUDIO_STATE_CHECKER)",
            "generate_adaptive_audio.py",
            "./$(BIN) --audio-state-test audio.cfg",
            "./$(BIN) --audio-check audio.cfg",
            "chumrunner-0.66.0.tar.gz",
        ),
        "audio-state build wiring",
    )
    require_tokens(
        readme,
        (
            "`audio.cfg`",
            "`./chumrunner --audio FILE`",
            "docs/audio-state-checklist.md",
            "packaging/audio-state-policy.json",
            "make test-audio-state",
        ),
        "audio-state documentation",
    )
    require_tokens(
        checklist,
        (
            "# Audio State Checklist",
            "persistent volume preferences",
            "World mode starts",
            "eight district",
            "four campaign acts",
            "Cinematic and interlude",
            "final mission",
            "Entering an encounter",
            "Entering the Matrix",
            "ALARMED",
            "make test-audio-state",
            "Physical listening remains release-blocking",
        ),
        "manual audio-state checklist",
    )

    for asset in EXPECTED_ASSETS:
        manifest = manifests.get(asset["manifest"])
        if not isinstance(manifest, dict):
            fail(f"audio state manifest is missing: {asset['manifest']}")
        artifacts = manifest.get("artifacts")
        if (
            manifest.get("schema_version") != 1
            or manifest.get("generator") != asset["generator"]
            or not isinstance(artifacts, list)
            or len(artifacts) != len(EXPECTED_ASSETS)
            or any(not isinstance(item, dict) for item in artifacts)
        ):
            fail(f"audio state manifest differs: {asset['manifest']}")
        manifest_root = Path(asset["manifest"]).parent
        relative_asset = Path(asset["path"]).relative_to(
            manifest_root
        ).as_posix()
        matches = [
            item for item in artifacts
            if item.get("file") == relative_asset
        ]
        if len(matches) != 1:
            fail(f"audio state manifest artifact differs: {asset['id']}")
        artifact = matches[0]
        seam = artifact.get("seam")
        if (
            artifact.get("cue") != asset["source_cue"]
            or artifact.get("loop") is not True
            or artifact.get("sha256") != asset["sha256"]
            or artifact.get("sources") != []
            or not isinstance(seam, dict)
            or seam.get("seamless") is not True
        ):
            fail(f"audio state manifest artifact differs: {asset['id']}")
        if asset_hashes.get(asset["path"]) != asset["sha256"]:
            fail(f"audio state asset checksum differs: {asset['id']}")

    requirement = profile_requirement(profile, "CR-PROD-006")
    if requirement.get("status") != "DONE":
        fail("CR-PROD-006 is not sealed DONE in the parity profile")
    evidence = requirement.get("evidence")
    required_evidence = {
        "audio.cfg",
        "src/audio.h",
        "src/audio.c",
        "src/game.h",
        "src/main.c",
        "src/profile.c",
        "docs/audio-state-checklist.md",
        "packaging/audio-state-policy.json",
        "tools/check_audio_state_policy.py",
        "tests/test_audio_state_policy.py",
        "assets/audio/adaptive/manifest.json",
        "tools/generate_adaptive_audio.py",
        "Makefile",
    }
    if not isinstance(evidence, list) or not required_evidence.issubset(
        set(evidence)
    ):
        fail("CR-PROD-006 parity evidence is incomplete")

    archive_requirements = {
        "audio.cfg",
        "docs/audio-state-checklist.md",
        "packaging/audio-state-policy.json",
        "tools/generate_adaptive_audio.py",
        *(asset["path"] for asset in EXPECTED_ASSETS),
        *(asset["manifest"] for asset in EXPECTED_ASSETS),
    }
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    archive_paths = provenance.get("required_archive_paths")
    if not isinstance(archive_paths, list) or not archive_requirements.issubset(
        set(archive_paths)
    ):
        fail("release provenance omits audio-state artifacts")
    for path in (
        "audio.cfg",
        "docs/audio-state-checklist.md",
        "packaging/audio-state-policy.json",
        "assets/audio/adaptive/manifest.json",
        "tools/generate_adaptive_audio.py",
    ):
        if f'"{path}"' not in package_source:
            fail(f"release package omits audio-state artifact: {path}")
    if 'root / "assets/audio/adaptive"' not in package_source:
        fail("release package omits the adaptive audio asset tree")

    return {
        "settings": 6,
        "buses": len(EXPECTED_BUSES),
        "contexts": len(EXPECTED_STATE["contexts"]),
        "scenes": len(EXPECTED_STATE["music_scenes"]),
        "districts": len(EXPECTED_STATE["district_ambience"]),
        "entries": EXPECTED_AUTOMATED["entries"],
        "exits": EXPECTED_AUTOMATED["exits"],
        "transitions": EXPECTED_AUTOMATED["music_transitions"],
        "district_transitions": EXPECTED_AUTOMATED[
            "district_transitions"
        ],
        "ambience": len(EXPECTED_STATE["district_ambience"]),
        "alarms": 2,
        "ducks": EXPECTED_AUTOMATED["ducks"],
        "fades": EXPECTED_AUTOMATED["fades"],
        "assets": len(EXPECTED_ASSETS),
        "manual_scenarios": len(EXPECTED_MANUAL["scenarios"]),
    }


def load_json(path: Path) -> object:
    return json.loads(path.read_text(encoding="utf-8"))


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def check(policy_path: Path, project_root: Path) -> dict[str, int]:
    project = project_root.resolve()
    manifests = {
        asset["manifest"]: load_json(project / asset["manifest"])
        for asset in EXPECTED_ASSETS
    }
    hashes = {
        asset["path"]: sha256_file(project / asset["path"])
        for asset in EXPECTED_ASSETS
    }
    return validate(
        load_json(policy_path.resolve()),
        config_source=(project / "audio.cfg").read_text(encoding="utf-8"),
        audio_header=(project / "src/audio.h").read_text(encoding="utf-8"),
        audio_source=(project / "src/audio.c").read_text(encoding="utf-8"),
        game_header=(project / "src/game.h").read_text(encoding="utf-8"),
        profile_source=(project / "src/profile.c").read_text(
            encoding="utf-8"
        ),
        main_source=read_source(project, "src/main.c"),
        makefile=(project / "Makefile").read_text(encoding="utf-8"),
        readme=(project / "README.md").read_text(encoding="utf-8"),
        checklist=(project / "docs/audio-state-checklist.md").read_text(
            encoding="utf-8"
        ),
        profile=load_json(project / "packaging/full-parity-profile.json"),
        provenance=load_json(project / "packaging/release-provenance.json"),
        package_source=(project / "tools/package_release.py").read_text(
            encoding="utf-8"
        ),
        manifests=manifests,
        asset_hashes=hashes,
    )


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate Chumrunner's audio-state policy"
    )
    parser.add_argument(
        "policy", type=Path, help="path to audio-state-policy.json"
    )
    parser.add_argument(
        "--project-root",
        type=Path,
        default=Path("."),
        help="project root containing source and policies",
    )
    args = parser.parse_args()
    try:
        result = check(args.policy, args.project_root)
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"FAIL audio-state-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS audio-state-policy "
        f"settings={result['settings']} buses={result['buses']} "
        f"contexts={result['contexts']} scenes={result['scenes']} "
        f"districts={result['districts']} entries={result['entries']} "
        f"exits={result['exits']} transitions={result['transitions']} "
        f"ambience={result['ambience']} "
        f"district-transitions={result['district_transitions']} "
        f"alarms={result['alarms']} "
        f"ducks={result['ducks']} fades={result['fades']} "
        f"assets={result['assets']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
