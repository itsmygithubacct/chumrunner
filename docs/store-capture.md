# Store capture

`packaging/store-capture-0.66.0.json` records where every gameplay image in
the 0.66.0 store media comes from and locks its pixels to this build. It
serves `CR-PRESENT-015`: the store screenshots and the trailer must be
captured from the qualifying presentation build and show no superseded
grid UI.

The media are frames from the game's own renderer. Nothing is staged,
retouched or recomposed, and each frame is scaled exactly 2x with point
sampling to 1920x1080, so a delivery pixel is a native pixel.

## What the manifest locks

| Media | Source | Lock |
|---|---|---|
| Six store screenshots | A named frame from `--render-test`, `--matrix-ui-test`, `--equipment-preview-test` or `--conversation-ui-test` | SHA-256 of the native PPM |
| Trailer gameplay clips | A replay script in `packaging/capture/trailer/` run by `--capture-replay` | Script CRC-32, tick range and capture digest |
| Trailer stills | A named fixture frame, as for the screenshots | SHA-256 of the native PPM |

Each clip script starts a fresh session, plays the opening and the route
to its scene through the ordinary input path, and captures every tick from
`from` to `ticks`, so a 30 fps clip shows each fixed update once. The
capture digest covers the pixels of every frame in the clip.

The manifest also records the revision and the executable SHA-256 that
produced the media, the delivery files' SHA-256 values, the trailer
master's SHA-256 and the encoded segments' SHA-256 values. Those files are
scaled, encoded and edited outside this tree, so the checker treats their
digests as a record. It cannot recompute them.

## Checks

- `make store-capture-policy` checks the manifest's shape, the clip script
  checksums, that each clip captures every tick it spans, that the
  delivery is a 2x point scale, and that the manifest, its document and
  every clip script ship in the release archive.
- `make test-store-capture` renders every locked screenshot, still and
  clip again with the development build and requires the same native
  pixels, then runs the checker's tests.
- `make test-package` repeats the renders with the packaged executable and
  the packaged scripts and requires the archived manifest to equal the
  tree's.

A change that moves any locked frame fails these checks. The store media
then no longer show the build, so recapture them, rebuild the delivery
files and the trailer, and update the manifest in the same change. The
manifest is named for its release, and a release bump needs a new
manifest.

## Reproducing the media

From the extracted release archive, with the packaged executable:

```sh
CHUMRUNNER_ASSET_ROOT=$PWD ./chumrunner --render-test OUT/core.ppm
CHUMRUNNER_ASSET_ROOT=$PWD ./chumrunner --matrix-ui-test OUT/matrix
CHUMRUNNER_ASSET_ROOT=$PWD ./chumrunner --equipment-preview-test OUT/equipment
CHUMRUNNER_ASSET_ROOT=$PWD ./chumrunner --conversation-ui-test OUT/conversation
CHUMRUNNER_ASSET_ROOT=$PWD ./chumrunner --capture-replay \
    packaging/capture/trailer/01-combat-cold-open.replay OUT/clip-01
```

Scale a frame for delivery with
`convert FRAME.ppm -filter point -resize 200% -strip FILE.png`. Encode a
clip at 30 fps with FFmpeg's `scale=1920:1080:flags=neighbor` filter.

The painted-art recapture uses H.264 at 30 fps, YUV 4:2:0, CRF 18 and the
veryfast preset. The first three clips precede the Matrix still, which holds
for 492 frames. Clips four through seven follow. The master uses the shipped
`chumrunner_theme.wav` score with a two-second fade at the end of the 50.4-second
cut. The media files are kept outside the repository. The manifest records
their hashes alongside the native captures.

## What this does not close

Marketing approval of the screenshots and the trailer, a physical listening
pass of the trailer mix, and the storefront upload are human steps.
`CR-PRESENT-015` therefore stays at `HUMAN-GATE`, not `DONE`.
