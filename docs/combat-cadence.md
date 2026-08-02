# Physical Combat Cadence

Physical encounters run on the same deterministic fixed-step loop as the rest
of Chumrunner. The runtime advances at 30 updates per second. While an
encounter is live, every 24 updates—800 milliseconds—companions follow their
selected posture and hostiles move, attack, reload, retreat, or use their role
behavior. Waiting is therefore a tactical choice, not a way to freeze the
battle.

The compact lower combat strip says `LIVE`, shows the current round and AP,
and identifies either the selected target and condition or the current alert
and hostile count. Its progress bar fills toward the next phase. Target and
damaged-actor vital bars remain beside their bodies in the world. Player
movement and commands respond immediately. The existing three-point AP budget
remains the initiative and recovery budget: spending the last AP in live play
advances the shared hostile/companion phase immediately. There is one
movement, damage, armor, status, ammunition, and AI model.

## Tactical command pause

Press `T`, or select `TACTICAL PAUSE` on the controller command strip, to hold
the action clock. The strip changes to the text label `PAUSE` and an amber bar,
so the state is not communicated by color alone. Commands still use normal AP,
ammunition, line-of-sight, and consequence rules. The partial action window is
preserved.

Spending the last AP while paused returns the encounter to live cadence. The
preserved window then reaches the same hostile/companion phase it would have
used without the pause. Pressing `T` again before the budget is exhausted also
resumes the clock. Tactical pause is an input adapter over the shared rules,
not a separate turn-based combat mode.

If a save is restored in an encounter, transient pause input is cleared and a
fresh 24-update live window begins. This avoids a hostile action on the first
restored frame while keeping every durable combat condition intact.

## Combat-linked Matrix pressure

Entering the Matrix from a live encounter clears tactical pause. Each exhausted
Matrix AP budget resolves one shared physical companion/hostile phase before
Matrix AP refreshes. Movement, hot-loading, program execution, and a successful
objective completed on the last AP all use this bridge. Matrix time is therefore
not a shelter from the physical fight.

The operator remains fixed at the jack-in cell and is unavailable to companion
AI during that phase. Other conscious runners execute their selected postures;
`FOLLOW` treats the exposed operator as its anchor. Hostiles retain their normal
targeting, movement, ammunition, morale, armor, damage, status, reinforcement,
and deterministic RNG rules. Hunters and Matrix-linked threats pursue the
actual selected operator rather than a fixed crew slot. Entering the Matrix and
resolving a host phase clear the old selected runner's brace bonus; the body
receives only cover at its own physical cell. Spoof's linked-phase suppression
is consumed by this same phase. Jacking in also drops the operator's armed
overwatch, and the unavailable body cannot fire physical reaction shots during
host pressure; ordinary active-runner overwatch remains unchanged. Matrix
support can therefore protect the body without creating a second combat model.

The Matrix rail says `HOST EXPOSED`, then names the operator and shows physical
HP and trace. A `HOST PHASE //` message reports the resolved physical reaction.
If the operator's body goes down, the run stops immediately: forced dumpshock
damages the deck, adds Stun, preserves the trace consequence, and returns to the
encounter. A full crew wipe still follows the normal persistent failure and
safehouse recovery path. Movement, hot-loading, and all five program roles
propagate that forced-disconnect result as a trace event, so input and audio do
not report a normal Matrix action after the body has fallen. Physical
Matrix-linked hits synchronize the trace stage after the full host phase, so a
final-AP hit that crosses the locked threshold still applies alarm,
reinforcement, and sensor consequences to the completed objective.

Physical victory remains authoritative too. If a defending companion clears
the last hostile, the physical return route becomes the world. A triggered
encounter cinematic takes over cleanly; when that phase coincides with the
final Matrix AP, the successful objective commits exactly once while the
already-started physical cinematic remains active.

Committed actions remain readable beside the actors rather than only in the
message line. Runners and hostiles use authored action, impact-reaction,
disabled, and defeated poses. `!` marks impact, `=` marks reload, and `+`
connects field support to its recipient; every marker also has an explicit
text label. Defeated hostiles remain anchored to their final encounter cell.

Those anchored defeats now shape later approach movement. Two defeated,
non-surrendered hostiles within one step mark a killzone cell; an advancing
hostile routes around a clear alternative or holds when every improving step
is a killzone. Retreat movement remains available. The same shared phase also
applies morale-based panic fire, while crew attacks resolve ambush damage and
their local wake radius immediately rather than waiting for the next cadence
deadline.

The deliberate, normal, and fast battle-speed settings affect attack and
feedback presentation only. Equal update counts always produce equal combat
outcomes.

## Deterministic acceptance

Run:

```sh
make test-combat-cadence
./chumrunner --combat-cadence-test
```

The native replay proves the 30 Hz runtime and 24-update deadline, an idle
hostile phase, byte-identical simulations, pause and partial-window resume,
both live and paused AP bridges, all three presentation-speed profiles, and a
canonical version-17 save round trip. It also proves combat-linked Matrix host
pressure, operator immobility, companion defense, pause equivalence, Spoof's
physical suppression, dynamic non-default operator targeting, local-only cover,
operator overwatch exclusion alongside ordinary overwatch preservation,
forced dumpshock through movement, loading, and all five program roles, a
final-AP objective concurrent with physical victory, locked trace crossed by a
final-AP Matrix-linked hit, and Matrix host save/resume equivalence. It runs
before graphics initialization and is repeated under two distinct process
environments.

`packaging/combat-cadence-policy.json` locks the runtime, UI, input, save,
documentation, and release wiring. `make test-package` compares both support
files with their archived copies and runs the replay directly from the
packaged executable.
