"""Logical C source units shared by the policy checkers.

`src/game.c`, `src/main.c`, and `src/render.c` each began as one translation
unit and are now implemented by a private header plus several modules. Policy
evidence still names the logical unit, so checkers read every file of a unit
as one text, in this order. The private header comes last and is read only up
to its cross-module declarations: checkers look for definitions, and a
prototype left behind must not stand in for a definition that was removed.
Any other path reads as the single file it names.
"""

from __future__ import annotations

from pathlib import Path, PurePosixPath


SOURCE_UNITS: dict[str, tuple[str, ...]] = {
    "src/game.c": (
        "src/game.c",
        "src/game_world.c",
        "src/game_crew.c",
        "src/game_economy.c",
        "src/game_combat.c",
        "src/game_story.c",
        "src/game_matrix.c",
        "src/game_validate.c",
        "src/game_save.c",
        "src/game_selftest.c",
        "src/game_selftest_economy.c",
        "src/game_selftest_campaign.c",
        "src/game_selftest_combat.c",
        "src/game_selftest_systems.c",
        "src/game_selftest_story.c",
        "src/game_selftest_state.c",
        "src/game_selftest_roster.c",
        "src/game_selftest_routes.c",
        "src/game_internal.h",
    ),
    "src/main.c": (
        "src/main.c",
        "src/main_tests.c",
        "src/main_render_tests.c",
        "src/main_art_tests.c",
        "src/main_input_tests.c",
        "src/main_ui_tests.c",
        "src/main_release_tests.c",
        "src/main_capture.c",
        "src/main_effect_tests.c",
        "src/main_internal.h",
    ),
    "src/render.c": (
        "src/render.c",
        "src/render_assets.c",
        "src/render_world.c",
        "src/render_hud.c",
        "src/render_combat.c",
        "src/render_matrix.c",
        "src/render_story.c",
        "src/render_workstation.c",
        "src/render_internal.h",
    ),
}


def unit_files(relative: str | PurePosixPath) -> tuple[str, ...]:
    key = PurePosixPath(relative).as_posix()
    return SOURCE_UNITS.get(key, (key,))


DECLARATIONS_MARKER = "/* Cross-module declarations"


def read_source(root: Path, relative: str | PurePosixPath) -> str:
    texts = []
    for path in unit_files(relative):
        text = (Path(root) / path).read_text(encoding="utf-8")
        if path.endswith("_internal.h"):
            text = text.split(DECLARATIONS_MARKER, 1)[0]
        texts.append(text)
    return "\n".join(texts)
