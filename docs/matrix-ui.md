# Matrix interface acceptance

The Matrix interface keeps every decision needed for a turn inside the main
320x240 logical view. Color distinguishes node families, but the interface
also uses fixed glyphs and text so topology and state remain readable without
color.

## Topology and position

The 7x5 map uses `@` for the current node, `E` for the exit, `O` for the
objective, `I` for ICE, and `?` for architecture that has not been mapped.
The current-state row repeats the underlying node type and coordinates,
available links as `U`, `R`, `D`, and `L`, the exit coordinates, and the
`MOVE 1AP` cost. The current node and exit therefore remain identifiable even
when two node colors appear alike.

## Programs, opposition, and resources

The right rail lists every active program, marks the selected one with `>`,
and shows each cooldown. The selected-program row includes role, rating,
active or stored state, cooldown, `RUN1AP`, the actual mid-run load cost, and
memory use. A successful hot-load appears in the rail immediately.

The remaining rows expose action points, persona, shield, deck condition,
trace stage and percentage, objective type and required program, ICE name and
integrity, blocking state, and storage. None of these required values is
available only through animation, color, or a transient message.

## Keyboard and controller audit

Keyboard prompts cover routing, program selection, execution, loading, quick
programs, and disconnect. Controller prompts cover D-pad or stick routing,
confirm, cancel, command cycling, and command execution. The locked controller
workflow routes to an adjacent node, selects SIPHON through the command strip,
hot-loads it, runs it, and disconnects.

Run `make test-matrix-ui` to generate and verify:

- a 640x400 keyboard capture with mapped topology, active ICE, trace, objective,
  resources, and all costs;
- the same 640x400 state with controller prompts;
- a 960x540 controller capture after the hot-load and execution workflow.

The native replay verifies both input paths, device-specific prompts, all nine
required UI field groups, five semantic markers, the active-program list, and
the three action-cost labels. The release gate repeats the replay from the
packaged executable.
