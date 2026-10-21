# Accessibility Checklist

Chumrunner keeps accessibility preferences in `accessibility.cfg`. The
packaged file is loaded automatically when present and seeds reduced motion
for new campaigns; an existing campaign retains the motion preference stored
in its save. A different file can be selected with
`./chumrunner --accessibility FILE` to override every setting, and
`./chumrunner --accessibility-check FILE` validates a file without launching
the terminal session.

Every setting is presentation-only. Text and battle speed do not alter
authored choices, random results, action-point costs, enemy decisions, or save
compatibility.

## Settings

| Key | Values | Packaged default | Behavior |
| --- | --- | --- | --- |
| `text-speed` | `slow`, `normal`, `fast`, `instant` | `instant` | Controls progressive text in dialogue, cinematics, and interludes. Confirm reveals the complete current text before advancing. |
| `battle-speed` | `deliberate`, `normal`, `fast` | `normal` | Changes only recoil, projectile, and hit-presentation duration. |
| `reduced-motion` | `true`, `false` | `false` | Freezes cinematic camera and world ambient motion and suppresses walk cycles, recoil, projectiles, and hit poses. The in-game `M` command changes the same motion preference. |
| `reduced-flash` | `true`, `false` | `false` | Suppresses world and tactical camera shake. |
| `hold-actions` | `hold`, `toggle` | `hold` | Makes cinematic skip require a held command or a press-on/press-off toggle. Keyboard and controller command labels follow the selection. |
| `tactical-assist` | `preview`, `quick` | `preview` | Keeps explicit aim/forecast/confirm or lets confirm forecast and fire at the current target in one step. |

The UI fits a 320x240 logical scene to the active framebuffer. The terminal
backend accepts 640x400 through 1280x800; the renderer uses integer scaling
where it fits cleanly and fractional fit otherwise. Panels, prompts, and
status text retain their logical layout at every supported size.

Dialogue, character, loadout, supplier, service, and pocket-terminal views
own that complete logical frame. Utility modes keep identity and categories
in a left rail, records in a main work area, consequences in a lower readout,
and controls in a fixed footer. Portraits and mode emblems reinforce context,
but every identity, category, meter, lock, and selection also has a text or
shape cue.

World interactions use distinct silhouettes and geometry: a person for
contacts, a screened kiosk for transit, a wired pedestal for a Matrix jack, a
directional arrow for an exit, and a screen-and-console terminal for an
objective. Null Market adds an amber safehouse canopy, a parcel-hung courier
spine, a three-symbol exchange/ferry/ready-room arcade, and four smaller
working-resident silhouettes. Optional opportunities use an open diamond and completed
opportunities use a framed tick. The active runner has both a chevron and a
panel border; condition meters are labeled `H` and `S`. Lists use `>` for
selection. Tactical forecasts spell out target, hit chance, damage, range,
armor, noise, action points, alert, condition, and status. Accordingly,
no required state is communicated by color alone.

## Automated acceptance

Run:

```sh
make test-accessibility
```

The target validates the exact settings schema, walks all 13 modes at
640x400, 960x540, and 1280x800, tests all text and battle speeds, exercises
both skip semantics and tactical assists, and compares five deterministic
golden captures. Captures are written to:

- `build/accessibility.small.ppm`
- `build/accessibility.medium.ppm`
- `build/accessibility.large.ppm`
- `build/accessibility.tactical-symbols.ppm`
- `build/accessibility.reduced-effects.ppm`

The locked CRC-32 values and dimensions live in
`packaging/accessibility-policy.json`.

## Release review

Before a release:

1. Set each text speed, open dialogue, a cinematic, and an interlude, and
   verify that confirm reveals unfinished text before it advances. In
   dialogue, repeat with 1–4, Y/N, and a controller command choice; none may
   bypass the reveal step.
2. Trigger a player shot and a hostile shot at every battle speed. Confirm
   that timing changes while damage, ammunition, action points, and the random
   result do not.
3. Inspect the small, medium, and large goldens. Text must remain readable,
   panels must remain on-screen, and the play area must not cover status
   information.
4. Inspect the world prop silhouettes, active-runner chevron, opportunity
   diamond/tick, labeled condition meters, and tactical-symbols golden without
   relying on hue. Each interaction, selected row, forecast, condition, and
   alert must remain identifiable from shape, position, or text. On the Null
   Market route, identify the safehouse canopy, courier spine, ferry arcade,
   and working residents from geometry alone.
5. Enable reduced motion and reduced flash. Verify a static cinematic crop,
   frozen Null Market steam, signs, and water glints, static character poses
   during movement and attacks, a still line of fire or slash for each attack
   with no projectile travel, and no camera shake.
   Confirm that impact, reload, support, and defeated states retain their
   authored poses and `!`, `=`, or `+` semantic markers.
6. Exercise both `hold` and `toggle` cinematic skip with keyboard and
   controller input. Release must cancel hold mode; release must not cancel
   toggle mode.
7. Exercise `preview` and `quick` tactical assist. Preview must remain
   cancellable without spending resources; quick must use the same visible
   forecast and deterministic combat resolution.
8. Switch between keyboard and controller input in every mode and confirm
   that the prompt strip describes the active device and current skip
   behavior.

Physical-device checks remain part of the release review because automated
input events cannot assess the comfort of a particular controller or display.
