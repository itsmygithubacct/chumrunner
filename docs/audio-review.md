# Audio technical review and audition

Chumrunner ships 85 mono 44.1 kHz signed 16-bit PCM WAV files. The release
review playlist at `docs/audio-review.m3u8` contains each file exactly once.
It presents the 40 runtime-selected cues first in semantic-cue order, followed
by the 45 additional library cues in path order. Each entry is labeled
`RUNTIME` or `LIBRARY` and `RECORDING` or `PROCEDURAL`.

Open the playlist from its packaged `docs` directory in a player that supports
extended M3U. Relative paths resolve to the packaged audio bank. Review all 85
entries, with explicit attention to the 21 loops and 10 recording-backed
cues. The labels describe selection and source construction; they are not
quality approvals.

## Automated technical gate

Run:

```sh
make test-audio-review
```

The checker reads all six manifests and independently decodes every WAV. It
requires the exact 85-entry inventory, 40/45 runtime/library split, 64/21
one-shot/loop split, 75/10 procedural/recording split, and 29 exact recording
inputs. It recomputes duration, sample peak, RMS level, absolute DC offset,
clipped-sample count, and loop endpoint step. Manifest duration and level
metrics must agree with the decoded samples, and every file must remain within
the locked headroom, level, DC, clipping, and loop-boundary limits.

The same analysis runs against the finished archive. The policy, this
document, playlist, manifests, and WAV bytes must match the source review
inputs exactly. The canonical per-file technical report has a locked SHA-256,
so classification or decoded-waveform drift fails even when an individual
threshold would still pass.

## Physical release review

The automated gate catches structural and measurable signal defects. It
cannot judge whether a cue communicates the intended action, whether layers
feel cohesive, whether relative loudness is comfortable, or whether the
release output backend introduces an audible defect.

Use the packaged playlist and interactive game on headphones, stereo
speakers, and integrated speakers:

1. Identify every cue without consulting its filename, then compare the
   perceived action with the playlist label.
2. Listen for clicks, harsh transients, clipped distortion, excessive noise,
   and unexpectedly silent beginnings or tails.
3. Compare UI, combat, Matrix, world, ambience, and music levels at packaged
   defaults, then at 50 and 100 on each independent bus.
4. Hear two full cycles of every loop and reject an audible endpoint or
   accumulating rhythm discontinuity.
5. Compare each of the 10 recording-backed cues with neighboring procedural
   cues. Reject a physical layer that sounds detached, overexposed, or masked.
6. Exercise combat, Matrix, cinematic, district, alarm-duck, and restoration
   transitions in the game rather than only in the playlist.
7. Launch without an output device and confirm silent, nonblocking fallback.

Record the device, backend, result, and any changed asset hash for each pass.
Physical listening remains release-blocking until a person completes this
matrix; a green technical report does not mark it complete.
