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
| `ambience-volume` | 0-100 | 65 | Continuous district crowd bed |
| `music-volume` | 0-100 | 70 | World, combat, and Matrix score scenes |
| `mute` | `true`, `false` | `false` | Master silence without changing the five stored levels |

The five gains and mute choice live in this versioned file, so the same
settings are restored on the next launch. They never change simulation state,
random results, save compatibility, or action timing.

## Runtime state

World mode starts a seamless crowd ambience loop on the ambience bus and the
world score on the music bus. Entering an encounter stops the crowd loop and
crossfades to the combat score. Entering the Matrix crossfades to its score.
Returning to the world restores both world layers.

When facility alert reaches `ALARMED`, the alarm-enter cue plays on SFX while
ambience fades to 35% and music to 45% of their configured bus gains over
0.5 seconds. Clearing the alarm plays a separate cue and restores both gains
over the same interval. UI feedback remains on its independent bus throughout.

Spell casts route distinct cast, impact or resistance, and drain cues.
Augmented role actions route a cyberware activation cue, while Matrix refresh
state routes a cooldown cue. These six feedback sounds share the SFX bus and
retain the same semantic route when reduced-motion or reduced-flash mode is
active.

The four continuous layers are project-generated, seamless PCM loops. Their
exact generator cue, options, seam measurement, and SHA-256 are recorded in:

- `assets/audio/state/world-ambience/manifest.json`
- `assets/audio/state/world-music/manifest.json`
- `assets/audio/state/combat-music/manifest.json`
- `assets/audio/state/matrix-music/manifest.json`

## Automated acceptance

Run:

```sh
make test-audio-state
```

The target validates the exact settings schema and asset hashes, then uses the
offline production mixer to trace world, combat, Matrix, alarm, and return-to-
world state. It requires four context entries, three exits, four music
transitions, two ambience starts, one ambience stop, alarm enter/clear, one
duck, four bus fades, UI/SFX routing, and a second initialization with the
same persistent settings.

## Release review

1. Remain in a district for two full crowd-loop cycles. Listen for a stable
   bed with no gap or click at the loop point.
2. Enter combat, enter the Matrix, and return to the district. Each score must
   crossfade once; the crowd bed must stop outside the world and resume on
   return.
3. Trigger confirmation, dialogue, attacks, Matrix actions, saves, and
   rewards. UI cues must follow only UI volume; gameplay cues must follow only
   SFX volume.
4. Raise facility alert to `ALARMED`, wait through the half-second duck, then
   clear it. Verify distinct enter/clear cues and smooth ambience/music
   reduction and restoration.
5. Test every bus at 0, 50, and 100 while leaving the other buses unchanged.
   Master must scale all output; no child bus may alter another child bus.
6. Enable mute, relaunch, and confirm silence without losing stored levels.
   Disable mute and confirm the prior mix returns.
7. Listen through two cycles of every score and repeat all three transitions
   on the release output device. Reject audible seams, clicks, or stacked
   duplicate loops.
8. Launch without an available output device. Gameplay, save/load, and clean
   shutdown must continue silently without blocking or crashing.

Physical listening remains release-blocking because an offline trace cannot
judge loop seams, perceived loudness, or a specific output backend.
