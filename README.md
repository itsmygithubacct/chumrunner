# Chumrunner

Chumrunner is a playable, deterministic crew-driven cyberpunk RPG campaign for
Kitty-compatible terminals. Three operatives take contracts across connected
district and interior maps, fight positional encounters, coordinate physical
and matrix actions, make persistent loyalty choices, and extract with durable
consequences.

## Campaign and content

The included campaign follows six complete contracts across Null Market,
Azure Transit, Kestrel Lab, flooded Relay Six in Brine Ward, the Sump Gardens
cooperative, and Cinder Steps. Each has an authored contact conversation,
mission site, battlefield, matrix objective, reward, advancement, and
extraction state. The Act I break reveals LOW TIDE and connects directly to
Voss's safehouse call before three playable Act II jobs. In Sump Gardens,
protecting the threatened vote unlocks its illustrated outcome; evacuating the
meeting records Kestrel's receiver without showing a contradictory victory
scene. Cinder Steps makes the crew choose how Finch's witness package survives
the curfew, then closes Act II with Voss offering to make the pursuit stop.
Supportive choices build crew loyalty; pragmatic choices pay immediately and
alter contract payouts. Failure and withdrawal also leave campaign flags
instead of silently resetting the run.

`content/campaign.json` is the only authoritative source for maps, collision
tiles, battlefields, the matrix graph, contracts, conversations, items,
equipment, enemy archetypes, matrix-success text, and mission-to-cinematic
trigger policy. The strict game-local compiler validates IDs, dimensions, tile
alphabets, references, ranges, runtime spawn cells, campaign routes, cinematic
policy, and matrix reachability before generating
`build/content_generated.h`. Generated output is never checked in.

`kilix-content` remains the separate immutable application catalog and
installer layer. Its local catalog fragment is validated during tests, but it
does not own game data or runtime logic.

## Crew and tactical systems

- Rook, Cipher, and Patch persist HP, Edge, XP, loyalty, status, weapons,
  armor, cyberware, and battlefield positions.
- Exploration spans six connected areas with authored collision, contacts,
  terminals, mission triggers, locked doors, infiltration cover, and explicit
  extraction routes.
- Encounters use a 10x7 grid, three AP, movement collision, range, line of
  sight, environmental cover, targeting, switching, items, overwatch,
  suppression, marking, jamming, burning, and hostile pathfinding.
- Street Enforcers assault, Watch Drones preserve range, Kestrel Guards seek
  cover, and ICE Hounds prioritize Cipher. Armor, cover, status, and loadouts
  all participate in damage resolution. Each archetype uses its authored atlas
  row, including attack and jammed poses.
- A won encounter stabilizes downed operatives at one HP. Withdrawal or a crew
  wipe records its consequence and reopens the contract fight for another run.
- Null Market's safehouse offers paid recovery: action on `P` spends 20 credits
  to restore substantial HP, one Edge, and clear field status when needed.
- Razor Burst marks and pierces armor, Ghost Hack jams a target while
  suppressing a hostile phase, and Drone Swarm attacks the formation while
  screening the crew.
- Matrix runs use a spatial node graph, AP, ICE integrity, persistent trace,
  Spoof, Sleaze, and Spike. Securing a network objective changes the physical
  mission state and unlocks extraction.
- Medpatches, frag charges, AP ammunition, and Edge stims are persistent
  inventory. Weapons, armor, and cyberware are validated typed loadouts.

## Controls

In the world, use WASD or arrows to move, Enter/Space to talk or use a nearby
terminal, rest while standing on Null Market's `P` safehouse tile, `M` to jack
in, `B` to begin an optional encounter, and `Z`/`X`/`C` to cycle the active
operative's weapon/armor/cyberware. `J` opens the cinematic journal. Dialogue
uses `Y` for a supportive choice and `N` for a pragmatic choice.

During encounters, WASD/arrows move the active operative for one AP. `1`
enters Fire targeting and raises the visible sight. The preview shows hit
chance, final damage range, armor, cover, range, and line of sight. `6` cycles
targets, Enter/Space or `Z` confirms the displayed shot, and Escape cancels
targeting before it withdraws from combat.
Confirmed crew attacks show a short muzzle trace and direction-aware recoil;
hostile attacks expose their source, target, projectile path, hit response,
and damage message.
`2` uses the role action, `3` takes cover, `4` switches operative, `5`
sets overwatch, `7` uses a context-appropriate item, and
`M` opens a combat-linked matrix run. In the matrix, use WASD/arrows to route,
`1` for Spoof, `2` for Sleaze, and `3` for Spike. Escape backs out of dialogue
or matrix mode and withdraws from combat. F5 saves, F9 loads, and Q quits.

During an illustrated cinematic, Enter or Space advances the current caption
page, holding `S` skips after a short confirmation delay, `M` toggles reduced
motion, and Escape skips immediately. In the journal, use the arrows to select
a previously seen scene, Enter or Space to replay it, `M` to toggle reduced
motion, and Escape or `J` to return.
Text-led interludes advance with Enter or Space. The Act I break connects to
its illustrated call automatically; the Act II break returns the crew to the
world after Voss's offer.

