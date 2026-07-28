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
| Viewport | 256x224 logical px |
| Extent | 2.50 viewport widths, 2.28 viewport heights |
| Camera clamp | 384 x 288 logical px (world minus viewport) |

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
| east | hold right along the north lane | 384, 0 |
| south | hold left, then hold down | 0, 236 |
| centre | hold up, hold right, then a short diagonal | 200, 84 |

The final leg is diagonal on purpose. Cardinal traversal advances 512
position units per update, which is a whole number of logical pixels, so
a cardinal-only route lands on an integral camera by accident and the
whole-pixel assertion would be vacuous. Diagonal traversal advances 362
units per axis, which is not, so the centre stop parks the walker on a
subcell position whose raw camera is fractional. The replay reports
`subcell=1` and fails if no stop exercises the floor.

## What the route proves, and what it does not

Across the five stops the camera origin ranges over 0..384 horizontally
and 0..236 vertically: 384 px is 1.50 viewport widths of travel and 236
px is 1.05 viewport heights. Both exceed one whole viewport, so the
declared extent is camera-reachable rather than merely declared, and the
horizontal maximum lands exactly on the 384 px clamp.

Two extents therefore exist and the difference matters. The authored map
is 640 x 512 logical pixels, or 2.50 x 2.29 viewports. The union of what
the camera can actually bring on screen is 640 x 460 px, or 2.50 x 2.05
viewports, because the vertical camera stops 52 px short of its bound.
Both figures clear the "more than two viewports on both axes" threshold,
and the smaller one is the honest measure of what a player can see.

The route walks one area, Null Market. The "every major area" half of the
requirement is carried by `tools/compile_game_content.py`, which runs as
part of the build and refuses to compile any of the 30 authored areas
whose map is not exactly `WORLD_W` x `WORLD_H` cells; the checker asserts
those constants still match the derived 20 x 16 geometry, so no area can
ship smaller than the one the camera route measured.

The vertical maximum, 236, stops 52 px short of the 288 px clamp,
because rows 11-14 are authored `#` and `~` scenery rather than walkable
ground. That boundary is deliberate and was chosen from measurement, not
convenience. Opening row 11 raises the camera maximum to 268 and opening
row 12 reaches the 288 px bound exactly, but each step enlarges the
same-world encounter arena: one open row makes the release-readiness soak
fail its `crew and hostile tactical positions overlap` invariant, and two
open rows additionally break the scripted high campaign route at its
eleventh mission. Both are recorded in the parity pass notes as a latent
spawn-placement defect to fix before the playfield is ever enlarged. A
correct invariant is worth more than 52 px of camera travel. The policy
records this as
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
PASS world-scroll world=640x512 view=256x224 extent=2.50x2.28 clamp=384x288 stops=5 camera-x=0..384 camera-y=0..236 travel=384x236 views=1.50x1.05 integer=5 clamped=5 subcell=1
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
