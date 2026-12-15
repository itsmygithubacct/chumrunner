# World scroll

Chumrunner locks the scrolling world under `CR-PRESENT-002`: major
exterior and mission areas must scroll for more than two viewport
widths *and* more than two viewport heights, with
clamped integer camera tracking.
The evidence is a deterministic camera route, not a screenshot:
`./chumrunner --world-scroll-test` measures the shipped geometry, walks a
fixed five-stop route with the real held-movement pipeline, and samples
the camera the renderer itself configures at every stop.

## The measured geometry

Every authored area is `GAME_WORLD_COLUMNS` x `GAME_WORLD_ROWS` cells of
`WORLD_TILE_SIZE` logical pixels, drawn into a `WORLD_VIEW_WIDTH` x
`WORLD_VIEW_HEIGHT` logical viewport. The instrument derives the numbers
from those macros rather than restating them.

| Measure | Value |
|---|---|
| World | 640x512 logical px (20 x 16 cells of 32) |
| Viewport | 258x224 logical px |
| Extent | 2.48 viewport widths, 2.28 viewport heights |
| Camera clamp | 382 x 288 logical px (world minus viewport) |

Both ratios must be strictly greater than two. A world exactly two
viewports wide or tall fails the gate, and shrinking the row count back
to the old 12-row map fails it immediately.

## The camera the instrument observes

`src/render.c` owns the camera. `scrolling_world_camera` centres the
viewport on the player's subcell world position, clamps the origin into
`[0, world - viewport]` on both axes, and only then floors it onto whole
logical pixels. `configure_scrolling_world_view` — the function the
interactive `game_render` frame calls for both `GAME_MODE_WORLD` and
`GAME_MODE_ENCOUNTER` — consumes exactly that origin, and
`game_world_camera_sample` publishes exactly that origin to the
instrument. There is deliberately no second copy of the arithmetic: a
test that recomputed the camera would assert against itself and could
never observe a regression in the shipped renderer.

The published sample carries both the clamped origin *and* the same value
before the whole-pixel floor, so the instrument can prove the floor is
doing work rather than assuming it. The checker also asserts the clamp
runs before the floor; a floor applied first would be silently discarded
by the clamp that followed it.

## The deterministic route

The route starts from `game_init` in Null Market and never teleports the
player: every leg holds a direction through `game_set_movement_input` and
advances `game_update`, so each sampled camera origin belongs to a
position the authored collision data actually allows. The route asserts
it stays in `GAME_MODE_WORLD` and in the starting area, so a stray travel
trigger or a forced encounter fails the run instead of quietly relocating
the camera.

| Stop | Reached by | Camera origin |
|---|---|---|
| west | hold left to the authored wall | 0, 0 |
| north | hold up to the authored wall | 0, 0 |
| east | hold right along the north lane | 382, 0 |
| south | hold left, then hold down | 0, 228 |
| centre | north lane, east to column 10, south to row 5, short diagonal | 199, 56 |

A targeted walk fails if collision stops the player before the requested
cell. On the former route, a turn at the west wall could leave the player
in column 2. The north lane provides a clear approach. The final sample
also requires both target coordinates after the diagonal.

The final leg is diagonal on purpose. Cardinal traversal advances 512
position units per update, which is a whole number of logical pixels, so
a cardinal-only route lands on an integral camera by accident and the
whole-pixel assertion would be vacuous. Diagonal traversal advances 362
units per axis, which is not, so the centre stop parks the walker on a
subcell position whose raw camera is fractional. The replay reports
`subcell=1` and fails if no stop exercises the floor.

## What the route proves, and what it does not

Across the five stops the camera moves 382 px horizontally and 228 px
vertically. That is 1.48 viewport widths and 1.01 viewport heights when
truncated to hundredths, as in the native report. The east stop reaches
the horizontal clamp. The southern stop stays 60 px inside the vertical
clamp.

The authored map spans 640 by 512 logical pixels, about 2.48 by 2.29
viewports. The route sees 382 + 258 = 640 horizontal pixels and
228 + 224 = 452 vertical pixels along its two axes, about 2.48 by 2.02
viewports. Both measurements exceed two viewports on each axis.

The route walks one area, Null Market. The "every major area" half of the
requirement is carried by `tools/compile_game_content.py`, which runs as
part of the build and refuses to compile any of the 30 authored areas
whose map is not exactly `WORLD_W` x `WORLD_H` cells; the checker asserts
those constants still match the derived 20 x 16 geometry, so no area can
ship smaller than the one the camera route measured.

The vertical maximum, 228, stops 60 px short of the 288 px clamp,
because rows 11-14 are authored `#` and `~` scenery rather than walkable
ground. That boundary is deliberate and was chosen from measurement, not
convenience. Opening row 11 raises the camera maximum to 268 and opening
row 12 reaches the 288 px bound exactly, but each step enlarges the
same-world encounter arena: one open row makes the release-readiness soak
fail its `crew and hostile tactical positions overlap` invariant, and two
open rows additionally break the scripted high campaign route at its
eleventh mission. Both are recorded in the parity pass notes as a latent
spawn-placement defect to fix before the playfield is ever enlarged. The policy records the remaining 60 px gap as
`"south_clamp_reached": false` instead of hiding it, and the checker
cross-checks that flag against the measured maximum, so a future change
that opens the band must update the recorded evidence. Every sample is
still asserted to be inside the clamp on both axes and on a whole pixel.

## Reproduction and automated acceptance

```sh
make world-scroll-policy
make test-world-scroll
./chumrunner --world-scroll-test
```

The binary prints exactly one line:

```
PASS world-scroll world=640x512 view=258x224 extent=2.48x2.28 clamp=382x288 stops=5 camera-x=0..382 camera-y=0..228 travel=382x228 views=1.48x1.01 integer=5 clamped=5 subcell=1
```

`tools/check_world_scroll_policy.py` mirrors every value in
`packaging/world-scroll-policy.json` as a constant, re-derives the world
and viewport geometry from `GAME_WORLD_COLUMNS`, `GAME_WORLD_ROWS`,
`WORLD_TILE_SIZE`, `WORLD_VIEW_WIDTH` and `WORLD_VIEW_HEIGHT`, re-applies
the two-viewport threshold to the derived numbers, asserts the clamp and
floor logic in `scrolling_world_camera` together with their ordering,
asserts that the camera helper is really called by the frame path and by
the accessor rather than merely defined, asserts the replay branch is
dispatched before graphics initialization, and — with `--binary` — runs
the replay in two independent processes in separate working directories
with no asset root, requiring identical stdout, empty stderr, exit 0, and
a byte-exact match against the locked line above. With `--archive` it
repeats the same paired replay from the packaged release.

## Release review

1. Confirm `make test-world-scroll` passes from a clean tree and that the
   replay line matches byte for byte.
2. Confirm `subcell=1` or higher; a drop to zero means the route stopped
   exercising the whole-pixel floor and the integer claim went vacuous.
3. Walk one exterior area to each edge at 1x and confirm the view stops
   flush against the world bound with no gutter and no visible shear on
   diagonal movement.
4. Confirm the camera never jitters by a pixel while the player moves
   diagonally; jitter means the floor was replaced by a round.
5. If the world dimensions, the viewport, or the authored south band ever
   change, update `packaging/world-scroll-policy.json` and this document
   in the same change; the checker refuses to run when they disagree.
