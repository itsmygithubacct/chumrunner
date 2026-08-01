# Runner AI profiles

Chumrunner's autonomous crew behavior comes from three campaign records rather
than runner-name checks. The same records bind authored crew contacts and
seeded generated recruits.

| Specialty | Default posture | Risk | Preferred range | Retreat rule |
|---|---|---:|---:|---|
| Vanguard | Hold | 100 | 2 | Withdraw at 20% physical condition |
| Operator | Follow | 99 | 4 | Withdraw when encounter pressure exceeds risk tolerance |
| Support | Follow | 90 | 6 | Withdraw when over tolerance and isolated |

`P` still cycles the active runner's posture. That explicit player order is
stored in the version-17 `crew_posture` fields. Profile defaults are
applied at initialization and when a facility resets crew orders; the other
profile fields continue to guide any autonomous turn.

Encounter pressure is deterministic. It combines active opposition, facility
alert, harmful status, and current Stun. A runner first evaluates the profile's
retreat rule, then risk tolerance, posture, preferred range, and finally a
legal shot. Retreat and range movement never enter a blocked or occupied
battlefield cell.

`retreat_hp_percent` is the threshold for the health retreat rule. Pressure
and isolation profiles carry the same field to keep authored records uniform,
but those rules decide from pressure and formation instead.

Authored bindings cover all ten recruitable runners. Rook, Kilo, and Knell use
Vanguard; Cipher, Latch, and Canto use Operator; Patch, Moth, Tern, and Oriel
use Support. Generated runners select one of the same ordered profiles with
`seed % 3`; seeds 0, 1, and 2 therefore provide a stable fixture for every
specialty.

Autonomous companion shots use the same encounter-awareness rules as commands
from the active runner: an unaware target takes the one-time ambush multiplier,
a survivor becomes alert, and weapon noise wakes hostiles around the target
cell. Hostile killzone routing does not change companion profile order or
retreat decisions; it changes only hostile approach candidates during the
shared encounter phase.

Run `./chumrunner --runner-ai-test` to execute the native replay. It compares
authored, repeated, and generated decisions in the same battlefield state,
expects Overwatch, Regroup, and Withdraw as three distinct specialty results,
checks all risk and retreat policies, and canonically round-trips the existing
4096-byte version-17 save. `make test-runner-ai` also audits the locked policy
in `packaging/runner-ai-policy.json`.
