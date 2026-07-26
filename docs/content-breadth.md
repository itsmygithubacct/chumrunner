# Content breadth contract

Chumrunner's production-scale content gate locks four complete catalog
families:

- 18 original spells cover offensive, defensive, healing, detection,
  concealment, and manipulation play, with three choices in every role.
- 36 hostile records cover 12 tactical roles. Every role has pressure, guard,
  and opportunist variants, and the catalog spans human, security, creature,
  drone, magic, and Matrix-linked threats.
- 21 repeatable run templates provide three original scenarios for each of
  seven mechanical families. Every family includes discreet, standard, and
  contested terms.
- 24 contacts cover seven operational roles: broker, employer, runner,
  transport, medicine, gear, and information. Their role is shown in the
  pocket terminal and remains independent from contract-generation kind.
  The original twelve retain their authored story and clue unlocks; the
  appended twelve are discovered through first visits to their districts.

The three hostile tactics change target selection, cover and withdrawal
decisions, and pressure damage. The expanded roles also add breaching,
suppression, Stun control, alarm sabotage, magical pressure, and
Matrix-linked trace behavior. These are gameplay differences, not labels on
otherwise identical stat blocks.

Repeatable templates are selected deterministically from the saved family and
seed. Their terms
change risk, opposition, deadline, base pay, quiet incentives, collateral pay,
and optional-objective bonuses. Names, objectives, optional routes, approach,
and effective terms remain visible in offers and the pocket terminal. The
high-content campaign route plays all 21; the dedicated gate also replays each
template from a canonical save round trip.

All twelve district-discovery paths are replayed before every contact is
checked at and immediately below their willingness threshold, for 48
availability routes. A canonical v13 round trip preserves all 24 reputation
entries, while the golden v12 fixture proves that the first 12 entries migrate
without shifting the released layout and the appended entries begin neutral.

`make test-content-breadth` validates the authored catalog, compiler contract,
runtime enums and behavior routes, then runs 1,000 seeded hostile turns, the
full spell-role replay, and 21 repeatable-template routes with 21 canonical
round trips, plus the 48 contact-threshold routes and the canonical
24-contact save. It also walks every district and verifies all twelve
visit-discovered contacts. `make content-breadth-policy` checks the same contract
without rebuilding. Release packaging repeats the locked command from the
finished archive.

This gate closes the spell, hostile, repeatable-template, and contact rows of the
production content table. District interiors, site kits, recruitable runners,
and equipment remain separate scale work.
