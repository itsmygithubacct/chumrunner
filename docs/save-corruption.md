# Corrupted-save recovery

The release gate treats a damaged campaign as untrusted input. A failed load
must return a fixed error, leave the caller's live state byte-for-byte
unchanged, and never expose a partly decoded campaign. A valid campaign beside
failed test inputs must still load exactly.

`make test-save-corruption` begins with a canonical version-17 payload. It
applies 65,536 deterministic mutations: the first 32,768 cover every payload
bit once, and the second pass combines each primary bit with one to three
seeded, non-repeating bit changes. Every accepted result must pass the complete
game invariant and an encode-decode-encode identity check. The locked corpus
accepts 21,488 valid variants and transactionally rejects 44,048 invalid ones.
The test also sweeps all 4,098 input lengths from zero through 4,097 bytes;
only the exact 4,096-byte current payload may pass.

The durable test writes the same campaign through the private state library,
then checks all 32,896 individual bits of its 4,112-byte CRC-protected record.
Every changed bit must fail before game state is committed. All 4,112 truncated
lengths, one appended-byte record, and four records with a valid outer checksum
but invalid game payloads must also fail without changing the destination.
The original record is restored and loaded exactly at the end.

Two clean native runs must reproduce console hash `c2014a66` and final save
SHA-256
`d9d2146884360c71b3aafb09bbdcd9b7acc6f36d74392df17b9a7ab387e0f284`.
The state root and application directory are mode `0700`; the only retained
file, `save-corruption.save`, is mode `0600`. `make test-package` repeats the
qualification using the executable and policy from the finished archive.
The machine-readable contract is `packaging/save-corruption-policy.json`.
