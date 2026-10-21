# Presentation parity

`packaging/full-parity-profile.json` holds the 73 systemic P0/P1 rows and is
fingerprint-locked. It deliberately says nothing about how the game looks or
feels. `packaging/presentation-parity-policy.json` is its companion: the
machine-readable ledger for the fifteen `CR-PRESENT-*` and ten `CR-FEEL-*`
rows of section 11 of the look-and-feel parity review. The two files are
separate on purpose — the systemic profile must not be edited to absorb a
perceptual claim, and the perceptual ledger must be free to record a row as
open without disturbing a locked fingerprint.

```sh
make presentation-parity-policy
make presentation-parity-complete   # RED today, and correctly so
```

## Status vocabulary

A three-word vocabulary cannot describe this work honestly, because some rows
exit on a human protocol that no test can ever run. Four words are used:

| Status | Meaning |
|---|---|
| `DONE` | Automated evidence exists in this tree and passes. |
| `PARTIAL` | Implementation exists; the stated evidence is incomplete or a recorded threshold is not met. |
| `HUMAN-GATE` | Closure requires a human protocol that no automated test can satisfy. |
| `FAIL` | Not satisfied; no qualifying evidence exists. |

`HUMAN-GATE` is not a softer `FAIL`. It is a claim about the *kind* of
evidence a row needs. A row that only needs more code is `PARTIAL`; a row that
needs a person to look, listen, or answer a questionnaire is `HUMAN-GATE`. The
distinction matters because only the first kind can be scheduled as
engineering work.

## What the checker enforces

`tools/check_presentation_parity_policy.py` refuses the ledger unless:

1. The row-id set is exactly the twenty-five section 11 rows, in order.
2. Every row's priority, requirement text, and required-evidence text match
   section 11 verbatim. A requirement cannot be reworded into compliance.
3. Every status is one of the four words above, and every non-`DONE` row
   records a blocker sentence.
4. Every `HUMAN-GATE` row names the human protocol that would close it.
5. Every evidence path exists in this tree, and every named make target
   exists in the `Makefile`.
6. A `DONE` row has evidence, has a make target, records no blocker, hides
   behind no human protocol, and — the load-bearing rule — every threshold it
   references is met. The arithmetic below cannot be decorative.
7. A `FAIL` row claims no evidence and no make target at all.
8. Every measurable threshold recomputed from source agrees with the recorded
   measurement, key for key.
9. The `--require-complete` flag exits non-zero while any row is not `DONE`,
   mirroring `make profile-complete`, so the ledger cannot quietly claim
   completion.

## Measurable thresholds

The section 11.3 thresholds that can be computed from this tree are recomputed
on every run from source constants and content, never restated. Each one names
its measurement basis in the ledger.

| Threshold | Measured | Required | Met |
|---|---|---|:-:|
| `world-hud-frame-split` | 74.667% world / 25.333% HUD (whole frame) | >= 75% / <= 25% | no |
| `scroll-extent-viewports` | 2.500 x 2.286 viewports | > 2 x > 2 | yes |
| `runner-identity-count` | 10 of 10 | 10 | yes |
| `enemy-visual-family-count` | 36 records over 12 families | 36 / >= 12 | yes |
| `input-to-feedback-ticks` | worst 0 visible, 0 audible | <= 2 at 30 Hz | yes |
| `store-revision-lock` | 0 qualifying captures in tree | 6 | no |
| `world-layer-text-cells` | 0 text draws in the world layer | 0 | yes |
| `traversal-prose-lines` | 0 persistent context lines, 0 log lines | 0 lines | yes |
| `identity-atlas-cells` | 40 portrait, 96 object cells | 100% coverage | yes |

### The frame split, on both bases

This is the number most easily flattered, so both denominators are recorded.

