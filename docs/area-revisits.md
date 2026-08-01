# Reusable area visits

Chumrunner treats a district as a persistent place, not as a disposable
mission backdrop. The authored terrain, links, landmarks, and action positions
stay fixed while a small visit record changes who is present and how prior
events are presented.

Brine Ward is the reference implementation. Its authored map remains 20 by 16
cells on every visit. Mission stage 3 presents Nix at the relay contact point;
mission stage 8 presents Patch there instead. Once stage 8 is complete, neither
contact remains in the exterior. The recorded choice from dialogue 8 then
selects one of three aftermaths.

## Visit table

| Visit | Selection | Contact | Presentation | Population mask | Inspect copy |
| --- | --- | --- | --- | ---: | --- |
| `baseline` | Fallback | None | Baseline | 0 | Authored area copy |
| `nix-on-deck` | Mission stage 3 | Nix | Active | 1 | Authored area copy |
| `patch-on-deck` | Mission stage 8 | Patch | Active | 3 | Authored area copy |
| `swarm-destroyed` | Stage 9 or later, dialogue 8 choice 0 | None | Disrupted | 5 | Pumps are dark and crews work by hand |
| `swarm-rewritten` | Stage 9 or later, dialogue 8 choice 1 | None | Monitored | 10 | Live pumps carry local-channel warning lamps |
| `manual-control` | Stage 9 or later, dialogue 8 choice 2 | None | Manual | 15 | A local switchboard runs without relationship telemetry |

The baseline is deliberately broad. More specific stage and dialogue
conditions take precedence. An active mission-stage visit therefore wins over
an already recorded briefing choice; the aftermath appears only from stage 9
onward.

Population masks are presentation inputs, not durable simulation state. They
let the renderer vary residents, work crews, warning fixtures, and repair
activity without moving walls or portals. Presentation variants likewise
decorate the stable authored map instead of substituting a second map.

## Actions and actors

The two dialogue actions share the established contact location. Runtime actor
visibility uses the same durable mission-stage input as visit selection, so
exactly Nix is available at stage 3, exactly Patch is available at stage 8,
and neither is available in an aftermath. Hidden actors cannot be opened
through interaction dispatch.

An area visit may override the message of an existing action by action ID. The
three aftermath visits override `brine-ward-inspect`; baseline and active visits
continue to use the message authored on that action. Overrides do not create
new action positions, verbs, or effects.

## Persistence boundary

Visit selection is a pure derived view over existing version-17 fields:
`mission_stage`, `dialogue_flags`, and `dialogue_choice_history`. A visit ID,
population mask, presentation value, and action-message override are never
written to a save. This feature adds no save field and does not change the save
version.

Leaving Brine Ward and entering it again must select the same visit while those
durable inputs are unchanged. Encoding and restoring a save must do the same.
Selection must not mutate the game state, consume an action, or record a second
copy of the outcome.

## Acceptance replay

`chumrunner --area-revisit-test FILE` exercises all six visit selections,
contact visibility, inspect-message routing, leave-and-re-enter invariance, and
save-and-load invariance. It also writes five deterministic 960 by 540 captures
using these suffixes:

- `baseline` (`dfcadc2f`)
- `patch-on-deck` (`a88d173f`)
- `swarm-destroyed` (`61d1f442`)
- `swarm-rewritten` (`dfdcb655`)
- `manual-control` (`d4d54a60`)

Every capture must differ from the other four. Nix is covered by the logic and
actor-visibility replay; the two active-contact visits intentionally share the
same presentation class. The replay reports those CRC32 values so presentation
drift is visible at the acceptance boundary.

The authored visit schema is closed: unknown fields, unpaired dialogue-choice
requirements, invalid stage ranges, unknown action IDs, and unsupported
presentation names are rejected before runtime.