## Build, test, and package

```sh
git submodule update --init --recursive
make
make test
./chumrunner
```

Version-5 saves are fixed-width, validated 512-byte payloads and preserve
active cinematic progress, text-interlude progress, seen scenes, journal
selection, reduced-motion preference, and an active tactical shot preview.
The loader explicitly migrates the prior 512-byte version-4 cinematic format,
version-3 campaign format, 160-byte version-2 crew format, and original
40-byte version-1 prototype through the shared bounded migration dispatcher;
direct golden fixtures cover all four.

`make test` runs genre contracts, enforced deterministic simulation and
world/dialogue/matrix/tactical/crew-recoil/hostile-attack/Brine Ward/Sump
Gardens/Cinder Steps/two interlude render goldens, an actually traversed
six-contract/50,000-tick campaign test, migration fixtures, generated-content
freshness, deterministic cinematic and journal captures, cinematic
trigger/replay/fallback coverage, catalog/audio validation, crash-safe
save/load, and shared-link audits.
`make release-gate` adds all shared-library suites, strict Clang warnings,
ASan/UBSan, sound-provider auditing, a clean rebuild, and a deterministic
self-contained archive in `dist/` with its SHA-256 file.

`packaging/full-parity-profile.json` is the machine-readable status ledger for
all 73 required P0/P1 requirements. `make profile` validates its locked ID and
priority set, evidence paths, and honest DONE/PARTIAL/MISSING totals, then
prints a PASS/FAIL/evidence line for every requirement.
`make profile-complete` is the final completion gate; it deliberately remains
red while any required item is partial or missing.

`packaging/compatibility-policy.json` freezes 51 ordered campaign/cinematic
IDs and save versions 1-5, including their wire sizes, production-state
boundaries, migration readers, and four prior-version golden fixtures.
`make compatibility` rejects accidental ID renames/removals, payload drift,
missing migration dispatch, and missing or malformed fixtures. Intentional
compatibility changes require updating both the policy and its locked identity.

The runtime uses game-kit's semantic audio buses for ten cues selected from the
complete 64-file cyberpunk/noir bank. `make audio` remains the explicit authoring operation;
the checked-in manifest and source ledger retain deterministic and CC0 Foley
provenance.

## Graphics pack

`assets/graphics/` contains seven clean-room pixel-art sheets: crew, enemies,
environment tiles, inventory/effects, dialogue portraits, interface components,
and four encounter backdrops. Generated masters remain under `source/`;
chroma-cleaned, grid-exact runtime sheets live under `atlases/`. Each backdrop
is also exported as a 320x180 PNG and load-ready P6 PPM. Fifteen illustrated
1280x720 story plates and their stable scene index live under `cinematics/`.

The runtime resolves the versioned graphics manifest with `kilix-assets`, then
loads and caches the four PNG backdrops, crew and enemy character atlases, and
the story plates. Brine Ward, Sump Gardens, and Cinder Steps reuse their
authored story plates beneath the gameplay overlay, while both act breaks use
the safehouse plate. The native
cinematic player adds authored caption pages, subtle camera motion, reduced
motion, delayed skip, save/resume, replay from the journal, and a readable
missing-illustration fallback. World movement keeps Rook
foot-anchored and registers walk-pose legs beneath a stable torso; the single
back pose alternates only its lower-body region so his sword and coat no longer
jump from side to side. The deterministic geometric renderer remains a
readable gameplay overlay and missing-asset fallback.
`CHUMRUNNER_ASSET_ROOT` can point at an alternate package root.

`make test-graphics` verifies dimensions, alpha contracts, grid labels,
provenance, safe paths, and every SHA-256 in the graphics manifest. The cinema
builder separately validates every indexed story plate, trigger link, declared
dimension, and checksum. Release archives include the manifest, cleaned
atlases, runtime bitmaps, and cinematic plates, but omit the larger authoring
masters.

## Shared stack

- `kilix-top-down-engine`: viewport fitting, transformed primitives, camera
  shake, visible-cell culling, and framebuffer presentation.
- `kilix-world`: shared grid passability, deterministic tactical sight lines,
  and top-down cell geometry.
- `kilix-game-kit`: fixed-step timing plus pinned terminal/input, soft-raster,
  PCM mixer/bank, and crash-safe state libraries.
- `kilix-assets`: safe asset-root resolution, manifest validation, shared PNG
  caching, and atlas descriptors.
- `kilix-ui`: shared panels, dialogue composition, meters, lists, and prompts.
- `kilix-story`: transactional flags and counters for dialogue consequences.
- `kilix-content`: distribution metadata and immutable install validation.
- `kilix-game-tools`: shared catalog, audio, and graphics release validation.
- `python_sound_generator`: external, pinned sound-authoring provider.
