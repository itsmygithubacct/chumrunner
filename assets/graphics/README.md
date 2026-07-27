# Chumrunner graphics pack

This directory contains the first clean-room production graphics pack for Chumrunner. It was generated on 2026-07-22 with OpenAI's built-in image generator exclusively from original Chumrunner descriptions.

`source/` preserves immutable generated masters, including magenta chroma sheets. `atlases/` contains chroma-cleaned, despilled PNGs normalized to exact cell grids. `bitmaps/backdrops/` contains each encounter scene as both a 320×180 PNG and a P6 PPM for package compatibility. `cinematics/` contains eighteen reviewed 1280×720 story plates and their game-owned scene index; the larger cinematic masters remain in the private research workspace.

`atlases/null-market-native.png` is separate from those generated masters. The
project-owned `tools/generate_native_environment.py` draws its eight opaque
32×32 cells directly at final logical resolution with a fixed twenty-color
palette. No resize or chroma pass occurs between that source program and the
runtime atlas. `make native-environment` reproduces it, and
`make test-graphics` rejects byte drift.

The game loads the PNG backdrops, native Null Market atlas, character sheets,
and cinematic plates at startup. It selects backdrops by current area or
Matrix mode, while the native cinematic player combines each plate with
authored caption pages and camera timing. Map, tactical, and Matrix geometry
remains layered over the backdrop art so collision and state stay legible.
Both gameplay and cinematics retain readable fallback rendering when packaged
images are unavailable.

The conversation panel also loads `atlases/portraits.png` for the authored
Mara Velle, Patch, and Cipher appearances. Speaker text remains the identity
fallback whenever a conversation has no assigned portrait or the atlas is
unavailable.

The graphics-pack contract is in `manifest.json`, and its `cinematic_index`
field points to the separate still-scene contract. Cinematic text remains a
localizable UI layer rather than part of the art. Cell coordinates are
zero-based: `x = column * cell_width`, `y = row * cell_height`. Transparent
sheets use straight RGBA; environment and backdrop sheets are opaque. Use
nearest-neighbor sampling for atlas pixel art.

Run `make test-graphics` after changing any generated file or grid metadata.
This provenance record documents the workflow; it is not a legal opinion
about any particular distribution.
