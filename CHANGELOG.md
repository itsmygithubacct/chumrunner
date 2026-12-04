# Changelog

All notable changes to Chumrunner are recorded here. Versions follow the
release archives built by `make dist`.

## Unreleased

### Changed

- Repainted all eight district material sets, city landmarks and mission
  fixtures. Each friendly and hostile identity has four-direction poses for
  movement, attacks, support, reactions, reloading and incapacitation.
- Added illustrated Matrix monuments, ICE states, inventory icons, combat
  cues, terminal panels and a brass title wordmark.

### Fixed

- Starting in a terminal that is still opening its tab no longer fails:
  the graphics probe waits three seconds and runs once more when the
  reply comes late, so `kilix games play` reaches the title screen.

### Added

- **Title screen.** The game opens on original rooftop key art with an
  brass wordmark, rain, and a menu: Continue, New Campaign, Settings,
  Controls, Dossier, Credits, and Quit. Continue shows where the last run
  stopped; New Campaign asks before replacing a save.
- **Attract reel.** After 25 idle seconds the title plays five scripted
  scenes built from real campaign states: a walk, a firefight, a Matrix run,
  a conversation, and a story plate. Any input returns to the menu.
- **Pause menu.** In the field, Esc opens Resume, Save Campaign, Load Last
  Save, Settings, Controls, Dossier, Quit to Title, and Quit Game instead of
  quitting outright.
- **Settings screen**, saved to `settings.state` in the data directory:
  difficulty, five volume buses and mute, text and battle speed, tactical
  assist, hold or toggle actions, reduced motion and flashes, frame
  transport, maximum frame scale, mouse input, and the title demo.
- **Difficulty.** Story (softer hits, harder shots, slower trace), Standard
  (the original balance, unchanged), and Hardboiled (harder hits, faster
  trace).
- **Controls reference** with five pages (explore, tactical, Matrix, story,
  mouse and pad), opened from menus or with F1 or `?` on the page for the
  current mode.
- **Dossier.** Lifetime records kept in `dossier.state`: campaigns, contracts,
  deepest job, fights won, Matrix runs, peak credits, fastest finale, time
  played, Hardboiled clears, and which of the four endings you have found,
  each with its own emblem.
- **Mouse support.** Hover, click, and wheel in every menu. In play, the
  wheel scrolls lists, a left click confirms or picks a dialogue response,
  and a right click backs out.
- Short wipes between game modes (disabled by reduced motion) and toasts
  for saves, loads, and settings.
- `make test-shell`: 598 headless checks of settings, records, difficulty,
  menus, pointer input, the attract reel, and wall collision, plus renders of
  every shell screen at three window sizes. `make test` runs it first.
- README screenshots, quick start, and front-end documentation;
  `assets/PROVENANCE.md`; a CI job that builds with `-Werror` and runs
  `make test` on a recursive checkout.
- `CHUMRUNNER_SKIP_TITLE=1` starts straight into the campaign.

### Changed

- Windows shorter than 480 pixels now fit the whole frame with a fractional
  scale instead of scrolling its top out of view.
- On the onboarding drill page, Enter runs the route your runner is
  strongest at.
- Release archives include the title art.

### Fixed

- Pressing up against a wall could slide the player's anchor cell into the
  wall, after which every save attempt was refused. Movement now stops at
  the wall edge in every direction.

## 0.66.0

The production campaign: twelve contracts across eight districts and thirty
connected areas, positional firefights, the Matrix, ten recruitable runners,
loyalty and roster consequences, eighteen illustrated story plates, four
endings, adaptive audio, controller support, accessibility options,
version-17 saves with migrations from every earlier format, and the full
deterministic release gate. See the README for the complete feature
description.
