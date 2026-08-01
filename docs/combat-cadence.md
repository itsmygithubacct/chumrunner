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

Entering and leaving a combat-linked Matrix run holds the physical clock while
the Matrix mode is active. If a save is restored in an encounter, transient
pause input is cleared and a fresh 24-update live window begins. This avoids a
hostile action on the first restored frame while keeping every durable combat
condition intact.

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
canonical version-17 save round trip. It runs before graphics initialization
and is repeated under two distinct process environments.

`packaging/combat-cadence-policy.json` locks the runtime, UI, input, save,
documentation, and release wiring. `make test-package` compares both support
files with their archived copies and runs the replay directly from the
packaged executable.