The canonical frame is 320x240 logical pixels. It is composed of a 256x224
world viewport, a persistent 64x224 party rail that `draw_world_party_rail`
fills at x=256, and a persistent 320x16 message bar that
`draw_bottom_message_bar` fills at y=224. The checker reads those three
rectangles out of `src/render.c`, proves both functions are actually called
from the interactive frame rather than merely defined, and asserts the three
areas sum exactly to the frame.

| Basis | Denominator | World | HUD |
|---|---:|---:|---:|
| Whole frame (320x240) | 76800 px | **74.667%** | **25.333%** |
| Action frame (320x224, message bar excluded) | 71680 px | **80.000%** | **20.000%** |

`CR-PRESENT-001` is judged against the **whole frame**. The message bar is
persistent chrome inside the canonical frame that a player sees, so excluding
it would be choosing the flattering denominator. On that basis the world holds
74.667% against a >= 75% requirement: a shortfall of 0.333 percentage points,
recorded in the ledger as `shortfall_percentage_points`. The action-frame
basis clears the threshold at 80.000%, and it is recorded too, because it is
the honest way to describe the world-versus-rail split during play. Neither
number is rounded in the checker: both are exact fractions (56/75 and 4/5)
rendered half-up to three decimals.

Closing this row is a design decision, not a measurement fix. Either the
message bar retracts during ordinary traversal, or the world viewport grows
into it, or the review's threshold is restated against the action frame. The
ledger refuses to pick one silently.

### The other quantitative bases

- **Scroll extent.** `GAME_WORLD_COLUMNS` x `GAME_WORLD_ROWS` cells of
  `WORLD_TILE_SIZE` gives 640x512 logical pixels against a 256x224 viewport:
  exactly 5/2 and 16/7 viewports, both strictly greater than two. The same
  constants are cross-checked against `packaging/world-scroll-policy.json`, so
  the two ledgers cannot drift apart.
- **Runner identities.** `CHUM_RECRUITABLE_RUNNER_COUNT`, the
  `recruitable_runners` array in `content/campaign.json`, and the
  `RUNNER_LABELS` row order in `tools/generate_native_actors.py` must agree,
  and the first ten sprite rows must be the ten content runner ids in order.
  The eleventh sprite row is the recurring principal and is excluded from the
  count rather than quietly inflating it.
- **Enemy families.** The distinct `ai` values across all 36 enemy records
  must equal the twelve hostile sprite rows exactly, so no archetype is
  unmapped and no drawn family is unused. Today each family carries exactly
  three records.
- **Input to feedback.** `CHUM_FEEDBACK_LATENCY_TICKS` and
  `CHUM_FIXED_UPDATE_HZ` are read from `src/game.h`, and the worst observed
  case comes from `packaging/feedback-latency-policy.json`, which
  `make test-feedback-latency` locks against the native six-case replay.
- **World-layer text.** The checker walks the transitive static call closure
  of `draw_scrolling_world` inside `src/render.c` — 65 functions today — and
  fails if any of them draws text. A semantic letter cannot reach a default
  world frame unless one of them does.
- **Traversal prose.** The message bar draws one control legend and a context
  line, and `src/game.h` declares no combat or action log structure at all.
  Every context draw sits inside the block guarded by
  `game_message_visible(game)`. The checker reads that predicate in
  `src/game.c` and requires it to test `GAME_MODE_WORLD` and expire against
  `message_tick`. In ordinary traversal a new message stays for
  `CHUM_MESSAGE_HOLD_TICKS` (two seconds) plus
  `CHUM_MESSAGE_HOLD_TICKS_PER_CHARACTER` per character (fifteen characters a
  second), doubled at slow text speed, and then clears. Outside traversal the
  bar keeps its context. Section 11.3's "0 persistent prose lines" is
  therefore met. `CR-PRESENT-008` stays `PARTIAL` only because it shares the
  whole-frame split above.
- **Store revision lock.** The scan looks for a store capture manifest under
  `packaging/store-capture-*.json` or media under `assets/store/`. It finds
  nothing, which is the honest measurement: the shipped store media was
  captured outside this repository, so the honest measurement here is zero
  qualifying captures, not "unverifiable".
