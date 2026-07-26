# Mixed-mode soak

The release gate includes a deterministic 24-hour simulation at 30 fixed
updates per second. One persistent campaign state receives 2,592,000 updates:
1,296,000 in the world, 648,000 in physical encounters, and 648,000 in the
Matrix. The replay divides the day into 96 fifteen-minute segments and performs
a world-to-encounter-to-world and world-to-Matrix-to-world cycle during every
campaign hour.

The replay begins by holding each of the 13 game modes for 120 updates. It
checks the full state invariant after every boundary update and performs one
canonical save round trip in every mode. During the continuous campaign it
checks the invariant once per simulated second, for 86,400 samples. The
campaign crosses all four time-of-day phases and completes 24 physical and 24
Matrix sessions with 96 explicit mode transitions.

Every fifteen-minute segment ends with a canonical codec round trip. Every
campaign hour also commits and reloads the same state through the durable save
path. The resulting 96 codec round trips and 24 disk save/reloads must preserve
the exact state. The private directory is mode `0700`, and
`mixed-mode-soak.save` is mode `0600`.

`make test-mixed-mode-soak` runs two clean native replays and requires identical
console output, final save bytes, CRC `23b00e59`, and save SHA-256
`11a0f8c19453b6632864f5549366f5890b8f76b2e66322966b41beb5c1e8ad43`.
`make test-package` repeats the replay from the finished archive. The machine
contract is `packaging/mixed-mode-soak-policy.json`.
