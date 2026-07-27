# Character sheet

Open the character sheet with `K`. A/D changes the viewed runner, W/S changes
the selected row, `X` advances through Attributes, Skills, and Derived, and
Enter buys or explains the selected row. A conscious viewed runner also
becomes the active field leader. Advancement purchases are final.

The character sheet owns the full 320×240 frame. The left rail keeps the
runner portrait, specialty, and three page choices visible; the work area
shows condition, Edge, advancement, and the selectable values; and the lower
readout is reserved for the projected effect or selected formula. Selection
uses a filled row, leading bar, trailing mark, `>` glyph, and text label, so
page and row state remain legible without hue. The fixed footer never shares
space with the consequence preview.

## Derived statistics

The Derived page shows every live value. Select a row to keep its formula and
gameplay purpose visible. Formula abbreviations are POW (Power), GRT (Grit),
RFX (Reflex), LOG (Logic), WIL (Will), and PRE (Presence). RESILIENCE is the
equipped armor's resilience bonus. AUGMENT terms come from installed
cyberware. STRAIN is current Stun and SUSTAIN is the cost of maintaining a
spell.

| Statistic | Formula | Gameplay use |
|---|---|---|
| Physical max | `40 + GRT*8 + POW*4 + RESILIENCE*3` | Maximum physical condition |
| Stun max | `8 + WIL*2 + RESILIENCE` | Maximum Stun condition |
| Initiative | `RFX*2 + LOG + REFLEX AUGMENT` | Readiness for turn-order planning |
| Defense | `RFX + GRT + SECURITY + REFLEX/SENSOR AUG` | Reduces incoming physical damage |
| Firearms | `RFX + FIREARMS*2 + REFLEX AUGMENT` | Firearm accuracy, damage, and route checks |
| Close Combat | `POW + CLOSE*2 + REFLEX AUGMENT` | Melee damage, restraint, and route checks |
| Matrix | `LOG + MATRIX*2 + MATRIX AUGMENT` | Program success, attack, and feedback |
| Social | `PRE + SOCIAL*2` | Dialogue choices and contract leverage |
| Security | `RFX + SECURITY*2 + CONTROL/SENSOR AUG` | Stealth, sensors, locks, and technical routes |
| Magic | `MAX(0,WIL + MAGIC*2 - STRAIN*2 - SUSTAIN*2)` | Spell force and resistance; strain lowers it |

## Upgrade previews

The Attributes and Skills pages show the current and next rank, exact
advancement cost, and whether the runner can afford it. The effect line lists
every derived value that would change as `before>after`. A preview is computed
from a copy of the runner and does not change the build.

`LOCKED` means the rank cap or linked-attribute prerequisite blocks the
upgrade. `INSUFFICIENT ADV` means the upgrade is legal but the runner lacks
enough advancement. Enter performs the same calculation again at the purchase
boundary, so the preview and final result cannot diverge.

Run `./chumrunner --character-sheet-test` for the native deterministic replay.
It checks all ten explanations, all twelve attribute and skill previews
against completed purchases, both lock classes, affordability, all three
pages, and canonical version-15 save round trips. `make test-character-sheet`
also audits `packaging/character-sheet-policy.json`.
