# Chumrunner graphics pack

This directory contains the first original production graphics pack for Chumrunner. It was generated on 2026-07-22 with OpenAI's built-in image generator exclusively from original Chumrunner descriptions.

`source/` preserves immutable generated masters, including magenta chroma sheets. `atlases/` contains chroma-cleaned, despilled PNGs normalized to exact cell grids. `bitmaps/backdrops/` contains each encounter scene as both a 320×180 PNG and a P6 PPM for package compatibility. `cinematics/` contains eighteen reviewed 1280×720 story plates and their game-owned scene index; the larger cinematic masters remain in the private research workspace.

`title/` holds the art for the title screen and Dossier: the 1280×720
title key art (three runners and a drone on a rainy rooftop above Tidelock)
and a 384×96 RGBA sheet of four 96×96 ending emblems for the Dossier. Both
were generated on 2026-12-02 with OpenAI's built-in image generator from
original Chumrunner descriptions, using the existing cinematics as style
references. They contain no text; the game draws every word over them.
`title/prompts.json` records the prompts and `title/PROVENANCE.md` the exact
crop, chroma, and resize steps. Untouched masters are in `source/title/`.

`atlases/null-market-native.png` is separate from those generated masters; the
legacy filename is retained for package compatibility. The project-owned
`tools/generate_native_environment.py` draws its sixty-four opaque 32×32 cells
directly at final logical resolution. Eight rows give Null Market, Azure
Transit, Kestrel Lab, Brine Ward, Sump Gardens, Cinder Steps, Pale Quarter, and
Glassbank distinct floor, frontage, terminal, cover, hazard, wall, and door
materials. Every district row uses no more than fourteen colors. No resize or
chroma pass occurs between that source program and the runtime atlas. `make
native-environment` reproduces it, and `make test-graphics` rejects byte drift.

`atlases/matrix-native.png` follows the same final-resolution rule. The
project-owned `tools/generate_native_matrix.py` draws a transparent 384×448
sheet containing 56 48×64 cells. Eight cells are node monuments, 30 give all
five ICE families distinct idle, entrance, attack, block, damage, and
defeated states, and 18 provide persona and stage effects including action,
portal travel, hit, shield, trace, barrier, objective, and collapse art. The
sheet uses no more than sixteen colors including transparency and reaches the
runtime without a resize or chroma pass. `make native-matrix` reproduces it.

`atlases/actors-native.png` and `atlases/hostiles-native.png` apply that rule
to physical characters. `tools/generate_native_actors.py` draws 28×32 cells
for four directions and nine gameplay states. The first sheet has 396 cells
covering all ten recruitable runners plus Mara Velle; the second has 432 cells
covering all twelve hostile behavior roles. Each cell is nonempty and unique,
each sheet uses no more than sixteen colors including transparency, and the
runtime selects runner rows by stable identity and hostile rows by AI role.
Both exploration and encounters draw these cells at the same physical scale.
`make native-actors` reproduces the sheets, while
`make test-physical-actors` locks their runtime direction, state, identity,
role, reduced-motion, and release behavior.

`atlases/portraits-native.png` and `atlases/objects-native.png` extend the
same rule to recurring identity and gameplay catalogs.
`tools/generate_native_identity_objects.py` draws 40 unique 80×80 portrait
cells for ten runners and ten recurring principals in neutral and high-stakes
states. It also draws 96 unique 24×24 cells covering every item, program,
equipment record, spell, condition, and system cue in stable content order.
Both sheets use binary alpha and no more than sixteen colors. Runtime mappings
carry them through party, inventory, vendor, service, Matrix, encounter,
conversation, cinematic, and interlude views. `make native-identity-objects`
reproduces both sheets, while `make test-identity-object-art` locks their
bytes, mappings, captures, and release behavior.

`atlases/landmarks-native.png` adds authored physical-world identity at the
same final-resolution boundary. `tools/generate_native_landmarks.py` draws 56
transparent 64×64 cells: one for every area, two additional route landmarks
for each exterior after Null Market, one resident activity per district, and
four story-prop clusters. Every cell is nonempty and unique, the complete
sheet uses no more than sixteen colors including transparency, and the runtime
draws it without an intermediate resize. `make native-landmarks` reproduces
the atlas, while `make test-district-landmarks` locks all 56 cell-specific
renderer captures and the reduced-motion equivalence frame.

`atlases/mission-sites-native.png` supplies a second 64×64 landmark layer for
active story work. `tools/generate_native_mission_sites.py` draws 36
transparent cells: objective, security, and extraction fixtures for each of
the twelve authored site kits. The stable mission-index mapping, final-size
rendering, sixteen-color ceiling, unique nonempty cells, actor-aware depth,
and shared exploration/encounter coordinates are locked by
`make test-mission-sites`. `make native-mission-sites` reproduces the atlas.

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
