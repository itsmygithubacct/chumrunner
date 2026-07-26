# Audio Provenance and Release Inventory

Chumrunner 0.65 ships 85 mono 44.1 kHz signed 16-bit PCM WAV files. Every
file is accounted for by one of six generated manifests:

- `assets/audio/core/noir/manifest.json` records the 64-cue one-shot bank.
- Four `assets/audio/state/*/manifest.json` files retain the original world,
  combat, and Matrix state loops and their stable cue identities.
- `assets/audio/adaptive/manifest.json` records eight district ambience loops
  and nine score loops for menu, campaign acts, combat, Matrix, cinematics,
  and finale state.

Each artifact record retains its generator, deterministic seed, cue,
variation, honored options, source list, output metrics, and SHA-256. Loop
records also retain their seam measurement. The five existing recipes target
`python-sound-generator` 0.2.0. The adaptive recipe targets the project-owned
`chumrunner_adaptive_audio_generator` 1.0. Exact operations, manifest hashes,
and counts are locked in `packaging/audio-provenance-policy.json`.

The external authoring package is pinned to
`python-sound-generator` revision
`476ea448f9e60ac6a805a77c9d77806c6cf81280`. `make audio-check` requires the
configured generator root to be that exact Git checkout with no tracked
changes before it compares the locked provider source bytes.

The adaptive renderer uses integer synthesis and fixed seeds. Running
`make adaptive-audio-check` renders all 17 layers in a temporary directory
and requires a byte-for-byte reproducible match for every WAV and the
manifest.

`make audio-check` also compares every locked recording with the configured
generator checkout. It requires the exact 29 source byte counts and hashes,
the provider provenance records, and the immutable shared-asset catalog hash
before the authoring checkout is accepted.

## Recording-backed layers

Seventy-five shipped WAVs are entirely procedural. Ten cues use
29 exact recording inputs from eight vetted CC0 1.0/public-domain source
collections, with the CC0 1.0 physical layers and public-domain layers
foregrounded at a 0.92 mix:

- `interface/terminal_key.wav` uses a trimmed mechanical-key contact by
  alpinemesh.
- `cyberware/implant_activate.wav` uses a trimmed servo impulse by derjuli.
- pistol, SMG, and rifle shots use deterministic report renderers plus
  recorded action, casing, and material-contact layers.
- reload and dry-fire cues use physical magazine, charging-handle, and
  mechanism contacts.
- melee, armor, and runner-down cues use real body and metal contacts.

`assets/audio/source-provenance.json` is the exported provider ledger: it
records six provider groups and the broader 42-file approved inventory.
`assets/audio/recording-source-lock.json` is the authoritative release lock
for the 29 inputs actually used. It records each converted-file path, byte
count, SHA-256, author, license, public source page, and upstream master or
archive hash across eight exact source collections.
`assets/audio/foley-transformations.json` additionally pins the two
project-local trimmed excerpts and their final artifact uses. Source
recordings are build inputs, not runtime files.

## Release gate

Run:

```sh
make test-audio-provenance
```

The source check reads all six manifests, validates all 85 WAV headers and
hashes, resolves all 29 used recording inputs through the exact source lock
and provider ledger, cross-checks the two local transformations, and compares
the complete audio tree with the manifest inventory.
Any extra common audio format, missing WAV, duplicate path, unknown source,
license drift, recipe drift, or checksum mismatch fails the gate.

`make test-audio-review` adds decoded-signal checks and verifies the complete
85-entry `docs/audio-review.m3u8` audition order. Its canonical source report
must match the report recomputed from the finished archive. The thresholds
and physical review procedure are documented in `docs/audio-review.md`.

`make test-package` repeats the comparison inside the finished archive. The
archive must contain exactly the same 85 audio paths and bytes plus byte-exact
copies of the six manifests, renderer, provider ledger, exact source lock,
transformation record, policy, and this document.

## Adding or replacing audio

1. Generate the asset with a supported renderer and retain the emitted seed,
   options, source list, metrics, and checksum in its manifest.
2. For a recording-backed layer, accept only a compatible source and add its
   source page, author, license, upstream hash, converted-file hash and byte
   count to the source lock. Record any project-local conversion operations,
   excerpt interval, excerpt hash, mix amount, and output hash in the
   transformation ledger.
3. Update the locked recipe manifest hash and expected counts in the policy.
4. Run `make adaptive-audio-check` when adaptive layers changed, then run
   `make test-audio-provenance`, `make test`, and `make test-package`.
5. Listen to the release output under the audio-state checklist before
   publication.

An asset is not releasable merely because it is present in the directory or
plays successfully. It must complete the manifest-to-recipe or
manifest-to-source chain and survive the exact archive inventory scan.
