# Capture replay

`./chumrunner --capture-replay SCRIPT DIR` plays a scripted session and
writes gameplay frames that are reproducible from a revision. It serves the
trailer half of `CR-PRESENT-015`: footage cut from a human-played screen
recording cannot be reproduced, but footage cut from a replay can be
regenerated, audited and locked to the build that made it.

The replay is not a separate renderer or a staged scene. Each key event in
the script goes through `game_input_key` and `handle_input_actions`, the
same semantic input path the interactive loop uses. Each tick then polls
the input mapper, runs one fixed 30 Hz `game_update`, and renders with
`game_render`. A session starts as a fresh install does, with `game_init`,
`game_begin_new_game` and the default accessibility settings, unless the
script says `start world`.

## Script format

One directive or event per line, `#` starting a comment:

| Line | Meaning |
|---|---|
| `size WIDTH HEIGHT` | Canvas in pixels, 320x240 to 3840x2160 (default 960x540) |
| `ticks N` | Fixed updates to run (required, at most one hour) |
| `every N` | Capture after every Nth update (required) |
| `from N` | First update to capture after (default: the `every` value) |
| `start new-game` or `start world` | Fresh session (default) or the bare world state |
| `TICK press KEY` | Key down before update `TICK` |
| `TICK release KEY` | Key up before update `TICK` |
| `TICK tap KEY` | Press and release before update `TICK` |

`KEY` is a lowercase letter, a digit, or `enter`, `escape`, `tab`,
`space`, `up`, `down`, `left` or `right`. Event ticks never decrease. A
malformed line fails the run with its line number. A held movement key
walks for as long as it is held, as it does at a keyboard.

## Output

`DIR/capture-TTTTTT.ppm` is the frame after update `TTTTTT`. Frames are
taken after update `from` and every `every` updates after it, so a clip
can start late in a session without writing the frames before it. Next
to the frames, `DIR/manifest.txt` records the script's CRC-32, the canvas
size, the tick plan (with `from` when the script sets it), and one line
per frame with its tick, the CRC-32 of its
packed RGBA pixels, its file name, and the game mode shown. The last line
gives the frame count and a digest: the CRC-32 of the frame checksums in
order, each as four little-endian bytes. The same script on the same
revision always produces a byte-identical manifest.

## The locked sample

`packaging/capture/traversal.replay` creates a new runner, takes the
combat drill, pages through the opening cinematic, and walks from Null
Market through its interior into Rook's ready room. It finishes with an
empty interaction. `packaging/capture-replay-policy.json` locks its
checksum, its 30 captures (28 distinct), its mode coverage, and its
digest. `make test-capture-replay` runs it twice under different process
identities and requires byte-identical manifests and output. It recomputes
each frame's pixel CRC from its file, compares it with the manifest, and
compares the measurement with the policy. The release archive carries the
script, the policy and this document, and `make test-package` repeats the
replay with the packaged executable and the packaged script.

A rendering change moves the digest. When it does, review the new frames
and then update the policy in the same commit.

## What this does not close

The trailer master and the store screenshots live in the private
production record. Recutting the trailer from replays is a production step
that this repository cannot perform or verify. `CR-PRESENT-015` therefore
stays open until a store capture manifest lands where the
`store-revision-lock` scan looks for it.
