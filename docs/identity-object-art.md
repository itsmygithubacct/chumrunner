# Native identity and object art

Chumrunner locks recurring-character continuity and named gameplay-object
coverage under `CR-DIALOG-005`, `CR-PRESENT-009`, `CR-PRESENT-010`,
`CR-PRESENT-012`, `CR-PRESENT-013`, and `CR-PRESENT-014`. Both runtime sheets
are drawn at their final logical resolution, use binary alpha, stay within a
sixteen-color ceiling, and contain only nonempty, byte-distinct cells.
Together they provide 40 portrait cells and 96 object cells.

## Portrait identity

`assets/graphics/atlases/portraits-native.png` is a 20×2 sheet of 80×80
cells composited from twenty committed authored likenesses in
`assets/graphics/source/portraits/`. Row zero is the authored neutral
portrait; row one grades each cell's own palette toward its high-stakes
state, so both rows are the same person rather than two unrelated
drawings. The palette ceiling is therefore enforced per cell rather than
across the sheet: twenty different people cannot share thirty-two
colours, and a sheet-wide ceiling would only be satisfiable by art that
is not a likeness. The first ten columns follow the stable recruitable-runner order:
Rook, Cipher, Patch, Moth, Latch, Tern, Kilo, Canto, Oriel, and Knell. The
next ten are Mara Velle, Sera Voss, Anja Lo, Doctor Pale, Edda Moss, Morrow
Finch, Darrow Senn, Uncle Static, Nix Bell, and Choir Nine. Row zero is the
neutral state and row one is the high-stakes state, producing 40 portrait
cells.

The same identity columns feed the world and encounter party rail, Matrix
operator rail, runner-contract service, all twelve full-screen conversations,
illustrated cinematic speaker chips, and text-led interlude speaker chips.
Every authored conversation has a portrait mapping; there are no label-only
fallbacks. All 46 named cinematic pages and all 13 interlude pages resolve
through the same speaker alias table. Narrator, system, voice-record, and
anonymous-passenger labels intentionally remain text-only because they do not
represent recurring characters.

Cinematic and interlude portraits occupy a framed 32×32 chip in the
illustration area. The caption panel therefore retains its original full text
width, including the longest authored story lines.

## Object identity

`assets/graphics/atlases/objects-native.png` is a 16×6 sheet of 24×24 cells.
Its 96 entries follow the compiled content order:

| Range | Family | Cells |
|---:|---|---:|
| 0–3 | items | 4 |
| 4–15 | Matrix programs | 12 |
| 16–66 | weapons, armor, and cyberware | 51 |
| 67–84 | spells | 18 |
| 85–89 | clear, marked, jammed, burning, and suppressed states | 5 |
| 90–95 | physical, Stun, Edge, alarm, trace, and objective cues | 6 |

Inventory and supplier screens use a large selected-object badge plus compact
row icons. Cyberware, spell, and program services show the selected catalog
cell. The party rail identifies equipped weapons; the Matrix rail identifies
loaded programs; encounters place sustained-spell and hostile-status cells
next to their actors. Names, selection markers, meters, and readable state
labels remain present, so color is never the sole identifier.

The runtime treats both sheets as mandatory assets and rejects unexpected
dimensions or grid metadata during startup. Catalog offsets are derived from
the same stable item, program, equipment, and spell counts used by compiled
content. Rendering uses nearest-neighbor scaling only.

## Reproduction and automated acceptance

Regenerate or check the exact sheets with:

```sh
make native-identity-objects
python3 tools/generate_native_identity_objects.py --check
make test-identity-object-art
```

The native replay validates source and packaged execution in two independent
processes and writes eight deterministic captures:

| Capture | Size | CRC-32 |
|---|---:|---:|
| `identity-items-keyboard` | 640×400 | `98f1e26d` |
| `identity-equipment-controller` | 640×400 | `1e7e4771` |
| `identity-spell-service` | 960×540 | `e0e020a4` |
| `identity-program-service` | 960×540 | `6a32c16a` |
| `identity-runner-service` | 640×400 | `e6148bc7` |
| `identity-matrix-programs` | 960×540 | `8910b258` |
| `identity-encounter-effects` | 960×540 | `c9000d44` |
| `identity-cinematic-speaker` | 960×540 | `4d2772cf` |

`packaging/identity-object-art-policy.json` also locks both atlas digests,
palette and alpha limits, every content-family count, speaker coverage,
runtime placement, release membership, and archive replay.

## Release review

1. Inspect both atlases at exact 1× and confirm adjacent cells remain
   distinguishable without smoothing.
2. Compare Rook, Cipher, Patch, Moth, Anja, and Voss between party,
   conversation, service, and story views for stable hair, clothing, facial,
   and equipment anchors.
3. Confirm inventory and service icons read as supporting identity while the
   text hierarchy remains dominant.
4. Confirm the encounter frame keeps spell and status icons attached to the
   correct actors and leaves the action forecast readable.
5. Confirm the cinematic chip matches Anja's gameplay portrait and does not
   shorten or clip the caption.
