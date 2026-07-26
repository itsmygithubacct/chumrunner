# Content breadth contract

Chumrunner's production-scale content gate locks three complete catalog
families:

- 18 original spells cover offensive, defensive, healing, detection,
  concealment, and manipulation play, with three choices in every role.
- 36 hostile records cover 12 tactical roles. Every role has pressure, guard,
  and opportunist variants, and the catalog spans human, security, creature,
  drone, magic, and Matrix-linked threats.
- 21 repeatable run templates provide three original scenarios for each of
  seven mechanical families. Every family includes discreet, standard, and
  contested terms.

The three hostile tactics change target selection, cover and withdrawal
decisions, and pressure damage. The expanded roles also add breaching,
suppression, Stun control, alarm sabotage, magical pressure, and
Matrix-linked trace behavior. These are gameplay differences, not labels on
otherwise identical stat blocks.

Repeatable templates are selected deterministically from the saved family and
seed, so the stable v12 save layout does not need another field. Their terms
change risk, opposition, deadline, base pay, quiet incentives, collateral pay,
and optional-objective bonuses. Names, objectives, optional routes, approach,
and effective terms remain visible in offers and the pocket terminal. The
high-content campaign route plays all 21; the dedicated gate also replays each
template from a canonical save round trip.

`make test-content-breadth` validates the authored catalog, compiler contract,
runtime enums and behavior routes, then runs 1,000 seeded hostile turns, the
full spell-role replay, and 21 repeatable-template routes with 21 canonical
round trips. `make content-breadth-policy` checks the same contract without
rebuilding. Release packaging repeats the locked command from the finished
archive.

This gate closes the spell, hostile, and repeatable-template rows of the
production content table. District interiors, site kits, recruitable runners,
equipment, and contacts remain separate scale work.
