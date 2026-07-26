# Content breadth contract

Chumrunner's production-scale content gate locks seven complete catalog
families:

- 18 original spells cover offensive, defensive, healing, detection,
  concealment, and manipulation play, with three choices in every role.
- 36 hostile records cover 12 tactical roles. Every role has pressure, guard,
  and opportunist variants, and the catalog spans human, security, creature,
  drone, magic, and Matrix-linked threats.
- 21 repeatable run templates provide three original scenarios for each of
  seven mechanical families. Every family includes discreet, standard, and
  contested terms.
- 31 contacts cover seven operational roles: broker, employer, runner,
  transport, medicine, gear, and information. Their role is shown in the
  pocket terminal and remains independent from contract-generation kind.
  The original twelve retain their authored story and clue unlocks; the
  appended nineteen are discovered through first visits to their districts.
- 10 recruitable runners provide physical, social, technical, and magical
  operational routes. Rook remains the player lead, while nine companions can
  be dismissed, hired, and rehired through their contact and campaign-stage
  gates. The crew remains capped at three active runners, and each reserve
  keeps personal condition, advancement, loadout, inventory, deck, spell, and
  recovery state.
- 51 equipment records provide 16 weapons across six tactical roles, 16 armor
  pieces with distinct protection/carry/stealth tradeoffs, and
  18 installable cyberware records—three for each of six effects—plus the unmodified
  sentinel. Every record has at least one supplier route.
- 12 site kits bind the milestone missions to twelve tactical layouts and
  four security tiers. Every site supports quiet, loud, technical, magical,
  and Matrix routes and contains one door, hazard, terminal, and protected
  objective.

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

Equipment behavior is replayed through live melee, area, and nonlethal attacks;
light and heavy armor are compared for both capacity and facility exposure;
and one augmentation from every cyberware effect is installed through clinic
rules. A canonical high-ID equipment save proves 64-bit ownership, ammunition,
installed augmentation, and stash masks survive byte-identical round trips.

Site behavior is replayed through the normal infiltration, negotiation,
technical bypass, spell, Matrix, tactical-interaction, cinematic, and
save-codec paths. The 12-by-5 matrix produces 60 completed routes and 60
canonical round trips, so route labels cannot pass without functioning game
behavior.

All nineteen district-discovery paths are replayed before every contact is
checked at and immediately below their willingness threshold, for 62
availability routes. A canonical v15 round trip preserves all 31 reputation
entries and the complete ten-runner roster, while golden v13 and v14 fixtures
prove that released layouts migrate without shifting and appended records
begin in their authored default state.

A companion city-breadth contract covers 20 reusable public interiors across
all eight districts. Every district has at least two; their 20 distinct hosts
span all seven contact roles, and their counters collectively expose all five
vendors and all eleven service choices. `make test-world-topology` traverses
the complete 30-area, 58-link graph in both directions, while `make
test-area-actions` executes the shared contact, vendor, service, and travel
dispatch used by the interiors.

`make test-content-breadth` validates the authored catalog, compiler contract,
runtime enums and behavior routes, then runs 1,000 seeded hostile turns, the
full spell-role replay, and 21 repeatable-template routes with 21 canonical
round trips, plus the 62 contact-threshold routes and the canonical
31-contact save. It hires every non-player recruit and proves nine canonical
roster round trips. It also validates all 51 equipment records, 11 live equipment
behavior routes, one canonical high-ID equipment round trip, and all supplier
routes, then walks every district and verifies all nineteen visit-discovered
contacts. It also completes all 60 site routes across the 12 site kits and
checks every site battlefield and security tier. `make
content-breadth-policy` checks the same contract without
rebuilding. Release packaging repeats the locked command from the finished
archive.

These gates close the spell, hostile, repeatable-template, contact,
recruitable-runner, weapon, armor, cyberware, public/service-interior, and
restricted/mission-site rows of the production content table.
