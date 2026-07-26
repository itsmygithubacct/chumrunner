# Content breadth contract

Chumrunner's first production-scale content gate locks two complete catalog
families:

- 18 original spells cover offensive, defensive, healing, detection,
  concealment, and manipulation play, with three choices in every role.
- 36 hostile records cover 12 tactical roles. Every role has pressure, guard,
  and opportunist variants, and the catalog spans human, security, creature,
  drone, magic, and Matrix-linked threats.

The three hostile tactics change target selection, cover and withdrawal
decisions, and pressure damage. The expanded roles also add breaching,
suppression, Stun control, alarm sabotage, magical pressure, and
Matrix-linked trace behavior. These are gameplay differences, not labels on
otherwise identical stat blocks.

`make test-content-breadth` validates the authored catalog, compiler contract,
runtime enums and behavior routes, then runs 1,000 seeded hostile turns and
the full spell-role replay. `make content-breadth-policy` checks the same
contract without rebuilding. Release packaging repeats the locked command
from the finished archive.

This gate closes the spell and hostile rows of the production content table.
District interiors, site kits, repeatable templates, recruitable runners,
equipment, and contacts remain separate scale work.
