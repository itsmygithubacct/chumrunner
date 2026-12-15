# Changelog

All notable changes to Chumrunner are recorded here. Versions follow the
release archives built by `make dist`.

## Unreleased

### Changed

- Escape now pauses in the Matrix and during encounters as well as in the
  field. Backspace cancels targeting, requests retreat or disconnects.
  The controller keeps its previous back action.
- Ctrl+C leaves the game running. Use Quit Game or Ctrl+Q to exit.
- Widened the physical playfield to 258 pixels by trimming the party rail
  margins. The world now occupies 75.25% of the complete frame. The message
  bar retains both its space and the control legend.
- Improved the contrast of secondary text in crew panels, shops, dialogue
  and other menus. The palette for walls and borders stays unchanged.
- Made the camera test reach its target cell on foot and reject a blocked
  approach. Native capture and traversal reviews still need a player.
- Repainted all eight district material sets, city landmarks and mission
  fixtures. Each friendly and hostile identity has four-direction poses for
  movement, attacks, support, reactions, reloading and incapacitation.
- Added illustrated Matrix monuments, ICE states, inventory icons, combat
  cues, terminal panels and a brass title wordmark.

### Fixed

- Normal exits no longer send redundant frame resets to Kitty. An
  interrupted frame still triggers terminal recovery.
- Left clicks select conversation responses and confirm menu choices.
  Right clicks go back. Clicking outside the response rows keeps the
  conversation open.
- Saves work when `~/.local/share` is a symlink.
- Starting in a terminal that is still opening its tab no longer fails:
  the graphics probe waits three seconds and runs once more when the
  reply comes late, so `kilix games play` reaches the title screen.

### Added

- **Title screen.** The game opens on original rooftop key art with a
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
- `make test-shell`: 857 headless checks of settings, records, difficulty,
  menus, pointer input, the attract reel, wall collision, shell string
  localization, and conversation-row clicks, plus renders of every shell
  screen at three window sizes and of the title, pause, settings, and
  confirmation screens in `qps-ploc`. `make test` runs it first.
- README screenshots, quick start, and front-end documentation;
  `assets/PROVENANCE.md`; a CI job that builds with `-Werror` and runs
  `make test` on a recursive checkout.
- `CHUMRUNNER_SKIP_TITLE=1` starts straight into the campaign.

### Changed

- Windows shorter than 480 pixels now fit the whole frame with a fractional
  scale instead of scrolling its top out of view.
- On the onboarding drill page, Enter runs the route your runner is
  strongest at, and the hint now says so: `1/2/3 RUN ROUTE  ENTER BEST  ESC
  BACK`.
- The front-end shell's strings (title, attract captions, pause, settings,
  controls, Dossier, credits, confirmations, and toasts) are in the locale
  catalog, so `--locale qps-ploc` covers them like the rest of the game.
- A click on a conversation response is mapped by the same helper the tests
  check against the drawn rows at 640x480, 700x440, 960x540, and 1280x800.
- Release archives include the title art.

### Fixed

- Pressing up against a wall could slide the player's anchor cell into the
  wall, after which every save attempt was refused. Movement now stops at
  the wall edge in every direction.
- Between 1.5x and 2x window scale, cinematic captions lost their last one or
  two characters: the game SDK drew text at 2x there. The SDK now rounds a
  fractional scale down, so a 36-character caption fits its box at 700x440.

## 0.66.0

The production campaign: twelve contracts across eight districts and thirty
connected areas, positional firefights, the Matrix, ten recruitable runners,
loyalty and roster consequences, eighteen illustrated story plates, four
endings, adaptive audio, controller support, accessibility options,
version-17 saves with migrations from every earlier format, and the full
deterministic release gate. See the README for the complete feature
description.
