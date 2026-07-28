# Feedback latency

Chumrunner locks committed-action responsiveness under `CR-FEEL-004`: an
attack or action input must begin visible and audible feedback within
two 30 Hz simulation ticks. The budget lives in `src/game.h` as
`CHUM_FEEDBACK_LATENCY_TICKS` next to `CHUM_STANDARD_ATTACK_TICKS`, so the
runtime and the instrument read the same number. The measurement is a
native replay, not a stopwatch: `./chumrunner --feedback-latency-test`
drives real input through the real semantic action boundary and counts
fixed updates.

## What is measured

Each measured case builds an encounter with `setup_input_encounter`, drains
the presentation state that encounter entry arms, samples the audio
baseline, injects exactly one committed confirm, and then counts how many
`game_update` calls pass before feedback appears.

| Axis | Values |
|---|---|
| Input device | keyboard (`KITTYKB_KEY_ENTER`), controller (button 0) |
| Battle speed | deliberate, normal, fast |
| Measured cases | 6 |
| Negative control | 1 |

The input boundary is deliberate. Keyboard events go through
`game_input_key` and controller events through
`kittyin_action_map_gamepad`, and both are committed with
`handle_input_actions`, the same semantic action entry point the
interactive loop uses. Nothing in the instrument calls the raw key handler
directly, so a regression that only survives in raw key handling cannot
hide from the measurement. Each case also asserts that the prompt device
resolved to the device under test.

"Visible" is the renderer-observable state the encounter frame actually
reads: `standard_attack_ticks`, `flash_ticks`, and `special_feedback.ticks`.
The policy names the four renderer functions that consume those fields —
`standard_attack_recoil_offset`, `encounter_crew_state`,
`draw_special_feedback`, and `game_render` — and the checker asserts each
one still reads its field, so a refactor that quietly stops drawing the
response breaks this contract instead of passing silently.

"Audible" is the real enqueue path. `game_audio_play` increments
`trace.bus_events` for the routed bus *before* it calls the mixer, so a
zero-initialised `game_audio` observes every cue the action enqueues
without loading a WAV bank. The replay therefore does not depend on audio
assets, and `make test-feedback-latency` runs it with a bogus
`CHUMRUNNER_ASSET_ROOT` to prove it.

## Quiet baseline and the negative control

Encounter entry arms its own presentation state. A zero-tick reading taken
from an already-flashing frame would prove nothing, so
`feedback_latency_drain` advances at most 23 updates until the observed
state is quiet, staying inside the first `CHUM_COMBAT_CADENCE_TICKS`
(24-update) hostile window so no hostile phase can re-arm feedback. Every
case starts from that quiet frame and from a fresh audio-event baseline.

`feedback_latency_absent_case` is the negative control. With the preview
tactical assist instead of the quick assist, an unaimed confirm is rejected
by `game_tactical_action`, and the control asserts that neither the visible
state nor the audio bus moves for the whole budget window. Without it a
zero-tick result would be indistinguishable from an instrument that cannot
observe anything at all.

## Why the observed result is 0 ticks

The replay reports `visible-worst=0 audible-worst=0`. That is the honest
observed value, not a rounding convenience. The committed action sets the
visible state and enqueues its audio cue synchronously inside the same
`handle_key` call that `handle_input_actions` dispatches, so both
observations are already true on the sample taken before the first
`game_update`. Zero means "same frame as the input", and the two-tick
budget remains the requirement ceiling: the instrument samples past the
budget and fails any case that needs more than
`CHUM_FEEDBACK_LATENCY_TICKS` updates.

Two different strengths therefore apply. The binary enforces the
requirement itself — feedback within two ticks. The policy additionally
pins the exact observed worst case in its byte-exact replay line, so a
change that defers feedback to one tick still satisfies CR-FEEL-004 but
fails `make test-feedback-latency` until the regression is understood and
the recorded value is deliberately updated. The audible axis is a
synchronicity proof rather than a latency measurement: `game_update` takes
no audio handle, so only the input dispatch itself can move the bus
counter.

## Reproduction and automated acceptance

```sh
make feedback-latency-policy
make test-feedback-latency
./chumrunner --feedback-latency-test
```

The binary prints exactly one line:

```
PASS feedback-latency budget=2 cases=6 devices=2 speeds=3 visible-worst=0 audible-worst=0 controls=1
```

`tools/check_feedback_latency_policy.py` mirrors every value in
`packaging/feedback-latency-policy.json` as a constant, re-derives the
budget from the `CHUM_FEEDBACK_LATENCY_TICKS` macro, re-derives the
instrument from the C sources, asserts the replay branch is dispatched
before graphics initialization, and — with `--binary` — runs the replay in
two independent processes in separate working directories with no asset
root, requiring identical stdout, empty stderr, exit 0, and a byte-exact
match against the locked line above. With `--archive` it repeats the same
paired replay from the packaged release.

## Release review

1. Confirm `make test-feedback-latency` passes from a clean tree and that
   the replay line matches byte for byte.
2. Confirm the negative control still reports `controls=1`; a drop to zero
   means the instrument stopped proving it can observe absence.
3. Play one encounter on each battle speed with a keyboard and with a
   controller and confirm the first frame after the confirm already shows
   the actor committing and plays its cue.
4. Confirm reduced-motion and reduced-flash settings still leave a visible
   commitment cue; the budget covers responsiveness, not intensity.
5. If `CHUM_FEEDBACK_LATENCY_TICKS` ever changes, update
   `packaging/feedback-latency-policy.json` and this document in the same
   change; the checker refuses to run when they disagree.
