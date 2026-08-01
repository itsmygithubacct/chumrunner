# Encounter Awareness

Physical encounters remember who has seen the crew, how steady each hostile
remains, and where a push has already failed. These rules make the first strike,
return fire, and approach movement respond to the encounter already on the
field.

## Ambush strikes and wake distance

A crew attack against an unaware hostile multiplies raw damage by `5 / 2`
before armor, cover, marked status, and the minimum-damage rule are applied.
The shot preview applies the same multiplier while the selected target remains
unaware. A hostile that survives crew damage becomes alert, so the multiplier
cannot repeat on the next hit. Burning terrain and burning status damage are
not crew attacks and never receive the multiplier.

Every crew attack also wakes active hostiles around its target cell. The radius
is at least one cell and otherwise equals weapon noise divided by four. An
attack without a weapon uses noise 8 for this wake calculation. A quiet strike
therefore alerts the target's immediate neighborhood, while a loud attack can
pull a wider formation into the fight. This local wake is separate from the
facility-wide noise alarm.

## Panic fire

Morale loss makes hostile fire less controlled. After a hostile assembles its
raw damage, it loses a fraction based on missing morale, with a divisor of four.
Full morale leaves damage unchanged. Near zero morale removes up to one quarter
before crew armor, defense, cover, barriers, and the existing minimum of one
are resolved.

## Killzone wariness

Defeated, non-surrendered hostiles remain at their final cells. A cell becomes
a killzone when at least two such defeats are within one step. Hostiles reject
killzone cells while approaching a target. If every immediately improving
candidate is a killzone, the hostile holds for that phase; when a clear
improving route exists, it can advance around the danger. Retreat movement is
unchanged.

## Deterministic acceptance

Encounter awareness adds no random draws and no persistent fields. Wake
distance uses integer arithmetic, panic fire derives from current morale, and
killzones are rebuilt from the existing hostile array whenever movement is
evaluated. Alert, morale, and final cells already cross the save boundary, so
equal inputs and update counts remain byte-identical across a save and restore.

Run:

```sh
make test-encounter-awareness
./chumrunner --encounter-awareness-test
```

The native replay checks ambush order and preview accuracy, quiet and loud wake
radii, exact full- and reduced-morale fire, blocked and clear killzone routes,
repeated byte identity, and a mid-encounter canonical round trip.
