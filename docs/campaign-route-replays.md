# Campaign Route Replays

Chumrunner's release gate completes three noninteractive campaign profiles
through the same runtime actions used by the game. Run them with:

```sh
./chumrunner --campaign-routes-test
```

The command runs before graphics initialization and does not open a terminal,
audio device, display, configuration file, or save directory. It uses compiled
campaign content and emits one stable result line, making it suitable for CI
and fresh package checks.

## Profiles

| Profile | Story missions | Optional work | Repeatable coverage | Finale |
|---|---:|---:|---|---|
| low | 12 | 0 | critical path only | Breakwater |
| median | 12 | 7 | one standard template from every family | Glass Harbor |
| high | 12 | 21 | all three templates from every family | The Price of Friends |

Optional contracts are inserted before the finale after the critical route has
unlocked the campaign's districts and contacts. Each contract uses generation,
negotiation, acceptance, activation, world travel, its physical or Matrix
objective, extraction when required, and terminal settlement. Recovery uses
the normal safehouse, clinic, deck bench, stash, vendor, and ammunition paths;
the replay does not grant objectives, rewards, health, equipment, or campaign
progress directly.
The high profile uses its earned social standing to negotiate the final
Tideglass checkpoint, exercising a noncombat site route after the full
repeatable-contract matrix.

The seven families are bodyguard, bounty, courier, enforcement, Matrix,
acquisition, and extraction. Each has discreet, standard, and contested
templates with different pay, risk, opposition, deadline, quiet, collateral,
and optional-objective terms. A fixed seed base selects both family and
template. If a seed does not produce a playable target for the route's current
persistent state, the replay tries the next seed for that same template at a
stride of 21, up to 64 attempts. The first successful path becomes the route
state, so selection is deterministic without weakening runtime availability
rules.

## Determinism and saves

Each profile is completed twice from a new game. Both copies then receive
4,096 deterministic update ticks. Their 4,096-byte v17 saves must match
byte-for-byte, decode successfully, validate, and re-encode canonically. The
three profile saves must remain distinct.

The locked save fingerprints are:

```text
low       7ba894a4
median    fe877fef
high      271f7649
aggregate 74bd4dd6
```

Across the first replay of each profile, the gate completes 36 story missions
and 28 optional contracts: four Matrix contracts and 24 physical contracts.
It reaches three distinct finale variants, compares three deterministic pairs,
performs six canonical round trips, and applies 12,288 post-campaign ticks.

## Release gates

`make test-campaign-routes` validates the locked policy and runs the native
replay. `make campaign-route-policy` checks the source, profile, build, public
documentation, and release wiring. `make test-package` also verifies the
packaged policy and guide, confirms that the packaged executable matches the
gated binary, and runs the replay directly from the archive.
