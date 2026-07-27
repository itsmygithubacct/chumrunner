# Equipment comparison previews

Weapon, armor, and cyberware selections show their consequences before a
purchase, field equip, clinic installation, or clinic removal. The same
nonmutating preview model supplies the inventory, vendor, and clinic views, so
the displayed result is calculated by the rules used by the completed action.

Inventory and suppliers use the complete 320×240 frame. A left rail carries a
loadout or storefront emblem, runner/load context, and vertical item-family
tabs. The record list occupies the main work area, while the lower readout is
reserved for the three-line equipment comparison. Services use the same
frame with a site emblem and labeled condition meters. Selected rows always
combine a filled band, leading bar, trailing mark, `>` glyph, and text; locked
records remain explicitly labeled.

## Visible comparisons

- Weapons identify their tactical role and compare power, maximum and optimal
  range, AP cost, accuracy, magazine size, and noise against the currently
  equipped weapon.
- Armor compares total protection, carried-capacity bonus, and stealth
  exposure before and after the swap.
- Cyberware shows its effect and power, installed capacity before and after,
  the six-point limit, magic before and after lasting integration strain, and
  every derived statistic that changes. Removing an augmentation previews the
  lost live bonus while correctly leaving prior integration strain in place.
- Every family also shows the quoted price, affordability, ownership or
  equipped state, carried load before and after, and a readable
  ready/blocked or fit/full result.

An unavailable runner, a full carried load, or an over-capacity clinic plan is
identified before confirmation. Rejected actions remain atomic: they do not
spend credits, change ownership, or alter the installed set.

## Controls

Keyboard players use `X` to change inventory or vendor section, movement keys
to choose a candidate, and Enter to buy or equip. Controller players use the
command strip to change section, the directional controls to select a record,
`A` to buy/equip/install, and `B` to close. The active prompt set is rendered
with the preview.

## Release check

`make test-equipment-preview` validates all 51 equipment records, nine
comparison fields, capacity and compatibility boundaries, four
tradeoff projections, and preview nonmutation. It then runs keyboard armor
equip plus controller weapon purchase and cyberware installation workflows.
Three deterministic captures cover all families at 640x400 and 960x540.
`make test-package` repeats the native replay from the release archive and
requires this document and the policy to ship with it.
