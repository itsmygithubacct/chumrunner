# Chumrunner graphics pack

This directory contains the first original production graphics pack for Chumrunner. It was generated on 2026-07-22 with OpenAI's built-in image generator exclusively from original Chumrunner descriptions.

`source/` preserves immutable generated masters, including magenta chroma sheets. `atlases/` contains chroma-cleaned, despilled PNGs normalized to exact cell grids. `bitmaps/backdrops/` contains each encounter scene as both a 320×180 PNG and a P6 PPM for package compatibility. `cinematics/` contains eighteen reviewed 1280×720 story plates and their game-owned scene index; the larger cinematic masters are not kept in this repository.

`title/` holds the art for the title screen and Dossier: the 1280×720
title key art (three runners and a drone on a rainy rooftop above Tidelock)
and a 384×96 RGBA sheet of four 96×96 ending emblems for the Dossier. Both
were generated on 2026-12-02 with OpenAI's built-in image generator from
original Chumrunner descriptions, using the existing cinematics as style
references. They contain no text; the game draws every word over them.
`title/prompts.json` records the prompts and `title/PROVENANCE.md` the exact
crop, chroma, and resize steps. Untouched masters are in `source/title/`.

The production sheets in `source/painted/` are the reviewed, cleaned masters at
logical resolution. `prompts.json` records the original image-generation requests.
The actor prompt was applied once per identity, with that character’s existing
four-view turnaround as the reference. The original title painting, emblems,
portrait likenesses, cinematic plates and four encounter backdrops remain in use.

- **Actors** use 28×32 transparent cells. Each of the eleven friendly rows and
  twelve hostile rows has nine poses in four directions. Front, profile and
  back poses were cut from illustrated sequences. The opposite profile is
  mirrored. The cuts remove stray edge fragments, preserve foot anchors,
  use binary alpha and retain up to 23 visible colors per cell.
- **Districts** use eight rows of eight opaque 32×32 tiles. Each material was
  cropped inside the sheet gutter, downsampled with Lanczos and reduced to
  at most twenty colors. Darker pavement keeps the crew legible. Walls,
  doors, water, cover and terminals occupy their existing map cells.
- **Architecture** includes 56 district landmarks and 36 mission fixtures
  on 64×64 grids. Resident sprites use a smaller footprint inside those
  cells. The source cuts were fitted proportionally and bottom-aligned.
- **Matrix** has eight node monuments, thirty ICE poses and eighteen persona
  and effect cells on a 48×64 grid. The **object catalog** has 96 inventory,
  spell, status and system icons on a 24×24 grid. These sheets and the
  architectural sheets each use fifteen visible colors and binary alpha.

The native generator targets pack the unfiltered PNG source strips by row
with Python’s standard library. `make test-graphics` reproduces the runtime
PNGs and verifies their digests. The runtime reads the packed assets directly.

The game loads the PNG backdrops, native eight-district atlas, character,
portrait, object, landmark, and mission-site sheets, plus cinematic plates at
startup.
Every exterior, public interior,
restricted interior, and mission instance selects the material row owned by
its district. On load, the cinematic player samples every 1280×720 plate into
a 320×180, 32-color runtime image with deterministic ordered texture. Caption
pages and nearest-neighbor camera timing are composed over that fixed image.
An eighteen-tick opening bridge retracts the live gameplay party rail and is
omitted in reduced-motion mode. Collision-authoritative map geometry and
semantic props remain layered with the district art so movement and state stay
legible. Both gameplay and cinematics retain readable fallback rendering when
packaged images are unavailable.

The conversation panel loads `atlases/portraits-native.png` for every authored
speaker. The same stable identities appear in party, Matrix-operator,
runner-contract, cinematic, and interlude views. Recruited runners and all
twelve hostile behavior families retain their distinct physical sheets in
world and combat views.

The graphics-pack contract is in `manifest.json`, and its `cinematic_index`
field points to the separate still-scene contract. Cinematic text remains a
localizable UI layer rather than part of the art. Cell coordinates are
zero-based: `x = column * cell_width`, `y = row * cell_height`. Transparent
sheets use straight RGBA; environment and backdrop sheets are opaque. Use
nearest-neighbor sampling for atlas pixel art.

Run `make test-graphics` after changing any generated file or grid metadata.
This provenance record documents the workflow; it is not a legal opinion
about any particular distribution.
