# Matrix interface acceptance

The Matrix is an alternate place, not a network diagram. Its default
presentation is a forward-perspective stage inside the main 320x240 logical
view. The 256x148 action region shows a vanishing-point floor, enclosing
architecture, directional link portals, an embodied persona, and embodied ICE.
The fixed right rail keeps the operator, active programs, and resources
visible; the lower rows preserve exact costs and state.

## Embodied stage

The stage owns a transparent 384x448 native atlas divided into 56 48x64
final-resolution cells. Its first row contains eight node monuments. Six
additional rows give every one of the five ICE families distinct idle,
entrance, attack, block, damage, and defeated silhouettes; the remaining
cells hold idle, action, portal-travel, hit, and shield persona poses plus
route, program, trace, barrier, objective, and collapse effects. The
checked-in atlas is produced byte-for-byte by
`tools/generate_native_matrix.py`, uses at most sixteen colors including
transparency, and is drawn without an intermediate resize. The painted Matrix backdrop supplies the architecture and floor. The stage
composes portals, meters and trace lines around the actor silhouettes.

The persona occupies the foreground as a complete authored silhouette with a
head, torso, arms, legs, shadow, shield field, and selected-program implement.
Execution selects a separate action pose. Idle motion is deterministic and
becomes a stable pose in reduced-motion mode. Routing interpolates the travel
pose from the chosen directional portal into the foreground; reduced-motion
mode snaps to the same arrival state without optional travel. An executing program travels
from the persona toward active ICE or the linked node instead of appearing
only as text.

Each current-node family changes the stage architecture:

- entry nodes use nested signal rings;
- control nodes use a lit console stack;
- data nodes use layered storage solids;
- gates use a large diamond frame;
- utility nodes use a cross-shaped machine;
- objectives use a luminous monument;
- exits use an outward arrow structure;
- ICE and black-ICE nodes use crossed warning architecture.

Available links appear as large spatial destinations. Up is the portal at the
vanishing point, left and right are wall openings, and down is a foreground
floor hatch. Each carries both directional geometry and a compact `U`, `R`,
`D`, or `L` label. A mapped destination shows its node-family glyph; an
unknown destination uses a cut-square silhouette. Blocking ICE projects a
crossed barrier over the route.

Every active ICE family has distinct embodied geometry: probe orb, blocker
tower, attack construct, suppressor knot, or black-ICE wraith. Each family
keeps that identity through entrance fragmentation, an attack pose, a raised
block, visible damage, and a collapsed defeated pose. Active ICE has scale, a
floor relationship, an integrity meter, and visible blocking or attack
presence. The color-independent `! ICE` label names entrance, attack, and
block phases, while `> ROUTE` names portal travel. Trace is reinforced by a
stage scan and progress strip, but reduced-motion mode freezes the scan.

## Optional topology instrument

Press `M` on a keyboard, or select `MAP OVERLAY` and execute it on a
controller, to open the optional 7x5 topology overlay. Opening or closing it
costs zero AP and does not stop route or program input.

The overlay draws every discovered route as a physical link. Entry, control,
data, gate, utility, objective, exit, ICE, and black-ICE nodes retain distinct
geometry. A warm core and white persona chevron identify the current node; a
right arrow identifies the exit; a ring and diamond identify the objective; a
crossed square identifies ICE; and a cut-square silhouette identifies
unmapped architecture. The map is secondary to the embodied default view and
is never required to remain open during play.

The current-state rows repeat the node name and coordinates, available links,
exit coordinates, and the `MOVE 1AP` cost. Current node, destinations, and
exit therefore remain identifiable when colors appear alike.

## Programs, opposition, and resources

The right rail anchors the operator portrait above persona, shield, and deck
condition meters. It lists every active program, uses a role-coded icon for
attack, defense, masking, sensing, or utility, marks the selected row with a
leading bar, and shows each cooldown. `VIEW STAGE` or `VIEW MAP` reports which
presentation is active.

The selected-program rows include role, rating, active or stored state,
cooldown, `RUN1AP`, the actual mid-run load cost, memory use, and storage use.
A successful hot-load appears in the rail immediately.

The remaining rows expose action points, persona, shield, deck condition,
trace stage and percentage, objective type and required program, ICE name and
integrity, blocking state, and storage. None of these required values is
available only through animation, color, or a transient message.

## Keyboard and controller audit

Keyboard prompts cover routing, map toggle, program selection, execution,
loading, quick programs, and disconnect. Controller prompts cover D-pad or
stick routing, confirm, cancel, command cycling, command execution, and the
map toggle. The locked controller workflow routes to an adjacent node, selects
SIPHON through the command strip, hot-loads it, runs it, opens the map,
captures the overlay, closes it, and disconnects.

Run `make test-matrix-ui` to generate and verify:

- a 640x400 keyboard capture of the perspective stage with active ICE, trace,
  directional portals, objective, resources, and all costs;
- the same 640x400 stage with controller state and prompts;
- a 960x540 controller capture of the optional topology overlay after the
  hot-load and execution workflow;
- normal and reduced-motion 960x540 portal-travel captures;
- six 960x540 captures covering ICE idle, entrance, attack, block, damage,
  and defeated phases.

The native replay verifies both input paths, device-specific prompts, all nine
required UI field groups, seven semantic cues, the active-program list, the
three action-cost labels, a zero-cost map toggle, four travel directions, 30
family-specific ICE state cells, and eleven render fixtures. The policy also
locks all 56 native art cells, their grid, generator, palette ceiling,
manifest digest, state wiring, and reduced-motion behavior. The release gate
repeats the replay from the packaged executable.
