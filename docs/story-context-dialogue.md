# Scene-context dialogue contract

`CR-DIALOG-006` makes dialogue choices respond to the scene and to durable
campaign history. The contract is authored in `content/campaign.json`, compiled
to typed choices, evaluated by one shared runtime path, and replayed before
graphics initialization. It is deliberately data-driven so another top-down
action RPG can reuse the same model without embedding story IDs in its UI.

## Authoring schema

The following are the exact JSON condition fields. A selector and its value
field must appear together; a boolean condition is omitted when it is not
required and is `true` when it is required.

| Fields | Values | Meaning |
|---|---|---|
| `attribute`, `attribute_difficulty` | `power`, `grit`, `reflex`, `logic`, `will`, or `presence`; rank 1–8 | The active operative must meet the raw attribute rank. This is independent of a `skill` check. |
| `requires_runner`, `runner_state` | a `recruitable_runners.id`; `active` or `surviving` | `active` requires the named runner in an active crew slot. `surviving` accepts any stored state except `LOST`, including reserve, recovery, incapacitation, or capture. |
| `requires_mission`, `mission_outcome` | a `missions.id`; `completed` or `matrix` | Both outcomes require the mission's completion bit and a campaign stage after that mission. `matrix` additionally requires that mission's Matrix objective history. The stage guard prevents obsolete overlapping Matrix markers from impersonating later mission completion. |
| `requires_route` | `quiet`, `loud`, `technical`, `magical`, `matrix`, or `escaped` | At least one earlier run must have recorded that resolution route. |
| `minimum_faction`, `minimum_faction_reputation` | a `factions.id`; -10–10 | Current reputation with the named faction must meet the inclusive threshold. |
| `requires_optional_objective` | `true` | A successful optional objective must exist in campaign history. |
| `requires_alarm_history` | `true` | At least one facility alarm must have been recorded. |
| `hide_when_unavailable` | `true` | Omit the choice until all of its requirements pass. It changes presentation, not the underlying requirements. |

All authored requirements on a choice use AND semantics. Legacy checks for
skills, credits, clues, key items, and prior dialogue choices participate in
the same aggregate. The evaluator returns required and met masks plus counts;
the presentation layer renders the complete result as `HAVE ... // NEED ...`
instead of reporting only the first failure.

For example, this route requires both a named runner and an earlier technical
resolution in addition to its skill, payment, clue, and prior-choice gates:

```json
{
  "label": "BUILD MANUAL CONTROL",
  "skill": "security",
  "difficulty": 8,
  "credit_delta": -60,
  "required_clue": "relay-debt",
  "requires_dialogue": "nix-bell",
  "requires_choice": 0,
  "requires_runner": "patch-recruit",
  "runner_state": "active",
  "requires_route": "technical"
}
```

## Authored coverage

The shipped campaign intentionally exercises the condition families in seven
multi-requirement choices:

| Conversation / choice | Scene context | Other requirements |
|---|---|---|
| Static Passenger Loop / Restore Selectively | hidden until its middle raw slot becomes available | Matrix skill, clue, prior choice |
| Static Passenger Loop / Private Extraction | Ghost Carriage completed, optional-objective history, hidden until available | none |
| Patch Swarm Plan / Build Manual Control | Patch active, technical-route history | Security skill, credits, clue, prior choice |
| Choir Nine Locks / Call in the Choir | Signal Union reputation 2, quiet-route history | none |
| Choir Nine Locks / Accept Kestrel Access | alarm history | clue and key item |
| Cipher Release Graph / Redact Proof | Logic 7, Choir of Locks Matrix outcome | Matrix skill, credits, clue, key item |
| Voss Core Settlement / Rebuild Opt-In | Cipher surviving | Security skill, clue, key item |

The policy records each route by dialogue ID and exact choice label, its exact
context field values, and its full compound requirement set. The checker
parses the campaign and compares that inventory; matching words in source or
documentation cannot substitute for authored coverage.

## Callback and history model

Eight callback categories feed the evaluator: prior choice, runner active,
runner surviving, mission completed, mission Matrix, route history, optional
objective, and alarm history. Each category has at least one exact authored
consumer in the policy.

