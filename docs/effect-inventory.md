# Effect inventory

`CR-PRESENT-012` asks for direct-pixel rules across the shipping art,
effects included. `./chumrunner --effect-inventory-test` lists every combat
and Matrix effect family and measures what each one draws.
`packaging/effect-inventory-policy.json` locks the result.

## Families

| Family | Drawn by | Trigger |
|---|---|---|
| `ranged-attack` | `draw_tactical` | `standard_attack_ticks` |
| `melee-attack` | `draw_tactical` | `game_standard_attack_melee_target` |
| `enemy-attack` | `draw_enemy_attack` | `enemy_attack_ticks` |
| `spell`, `cyberware`, `cooldown`, `impact`, `reload`, `support`, `matrix-travel`, `matrix-ice` | `draw_special_feedback` | one `CHUM_SPECIAL_FEEDBACK_*` kind each |
| `downed` | `encounter_crew_state` | `PHYSICAL_ACTOR_DOWN` |
| `defeated` | `encounter_enemy_state` | `PHYSICAL_ACTOR_DOWN` |

The checker reads `chum_special_feedback_kind` from `src/game.h`, so a new
feedback kind fails the inventory until it is listed. The fixture table in
`src/main_effect_tests.c` must name the same families in the same order.

## Measurement

Each fixture builds one game state twice: once with the effect active and
once with only the effect state cleared. Both are rendered at 960x540,
where the 320x240 logical frame is drawn at integer scale 2. Each logical
pixel then covers a 2x2 block of screen pixels. A logical pixel belongs to
the effect when any of its screen pixels differs between the two frames.
The art is rendered with the UI-font result tags hidden, then once more
with them shown. For each family the test records:

- `world` and `hud` count logical pixels inside and outside the playfield.
  Encounters use 258x224. Cooldown, Matrix travel and Matrix ICE use
  the separate 256x224 Matrix view.
- `split`: effect logical pixels whose 2x2 block holds more than one
  colour. Art drawn on the logical pixel grid never splits a block;
- `colors`: distinct colours among the changed screen pixels;
- `text`: logical pixels the result tag adds. The tag is UI text in the
  screen-resolution font, like the message bar, and is counted apart from
  the art;
- `box`: the logical bounding box of the effect inside the world view.

The fixtures run again in reduced motion and record the same counts.

Last, the test draws each grid primitive at half alpha into a frame at
scale 1.25, where a logical pixel is one or two screen pixels wide. Every
screen pixel a primitive touches must be blended exactly once. A seam or
an overlap between neighbouring logical pixels shows as a pixel blended
zero or two times, and the summary reports the count as
`fractional-seams`.

## How the effects stay on the grid

Effect art draws through the grid primitives in `src/render.c`:
`grid_rect`, `grid_line`, `grid_circle`, `grid_ellipse`, `grid_icon` and
`matrix_fill_quad`. Each one fills whole logical pixels and maps both
edges of a pixel through the view, so neighbouring pixels share a screen
edge at any scale. Lines step one logical pixel at a time, with a brush
of whole pixels. Circles and ellipses fill the pixels whose centres fall
inside them. Result marks draw the matching painted spell, equipment, program or system
icon at a whole-pixel anchor. The inventory loads the shipping graphics pack. Foot-anchored actor sprites, including recoil and
knockback offsets, land on whole logical pixels. The checker rejects an
effect function that calls the coverage-blended `ki_td_soft_line`,
`ki_td_soft_fill_circle` or `ki_td_soft_fill_ellipse`.

In reduced motion the attacks keep a still cue for the same ticks. The
ranged tracer holds at full strength instead of fading. The enemy attack
keeps its line of fire and a fixed ring on the struck runner, without the
travelling round or the pulse. The melee slash draws at its midpoint
sweep.

## What it shows

All thirteen families draw inside the world view, and all thirteen stay
on the logical pixel grid in both normal and reduced motion: no family
splits a single logical pixel. Every family keeps a cue in reduced motion.
Eight families carry a result tag. The primitives report no fractional
seams.

The checker requires all of this. A family that splits a pixel, vanishes
in reduced motion, or draws through a coverage-blended shape fails
`make test-effect-inventory`, as does a seam at the fractional scale.
These are measurements of where the art lands. Whether the effect art
reads well at 1x is a signed art review, so `CR-PRESENT-012` is
`HUMAN-GATE` rather than `DONE`. A change to an effect must update the
policy in the same commit.
