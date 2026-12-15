# Chumrunner

Chumrunner is a playable, deterministic crew-driven cyberpunk RPG campaign for
Kitty-compatible terminals. Three operatives take contracts across connected
district and interior maps, fight positional encounters, coordinate physical
and matrix actions, make persistent loyalty choices, and extract with durable
consequences.

![Title screen: the crew on a rain-soaked rooftop above Tidelock](docs/screenshots/title.png)

All eight districts have painted material sets. The crew and twelve hostile roles share the same foot-anchored animation scale in exploration and combat.

| | |
|---|---|
| ![Brine Ward at Relay Six, with the crew rail on the right](docs/screenshots/field.png) | ![A positional firefight: recoil, cover, and the action forecast](docs/screenshots/combat.png) |
| ![Jacked in: the forward-perspective Matrix linkspace](docs/screenshots/matrix.png) | ![A portrait-led conversation with authored response routes](docs/screenshots/dialogue.png) |
| ![The pause menu over a live campaign](docs/screenshots/pause.png) | ![The lifetime dossier and the four endings](docs/screenshots/dossier.png) |

## Quick start

Requirements: Linux x86-64, a C11 compiler (GCC or Clang), `make`, zlib
development headers, and Python 3.10 or newer. The test suite also needs
NumPy for audio checks. The release gate uses Python 3.12 with
`numpy==2.2.4` and `scipy==1.15.3`. Use the generator revision in
[the audio policy](packaging/audio-provenance-policy.json) for `SOUND_GENERATOR_DIR`.
Play in a
terminal that speaks the Kitty graphics and keyboard protocols, such as
Kitty or the Kilix terminal; the game draws pixel frames, not characters.

```sh
git clone --recursive https://github.com/itsmygithubacct/chumrunner.git
cd chumrunner
make
./chumrunner
```

