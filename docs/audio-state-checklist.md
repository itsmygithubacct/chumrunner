# Audio State Checklist

Chumrunner keeps persistent volume preferences in `audio.cfg`. The packaged
file is loaded automatically when present. Use `./chumrunner --audio FILE` to
load a complete alternate file or `./chumrunner --audio-check FILE` to
validate one without opening the terminal session. Parsing is transactional:
an incomplete, duplicated, unknown, or out-of-range entry rejects the whole
file.

## Persistent settings

| Key | Range | Packaged default | Bus |
| --- | --- | ---: | --- |
| `master-volume` | 0-100 | 100 | Final gain over every other bus |
| `sfx-volume` | 0-100 | 90 | Combat, Matrix actions, alarms, rewards, and saves |
| `ui-volume` | 0-100 | 90 | Confirmation and dialogue feedback |
| `ambience-volume` | 0-100 | 65 | Continuous district-specific sound beds |
| `music-volume` | 0-100 | 70 | Menu, campaign, combat, Matrix, cinematic, and finale score |
| `mute` | `true`, `false` | `false` | Master silence without changing stored levels |

The five gains and mute choice live in this versioned file, so the same
settings are restored on the next launch. They never change simulation state,
random results, save compatibility, or action timing.

## Runtime state

World mode starts one of eight district ambience loops on the ambience bus.
Moving between Null Market, Azure Transit, Kestrel Lab, Brine Ward, Sump
Gardens, Cinder Steps, Pale Quarter, and Glassbank replaces the prior loop
without stacking voices.

The exploration score advances through four campaign acts, with three story
missions assigned to each act. The new-game flow uses the title theme.
Entering an encounter crossfades to the physical-combat score.
Entering the Matrix crossfades to its intrusion score. Cinematic and interlude modes share
a reflective story score. Combat, Matrix, or cinematic state during the final
mission selects the finale score; this final mission selection persists across
those three contexts. Returning to world mode restores the
current act score and current district ambience.

When facility alert reaches `ALARMED`, the alarm-enter cue plays on SFX while
ambience fades to 35% and music to 45% of their configured bus gains over
0.5 seconds. Clearing the alarm plays a separate cue and restores both gains
over the same interval. UI feedback remains on its independent bus throughout.

Spell casts route distinct cast, impact or resistance, and drain cues.
Augmented role actions route a cyberware activation cue, while Matrix refresh
state routes a cooldown cue. These sounds share the SFX bus and retain the
same semantic route when reduced-motion or reduced-flash mode is active.

The 17 adaptive layers are project-authored seamless PCM loops recorded in
`assets/audio/adaptive/manifest.json`. That manifest locks the purpose, seed,
rendering options, output metrics, seam measurement, and SHA-256 of each
district and score file. Existing cue numbers remain append-only, and the save
format is unchanged.

## Deterministic authoring

Python 3 and NumPy are required only to author or audit the adaptive audio.
Render the checked-in bank with:

```sh
make adaptive-audio
```

Prove that a fresh render matches every checked-in byte with:

```sh
make adaptive-audio-check
```

## Automated acceptance

Run:

```sh
make test-audio-state
```

The target first repeats the byte-for-byte render check, validates the exact
settings schema and asset hashes, and then uses the offline production mixer
to trace all state routes. It requires five contexts, nine score scenes,
eight district selections, nine context entries, eight exits, ten music
transitions, nine ambience starts, eight ambience stops, nine district
transitions, alarm enter/clear, one duck, four bus fades, UI/SFX routing, and
a second initialization with the same persistent settings.

## Release review

1. Start a new game and confirm the title theme plays once without duplicate
   voices.
2. Visit all eight districts and remain for two full ambience cycles in each.
   Confirm that every district has a distinct identity and a clean loop point.
3. Advance through all four campaign acts and confirm one clean score
   transition at each boundary.
4. Enter combat, enter the Matrix, play a cinematic and an interlude, then
   return to the district. Confirm each score crossfade and ambience stop or
   resume.
5. Enter final-mission combat, Matrix, and cinematic states. The finale cue
   must persist across those state changes without restarting.
6. Trigger confirmation, dialogue, attacks, Matrix actions, saves, and
   rewards. UI cues must follow only UI volume; gameplay cues must follow only
   SFX volume.
7. Raise facility alert to `ALARMED`, wait through the half-second duck, then
   clear it. Verify distinct enter/clear cues and smooth restoration.
8. Test every bus at 0, 50, and 100 while leaving the other buses unchanged.
   Master must scale all output; no child bus may alter another child bus.
9. Enable mute, relaunch, and confirm silence without losing stored levels.
   Disable mute and confirm the prior mix returns.
10. Open the packaged `docs/audio-review.m3u8` playlist and review all 85
    entries. Give explicit passes to all 21 loops and all 10
    recording-backed cues.
11. Listen through two cycles of all 17 adaptive loops in the game on the
    release output device. Reject audible seams, clicks, or stacked duplicate
    loops.
12. Launch without an available output device. Gameplay, save/load, and clean
    shutdown must continue silently without blocking or crashing.

`make test-audio-review` independently checks decoded waveform metrics and
the exact playlist in source and archive. Physical listening remains release-blocking
because an offline trace cannot judge cue identity, loop seams, perceived
loudness, musical balance, or a specific output backend.
