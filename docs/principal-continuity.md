# Principal continuity

`CR-PRESENT-014` asks that cinematics and gameplay share character
models. Its blocker was that no checker enumerated which principal
appears where. `packaging/principal-continuity-policy.json` now lists
all twenty principals and every medium that shows each one.
`make test-principal-continuity` rebuilds the list from the sources and
fails on any difference.

## One index per principal

Each principal has one index, and every gameplay view uses it:

- the portrait column in `assets/graphics/atlases/portraits-native.png`
  (`PORTRAIT_LABELS` in `tools/generate_native_identity_objects.py`);
- the sprite row in the physical actor atlas (`RUNNER_LABELS` in
  `tools/generate_native_actors.py`), for the ten runners and Mara Velle;
- the party rail, which draws `portrait_cell(runner_id, 0, ...)` for the
  ten recruitable runners;
- the speaker map in `game_speaker_portrait_cell`, which resolves every
  dialogue, interlude and cinematic speaker name to a portrait column.

The checker requires the sprite rows to equal the first eleven portrait
columns, the recruitable runners to follow the same order, and each
speaker alias to name its column's label. A reordered atlas row or a
speaker mapped to the wrong face fails the target.

## Where each principal appears

Story media are cinematic captions, cinematic art (a scene's alt text
names the principal) and interlude pages. Gameplay media are the world
sprite, the party rail and conversation dialogues.

| Principal | Column | Sprite row | Cinematic art | Cinematic lines | Interlude pages | Dialogues |
|---|---:|---:|---:|---:|---:|---:|
| Rook | 0 | 0 | 10 | 6 | 1 | 0 |
| Cipher | 1 | 1 | 11 | 10 | 2 | 1 |
| Patch | 2 | 2 | 8 | 7 | 1 | 1 |
| Moth | 3 | 3 | 2 | 3 | 0 | 0 |
| Mara Velle | 10 | 10 | 1 | 1 | 0 | 2 |
| Sera Voss | 11 | - | 1 | 2 | 3 | 1 |
| Anja Lo | 12 | - | 5 | 4 | 6 | 0 |
| Doctor Pale | 13 | - | 0 | 1 | 0 | 1 |
| Edda Moss | 14 | - | 1 | 1 | 0 | 1 |
| Morrow Finch | 15 | - | 1 | 1 | 0 | 0 |
| Darrow Senn | 16 | - | 1 | 0 | 0 | 1 |

The other nine principals appear only in gameplay. They are the six
runners Latch, Tern, Kilo, Canto, Oriel and Knell, plus Uncle Static,
Nix Bell and Choir Nine. Nine principals cross both kinds of media.
Anja Lo and Morrow Finch appear only in story media. In play, their
likeness is the portrait chip beside their lines.

## Limits

Alt text names who is visible, so a principal drawn but not named in a
scene's alt text is not counted. Scenes that show "the crew" without
names count nobody. The inventory records where each likeness must
match. It cannot judge whether a painted cinematic figure matches the
sprite and portrait. That comparison is the independent model-sheet
and transition review that keeps `CR-PRESENT-014` at `HUMAN-GATE`.
