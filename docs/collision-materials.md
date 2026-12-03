# Collision materials

`CR-PRESENT-003` asks for layered environment art aligned with collision,
with compiler coverage plus a visual/collision fixture as evidence. The
look-and-feel requirements' compiler gate is that every collision cell has a
compatible visible material. `make test-collision-materials` checks that
gate for every cell of the thirty authored areas.
`packaging/collision-material-policy.json` locks the result.

## One map, two readers

`world_tile` (collision) and `visual_world_tile` (rendering) both return
`area->world[y][x]`, the map compiled from `content/campaign.json`. The
checker reads two rules from the source:

- `world_cell_walkable` in `src/game_world.c` makes `#` and `~` solid and
  keeps the facility door `D` closed until the mission opens it. Every
  other tile is walkable.
- `district_environment_column` in `src/render_world.c` picks the
  environment atlas column each tile draws. The column labels come from
  `COLUMN_LABELS` in `tools/generate_native_environment.py`.

It then classifies every authored cell and applies three rules. A solid
cell may draw only `frontage`, `wall` or `hazard`. The facility door must
draw `door`. A walkable cell may never draw `wall` or `hazard`.

## Result

| Tile | Meaning | Collision | Material | Cells |
|---|---|---|---|---:|
| `#` | Wall | solid | `wall`, or `frontage` on some faces above open floor | 2864 |
| `~` | Water | solid | `hazard` | 1953 |
| `D` | Facility door | door | `door` | 6 |
| `.` | Floor | walkable | `floor-primary` or `floor-feature` | 4586 |
| `N` | Contact | walkable | `floor-primary` or `floor-feature` | 29 |
| `P` | Safehouse | walkable | `floor-feature` | 2 |
| `<`, `>`, `I` | Travel | walkable | `door` | 58 |
| `E` | Extraction | walkable | `door` | 7 |
| `T`, `J`, `S` | Jack, objective, service | walkable | `terminal` | 32 |
| `c` | Inspect | walkable | `cover` | 58 |
| `V` | Vendor | walkable | `frontage` | 5 |

All 9600 cells pass: 4817 solid, 6 door and 4777 walkable, with no cell
drawing a material its collision forbids.

One material is shared. The five vendor cells are walkable and draw
`frontage`, the same building face some solid `#` cells draw. A vendor is
entered by walking into its frontage, so the shared material is the
current design, but the base layer alone does not tell a vendor from a
wall. The checker records it under `shared_materials`; a change to it
must update the policy.

## Limits

This fixture checks the base material layer of the thirty world areas.
Landmark overlays and encounter arenas, which use their own battle grid,
are outside it. Whether a player reads the materials as the collision
they encode is a human question. It is answered by the no-marker
navigation session that keeps `CR-PRESENT-003` at `HUMAN-GATE`.