- **Identity atlases.** The portrait grid (20x2) and object grid (16x6) are
  read from `src/render.c`, and the addressed object count is recomputed from
  the item, program, equipment, spell, status, and system-cue family sizes.
  Those two numbers must be equal — 96 — so no cell is unaddressed and no
  content id is unpainted.

## What remains, and why automation cannot close it

Fifteen of the twenty-five rows are not `DONE`. They fall into three groups.

### Human protocols (twelve rows)

No test this repository can run will ever close these. They need a person.

| Row | Protocol that would close it |
|---|---|
| `CR-PRESENT-003` | No-marker navigation record that the materials in `docs/collision-materials.md` read as collision. |
| `CR-PRESENT-009` | Signed native-1x readability approval of the dialogue composition. |
| `CR-PRESENT-010` | Native-scale readability and hierarchy audit of every service screen. |
| `CR-PRESENT-011` | Reference-blind classification panel: >= 80% "embodied Matrix, not menu/map". |
| `CR-PRESENT-012` | Signed native-1x art review, including the thirteen on-grid effect families in `docs/effect-inventory.md`. |
| `CR-PRESENT-014` | Independent model-sheet and transition review of the nine cross-medium principals (`docs/principal-continuity.md`). |
| `CR-FEEL-003` | Independent no-HUD comprehension record of a party-AI encounter. |
| `CR-FEEL-005` | No-marker human navigation session across the authored areas. |
| `CR-FEEL-006` | Full human review of a complete Matrix session. |
| `CR-FEEL-007` | Physical listening pass and mix audit on reference monitoring hardware. |
| `CR-FEEL-008` | Reference-blind 30-second no-log comprehension test. |
| `CR-FEEL-010` | Six-to-eight-person reference-aware panel with a recorded questionnaire. |

`CR-FEEL-008` and `CR-FEEL-010` were previously recorded as `FAIL`. Nothing
about them improved; they are reclassified because calling them `FAIL`
implied engineering work would fix them, and it will not.

The automated half of most of these rows is already locked — the atlases, the
capture sets, the deterministic replays. What is missing is a response, a
signature, or a recorded session. Those belong in the release qualification
record, not in a checker.

### Engineering work remains (two rows)

| Row | What is still missing in code or content |
|---|---|
| `CR-PRESENT-001` | 0.333 percentage points of world area on the whole-frame basis. |
| `CR-PRESENT-008` | The whole-frame split it shares with `CR-PRESENT-001`. |

### Superseded media (one row)

`CR-PRESENT-015` is `PARTIAL`. The six store screenshots have been
recaptured from a frozen revision, and their digests live in the private
production record. The trailer is still the cut from a human-played screen
recording. The binary can now reproduce gameplay footage:
`--capture-replay` plays a scripted session through the real input path
and writes frames plus a checksummed manifest (see `docs/capture-replay.md`).
`make test-capture-replay` keeps a sample replay byte-identical and locked.
No store capture manifest exists in this tree yet. The row closes only when
a trailer recut from replays and a manifest that the `store-revision-lock`
scan finds both land.

## Release review

1. Run `make presentation-parity-policy` and confirm the totals line matches
   the ledger you expect.
2. Run `make presentation-parity-complete` and confirm it exits non-zero.
   A green run means every row is `DONE`; if that happens without a human
   protocol record landing, the ledger has been falsified.
3. Run `python3 -m unittest discover -s tests -p
   'test_presentation_parity_policy.py'` after any change to `src/render.c`,
   `src/game.h`, `content/campaign.json`, or a sibling policy.
4. When a row changes status, change the ledger and this document in the same
   commit. The checker refuses to run when they disagree.
5. Never upgrade a row because a sibling review says it passed. Upgrade it
   because an evidence file in this tree says so.
