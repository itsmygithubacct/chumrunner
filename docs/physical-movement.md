# Physical World Movement

World traversal uses continuous, held movement on Chumrunner's deterministic
30-update-per-second clock. Pressing a direction changes facing immediately;
holding it advances the party every fixed update, and releasing it stops the
party without depending on keyboard repeat rate or render speed. Keyboard,
arrow-key, and controller-stick routes all feed the same semantic input state.

The world position uses 4,096 fixed units per authored map cell. Cardinal
movement advances 512 units per update, or one map cell every eight updates.
Diagonal movement advances 362 units on each axis, keeping its total speed
within one fixed unit of cardinal speed. Opposite directions cancel on their
shared axis. Releasing one of them immediately resumes the remaining held
direction and updates facing.

The party collides through a feet-centered rectangular footprint rather than
the full sprite image. Every cell touched by that footprint must be walkable.
Horizontal and vertical candidates are resolved separately, so a diagonal
approach slides along an open edge instead of snagging or crossing a solid
corner. Entering a new logical cell still invokes the existing authored step,
travel, facility-awareness, prompt, encounter, and campaign-time rules once.

The renderer, party formation, occlusion tests, and scrolling camera consume
the same subcell position. The actor and camera therefore move together
between cell centers while depth ordering remains tied to the actors' feet.
Live physical encounters reuse this fixed-point clock and spend one action
point whenever the active runner crosses an authored cell. Their additional
rules are documented in `docs/same-world-encounters.md`.

## Save and restore

Version-17 and version-16 saves preserve the logical cell, subcell offsets,
and facing.
Keyboard or controller intent is session input and is cleared at the save
boundary. Version-15 and earlier saves have no subcell record, so migration
places the party at the stored cell center facing down. Re-encoding either
path produces one canonical payload.

## Deterministic acceptance

Run:

```sh
make test-physical-movement
./chumrunner --physical-movement-test
```

The native replay proves held press/release behavior, opposing-direction
cancellation, normalized diagonals, immediate facing, footprint blocking,
open-axis sliding, logical cell entry, byte-identical simulations, current and
previous-version save paths, keyboard input, controller input, and release-all
handling. It runs before graphics initialization and is repeated under two
distinct process environments.

`packaging/physical-movement-policy.json` locks the runtime, input, collision,
render, save, documentation, and release wiring. `make test-package` compares
both support files with their archived copies and runs the replay directly
from the packaged executable.
