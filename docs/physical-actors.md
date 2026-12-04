# Native Physical Actors

Each identity has an illustrated pose sheet based on its existing four-view turnaround.
The producer cropped the front, profile and back sequences, mirrored the opposite
profile and aligned every frame at the feet. The reviewed rows live in
`assets/graphics/source/painted/actors/`.

Chumrunner's exploration and physical encounters use one final-resolution
actor language. Every body is drawn as a 28×32 cell and reaches the logical
game canvas at that exact size. Exploration and combat therefore preserve the
same silhouette scale, foot anchor, palette density, and directional read
instead of changing character proportions between modes.

The runner atlas contains all ten recruitable runners plus Mara Velle. The
hostile atlas contains one row for each of the twelve behavior roles:
assault, ranged, cover, hunter, sentry, support, breacher, suppressor,
controller, saboteur, adept, and Matrix-linked. Runner rows are selected by
stable runner ID; hostile rows are selected by the encounter archetype's AI
role. This keeps appearance tied to gameplay identity rather than encounter
order or a generic faction body.

Each row contains four directions—down, left, right, and up—and nine gameplay
states: idle, two walk phases, aim, action, support, hit, reload, and down.
Movement selects its travel direction. Aim, attack, support, and reaction
states face their authoritative target when one exists. Incapacitation and
surrender use the down state. Reduced-motion mode retains direction and
gameplay state while replacing optional alternating gait with a stable idle
pose.

The transparent atlases use up to twenty-four colors per cell including
transparency, with fully transparent or fully opaque alpha. Every one of the
396 runner/contact cells and 432 hostile cells is nonempty and byte-distinct.
`tools/generate_native_actors.py` is the reproducible source and writes the
PNG sheets directly at runtime resolution; no resize or intermediate
color-key step is part of this path. Procedural fallback bodies remain
available if an installed graphics pack cannot be loaded.

## Deterministic acceptance

Run:

```sh
make native-actors
make test-physical-actors
./chumrunner --physical-actors-test build/physical-actors
```

The generator check rejects atlas drift. The native render replay writes
thirteen 960×540 fixtures: four exploration directions, four runner groups
covering all ten recruitable identities, four hostile groups covering all
twelve roles, and Mara in her authored interior. CRC-32 values lock those
images and the replay is repeated in distinct process environments.

`packaging/physical-actor-policy.json` locks atlas geometry and hashes,
coverage, runtime row selection, direction and state wiring, reduced-motion
behavior, captures, documentation, and release integration. `make
test-package` compares the support files with the archive and executes the
same replay from the packaged game and packaged graphics.
