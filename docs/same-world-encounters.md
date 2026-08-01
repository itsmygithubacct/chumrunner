# Same-World Encounters

Chumrunner encounters take place directly in the authored district or interior
where contact begins. Entering combat does not replace the location with a
separate tactical board. The active runner keeps the same fixed-point world
position, the camera stays centered on that runner, and the existing ground,
walls, water, cover, doors, terminals, objectives, ambient treatment, and
foreground props remain visible.

The encounter space is the full 20-by-12 authored area. Its tile meanings are
shared with traversal: solid walls block movement and sight, floodwater is a
combat hazard, cover remains cover, restricted doors follow their unlocked
state, job and extraction cells remain objectives, and terminal or interior
markers retain their authored visual identity. Hostiles and companions are
placed into legal nearby world cells instead of fixed deployment coordinates.
All actors are anchored at their feet in 32-pixel world cells. Actors, props,
residents, and tall landmarks share one ground-contact-Y depth queue with
explicit stable kind and identity tie-breaks, so exploration and combat keep
the same deterministic occlusion.

## Canonical landmark route

Null Market's opening route now carries three large, authored silhouettes in
addition to the reusable district materials. The safehouse canopy combines an
amber tarp, two steel supports, a hanging lamp, a cot, and a utility locker.
The courier spine spans the parcel exchange with a gantry, suspended parcels,
a diamond route beacon, sorting rack, and objective pedestal. The ferry arcade
joins three distinct storefronts: linked exchange rings, a skiff over waves,
and a ready-room shield, all beneath a dock crane and cable rail.

Four muted ambient residents work along that route as a scrap sorter,
courier, stall keeper, and dockhand. Their small activity cycles, vent steam,
water glints, and hanging parcels freeze under reduced motion. Cables, coiled
scrap, refuse, benches, lockers, parcel racks, counters, and crane fittings
remain scenery only; authored tile collision and interaction locations remain
the spatial authority.

The deterministic renderer locks `null-market-landmarks` and
`null-market-landmarks-encounter` at the same courier-spine camera position,
plus `null-market-ferry` at the arcade. The encounter capture preserves the
landmark, resident, and story-prop art in the shared depth queue while adding
only same-world combat actors and cues.

## Movement and combat

Live encounters use the same deterministic 30-update-per-second fixed-point
clock as world traversal. Holding a keyboard direction or controller axis
moves the active runner at actor scale. Cardinal movement advances 512 of the
4,096 fixed units in a cell per update; diagonals use 362 units per axis.
The same proposed-position feet box and separated-axis resolver used during
travel preserve sliding along authored walls. A blocked full step tries a
half step and then a single-direction corner nudge. Crossing a cell spends one
action point and applies that cell's cover, noise, hazard, and exit rules.

The tactical pause remains available for deliberate commands. A paused
directional command moves one authored cell and spends one action point.
Companion and hostile cell decisions are authoritative immediately, while
their sprites interpolate across the cell at the same actor-scale speed. Aim
lines, attacks, spell feedback, target brackets, shadows, and the scrolling
camera all consume those shared world positions. Aim forecasts use a compact
target-anchored tag; round, action-point, and noise state lives in the party
rail, and command text stays in the off-playfield message strip.

## Physical retreat and continuity

District and interior exits are marked during an encounter. Pressing Escape
away from an exit explains the route but does not teleport the crew out.
Retreat occurs when the active runner physically reaches an authored travel or
exit cell. Combat resolution and retreat both preserve the runner's resulting
world position, so the scene never returns at an unrelated location.

Entering the Matrix settles transient companion and hostile interpolation
before changing modes. Returning to physical space therefore restores a valid
encounter on the same authored location.

## Save and migration

Version-17 saves treat crew and hostile encounter cells as absolute authored
world cells. The active runner's durable world cell, subcell offsets, and
facing preserve an in-progress continuous position. Companion and hostile
interpolation offsets are presentation state and are rebuilt or settled.

Version-16 encounter saves used local tactical coordinates. Migration anchors
the active runner at the saved world position, translates the remaining
formation around that anchor, finds legal authored cells, and preserves the
saved active-runner subcell offset. Re-encoding produces a canonical
version-17 payload.

## Deterministic acceptance

Run:

```sh
make test-same-world-encounters
./chumrunner --same-world-encounter-test
```

The native replay proves origin continuity, held actor-scale movement,
feet-based proposed-position collision, the shared corner-nudge fallback,
eight authored tile semantics, companion and hostile interpolation, Escape
behavior, physical exit retreat, post-combat position continuity,
deterministic paired simulation, current-version round trips, version-16
migration, keyboard input, controller input, and release-all handling. It runs
before graphics initialization and is repeated in distinct process
environments.

`packaging/same-world-encounter-policy.json` locks the runtime, render, input,
save, documentation, build, and release-package wiring. `make test-package`
compares both support files with their archived copies and runs the replay
directly from the packaged executable.
