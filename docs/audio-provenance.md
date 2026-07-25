# Audio Provenance and Release Inventory

Chumrunner 0.41 ships 68 mono 44.1 kHz signed 16-bit PCM WAV files. Every
file is accounted for by one of five generated manifests:

- `assets/audio/core/noir/manifest.json` records the 64-cue one-shot bank.
- Four `assets/audio/state/*/manifest.json` files record the world ambience
  and world, combat, and Matrix score loops.

Each artifact record retains its generator, final deterministic seed, cue,
variation, honored options, source list, output metrics, and SHA-256. Loop
records also retain their seam measurement. The recipes target
`python-sound-generator` 0.2.0; the exact provider operations and manifest
hashes are locked in `packaging/audio-provenance-policy.json`.

## Recording-backed layers

Sixty-six shipped WAVs are entirely procedural. Two procedural cues add a
small CC0 1.0 physical layer at a 0.35 mix:

- `interface/terminal_key.wav` uses a trimmed mechanical-key contact by
  alpinemesh.
- `cyberware/implant_activate.wav` uses a trimmed servo impulse by derjuli.

`assets/audio/source-provenance.json` records the source collections, license,
source pages, approved source inventory, and unresolved-input status.
`assets/audio/foley-transformations.json` narrows that ledger to the two
sources actually used by shipped artifacts and records each original-file
hash, trim interval, conversion operations, excerpt hash, mix amount, and
final artifact hash. Source recordings are not runtime files.

## Release gate

Run:

```sh
make test-audio-provenance
```

The source check reads all five manifests, validates all 68 WAV headers and
hashes, resolves both Foley references through the source and transformation
records, and compares the complete audio tree with the manifest inventory.
Any extra common audio format, missing WAV, duplicate path, unknown source,
license drift, recipe drift, or checksum mismatch fails the gate.

`make test-package` repeats the comparison inside the finished archive. The
archive must contain exactly the same 68 audio paths and bytes plus byte-exact
copies of the five manifests, source ledger, transformation record, policy,
and this document.

## Adding or replacing audio

1. Generate the asset with a supported provider and retain the emitted seed,
   options, source list, metrics, and checksum in its manifest.
2. For a recording-backed layer, accept only a compatible source and add its
   source page, author, license, original hash, conversion operations, excerpt
   interval, excerpt hash, mix amount, and output hash to the two provenance
   records.
3. Update the locked recipe manifest hash and expected counts in the policy.
4. Run `make test-audio-provenance`, `make test`, and `make test-package`.
5. Listen to the release output under the audio-state checklist before
   publication.

An asset is not releasable merely because it is present in the directory or
plays successfully. It must complete the manifest-to-recipe or
manifest-to-source chain and survive the exact archive inventory scan.
