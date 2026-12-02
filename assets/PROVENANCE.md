# Asset provenance

Every asset Chumrunner ships is original to this project. No art, sound,
music, character, logo, map, or text is taken from another game or
franchise. Names, places, and faces in Tidelock are invented. This file is
the index; each linked record holds the details.

## Graphics

| Asset | Origin | Record |
|---|---|---|
| Crew, hostile, portrait, interface, item, environment, and backdrop sheets (`graphics/atlases/`, `graphics/bitmaps/`) | Generated 2026-07-22 with OpenAI's built-in image generator from original descriptions, then chroma-cleaned and grid-normalized | [`graphics/README.md`](graphics/README.md), `graphics/manifest.json` (SHA-256 for every file) |
| Native environment, landmark, Matrix, actor, hostile, mission-site, and identity atlases | Drawn at final resolution by project-owned generators in `tools/generate_native_*.py`; `make test-graphics` re-renders and byte-compares them | [`graphics/README.md`](graphics/README.md) |
| Eighteen story plates (`graphics/cinematics/`) | Generated from original scene descriptions; the game converts each to a 32-color runtime image | `graphics/cinematics/index.json`, [`graphics/README.md`](graphics/README.md) |
| Title key art and four Dossier ending emblems (`graphics/title/`) | Generated 2026-12-02 with OpenAI's built-in image generator from original descriptions; masters in `graphics/source/title/` | [`graphics/title/PROVENANCE.md`](graphics/title/PROVENANCE.md), [`graphics/title/prompts.json`](graphics/title/prompts.json) |
| Title logo, menus, Dossier, settings, and HUD chrome | Drawn in code (`src/render*.c`); the logo is a 5x7 block font defined in `src/render_shell.c` | Source |
| Text glyphs | The 8x16 and 7x14 bitmap faces built into the `soft-raster` library (MIT) | `third_party/kilix-game-kit/third_party/soft-raster/` |

Generated masters keep their untouched originals under `graphics/source/`.
No image contains baked-in text; every word on screen is drawn by the game.

## Audio

| Asset | Origin | Record |
|---|---|---|
| 64-cue one-shot bank (`audio/core/noir/`) and state loops (`audio/state/`) | Rendered by the pinned external `python-sound-generator` with fixed seeds; any recorded layer is CC0 or public domain | [`../docs/audio-provenance.md`](../docs/audio-provenance.md), each `manifest.json`, `audio/recording-source-lock.json` |
| District ambience and score layers (`audio/adaptive/`) | Rendered by the project-owned integer synthesizer `tools/generate_adaptive_audio.py`; byte-reproducible with `make adaptive-audio-check` | [`../docs/audio-provenance.md`](../docs/audio-provenance.md), `audio/adaptive/manifest.json` |

## Writing and content

Campaign text, dialogue, contracts, districts, and characters in
`content/` were written for this project.