The facts reuse version-17 state. Mission completion uses the existing mission
mask together with the linear mission stage, prior choices use stable two-bit
dialogue history, and roster and faction checks read their existing records.
On load, unambiguous legacy Matrix markers in mission-mask bits 12–19 are
copied into the new history. Overlapping bits 8–11 are copied only when the
campaign stage proves that the later mission using that completion bit could
not yet have finished; otherwise they are conservatively ignored. Matrix
outcomes occupy consequence bits 12–23. Optional-objective and alarm history
use bits `0x01000000` and
`0x02000000`. Quiet, loud, technical, magical, and escaped histories use bits
`0x04000000` through `0x40000000`; the Matrix route is derived from the mission
Matrix bits. These are previously reserved `consequence_flags` bits, so the
feature adds no persistent field and does not change the save version.

History is recorded at the event boundary: Matrix objective completion,
contract settlement, facility alert, and run resolution update the durable
facts. Dialogue merely reads them. Loading a version-17 save with those
reserved bits clear therefore produces a valid history with no invented
outcomes.

## LOW TIDE safehouse responses

The Act I `low-tide-reveal` interlude now has a concrete later callback. It
does not unlock from mission stage alone: the response queue starts only after
the linked **VOSS CALLS** cinematic has completed or been skipped and its seen
bit is durable. Only the `null-market-safehouse` and
`mara-back-room-safehouse` actions can deliver it. A transit kiosk, clinic, or
runner-contract counter elsewhere in the city cannot impersonate a safehouse.

Each recruitable runner owns one `low_tide_callback`. On a safehouse open, the
runtime considers the assigned crew in stable runner-ID order, requires the
runner to be active and conscious, and presents one response at most. A downed,
recovering, or captured runner is deferred rather than speaking through an
unavailable body; a later return to active duty makes an unseen response
eligible again. `LOST` is irreversible, so a lost runner's unseen response is
permanently forfeited. There is no random rotation and acknowledging a card
changes no credits, clock, loyalty, faction, contract, goal, or mission state.

The response is an opaque modal card over the services screen. Navigation,
option, confirm, and back inputs acknowledge the card before they can mutate
the menu, and services remain open afterward. Delivery is one-shot, while the
runner-contract archive shows an acknowledged runner's Act I response again.
Its selector cycles every stable runner ID, including Rook, and confirming
Rook's read-only player contract cannot dismiss or mutate another runner. The
renderer uses the runner's high-stakes portrait. Both delivery and archive
surfaces use overflow-aware 35-by-3 wrapping across 105 columns of translation
budget; pseudolocale replays lock the keyboard modal, controller modal, and
acknowledged archive.

The feature retains save version 17 by explicitly partitioning
`dialogue_flags`: dialogue completion remains in bits 0-11, acknowledged
runner responses use bits 12-21, and pending modal cards use bits 22-31. One
pending bit identifies the exact runner without a second field. Validation
rejects acknowledged history before the reveal, multiple pending bits,
pending/seen overlap, an unavailable pending runner, or a pending card outside
safehouse services. Saving on the card
restores that same card; saving after acknowledgement never replays it. An old
version-17 save already inside services has no invented pending state and
begins the queue on its next safehouse reopen.

## Visibility and transactional selection

Normally an unavailable route remains visible and shows every met and missing
requirement. A route with `hide_when_unavailable` is removed from the visible
projection. Cursor movement, direct-number input, and confirm operate on that
projection, so visible choices stay contiguously numbered even when a raw
authored choice is hidden.

Both visible-index selection and raw selection recheck visibility and the
aggregate requirements. A hidden or unavailable attempt returns feedback
without changing credits, inventory, clues, contacts, loyalty, contracts,
dialogue history, or consequence state. The existing snapshot rollback still
protects later contract-start failures.

## Validation and replay

Run:

```sh
make test-story-context
./chumrunner --dialogue-test
```

The policy checker validates exact field names, enum domains, paired fields,
numeric ranges, catalog references, the seven-route inventory, every authored
coverage category, all eight callback categories, compound summaries, hidden
choice projection, version-17 persistence, and release archive support. Its
unit suite mutates each schema, authored, and callback category so a renamed,
removed, weakened, or untested condition fails closed.

The same gate also audits all ten LOW TIDE response records, their two
safehouse action sites, reveal handoff, fixed bit layout, modal input gates,
localized overlay and runner-contract archive, render golden, and canonical
pending/acknowledged save replays.

The native report counts twelve aggregate requirement kinds plus hidden-choice
visibility as `conditions=13`; runner and mission variants remain separately
accounted for in the eight callback categories.
