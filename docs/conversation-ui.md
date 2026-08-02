# Conversation UI contract

Chumrunner conversations keep authored choice consequences and presentation
under the `CR-DIALOG-005` acceptance contract. Every conversation identifies
its speaker in text and uses a native-resolution portrait with a neutral or
high-stakes expression. Distinct hair, clothing, face, and equipment geometry
keeps recurring speakers recognizable across the full campaign.

## Identity and full-screen layout

`assets/graphics/atlases/portraits-native.png` is a 20×2 atlas of 80×80
cells. Its first ten columns cover every recruitable runner and its next ten
cover Mara Velle, Sera Voss, Anja Lo, Doctor Pale, Edda Moss, Morrow Finch,
Darrow Senn, Uncle Static, Nix Bell, and Choir Nine. The first row is neutral;
the second is high-stakes. The renderer loads the atlas through the graphics
manifest as a mandatory runtime asset, while the visible speaker label remains
present for redundant identification.

The canonical presentation is a 320×240 full-screen mode. The world backdrop is not rendered,
so exploration art, the party rail, and routine log text cannot compete with
the decision. Its fixed hierarchy is:

- a 24-pixel mode/name header;
- an 80×80 portrait well using the speaker's authored identity cell;
- an identity and location field;
- a two-line prompt panel;
- up to four full-width response rows plus a selected requirement summary;
  and
- a 20-pixel input, reveal-state, text-speed, and history footer.

The dialogue screen shows, without depending on color:

- speaker identity and the progressively revealed prompt;
- contiguously numbered visible choices, a `>` selection marker, a met/total
  requirement count, and a complete `HAVE ... // NEED ...` summary; compound
  summaries wrap across as many as three lines, and an unavailable compound row
  reports `MET` rather than claiming it is `READY`;
- `REVEAL` while text is incomplete and `PICK` after it is complete;
- the active text-speed label and `Hn/12`, the number of recorded authored
  conversations.

The screen is locked at the 320×240 logical layout and is captured at both
640×400 and 960×540. Every identity uses the same choice area, so portrait
selection never changes choice semantics.

## Advance, shortcuts, and interruption

Text speed supports `slow`, `normal`, `fast`, and `instant`. At the first three
speeds, every activation path reveals unfinished text before it can record a
choice: Enter/Space, number keys 1–4, Y/N, the controller confirm button, and a
controller command-strip choice. A second activation selects the choice. At
`instant`, text is already complete and one activation can select.

W/S or the controller vertical direction changes the highlighted choice.
Choices authored as hidden are omitted until every requirement is met;
navigation skips their raw slot, and number shortcuts plus the Y/N
supportive-pragmatic shortcuts address the visible, contiguously numbered
projection. The durable history still records the raw authored index.
Acceptance replay includes a hidden middle raw slot: keyboard choice 2, N,
and controller navigation all select the later visible route while the save
retains authored raw index 2.
Escape or controller cancel defers the conversation, returns to the world,
and records no choice, consequence, or history. The contact can be used again
while its conversation remains unsettled.

## History

The version-17 save retains one stable two-bit choice record for
each of the twelve authored conversations, including the finale's compatible
fourth-route representation. The history count is derived without mutation,
is shown as `Hn/12`, survives save/load, and continues to drive later-choice
callbacks. Interrupting a conversation leaves both the completion flags and
choice history unchanged.

Only the finale may author a fourth response. The compiler rejects a fourth
choice elsewhere because non-finale histories use the stable two-bit
`choice + 1` encoding.

## Automated acceptance

Run:

```sh
make test-conversation-ui
```

The native replay covers all twelve speaker records and portrait mappings,
with no label-only fallbacks, all four text speeds, eight reveal gates, keyboard and
controller interruption, durable history, and three deterministic captures:

| Capture | Size | Device | CRC-32 |
|---|---:|---|---|
| `conversation-reveal-keyboard` | 640×400 | keyboard | `7635a297` |
| `conversation-ready-controller` | 960×540 | controller | `0490ac54` |
| `conversation-principal-keyboard` | 640×400 | keyboard | `8b4e41ee` |

The policy in `packaging/conversation-ui-policy.json` locks these counts,
mappings, controls, dimensions, and hashes. The checker also replays the
packaged executable from the release archive.

## Release review

1. Inspect the reveal capture for a partial prompt, Mara's portrait, the
   `REVEAL` state, `FAST`, and `H0/12`.
2. Inspect the controller capture for Cipher's high-stakes portrait, the full
   prompt, selected third choice, `PICK`, `INSTANT`, and `H1/12`.
3. Inspect the principal capture for Doctor Pale's high-stakes portrait,
   complete prompt, readable choices, and stable identity treatment.
4. At each non-instant speed, try Enter, a number shortcut, Y/N, controller
   confirm, and a command-strip choice. Each first activation must reveal only.
5. Interrupt once with Escape and once with controller cancel, then reopen the
   contact. No route may have been recorded.
