# Story goal lifecycle

Chumrunner presents mission progress as readable goals rather than internal
bit masks. Authored missions and generated work share the same four-state
lifecycle, while keeping their text and progression rules in campaign data.

## Authored mission chains

The twelve story missions contain 52 globally unique goal IDs. Every mission
starts with one `briefing` goal, follows its run-family objectives in authored
order, and ends with an extraction goal. Families that already require
extraction reuse that objective; the other four story chains add a story-only
extraction step. Each goal after the briefing names the immediately preceding
goal in `reveal_after`, producing one explicit chain with no inferred or
coordinate-specific dependency.

Accepting a mission through dialogue completes its briefing goal and reveals
the first objective. Completing an objective marks its goal done and reveals
the next one. Securing an authored site through any supported quiet, loud,
technical, magical, or Matrix route completes its physical conflict, package,
and protection milestones; `combat` describes a resolved confrontation, not a
mandatory attack input. An authored Matrix objective remains a distinct
required milestone on every physical approach. A route may therefore complete
a later objective at the same time as an earlier one, but its status and text
remain hidden until the preceding goal succeeds. Story settlement records the
final extraction through the ordered objective writer and rejects any
unresolved predecessor.

Each authored goal has exactly four fields:

| Field | Contract |
|---|---|
| `id` | Stable, globally unique lowercase content ID. |
| `text` | Player-facing original objective text, at most 72 characters. |
| `trigger` | `briefing`, `arrive`, `combat`, `matrix`, `package`, `protect`, or `extract`. |
| `reveal_after` | `null` for the briefing; otherwise the preceding goal's exact ID. |

## Generated goal views

The seven repeatable-run families author 28 goal texts across their required
objective triggers and optional `opportunity` trigger. A generated contract
projects those texts over its existing objective and completion masks. This
keeps seeded work specific and readable without creating a second progression
record.

Generated arrival is active when a contract begins and completes on activation
inside the target district, entry through a district link, or paid transit.
Other required goals stay hidden until arrival succeeds; extraction also waits
for every earlier required objective. Optional opportunities are identified as
`SIDE` goals.
The durable writer rejects every out-of-order objective before arrival and
rejects extraction before all required pre-extraction work. A version-17 save
with a legacy premature extraction bit remains safe: the projection hides it,
required completion rejects it, and the next accepted objective normalizes the
mask before progression continues. Partial resolution also requires
order-valid progress, so a premature legacy bit cannot become a payout.

## Lifecycle and failure

| Runtime state | UI label | Meaning |
|---|---|---|
| `hidden` | `HIDDEN` | Its dependency is unresolved; its text is omitted from the terminal. |
| `started` | `ACTIVE` | The goal is visible and can be advanced. |
| `success` | `DONE` | Its existing durable trigger has completed. |
| `failure` | `FAILED` | The contract ended before the goal completed. |

Failure is explicit. A skipped optional opportunity becomes `FAILED` when an
otherwise successful generated contract resolves. Any unresolved goal becomes
`FAILED` after a partial, failed, expired, or non-successfully settled result;
completed goals never regress.

The terminal renders `GOAL` or `SIDE` plus the status word and the goal's full
wrapped text, so meaning never depends on color or clipping. Hidden goal text
is not rendered. During world exploration and encounters, the live HUD shows
the full wrapped current goal, job name, lifecycle label, and completed/total
count. Resolved repeatable work says to return to the terminal for settlement.
Neither presentation exposes objective masks or hexadecimal progress.

## Persistence boundary

Goal state is derived from the existing version-17 `dialogue_flags`,
`mission_flags`, and contract `completed_mask` records. No goal-state field,
parallel progress mask, save-version change, or migration is required.
Canonical mid-chain saves prove that the same visible state is reconstructed
after load, including out-of-order rejection and legacy-mask normalization.

## Validation and replay

Run the source policy and native replay with:

```sh
make test-story-goals
python3 tools/check_story_goal_policy.py \
  packaging/story-goal-policy.json --project-root . --binary ./chumrunner
./chumrunner --goal-lifecycle-test
```

The source checker locks all twelve exact chains and their authored wording,
all 28 generated family views, global ID uniqueness, four lifecycle states,
hidden-text omission,
textual status labels, full terminal and live HUD goals, durable objective
ordering, failure behavior, version-17 derivation, twenty-one canonical round
trips, and two environment-varied native process replays.
