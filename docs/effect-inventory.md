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
For each family the test records:

- `world` and `hud`: effect logical pixels inside and outside the 256x224
  world view;
- `split`: effect logical pixels whose 2x2 block holds more than one
  colour. Art drawn on the logical pixel grid never splits a block;
- `colors`: distinct colours among the changed screen pixels;
- `box`: the logical bounding box of the effect inside the world view.

The fixtures run again in reduced motion and record the same counts.

## What it shows

All thirteen families draw inside the world view. None stays on the
logical pixel grid. The effects are procedural lines, circles and
alpha-blended fills placed at screen resolution, and their banners use
the screen-resolution font. Even the authored downed and defeated poses
split 12 and 48 cells. Ten families keep a cue in reduced motion. The
ranged, melee and enemy attack effects are gated on
`cinematic_reduced_motion` and draw nothing there, so other channels,
such as the message bar and audio, have to carry the action.

These are measurements, not passes. Moving the effects onto the logical
pixel grid needs authored effect sprites. A reduced-motion cue for
attacks is a design choice. Until both are made, `CR-PRESENT-012` stays
`PARTIAL`. `make test-effect-inventory` keeps the inventory and every
count locked, and a change to an effect must update the policy in the
same commit.
