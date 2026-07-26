# Audio Provenance and Release Inventory

Chumrunner 0.62 ships 85 mono 44.1 kHz signed 16-bit PCM WAV files. Every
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

The adaptive renderer uses integer synthesis and fixed seeds. Running
`make adaptive-audio-check` renders all 17 layers in a temporary directory
and requires a byte-for-byte reproducible match for every WAV and the
manifest.

## Recording-backed layers

Eighty-three shipped WAVs are entirely procedural. Two procedural cues add a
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

The source check reads all six manifests, validates all 85 WAV headers and
hashes, resolves both Foley references through the source and transformation
records, and compares the complete audio tree with the manifest inventory.
Any extra common audio format, missing WAV, duplicate path, unknown source,
license drift, recipe drift, or checksum mismatch fails the gate.

`make test-package` repeats the comparison inside the finished archive. The
archive must contain exactly the same 85 audio paths and bytes plus byte-exact
copies of the six manifests, renderer, source ledger, transformation record,
policy, and this document.

## Adding or replacing audio

1. Generate the asset with a supported renderer and retain the emitted seed,
   options, source list, metrics, and checksum in its manifest.
2. For a recording-backed layer, accept only a compatible source and add its
   source page, author, license, original hash, conversion operations, excerpt
   interval, excerpt hash, mix amount, and output hash to the two provenance
   records.
3. Update the locked recipe manifest hash and expected counts in the policy.
4. Run `make adaptive-audio-check` when adaptive layers changed, then run
   `make test-audio-provenance`, `make test`, and `make test-package`.
5. Listen to the release output under the audio-state checklist before
   publication.

An asset is not releasable merely because it is present in the directory or
plays successfully. It must complete the manifest-to-recipe or
manifest-to-source chain and survive the exact archive inventory scan.