If you cloned without `--recursive`, run
`git submodule update --init --recursive` first. Inside [Kilix](https://github.com/itsmygithubacct/kilix), the game is
also available as `kilix games play chumrunner`.

## Front end

The game opens on a title screen. **Continue** resumes the saved campaign,
**New Campaign** starts over (after a confirmation if a save exists), and
**Settings**, **Controls**, **Dossier**, and **Credits** are one keypress
away. Leave the title alone for about 25 seconds and it plays an attract
reel: real campaign states, a walk, a firefight, a Matrix run, a
conversation, and a story plate, driven by a fixed script. Any key returns
to the menu. Set `CHUMRUNNER_SKIP_TITLE=1` to go straight into the campaign.

In the field, during encounters and in the Matrix, **Esc opens the pause
menu**. Resume, save or reload the game, change settings, view the controls
or dossier, return to the title or quit. F1 or `?` opens the controls page for whatever
you are doing. Mode changes play a short wipe, and saves, loads, and settings
changes show a brief toast. Reduced motion disables the wipe and the title
camera drift.

**Settings** (saved to `settings.state` in the data directory):

- Difficulty: *Story* (incoming damage x0.6, +2 outgoing, half Matrix trace),
  *Standard* (the original balance, unchanged), or *Hardboiled* (+1/3
  incoming damage, +50% trace). Hardboiled clears are counted in the dossier.
- Master, music, effects, interface, and ambience volume, plus mute.
- Text speed, battle speed, tactical assist (forecast or quick fire), hold or
  toggle for held actions, reduced motion, and reduced full-frame flashes.
- Frame transport (auto, shared memory, inline), the largest integer frame
  scale, mouse input, and the title demo reel.

Settings start from `audio.cfg` and `accessibility.cfg`, so an explicit
`--audio FILE` or `--accessibility FILE` still wins for that session.

The **Dossier** (`dossier.state`) keeps lifetime records across campaigns:
campaigns started and finished, contracts closed, the deepest job reached,
fights won, Matrix runs, peak credits, the fastest finale, time on the
streets, Hardboiled clears, and which of the four endings you have found.

### Mouse

Every menu takes the mouse: hover to focus, click to choose, and use the
wheel to move through lists. In settings, click the right part of a slider
to raise it and the left part to lower it. During play, the wheel scrolls
list screens, a left click confirms, a right click backs out, and dialogue
responses can be clicked directly.

### Quick controls

| Action | Keyboard | Controller |
|---|---|---|
| Move / select | WASD or arrows | Left stick or D-pad |
| Confirm, talk, use | Enter or Space | South button |
| Pause or go back | Esc | East button in the field or in a panel |
| Cancel aim, retreat or disconnect | Backspace | East button |
| Controls help | F1 or `?` | - |
| Pocket terminal / inventory / sheet | `T` / `I` / `K` | Command strip |
| Jack in | `M` | Command strip |
| Dialogue route | `1`-`4` or W/S + Enter | D-pad + south |

The complete reference follows in [Controls](#controls) and in-game on the
Controls screen.

## Campaign and content

The included campaign follows twelve complete contracts across eight connected
districts: Null Market,
Azure Transit, Kestrel Lab, flooded Relay Six in Brine Ward, the Sump Gardens
cooperative, Cinder Steps, the Pale Quarter, and Glassbank. Each has an authored contact
conversation, mission site, battlefield, matrix objective, reward,
advancement, and extraction state. The Act I break reveals LOW TIDE and
connects directly to Voss's safehouse call before three playable Act II jobs.
The connected city graph preserves those eight exterior IDs and adds distinct
public interiors, restricted interiors, and mission instances. Mara's back
room is always enterable, Kestrel quarantine requires earned campaign
clearance, and the Mercy Protocol ward exists only while that story mission is
active. Interior movement shares district security and costs no campaign hour;
cross-district links retain map-discovery gates and one-hour travel.
Twenty reusable public interiors now give every district at least two local
destinations. Their authored hosts cover all seven contact roles; their
counters cover every vendor and preparation service, including clinics,
transport, hiring, deck work, program loadouts, spell training, augmentation,
and stash access. Each interior is entered and left through the same
data-defined action graph used by the campaign sites.
The 12 site kits bind every milestone mission to its own security tier and
tactical layout. Every kit supports quiet, loud, technical, magical, and
Matrix approaches; each battlefield carries a door, hazard, terminal, and
protected objective instead of falling back to a generic encounter space.
The roster contains 10 recruitable runners across physical, social,
technical, and magical specialties. Rook remains the player lead, and nine
companions can be hired, dismissed, and rehired while the field crew remains
capped at three active runners. Reserve runners keep their condition,
advancement, loadout, inventory, deck, spell, and recovery state.
In Sump Gardens,
protecting the threatened vote unlocks its illustrated outcome; evacuating the
meeting records Kestrel's receiver without showing a contradictory victory
scene. Cinder Steps makes the crew choose how Finch's witness package survives
the curfew, then closes Act II with Voss offering to make the pursuit stop. The
first Act III job carries both Finch's archive and Rook's sealed record into
the Pale Quarter, where Field Order 71 can be published, used to leverage its
commander, or broken in a direct confrontation. Choices can test a visible
skill score, require or exchange key items, pay immediately, depend on an
earlier decision, change faction/contact standing and loyalty, and start the
shared contract lifecycle. The next job returns to Azure Transit, where
Cipher can publish every erased passenger identity, restore selected records
through the Conductors, or extract everyone under protected names. Authored
dialogues carry their own area IDs, so later contracts can revisit established
districts without relying on campaign-index coordinates. Failure and
withdrawal also leave campaign flags
instead of silently resetting the run.
Patch then returns to Brine Ward to reclaim a maintenance swarm whose repair
visits secretly map household relationships. Destroying it risks the pumps,
rewriting it preserves a hidden-channel risk, and an allied manual rebuild
costs immediate resources. Every route exposes Glassbank and the three
outer-vault locks that begin the next act. In Glassbank, Choir Nine can spend
allied favors to align those physical, mesh, and Wake locks, the crew can take
every danger directly, or Field Order 71 can buy sanctioned Kestrel access at
the cost of new leverage. The mission opens Crown Array and preserves which
side paid for the breach. Inside the Array, Cipher must publish the complete
TIDEGLASS relationship graph, destroy it while keeping signed orders, or fund
three independent redaction passes. The selected evidence/privacy tradeoff,
LOW TIDE's one-hour deadline, and the crew's technical support persist for the
finale. The last run returns to Glassbank to settle the live TIDEGLASS core:
destroy it, rebuild an opt-in civic service, transfer its public keys, or take
Kestrel's immunity deal. Those choices and the crew's accumulated loyalty
select one of four illustrated epilogues after extraction: Breakwater, Glass
Harbor, No One Is Bait, or The Price of Friends.

Known brokers also source deterministic bodyguard, bounty, courier,
enforcement, Matrix, acquisition, and extraction work. Every offer has a
negotiation state, indexed employer and opposition, risk-priced reward,
deadline, physical or network objectives, alternate settlement consequences,
and an explicit recovery route after failure or expiry. Authored and repeatable
work use the same objective and settlement records. Every repeatable family
also has a district opportunity that is optional for success, improves a
successful settlement, and can unlock a paid safehouse handoff for eligible
extraction work. Standard district-link, marked-exit, and transit routes remain
available, and the completed-work view preserves the chosen outcome.

Restricted facilities share one persistent security model across the world,
dialogue, Matrix, and tactical layers. A crew can cross a checkpoint
unnoticed, negotiate clearance, bypass it with Security, reshape it with
magic, disable sensors from the Matrix, fight through an alarmed site, or
escape after a failed attempt. Detection, noise, staged alerts, locked doors,
terminals, hazards, reinforcements, pursuit pressure, captured hostiles, and
objective possession remain coherent when play changes modes or the run is
saved.

`content/campaign.json` is the only authoritative source for 30 maps,
collision tiles, area actions, battlefields, Matrix systems, cyberdecks,
programs, ICE, files and objectives, contracts, seven run families, 21
repeatable run templates, five factions, 31 contacts across seven operational roles,
10 recruitable runners across four operational routes,
clues, key items,
conversations, items, ammunition, 51 equipment records, five vendor catalogs, three
starter archetypes, enemy archetypes, 18 spells across six functional roles,
36 hostile records across 12 tactical roles, 16 weapons across six roles,
16 armor pieces with protection/carry/stealth tradeoffs, 18 installable cyberware
records across six effects,
matrix-success text, and
mission-to-cinematic trigger policy. The strict
game-local compiler validates exact record fields, IDs, dimensions, tile
alphabets, references,
prices, vendor policy, reputation thresholds, objective signatures, contact
coverage, ranges, cyberware metadata, spell targeting and sustaining, runtime
spawn cells, campaign routes, cinematic policy, program compatibility, and
Matrix topology before generating
`build/content_generated.h`. Generated output is never checked in.
`make content-schema` executes a locked negative corpus for all 38 campaign
and cinematic record shapes and all 52 cross-reference families, including
mission and interlude links to the independently authored cinematic index.

`kilix-content` remains the separate immutable application catalog and
installer layer. Its local catalog fragment is validated during tests, but it
does not own game data or runtime logic.

## Crew and tactical systems

- A new campaign offers three original starting builds: the combat-focused
  Iron Jackal, Matrix-focused Ghost Wire, and magic-focused Ember Seer. Each
  uses distinct attributes, skills, loadout, derived statistics, role action,
  and route through a common onboarding drill. All three also complete Mercy
  Protocol as the same accepted story run: Iron Jackal drives the tactical
  solution, Ghost Wire operates the Matrix solution, and Ember Seer prepares
  the magical solution.
- Rook, Cipher, and Patch persist six attributes, six skills, physical and
  Stun condition, Edge, advancement, loyalty, availability, fee, recovery
  state, personal equipment ownership, and battlefield positions.
- Loyalty is bounded from 0 to 10 and shown as STRAINED, PROFESSIONAL, or
  TRUSTED. Paid rehiring, withdrawal with a downed teammate, allied blast
  damage, repeatable-run settlement, authored dialogue, and dismissal all use
  one event policy. Trust changes runner-contract quotes, while the TRUSTED
  threshold remains part of the most stable ending route.
- Every positive authored or repeatable settlement pays recurring runner
  shares to active companions. The visible quote is one tenth of the
  loyalty-adjusted contract fee, with a five-credit minimum; Rook never charges
  the player. Routine payment preserves loyalty. If the settlement and current
  balance cannot cover a share, remaining credits are spent and that
  companion's contract lapses to AVAILABLE with one loyalty lost, leaving Rook
  able to take zero-credit recovery work.
- The three-page character sheet shows every current derived score with its
  formula and gameplay use. Attribute and skill rows preview rank, exact cost,
  affordability, and every resulting derived-value change before purchase.
  Its full-frame runner record keeps a portrait and page rail beside the
  selected build rows, with a separate lower readout for consequences and a
  fixed control footer.
  Advancement uses hard caps and linked-attribute prerequisites.
  Matrix and Magic ranks are the program and spell expertise paths;
  individual spell training, program licenses, and full-price higher-tier
  cyberdeck upgrades remain credit-priced safehouse services. Advancement
  purchases are final.
- Exploration spans eight exterior districts and 22 linked interiors with
  authored collision, contacts, terminals, mission triggers, locked doors,
  infiltration cover, and explicit extraction routes.
- Encounters use a 10x7 grid on a deterministic 30 Hz live clock. Every
  24 updates, companions and hostiles take their shared phase even when the
  player waits; three AP remains the immediate initiative budget, and `T`
  provides an explicit tactical command pause over the same rules. Movement
  collision, range, line of sight, environmental cover, targeting, switching,
  items, overwatch,
  suppression, marking, jamming, burning, doors, hazards, terminals, objective
  zones, retreat, and hostile pathfinding. Firearms expose accuracy, power,
  armor interaction, optimal and maximum range, AP cost, and noise as separate
  forecast factors.
- Spell and cyberware feedback reports force, resistance, and drain with
  color-independent markers and outcome words. Augmented role actions identify
  the active implant and its power; Matrix actions show both armed and blocked
  cooldown state. Physical impact, reload, support, and defeated states use
  authored actor poses plus `!`, `=`, and `+` actor-local markers. Reduced-motion
  and reduced-flash modes remove optional animation and shake while retaining
  the poses, numbers, labels, message log, and semantic audio route. Run
  `make test-special-feedback` to replay the locked presentation contract
  documented in `docs/special-feedback.md`.
- Exploration and live physical encounters share final-resolution 28x32 actor
  cells at one consistent scale. All ten recruitable runners, Mara Velle, and
  all twelve hostile behavior roles have distinct rows with down, left, right,
  and up art across idle, two-step walk, aim, action, support, hit, reload, and
  down states. Gameplay movement and targets select direction; authoritative
  combat state selects the pose, while reduced motion keeps semantic poses and
  removes only optional gait alternation. The complete contract is in
  `docs/physical-actors.md` and
  `packaging/physical-actor-policy.json`. Run
  `make test-physical-actors` or
  `./chumrunner --physical-actors-test build/physical-actors` to replay all
  thirteen locked direction, identity, role, and principal-contact captures.
- Every physical-world area has an authored 64x64 signature in a reproducible
  native landmark atlas. The seven exterior routes after Null Market add two
  larger landmarks apiece, all eight districts show a local resident at work,
  and interiors select from four story-prop clusters. These cells use their
  authored world coordinates in exploration and live encounters. Every cell
  joins props and actors in one stable ground-contact-Y depth pass, while
  optional resident activity freezes under reduced motion. The complete
  contract is in `docs/district-landmarks.md` and
  `packaging/district-landmark-policy.json`. Run
  `make test-district-landmarks` or
  `./chumrunner --district-landmarks-test build/district-landmarks` to replay
  all 57 area, route, resident, story, and reduced-motion captures.
- Every authored story run adds its own objective, security, and extraction
  fixtures to the active target district. The thirty-six original 64x64 cells
  cover all twelve site kits, retain the same coordinates under live combat,
  share the stable ground-contact-Y pass with actors, and mark a ready
  extraction with a fixed shape. The complete contract is in
  `docs/mission-site-landmarks.md` and
  `packaging/mission-site-landmark-policy.json`. Run
  `make test-mission-sites` or
  `./chumrunner --mission-sites-test build/mission-sites` to replay all
  thirty-six target-area world views, twelve same-world encounter views, and
  four additional Mercy Protocol ward-instance views.
- The Matrix interface defaults to a forward-perspective stage with an
  embodied persona, directional link portals, node-specific architecture,
  role-coded program implements, five visibly distinct ICE forms, blocking
  barriers, and trace scans. Every ICE family has distinct idle, entrance,
  attack, block, damage, and defeated art; the persona has idle, action,
  portal-travel, hit, and shield states. Eight node monuments and those
  state-specific silhouettes occupy a reproducible 56-cell final-resolution
  atlas with a sixteen-color ceiling. The shape-coded 7x5
  topology is an optional, zero-AP map overlay opened with `M` or the
  controller command strip.
  Explicit link and exit coordinates accompany a complete active program rail
  with per-program cooldowns. Turn rows expose persona, shield, deck
  condition, trace, memory, storage, objective requirements, ICE integrity
  and blocking, plus the exact `MOVE 1AP`, run, and load costs. Keyboard and
  controller workflows are locked at the 640x400 small-window size. Normal
  and reduced-motion portal travel plus all six ICE phases have dedicated
  960x540 render fixtures; run
  `make test-matrix-ui` for the source and packaged replay documented in
  `docs/matrix-ui.md`.
- Street Enforcers assault, Watch Drones preserve range, Kestrel Guards seek
  cover, ICE Hounds prioritize Cipher, Signal Sentries detect intruders, and
  Field Medics support wounded allies. The full hostile catalog has 36 records
  across 12 tactical roles and six setting kinds. Each role has pressure,
  guard, and opportunist variants, while breachers, suppressors, controllers,
  saboteurs, adepts, and Matrix-linked threats add distinct battlefield
  effects. Authored perception, morale, preferred range, target priorities,
  retreat, and surrender rules produce distinct behavior. Armor, cover,
  status, and loadouts all participate in damage resolution.
- Companion postures are persistent per runner: hold establishes overwatch,
  follow regroups around the active operative, and aggressive closes distance
  and fires. Authored crew and seeded recruits share data-defined Vanguard,
  Operator, and Support profiles with explicit risk tolerance, preferred
  range, and health-, pressure-, or isolation-based withdrawal rules.
  Adjacent melee, restraint, firearms, and area charges create separate
  positioning, ammunition, noise, and capture choices.
- A won encounter stabilizes downed operatives into an explicit RECOVERING
  state. Withdrawal charges pursuit costs and moves an incapacitated runner to
  CAPTURED, preserving the alarm, secured objectives, and a contract-desk
  recovery lead. New-game onboarding can instead enable permanent roster loss:
  a downed companion becomes LOST and their inventory is inaccessible, while
  Rook always remains capturable and recoverable so the campaign has a defined
  continuation. A crew wipe still returns deployed runners wounded to the
  safehouse after 12 recovery hours, with the failed route recorded. Enemy
  damage, battlefield hazards, spell drain, channeling, facility magic, and
  Matrix dumpshock all share that time-costed total-loss recovery boundary.
- Every runner has a bounded personal inventory, equipped loadout, compatible
  reserve ammunition, and persistent magazines. The Null Market safehouse
  keeps a separate 96-slot group stash; items, ammunition splits or full
  bundles, and unequipped gear can be moved among owners. Active, dismissed and
  incapacitated runners retain their personal holdings and can prepare through
  the safehouse; captured or permanently lost holdings persist but remain
  inaccessible. Key items remain campaign-scoped, and mission-bound data
  cannot be deleted or sold.
- General, weapons, technical, magical, and restricted suppliers expose
  distinct stock and access policies. Prices include each catalog's markup and
  the buyer's visible Social discount; immediate buy/sell round trips always
  lose value. General and weapons counters stay open around the clock, while
  the three specialist suppliers keep authored hours that can cross midnight.
  The current day, local hour, phase, and supplier window remain visible.
- AP AMMO has three supplier routes with visible cost and risk differences:
  Razor Counter is immediate public retail, Signal House spends one campaign
  hour on specialist sourcing, and Undertow Cache spends two hours plus one
  faction favor. District, progression, qualification, contact, faction, and
  global-reputation gates are rechecked before purchase. A spent underground
  favor can close the cache until trust is rebuilt, while every route applies
  the same buyer-specific social discount before showing its final price.
- Null Market's paid services cover stash preparation, bunk recovery, full
  clinic treatment, captured-runner recovery, deck repair, runner dismissal
  and rehiring, cyberware installation/removal, spell training, program
  licensing, cyberdeck upgrade, and outbound transit. A recovery lead costs
  the larger of 40 credits or half the runner's fee; insufficient funds spend
  remaining credits and up to one reputation so capture cannot become a money
  soft lock. District entry kiosks provide paid forward and return routes. If
  a fare cannot be paid, the kiosk preserves all resources and every district
  retains its connected physical return route.
- Cyberware uses a visible six-point capacity. Installed augmentations apply
  data-defined reaction, technical, defensive, resilience, or sensory effects;
  clinic removal frees capacity but does not erase the integration strain that
  lowers magical potential.
- Magic rating combines Will and Magic skill, then accounts for integrated
  cyberware and sustaining. Six learnable spells cover armor-piercing offense,
  barriers, healing, detection, concealment, and manipulation with visible
  potency, resistance, Stun drain, and training price. Learned spells and the
  prepared spell remain bound to the runner who trained them.
- Iron Jackal's burst marks and pierces armor, Ghost Wire forks hostile
  telemetry, and Ember Seer's channel ignores armor while adding Stun drain.
  Cipher's Ghost Hack and Patch's Drone Swarm retain their team roles.
- Matrix runs use a spatial node graph, AP, ICE integrity, persistent trace,
  three cyberdeck tiers, bounded active memory, persistent storage, deck and
  persona condition, and twelve data-defined programs across attack, defense,
  masking, sensing, and utility roles. Five ICE families, eight objective
  families, functional control/data/core/security/I/O nodes, and authored or
  generated systems feed the same evaluator. Physical security changes Matrix
  topology, while network actions change sensors, doors, alerts, and extraction.
  Program licenses and active-memory sets are runner-owned; weapon, armor,
  spell, and Spoof/Sleaze/Spike shortcuts all pass through one ownership-aware
  quick-action boundary.
- Medpatches, frag charges, AP ammunition, and Edge stims are persistent
  consumables.

### Equipment comparisons

Inventory, supplier, and clinic selections use one nonmutating projection
before purchase, equip, installation, or removal. Weapons compare power,
maximum and optimal range, AP cost, accuracy, magazine size, and noise. Armor
compares both gear and total protection. Cyberware compares capacity, Magic,
every affected derived statistic, and persistent integration strain. Every
view also exposes ownership, price, affordability, carried load, compatibility,
and ready or blocked state. Run `make test-equipment-preview` for the locked
keyboard, controller, small-window, source, and packaged replay described in
`docs/equipment-previews.md`.

Character, inventory, supplier, service, and pocket-terminal modes share a
full 320×240 industrial workstation grammar instead of floating over the
world: a compact title strip, a mode-specific portrait or equipment/site
emblem, a left context rail, shape-and-text selected rows, a dedicated detail
readout, and a fixed keyboard/controller footer. Amber runner/store records,
teal loadout screens, green service screens, and blue terminal screens remain
distinguishable without using color as the only signal.

### Conversation presentation

Every authored conversation now owns the 320×240 full-screen frame; the world
backdrop, party rail, and routine status log do not compete with the speaker.
All twelve conversations use reviewed 80×80 cells from a native portrait
sheet covering every recruitable runner and ten recurring principals in
neutral and high-stakes states. The always-visible speaker label provides a
second identity channel. Two compact prompt lines sit above as many as four
full-width response rows. The footer explicitly switches from
`REVEAL` to `PICK`, shows the active text speed, and displays the durable
choice count as `Hn/12`. At non-instant speeds, Enter/Space, 1–4, Y/N,
controller confirm, and controller command choices all reveal unfinished text
before they can record a route. Escape or controller cancel defers the
conversation without changing its history, so the unsettled contact can be
used again. Run `make test-conversation-ui` for the keyboard/controller
workflows and locked small-window captures documented in
`docs/conversation-ui.md`.

### Native identity and object art

Two final-resolution sheets close the recurring-character and named-object
inventories. The 40 portrait cells cover ten runners and ten principals in
two emotional states, composited from twenty authored likenesses committed
under `assets/graphics/source/portraits/`; the neutral row is the authored
cell and the high-stakes row grades that cell's own palette, so both rows
are the same person. Rook, Cipher, Patch, and Mara Velle follow their
story-bible visual anchors. The palette ceiling is enforced per cell,
because twenty different people cannot share one thirty-two colour
palette; the 96 object cells cover all four items, twelve
programs, 51 equipment records, eighteen spells, five conditions, and six
system cues. Stable content indexes drive the party rail, inventory, vendor,
services, Matrix, encounter, conversation, cinematic, and interlude views.
Run `make test-identity-object-art` for atlas byte checks, palette and cell
coverage, eight locked renderer captures, paired process replay, and packaged
replay. The complete mapping and 1× review checklist are in
`docs/identity-object-art.md`.

### Scrolling extent and response latency

Every authored area is 20x16 tiles of 32 logical pixels, so the world is
640x512 against the 258x224 playfield. That spans about 2.48 viewport
widths and 2.29 viewport heights. Rows 11 through 15 are an authored south band of district material
and water that extends each place without changing the walkable playfield,
any authored coordinate, or the encounter arena. The camera clamps to the
world on both axes and lands on whole logical pixels, so integer scaling
never puts the world on a half pixel. `make test-world-scroll` walks a
deterministic five-stop camera route through the real renderer accessor and
checks measured extent, travel, clamping, and whole-pixel origins, including
a subcell diagonal stop that would expose a missing floor; the contract is in
`docs/world-scroll.md`.

Committed attack and action input begins visible and audible feedback inside
two 30 Hz updates. `make test-feedback-latency` measures both axes across
keyboard and controller at all three battle speeds from a drained, quiet
baseline, and carries a negative control in which a rejected action must
produce no feedback at all, so a zero-tick reading cannot come from an
instrument that observes nothing. `docs/feedback-latency.md` records what the
binary enforces and what the policy pins.

The bottom bar carries context only while it is fresh. In ordinary traversal
a new message holds for two seconds plus fifteen characters a second (twice
that at slow text speed) and then clears, and walking writes no routine
status line. Encounters, the Matrix and other modes keep their context. A
message longer than the bar wraps onto a second line wherever the canvas is
tall enough, instead of being cut at 36 characters.

`./chumrunner --capture-replay SCRIPT DIR` plays a scripted session through
the real input path and writes frames plus a checksummed manifest, so
gameplay footage can be regenerated from a revision.
`make test-capture-replay` runs the sample in
`packaging/capture/traversal.replay` twice and holds it to
`packaging/capture-replay-policy.json`. The script format is in
`docs/capture-replay.md`.

`make test-store-capture` renders the store media again: the six store
screenshots, and the trailer's seven gameplay clips and Matrix still.
`packaging/store-capture-0.66.0.json` locks the native frame behind each
screenshot and still and the capture digest of each clip. The check fails
when the build no longer draws them, so the store media cannot fall
behind the game unnoticed. `docs/store-capture.md` describes the manifest.

`make test-effect-inventory` lists all thirteen combat and Matrix effect
families and renders each with and without its effect, in normal and
reduced motion. It locks how many logical pixels each effect draws and
fails if any of them falls off the logical pixel grid, if an effect
vanishes in reduced motion, or if the grid primitives seam at a
fractional scale. `docs/effect-inventory.md` records the result: all
thirteen effects draw in the world on the logical grid, and each keeps a
still cue in reduced motion.

`make test-principal-continuity` lists all twenty principals and every
medium that shows each one: cinematic art and captions, interlude pages,
dialogues, the world sprite and the party rail. It fails if a sprite row,
portrait column or speaker name stops pointing at the same person.
`docs/principal-continuity.md` records the inventory for the human
model-sheet review.

`make test-collision-materials` reads the world collision rule and the
environment material rule from the source and checks every cell of the
thirty authored areas: solid cells must look solid and walkable cells
must never wear a wall or hazard. `docs/collision-materials.md` lists the
result, including the vendor frontage that walls also use.

Presentation and feel parity is tracked separately from the systemic profile.
`packaging/presentation-parity-policy.json` is the machine-readable ledger for
the fifteen `CR-PRESENT-*` and ten `CR-FEEL-*` rows, with a four-word status
vocabulary (`DONE`, `PARTIAL`, `HUMAN-GATE`, `FAIL`) so rows that exit on a
human protocol are not confused with rows that need more code. Nine section
11.3 thresholds are recomputed from source constants and content on every run
rather than restated, including the canonical frame split on both its
whole-frame and action-frame bases. Run `make presentation-parity-policy` for
the ledger and open-row report; `make presentation-parity-complete` is
expected to exit non-zero until every row is `DONE`. The ledger and what
remains outside automation are explained in `docs/presentation-parity.md`.

All authored story text and presentation strings, including the title,
pause, and settings screens, are indexed in the committed
`locales/en-US.json` catalog. Variable-bearing labels and one/other record
counts use locale-aware formatting, while the embedded font contract covers
all 95 printable ASCII glyphs. `make test-localization` compiles the
deterministic `qps-ploc` acceptance locale, replays all 13 modes at three
viewports, and rejects missing IDs, unsupported glyphs, or clipped required
controls. The translator workflow and locked captures are documented in
`docs/localization.md`; `./chumrunner --locale qps-ploc` enables an interactive
layout pass.

## Controls

In the world, use WASD or arrows to move, Enter/Space to talk or use a nearby
terminal, `T` for the pocket terminal, `I` for carried inventory or the
safehouse stash, `V` beside a contact for its supplier catalog, `P` for
safehouse services or a district entry transit kiosk, `M` to jack in, `F` to
toggle stealth near a restricted facility, `H` to negotiate checkpoint
clearance, `G` for a technical facility bypass, `L` for a prepared magical
facility route, and `B` to begin an optional encounter. `C` cycles learned
spells and `U` releases a sustained spell.
`Z`/`X` cycle the active operative's owned weapon/armor; cyberware changes
require the clinic. `K` opens the character sheet and
also makes the viewed conscious runner the active field leader; use A/D to
change runner, W/S to select a row, `X` to advance through Attributes, Skills,
and Derived, and Enter to buy an upgrade or explain a derived statistic. The
formulas, abbreviations, and preview states are documented in
`docs/character-sheet.md`. `J` opens the cinematic journal. Dialogue
uses W/S to select among two or three authored routes and Enter to confirm;
`1`/`2`/`3`/`4` choose directly. `Y` and `N` remain shortcuts for the first
two routes. Any of those choice inputs first completes unfinished dialogue
text at a non-instant text speed.

On a controller, the left stick or D-pad moves and selects, the south face
button confirms, and the east face button cancels. The shoulder buttons cycle
a mode-specific command strip; either remaining face button executes its
label, including contextual actions and Save, Load, or Quit. Prompts switch to
the last active device. Controllers can be connected or disconnected during a
session, and disconnecting releases held input. The default dead-zone, repeat
timing, keyboard map, and controller map are in `controls.cfg`; start with
`./chumrunner --controls FILE` to use a complete remapped copy. Plain Esc
remains available alongside a custom Back key. Holding Esc opens the
menu once. Release and press it again to resume. The supported layouts and physical release checklist are in
`docs/controller-device-matrix.md`.

Presentation preferences are in `accessibility.cfg`. Text can reveal at slow,
normal, fast, or instant speed; battle presentation can be deliberate,
normal, or fast; motion and camera shake can be reduced independently;
cinematic skip can use hold or toggle semantics; and firearm confirmation can
retain the explicit forecast or use the current target in one step. Start with
`./chumrunner --accessibility FILE` to load a complete alternate file. The
packaged file seeds reduced motion for a new campaign, while an existing save
retains its in-game motion preference unless an alternate file is explicitly
selected. The UI fits every mode from 640x400 through 1280x800. World
interactions use distinct silhouettes and shapes, the active runner uses a
chevron and border, condition meters carry text labels, and tactical state is
written out in text. The acceptance and physical review steps are in
`docs/accessibility-checklist.md`.

Persistent audio levels are in `audio.cfg`. Master, SFX, UI, ambience, and
music buses have independent 0-100 gains plus a non-destructive mute setting;
start with `./chumrunner --audio FILE` to load a complete alternate file.
World exploration selects one of eight district sound beds and one of four
campaign-act scores. New-game, combat, Matrix, cinematic/interlude, and finale
states each select an authored score while facility alarms play enter/clear
cues and smoothly duck and restore ambience and music. The listening and
output-device review is in `docs/audio-state-checklist.md`; the complete
technical report and 85-entry audition playlist are described in
`docs/audio-review.md`.

A deterministic local balance report can be written with
`./chumrunner --telemetry-report FILE`. The export contains only fixed-seed
aggregate run-generation, economy, combat, Matrix, build, and failure
statistics. It reads no player session or account data, records no environment
or timestamps, and performs no network access. The field and privacy contract
is documented in `docs/local-telemetry.md`.

The noninteractive `./chumrunner --campaign-routes-test` gate completes low-,
median-, and high-content campaigns before graphics initialization. The three
profiles finish all twelve story missions with 0, 7, and 21 optional contracts;
the latter two cover all seven generated-run families through real world,
physical, Matrix, extraction, and settlement paths, while the high profile
plays all 21 templates. Each profile is replayed twice, compared byte for
byte, and canonically round-tripped through v17 saves.
The exact route contract is documented in
`docs/campaign-route-replays.md`.

The persistent campaign clock begins at 08:00 and divides each day into dawn,
day, dusk, and night. Supplier schedules can close or cross midnight, dusk and
night raise transit fares, and withdrawing from an optional street encounter
at night costs four additional credits. Story and generated contract balance
is unchanged. `./chumrunner --campaign-cadence-test` checks every boundary,
supplier window, fare profile, atomic purchase rejection, and version-17 save
round trip before graphics initialization. The exact behavior and acceptance
contract are in `docs/campaign-cadence.md`.

Generated work marks its optional opportunity with an open diamond and changes
that cue to a framed tick after completion. Bodyguard, courier, acquisition,
and extraction work can then use the location for an alternate safehouse
handoff once all other required objectives are complete.
`./chumrunner --run-resolution-test` replays
quiet, loud, collateral, and alternate settlements before graphics
initialization. `make test-run-resolutions` also audits the contract in
`packaging/run-resolution-policy.json`; player-facing route details are in
`docs/run-resolutions.md`.

`./chumrunner --runner-ai-test` runs the same battlefield fixture through
authored, repeated, and seeded-generated Vanguard, Operator, and Support
profiles before graphics initialization. The replay expects three distinct
decisions, exercises every risk and retreat policy, and canonically
round-trips the version-17 posture fields. `make test-runner-ai`
audits `packaging/runner-ai-policy.json`; the decision rules are documented in
`docs/runner-ai.md`.

`./chumrunner --character-sheet-test` checks all ten derived-stat
explanations, all twelve attribute and skill previews against completed
purchases, cap and prerequisite locks, affordability, the three-page cycle,
and three canonical version-17 save round trips before graphics
initialization. `make test-character-sheet` also audits the frozen contract in
`packaging/character-sheet-policy.json`; player-facing formulas and controls
are in `docs/character-sheet.md`.

Inventory, supplier, and service screens use A/D to change runner or owner,
W/S to select a row, and `X` to change inventory section. In inventory, `T`
moves one unit, `R` moves an authored ammunition bundle, `G` drops, and Enter
uses or equips. In a supplier catalog, Enter or `B` buys and `Z` sells.
In services, `X`/`Z` changes the selected clinic augmentation, training spell,
program, or cyberdeck; Enter installs/removes, learns/prepares, licenses and
toggles a program, or buys a higher-tier deck at its full authored price.
In the pocket terminal, A/D changes among work, completed jobs, deadlines,
clues, contacts, maps, key items, and deck files; W/S selects a record and
Enter advances an offer, settles an outcome, or inspects a file. In the Files
category, `T` transfers to the next runner, `G` deletes transferable data, and
`Z` sells it. `H` makes a hard bid while an offer is being negotiated, and
`T` or Escape closes the terminal outside the Files category.
Each clue record now shows its source, related contact, destination, intended
use, and whether the crew has left the thread `OPEN` or put it to `USED`
effect. Six optional dialogue routes require that learned information and
combine it with skills, key items, funding, or an earlier choice; absent
knowledge reports `CLUE MISSING` without mutating the campaign. The complete
contract and replay are in `docs/knowledge-threads.md`; run
`make test-knowledge-threads` to audit them.

The scene-context dialogue layer can combine raw attributes, named-runner
presence or survival, completed or Matrix mission outcomes, earlier run
routes, faction reputation, optional objectives, alarms, and prior choices.
All compound requirements are reported together as met and missing facts;
authored hidden choices are omitted and contiguously renumbered until their
requirements pass. These facts reuse version-17 campaign state, so no save
field or migration was added. The exact authoring and callback contract is in
`docs/story-context-dialogue.md`; run `make test-story-context` to audit the
campaign inventory, native replay, and release wiring.

After the Act I LOW TIDE reveal and the completed VOSS CALLS handoff, each
active, conscious crew member can post one safehouse response. Null Market and
Mara's back room surface one unseen response per services open in stable runner
order; the modal consumes no money or campaign time, acknowledges before any
menu action, remains save-safe in version 17, and leaves services open. Seen
responses remain readable from that runner's contract archive. The same
story-context gate audits all ten authored reactions, both safehouses,
localization, rendering, input isolation, and pending/acknowledged save replays.

Every authored job now carries a stable, progressively revealed goal chain.
Briefing choices start the chain; arrival, combat, Matrix, package, protection,
and extraction events advance the contract facts already written to the
version-17 save, and every story chain now ends at extraction. The pocket
terminal lists only revealed goals with explicit `ACTIVE`, `DONE`, or `FAILED`
text and full wrapped instructions. The live world and encounter HUD shows the
next instruction instead of an objective bitmask. Repeatable work uses the
same ordered writer, rejecting premature extraction and normalizing legacy
out-of-order completion masks, with explicit failure for skipped opportunities
and unresolved partial runs. See `docs/story-goals.md`; run
`make test-story-goals` for the compiler, dialogue, ordering, failure, UI, and
canonical-save replay.

On a fresh save, left/right selects a starter archetype and Enter advances the
stat explanations. The common drill accepts `1` for Combat, `2` for Matrix,
or `3` for Magic; a score of 15 passes that route and begins the opening scene.

During encounters, held WASD/arrows or the controller stick move the active
operative through the same authored district at actor scale; crossing a world
cell spends one AP. `1` enters Fire targeting and raises the visible sight.
The preview shows hit
chance, final damage range, armor, cover, range, and line of sight. `6` cycles
targets, Enter/Space or `Z` confirms the displayed shot, and Backspace cancels
targeting. Away from a marked district or interior exit, Backspace explains the
physical retreat route instead of teleporting the party. `8` reloads the
current weapon for one AP from its compatible personal reserve; an empty
weapon cannot fire or arm overwatch.
Combat is live by default: the upper rail counts down a 24-update action
window, then companions follow their postures and hostiles act. Spending the
last AP advances that shared phase immediately. `T` or the controller command
strip holds the clock for tactical commands; pressing `T` again resumes it,
and spending the final AP while paused resumes automatically. Battle-speed
preferences alter presentation timing only. The exact contract is documented
in `docs/combat-cadence.md`.

World traversal is continuous on the same 30-update-per-second clock. Holding
WASD, an arrow key, or the controller stick moves every fixed update; facing
changes on the input edge, opposing directions cancel, and diagonal speed is
normalized. A 21-by-8 feet box tests proposed positions against authored
solidity and world contacts. Separated axes, half steps, and single-direction
corner nudges preserve sliding while keeping authored step, travel, prompt,
and encounter behavior. The party formation and scrolling camera use the same
subcell position. The exact contract is documented in
`docs/physical-movement.md`.
Encounters retain that world, camera, collision, and fixed-point position
instead of switching to a separate tactical board. Authored cover, hazards,
doors, terminals, objectives, exits, and props remain spatially authoritative;
scenery and actors share one stable ground-contact-Y pass, while companion and
hostile cell decisions interpolate at actor scale. Tactical forecasts anchor
to their target, and persistent controls remain outside the playfield. The
exact contract is documented in
`docs/same-world-encounters.md`.
Confirmed crew attacks show a short muzzle trace and direction-aware recoil;
hostile attacks expose their source, target, projectile path, hit response,
and damage message.
`2` uses the role action, `3` takes cover, `4` switches operative, `5`
sets overwatch, `7` uses a context-appropriate item, and
`Z` while not aiming, or `9`, swings the pistol butt even when the selected
hostile is out of reach; it uses the operative's Close Combat score and deals
damage when adjacent. `0` restrains a low-morale adjacent
hostile, `E` interacts with a nearby terminal or objective, and `P` cycles the
active runner's hold/follow/aggressive posture. `C` cycles learned spells,
`L` casts the prepared spell for two AP, and `U` releases a sustained spell.
`M` opens a combat-linked
Matrix run. In the Matrix, use WASD/arrows to route, Q/E to select a licensed
program, Enter to run it, and `L` to hot-load a stored program at its displayed
AP and trace cost. `M` toggles the zero-cost topology overlay. `1` runs Spoof,
`2` Sleaze, and `3` Spike as shortcuts.
Escape opens the pause menu in the field, in the Matrix and during combat.
Press it again to resume. In dialogue it still goes back. Backspace leaves
the Matrix or requests withdrawal from combat. F5 saves, F9 loads, and
Ctrl+Q quits. Ctrl+C leaves the game running. Use F1 or `?` for controls.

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

Version-17 saves are fixed-width, validated 4096-byte payloads and preserve
runner builds, physical/Stun condition, advancement, personal ownership,
recovery state, onboarding and character-sheet state, the selected Matrix
operator, active cinematic and interlude progress, seen scenes, journal
selection, reduced-motion preference, an active tactical shot preview,
personal consumables and ammunition, loaded magazines, group-stash contents,
deck condition, economy-menu state, campaign time, learned contacts, clues,
maps, key items, faction and contact reputation, active contract lifecycle,
settlement history, facility awareness and alarm state, noise, stealth,
sensors, clearance, doors, objectives, route outcome, reinforcements, pursuit,
enemy morale and surrender, captured hostiles, and companion postures. The
save also includes cyberdeck identity, active and licensed programs, refresh
timers, stored Matrix files, persona and shield condition, authored/generated
system parameters, mapped topology, trace stage and source consequences,
installed and historically integrated cyberware, known and prepared spells, a
sustained spell, magical barriers, the active clinic or training choice,
authored dialogue selection, and a stable two-bit choice history for later
callbacks. The loader explicitly migrates the 4096-byte payloads of versions
10 through 16, the 2048-byte versions 8 and 9, 1024-byte version 7, 768-byte
version 6, 512-byte versions 3 through 5, 160-byte version 2, and 40-byte
version 1 through the shared bounded migration dispatcher; direct golden
fixtures cover all sixteen prior versions.
`make test-save-boundaries` validates and canonically round-trips every one of
the 13 game modes, all five mission phases, nine contract states, four alarm
levels, and five Matrix trace stages. Its machine-readable policy classifies
all 157 state leaves as 115 durable fields or 42 explicitly reset
presentation/input fields, and requires complete encode/decode coverage for
all 72 nested runner, hostile, and contract fields.

`make test` runs genre contracts, enforced deterministic simulation and
world/dialogue/matrix/tactical/crew-recoil/hostile-attack/Brine Ward/Sump
Gardens/Cinder Steps/Pale Quarter/Glassbank/two interlude/new-game/onboarding/character-sheet/pistol-butt render
goldens, an actually traversed
twelve-contract/50,000-tick campaign test, migration fixtures, generated-content
freshness, deterministic cinematic and journal captures, cinematic
trigger/replay/fallback coverage, catalog/audio validation, crash-safe
save/load, exhaustive save-boundary checks, three starter-driven shared-run
routes, advancement prerequisites/caps/refunds/migration, shared-link audits,
and 6,144 seeded economy campaigns covering three runner-payroll profiles,
8,340 bankruptcy recoveries, broader upgrade sinks, bounded shortfalls, and
768 strict-loss store round trips. The acquisition replay buys AP ammunition
through public, specialist, and underground routes, checks three price/risk
profiles and six access failures, and canonically saves each result. Contract
tests validate
10,000 generated offers and then play all 21 templates across seven families
end to end through world travel, encounters or Matrix routing, extraction,
canonical save round trips, and terminal settlement. The infiltration replay
covers five facility outcomes, four
combat-entry origins, three district-security profiles, deadline escape,
hazards, terminals, reinforcements, postures, morale, nonlethal capture, and
all 36 hostile variants across 12 tactical roles and three tactics over 1,000
seeded turns. `make test-content-breadth` locks that hostile matrix together
with 18 spells—three choices for each of six roles—and three mechanically
distinct discreet, standard, and contested repeatable templates for each
family, plus every availability threshold for the 31 contacts in the
seven operational roles and their canonical save, as documented in
`docs/content-breadth.md`. The same gate covers all 51 equipment records:
16 weapons, 16 armor records, and 18 installable cyberware records plus the
unmodified sentinel, including supplier coverage and live tactical, stealth,
capacity, clinic, and save behavior.
It also hires all nine non-player runners through the normal service path,
enforces the cap of three active runners, and proves every recruited roster is
canonical after a v17 save round trip.
It also replays all five approaches through all 12 site kits for 60 playable
routes and 60 canonical save round trips across four security tiers.
The special-capability replay installs, rejects, removes, and reloads
cyberware; exercises all six spell roles plus resistance, drain,
unconsciousness, recovery, and sustaining; and proves combat, technical,
social, and magical builds can complete one shared facility.
The Matrix replay compares all three decks, runs twelve programs and five ICE
families, completes all eight authored and generated objective families,
checks file and trace lifecycles plus two-way facility links, routes every
damage channel, round-trips v17 state, and validates 10,000 generated systems.
The dialogue replay executes all three Pale Quarter routes, the
Conductors-gated Azure restoration route, and Brine Ward's allied manual
controller route, plus Glassbank's Field Order-gated Kestrel access; it checks
visible Social, Matrix, and Security thresholds. It also executes the
skill-, funding-, and access-tone-gated redacted evidence route in Crown Array.
Those optional routes now name their required clue in authored data, and the
replay proves that terminal `USED` status is derived from saved choice history.
The finale replay covers all four TIDEGLASS settlements and proves that each
route reaches its intended epilogue, including the loyalty- and prior-choice
gates on the hopeful ending.
The conversation-presentation replay separately checks all twelve speaker
labels and portrait mappings, zero label-only fallbacks, four text speeds,
reveal-before-choice across every shortcut family, interruption on both input
devices, visible history, and three small-window captures.
Together these routes check
payment and key-item conditions, item exchange,
faction/contact/loyalty consequences, contract settlement, unavailable-route
immutability, clue-driven contact/map unlocks, district revisits, and later
callbacks across v11 migration and a v17 round trip.
`make release-gate` adds all shared-library suites, strict Clang warnings,
ASan/UBSan, sound-provider auditing, a clean rebuild, and a deterministic
self-contained archive in `dist/` with its SHA-256 file.
`make provenance` validates the complete runtime license inventory, asset
source assertions, public-document hygiene, and denied binary inputs by name,
signature, and hash. The same policy audits every finished release archive.

`packaging/full-parity-profile.json` is the machine-readable status ledger for
all 73 required P0/P1 requirements. `make profile` validates its locked ID and
priority set, evidence paths, and honest DONE/PARTIAL/MISSING totals, then
prints a PASS/FAIL/evidence line for every requirement.
`make profile-complete` is the final completion gate; it deliberately remains
red while any required item is partial or missing.

`packaging/compatibility-policy.json` freezes 358 ordered campaign, cinematic,
site-kit, archetype, runner-AI, ammunition, vendor, faction, contact, clue,
run-family, run-template, and key-item IDs, including spells, cyberware, decks,
programs, files, ICE, objectives, and systems, and save versions 1-16,
including their wire sizes, production-state boundaries, migration readers,
and fifteen prior-version
golden fixtures.
`make compatibility` rejects accidental ID renames/removals, payload drift,
missing migration dispatch, and missing or malformed fixtures. Intentional
compatibility changes require updating both the policy and its locked identity.

`packaging/failure-recovery-matrix.json` locks ten combat-loss, run-failure,
and travel-exhaustion cases with their credit, time, reputation, loyalty, and
deck-condition costs. `make failure-recovery-matrix` verifies the declared
runtime entry points and test wiring; `make test-failures` replays every case,
all seven zero-credit return routes, and sixteen canonical save round trips.

`packaging/archetype-route-matrix.json` locks the common tutorial and Mercy
Protocol acceptance path for all three starter builds. `make
archetype-route-matrix` verifies the authored IDs, distinct tactical, Matrix,
and magical routes, starter ownership of each solution, extraction and
settlement, and canonical save evidence; `make test-archetype-routes` runs the
three native replays.

`packaging/advancement-policy.json` locks earned-currency thresholds, four
attribute/skill/expertise paths, hard caps, linked-attribute prerequisites,
the final-purchase rule, and v5/v6 migration behavior. `make
advancement-policy` checks that contract statically; `make test-advancement`
also replays every purchase and canonical save path.

`packaging/loyalty-policy.json` locks all six trust sources, 0-10 clamps,
STRAINED, PROFESSIONAL, and TRUSTED thresholds, contract-fee effects, and v17
persistence. `make loyalty-policy` checks the runtime wiring; `make
test-loyalty` also runs positive, negative, clamped, threshold, integration,
and canonical save cases.

`packaging/roster-consequence-policy.json` locks all six runner states,
recovery and permanent loss modes, unambiguous zero-HP invariants, withdrawal
capture, the paid-or-debt recovery lead, absent-runner access locks, and v17
persistence. `make roster-consequence-policy` checks the runtime wiring;
`make test-roster-consequences` replays twelve lifecycle transitions, both
recovery paths, permanent companion loss, player-character protection, and
canonical CAPTURED and LOST saves.

`packaging/runner-loadout-policy.json` locks eight personal ownership families,
the four transfer/equip boundaries, learned-spell and licensed-program
isolation, eight semantic quick actions, their controller keys, and v17
persistence. `make runner-loadout-policy` checks the runtime and input wiring;
`make test-runner-loadouts` also replays runner-to-runner trade, nine loadout
paths, invalid ownership attempts, all eight controller shortcuts, and a
canonical three-runner save.

`packaging/combat-choice-policy.json` locks four ordinary armor scenarios in
which close combat, firearms, area effects, and nonlethal restraint each
become the best legal choice through positioning, ammunition, consumables,
action points, blast exposure, or the capture objective.
`make combat-choice-policy` checks the runtime comparison contract.
`make test-combat-choices` executes all twelve winner-to-alternative
comparisons plus safe and unsafe blast placements.

`packaging/combat-cadence-policy.json` locks the 30 Hz fixed-step runtime,
24-update live phase, tactical pause, both AP bridges, presentation-speed
invariance, combat-linked Matrix host pressure, operator immobility, companion
defense, actual-operator targeting, local physical cover, jacked-in overwatch
exclusion with ordinary overwatch preservation, Spoof suppression,
forced-dumpshock event propagation, final-AP trace-stage synchronization,
final-AP objective commitment during physical victory, save-boundary reset,
text labels, controller command, and
release inventory. Each exhausted Matrix AP budget advances the shared physical
phase; the Matrix rail labels the operator `HOST EXPOSED` with physical HP and
trace. `make combat-cadence-policy` audits the contract;
`make test-combat-cadence` and `./chumrunner --combat-cadence-test` replay it
twice before graphics initialization, while `make test-package` repeats it
from the packaged binary.

`packaging/physical-movement-policy.json` locks continuous world position,
held input, facing, normalized diagonals, feet-based collision and sliding,
cell-entry behavior, rendering, version-17 persistence, preserved version-16
positions, version-15 migration, and release inventory.
`make physical-movement-policy` audits the contract;
`make test-physical-movement` and
`./chumrunner --physical-movement-test` replay it twice before graphics
initialization, while `make test-package` repeats it from the packaged binary.

`packaging/district-landmark-policy.json` locks the 56-cell native landmark
atlas, all thirty authored area signatures, fourteen exterior route
landmarks, eight resident activities, four story clusters, exact world-layer
mapping, depth behavior, reduced-motion equivalence, and release inventory.
`make district-landmark-policy` audits the static contract;
`make test-district-landmarks` and
`./chumrunner --district-landmarks-test build/district-landmarks` replay it in
independent processes, while `make test-package` repeats it from the packaged
binary and packaged graphics.

`packaging/mission-site-landmark-policy.json` locks the 36-cell native
mission-site atlas, campaign and site-kit order, objective/security/extraction
inventory, security tiers, five-route coverage, exact active-contract
placement, same-world encounter continuity, actor-aware depth, and release
inventory. `make mission-site-landmark-policy` audits the static contract;
`make test-mission-sites` and
`./chumrunner --mission-sites-test build/mission-sites` replay it in
independent processes, while `make test-package` repeats it from the packaged
binary and packaged graphics.

`packaging/same-world-encounter-policy.json` locks the full 20-by-12 authored
encounter space, origin and resolution continuity, held movement, AP cell
crossings, world tile semantics, actor interpolation, scrolling render,
physical exit retreat, version-17 persistence, version-16 migration, semantic
keyboard/controller routes, and release inventory.
`make same-world-encounter-policy` audits the contract;
`make test-same-world-encounters` and
`./chumrunner --same-world-encounter-test` replay it twice before graphics
initialization, while `make test-package` repeats it from the packaged binary.

`packaging/recovery-economy-policy.json` locks finite medpatches, a
Stun-draining healing spell, 20-credit/eight-hour group rest, 45-credit
single-runner clinic care, victory stabilization, and persistent v17 wounds.
Equipped armor is static rather than degradable; condition, consumables,
credits, and campaign time carry the recovery cost. A 768-cycle soak proves
that every crew wipe spends twelve hours while 256 zero-credit cases still
resume playable work. `make recovery-economy-policy` checks the contract;
`make test-recovery-economy` executes the native route and soak replay.

`packaging/campaign-economy-policy.json` locks two income routes, eleven
expense families, recurring runner shares, five upgrade sinks, and a
full-price higher-tier cyberdeck upgrade path. Three 2,048-campaign profiles
cover lean trusted, full professional, and full strained crews; all 6,144
campaigns stay within the locked credit bound, while zero-credit crews recover
through solo repeatable work. `make campaign-economy-policy` checks the static
contract; `make test-economy` runs the payroll, upgrade, anti-profit, and
campaign soak replay.

`packaging/acquisition-route-policy.json` locks AP ammunition as one shared
target across public retail, specialist sourcing, and an underground cache.
It records each markup, low/high-Social quote, access gate, fulfillment time,
and faction-favor cost. `make acquisition-route-policy` checks the authored,
runtime, UI, and packaging contract; `make test-acquisition-routes` acquires
the item through all three routes, rejects all six availability dimensions,
and round-trips each resulting state.

`packaging/world-topology-policy.json` locks the append-only eight-district
prefix, three interior node classes, all 58 directed links, four gate
classes, and zero-hour local versus one-hour district travel. `make
world-topology-policy` checks the authored graph; `make test-world-topology`
also traverses every node and directed link, rejects every early gate, and
round-trips a save inside the mission instance.

`packaging/area-action-policy.json` locks 174 authored actions across every
area. The inspect, converse, use, enter, leave, and context verbs compile to
one generic runtime dispatcher instead of embedding map positions in game
logic. `make area-action-policy` checks marker coverage, trigger/effect
relations, and the absence of glyph-specific action dispatch; `make
test-area-actions` also executes one fixture for every verb.

`packaging/inventory-ownership-policy.json` locks twelve-slot base personal
carries adjusted by equipped armor, the 96-slot safehouse stash, authored
ammunition bundles, six-point cyberware capacity, and the seven per-runner
ownership families. `make
inventory-ownership-policy` checks the runtime and v17 save contract;
`make test-inventory-ownership` also fills every runner exactly to capacity,
proves overflow and equipped-gear transfers reject atomically, exercises all
loadout families, and canonically round-trips the result.

`packaging/stash-lifecycle-policy.json` locks the separation between shared
consumables, ammunition, and equipment; personal loadouts; campaign key items;
and runner-deck files. `make stash-lifecycle-policy` checks all six roster-state
access rules and the v17 wire layout; `make test-stash-lifecycle`
replays dismissal, incapacitation, capture, recovery, and permanent loss,
proves six normal or atomic-rejection transfers, protects mission-bound data,
migrates the v6 ownership boundary, and canonically saves every state.

`packaging/controller-input-policy.json` locks 43 semantic actions, all 13
mode walks, keyboard/controller equivalence, the command strip,
both safehouse modal command-cycle gates, hot-plug
release, prompt switching, remapping, dead-zone behavior, repeat timing, and
the four-layout device matrix. `make controller-input-policy` audits the
source, shared runtime revisions, controls file, prompts, documentation, and
release inventory; `make test-controller-input` also executes all 26 action
walks and validates `controls.cfg`.

`packaging/accessibility-policy.json` locks six settings, four text speeds,
three battle speeds, three story-text modes, all 39 mode/viewport render
walks, five color-independent world prop families, reduced motion and shake,
both skip semantics, both tactical assists, and five deterministic golden
captures. `make accessibility-policy` audits the configuration, runtime,
documentation, save classification, and release inventory; `make test-accessibility`
also executes the behavioral walks and validates
`accessibility.cfg`.

`packaging/audio-state-policy.json` locks six persistent settings, all five
buses, five contexts, nine music scenes, eight district ambience routes, four
campaign acts, the final-mission override, UI/SFX routing, alarm enter/clear,
ducking, fades, 17 seamless adaptive loops, and the physical listening
checklist. `make audio-state-policy` audits the runtime, exact asset hashes and
manifest, documentation, and release inventory; `make test-audio-state`
rebuilds the adaptive bank for a byte comparison, executes the offline event
trace, and validates `audio.cfg`.

`packaging/audio-review-policy.json` independently decodes all 85 shipped
WAVs, recomputes duration, peak, RMS, DC offset, clipping, and loop-boundary
metrics, locks the 40/45 runtime/library and 75/10 procedural/recording
classifications, and generates the exact `docs/audio-review.m3u8` listening
order. `make test-audio-review` runs the technical gate; `make test-package`
repeats it over the finished archive. Physical listening remains a separate
release-blocking review.

`packaging/audio-provenance-policy.json` accounts for all 85 shipped WAVs
through six exact generator manifests. It resolves 29 recording inputs used
by ten physical cues through a per-file CC0/public-domain source lock; the
provider ledger retains the broader approved inventory, and the two
project-local excerpts are additionally pinned through original-file,
transformation, mix, and output hashes. The other 75 WAVs are entirely
procedural. The policy also pins the exact external authoring-provider Git
revision; `make audio-check` rejects a different or tracked-dirty provider
checkout before comparing its source bytes. `make test-audio-provenance`
compares the source tree with that inventory, while `make test-package` repeats
the comparison inside the finished archive and rejects any extra audio file.
The public chain and addition rules are in `docs/audio-provenance.md`.

`packaging/local-telemetry-schema.json` defines the closed, versioned JSON
shape for the six aggregate report sections.
`packaging/local-telemetry-policy.json` locks their fixed seeds, exact field
allowlist, privacy boundary, canonical checksum, and release support files.
`make test-local-telemetry` generates a local report, validates it, scans every
string value for prohibited personal or network-shaped data, and compares two
exports made under different process markers byte for byte. The companion
`make local-telemetry-policy` target audits the static runtime, documentation,
schema, parity, and packaging evidence.

`packaging/campaign-route-policy.json` locks the three campaign profiles,
fixed seed search, every-family coverage, finale variants, save fingerprints,
and archive replay. `make test-campaign-routes` runs the native routes twice
under distinct process markers. The companion `make campaign-route-policy`
target audits runtime lifecycle calls, headless ordering, public documentation,
parity evidence, and release wiring; `make test-package` executes the same
replay from the packaged binary.

`packaging/campaign-cadence-policy.json` locks the 24-hour clock, four phase
boundaries, five supplier schedules, ambient night-withdrawal pressure, and
phase-sensitive transit fares. `make campaign-cadence-policy` audits authored
content, runtime, UI, documentation, and release wiring;
`make test-campaign-cadence` runs the deterministic native replay twice under
distinct process markers, while `make test-package` repeats it from the
packaged binary.

`packaging/inventory-verbs-policy.json` locks inspect, use, equip, trade,
single-round split, authored-bundle distribution, drop, and sell controls plus
eleven invalid cases. `make inventory-verbs-policy` audits the dispatcher;
`make test-inventory-verbs` drives all 52 events through the same key handler
as interactive play and proves protected key items and mission-bound deck data
cannot be dropped, deleted, or sold.

`packaging/store-availability-policy.json` locks five readable supplier
classes, their authored catalogs, districts, progression thresholds, faction
requirements, specialist qualifications, cadence windows, and the restricted
contact gate.
`make store-availability-policy` audits the content compiler and runtime;
`make test-store-availability` admits every valid store, rejects wrong
district/progression/qualification/contact/faction/reputation/cadence states,
and
proves purchases recheck access without partially changing inventory.

The runtime uses game-kit's five semantic audio buses for 19 one-shot routes
selected from the complete 64-file cyberpunk/noir bank, eight adaptive
district sound beds, and nine adaptive score scenes. `make audio` remains the
explicit one-shot-bank authoring operation; `make adaptive-audio` renders the
project-owned score and `make adaptive-audio-check` requires an exact fresh
render. The six checked-in manifests, source ledger, and exact Foley
transformation record retain deterministic recipes and CC0 provenance. The
release gate requires a one-to-one match between all six manifests and the 85
packaged WAV paths and bytes. The packaged `docs/audio-review.m3u8` playlist
then presents all runtime-selected cues followed by the authored reserve for
physical review.

## Graphics pack

`assets/graphics/` contains original pixel-art sheets for crew, enemies,
high-resolution environment concepts, a final-resolution eight-district
material atlas, a final-resolution physical-world landmark atlas, a
final-resolution Matrix atlas, 96 native inventory/effect cells, 40 native
dialogue/principal portrait cells,
interface components, and four encounter backdrops. Generated
masters remain under `source/`;
chroma-cleaned, grid-exact runtime sheets live under `atlases/`. Each backdrop
is also exported as a 320x180 PNG and load-ready P6 PPM. Eighteen illustrated
1280x720 story plates and their stable scene index live under `cinematics/`.

The runtime resolves the versioned graphics manifest with `kilix-assets`, then
loads and caches the four PNG backdrops, crew, enemy, environment, and
portrait atlases, and the story plates. World exploration uses an opaque,
scrolling 258x224 playfield with district-specific material palettes,
recognizable prop silhouettes, a fixed 64-pixel party rail, and all three
active runners visible in formation. Every district resolves its own row of a
project-generated 32-pixel material atlas, with distinct floors, frontage,
terminals, cover, hazards, walls, and doors. District decals, weather, service
badges, vendor fixtures, contact silhouettes, and restricted-floor markings
add scene identity. Tall scenery, contacts, residents, and actors share one
stable ground-contact-Y pass for deterministic occlusion without changing
simulation.
The Null Market route passes the safehouse canopy, courier station and
ferry office. Cable spools, parcels, stalls and workers share the same
depth ordering in exploration and encounters.
Every one of the thirty physical areas also resolves a byte-distinct 64x64
signature. Azure Transit through Glassbank add two route landmarks per
district, every exterior has a distinct working-resident scene, and interiors
pair their signature with a semantic story-prop cluster. All 56 cells are
drawn at final logical resolution from one palette-bounded atlas.
Ambient motion freezes under reduced motion. The camera follows and clamps
inside each map. Encounters retain that composition and district palette,
replacing the detached battle frame with material cover, doors, hazards,
terminals, objectives, full actor sprites, actor-local condition bars, twelve
hostile-role silhouettes, and a compact 34-pixel forecast strip. The ten recruitable runners have individual pose sheets and portraits. Matrix runs use an embodied,
forward-perspective linkspace with large directional portals, visible ICE,
node-family architecture, stepped pixel strata, an optional topology overlay,
and a persistent operator/program rail. Eight native node monuments, five ICE
families, and two persona poses are drawn from exact 48x64 cells rather than
being resized into the stage.
Dialogue owns the complete 320×240 frame with a portrait-led identity block;
all twelve speakers resolve through the native 20-identity portrait sheet.
Its prompt panel, response rows, and compact footer preserve the same choice
layout. Character and economy modes
use the same full-frame visual language with purpose-built runner, loadout,
store, service, and terminal identities. Brine Ward, Sump Gardens, Cinder
Steps, and the Pale Quarter reuse their authored story plates for cinematic
presentation, while both act breaks use the safehouse plate. The
native cinematic player converts every story plate into a deterministic
320x180, 32-color runtime image before adding authored caption pages and
nearest-neighbor camera motion. An eighteen-tick entry bridge retracts the
live party rail into the story frame; reduced-motion mode omits that bridge.
Mapped story speakers also use a small portrait chip in the illustration area,
preserving the caption panel's full text width.
The player also supports delayed skip, save/resume, journal replay, and a
readable missing-illustration fallback. World movement keeps each runner
foot-anchored;
Rook's walk-pose legs register beneath a stable torso, and his single back pose
alternates only its lower-body region so his sword and coat no longer jump
from side to side. The deterministic renderer remains the gameplay and
missing-asset fallback.
`CHUMRUNNER_ASSET_ROOT` can point at an alternate package root.

`make test-graphics` verifies dimensions, alpha contracts, grid labels,
provenance, safe paths, native environment, landmark, actor, and Matrix
regeneration, and every SHA-256 in the graphics manifest. The cinema
builder separately validates every indexed story plate, trigger link, declared
dimension, and checksum. Release archives include the manifest, cleaned
atlases, runtime bitmaps, and cinematic plates, but omit the larger authoring
masters.

## Release readiness

The declared binary package targets Linux x86-64 with a little-endian System V
ELF64 ABI. `make test-package` locks its glibc loader, three-library dependency
allowlist, glibc 2.34 symbol-version ceiling, PIE/RELRO/immediate-binding
hardening, non-executable stack, and absence of embedded runtime search paths.
The archived executable is stripped, and the package gate rejects
debug/static-symbol sections, private build paths, and credential markers
while developer builds remain debuggable. Every object, the SDK libraries
included, maps the checkout path out of its debug info, so two checkouts
of one revision build a byte-identical executable.

Interactive saves and the bounded structured log live under
`$XDG_DATA_HOME/chumrunner`, falling back to
`$HOME/.local/share/chumrunner`. The private application directory is mode
`0700`; `campaign.save` and `runtime.log` are mode `0600` and use atomic
same-directory replacement. The log has fixed event/result fields, no
timestamps, paths, player text, or dialogue, and rotates before 16 KiB.
SIGINT, SIGTERM, SIGHUP, and SIGQUIT request an orderly final save and terminal
restore.

`make test-release-readiness` checks writable-path isolation, an interrupted
temporary write beside the last committed save, signal recovery, bounded-log
grammar, 36,000 invariant-checked updates, four codec round trips, and two
durable save/reloads. The archive half of `make test-package` runs six commands
from a read-only install and unrelated read-only working directory with
`CHUMRUNNER_ASSET_ROOT` set to the package root. It proves only the private XDG
root changes, then removes the installation and verifies the save/log bytes
survive unchanged. The exact automated and physical release checklist is in
`docs/release-readiness.md`.

`make test-mixed-mode-soak` advances one persistent campaign through
2,592,000 fixed updates, representing 86,400 seconds. It checks all 13 mode
boundaries, holds world, encounter, and Matrix states for a full simulated
day, validates state once per second, and performs 96 codec round trips plus
24 durable save/reloads. Two clean native runs must reproduce the locked final
save and checksum; `make test-package` repeats the replay from the release
archive. The full evidence contract is in `docs/mixed-mode-soak.md`.

`make test-save-corruption` subjects the current payload to 65,536
deterministic mutations and every length from zero through 4,097 bytes.
Accepted variants must validate and round-trip canonically; rejected variants
must leave the live destination unchanged. The durable half changes all 32,896
bits of the protected save record one at a time, tests every truncation, and
restores the exact valid campaign afterward. Two native runs and the packaged
binary must agree. The full contract is in `docs/save-corruption.md`.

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

## License

Chumrunner is released under the MIT License; see `LICENSE`. The bundled
Kilix libraries carry their own MIT licenses under `third_party/`, and the
release archive collects them in `licenses/`. Asset origins are indexed in
[`assets/PROVENANCE.md`](assets/PROVENANCE.md), and changes are listed in
[`CHANGELOG.md`](CHANGELOG.md).
