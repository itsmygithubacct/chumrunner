# Knowledge Threads

Chumrunner treats learned information as campaign state, not disposable flavor
text. Each clue has a stable ID, a source contact, a related contact, a
destination district, a concise account of what was learned, and an authored
description of how the information can be used.

## Open and used leads

The pocket terminal's `CLUES` section labels every known thread `OPEN` or
`USED`. Its selected-record detail follows one consistent chain:

```text
SOURCE > RELATED CONTACT / DESTINATION // STATUS // USE
```

Pressing confirm repeats the clue summary and its current status in the message
area. The list displays eight records at once and scrolls around the selected
record, so the complete fourteen-clue campaign catalog remains readable at the
small logical viewport.

A clue becomes `USED` only when the player selects a dialogue route that
explicitly requires it. The runtime derives that result from the saved
two-bit dialogue-choice history. It does not maintain a second mutable status
mask, so the journal cannot disagree with the choice that resolved the lead.

## Knowledge-gated choices

Six optional authored routes name a required clue in campaign data. Knowledge
is permanent: selecting a route never consumes its clue. Every affected
conversation retains an unconditional playable route, while the gated routes
combine information with other established systems:

| Conversation | Knowledge route | Compound requirements |
|---|---|---|
| Darrow Senn | Leverage Senn | key item and prior choice |
| Static Passenger Loop | Restore Selectively | Matrix skill and prior choice |
| Patch Swarm Plan | Build Manual Control | Security skill, credits, and prior choice |
| Choir Nine Locks | Accept Kestrel Access | key item |
| Cipher Release Graph | Redact Proof | Matrix skill, credits, and key item |
| Voss Core Settlement | Rebuild Opt-In | Security skill and key item |

When a clue is absent, the option reports `CLUE MISSING` through the same
availability path used by skill, credit, item, and callback failures. Rejected
choices remain transactional and cannot mutate campaign state.

## Content and save contract

`content/campaign.json` is authoritative for provenance, follow-up, use text,
and clue requirements. The strict compiler rejects unknown source contacts,
related contacts, destinations, granted clues, and required clues. The content
negative corpus exercises both provenance and requirement references.

No persistent field was added. Existing version-17 saves retain their clue
mask and dialogue-choice history; after load, the runtime reconstructs used
threads from those existing records. Older saves that reached a conversation
without a newly declared clue still retain an unconditional route and cannot
become stranded.

Run:

```sh
make test-knowledge-threads
./chumrunner --dialogue-test
```

The policy audit checks all fourteen provenance records, the six exact gated
routes, every compound requirement family, open and used status derivation,
terminal inspection, a canonical save round trip, compiler negatives,
documentation, and release-package wiring.
