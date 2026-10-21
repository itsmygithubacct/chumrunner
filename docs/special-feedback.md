# Special-action and reaction feedback

Chumrunner presents special actions with text, shapes, motion, and semantic
audio. Color is supplementary: every state remains identifiable through a
marker, numeric banner, outcome word, and the normal message log.

## Spell presentation

The `*` marker identifies a spell. Its banner reports `F` force, `R`
resistance, and `D` drain. `>` with `APPLY` identifies a successful effect;
`<` with `RESIST` and a visible cross on the target identifies resistance.
Spells without an opposed target show `R--`. Drain is shown and sounded on
both successful and resisted casts.

## Cyberware and cooldown presentation

The `#` marker identifies an installed cyberware overclock. The banner names
the active implant, its power contribution, and `ACTIVE`. Augmented role
actions route a dedicated procedural activation cue.

The `@` marker identifies program refresh state. `ARMED` shows the cooldown
created by a completed program action. `WAIT` shows a rejected action and the
exact number of turns remaining. The selected Matrix program row continues to
show the same refresh count.

## Physical action and reaction presentation

The `!` marker identifies a confirmed impact. Its banner reports raw impact
against armor, the acting runner uses the authored action pose, and the target
uses the authored reaction pose. A static burst remains around the target when
motion is reduced.

The `=` marker identifies a reload. The acting runner or hostile changes to an
action pose while a local magazine and cartridge shape shows the completed
load; `RELOAD`, the number of rounds, and `READY` carry the same meaning
without color.

The `+` marker identifies hostile field support. `SUPPORT` and `RESTORE`
identify the source and amount, while a line and static cross connect the
support actor to the recipient. Defeated hostiles remain on their encounter
cell in the authored defeated pose instead of disappearing.

## Accessibility behavior

The compact numeric banner is anchored above its target (or source when there
is no target), converted through the scrolling camera, and clamped to the
playfield edge. It no longer occupies a fixed panel over unrelated action.
Reduced-motion mode removes animated pulses and spell beams. Reduced-flash mode
removes screen shake. Both modes retain the static marker, numeric
banner, explicit outcome word, message text, and semantic audio route.
The world markers are five-pixel icons drawn on the logical pixel grid,
with the same one-pixel shadow as the banner text, which keeps the
matching glyph.

The deterministic capture set covers applied, resisted, and reduced-effects
spells; cyberware activation; blocked cooldown; impact reaction; reload;
hostile support; and an enemy defeated pose. Review at the supported small,
medium, and large viewport scales and confirm:

- `F`, `R`, and `D` remain readable without relying on color;
- the resistance cross and `RESIST` label remain distinct from `APPLY`;
- `# ... ACTIVE` and `@ ... ARMED/WAIT` remain visible;
- `! ... IMPACT`, `= ... RELOAD`, and `+ ... SUPPORT` remain readable;
- action, reaction, support, and defeated poses remain spatially anchored;
- reduced effects retain all required numbers and labels;
- cast, impact, resistance, drain, cyberware, and cooldown cues are distinct.

Run `make test-special-feedback` for the locked state, audio, accessibility,
and render contract. The release gate repeats the replay from the packaged
executable.
