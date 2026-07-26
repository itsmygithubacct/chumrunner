# Conversation UI contract

Chumrunner conversations keep authored choice consequences and presentation
under the `CR-DIALOG-005` acceptance contract. Every conversation identifies
its speaker in text. Four conversations also use the shipped portrait atlas;
the other eight retain the speaker label as the complete fallback, so missing
or inapplicable art never hides identity.

## Identity and layout

`assets/graphics/atlases/portraits.png` is a 4×2 atlas of 444×444 cells. The
opening Mara Velle briefing uses the neutral Mara cell. Her later Finch
briefing, Patch's swarm plan, and Cipher's release-graph decision use their
high-stakes cells. Rook's cells remain available to later authored
conversations. The renderer loads the atlas through the graphics manifest and
keeps portrait loading optional at runtime; the visible speaker label is
always present.

The dialogue panel shows, without depending on color:

- speaker identity and the progressively revealed prompt;
- numbered choices, a `>` selection marker, and `READY` or a readable block
  reason;
- `REVEAL` while text is incomplete and `PICK` after it is complete;
- the active text-speed label and `Hn/12`, the number of recorded authored
  conversations.

The panel is locked at the 320×240 logical layout and is captured at both
640×400 and 960×540. Portrait-bearing and label-only layouts use the same
choice area, so neither changes choice semantics.

## Advance, shortcuts, and interruption

Text speed supports `slow`, `normal`, `fast`, and `instant`. At the first three
speeds, every activation path reveals unfinished text before it can record a
choice: Enter/Space, number keys 1–4, Y/N, the controller confirm button, and a
controller command-strip choice. A second activation selects the choice. At
`instant`, text is already complete and one activation can select.

W/S or the controller vertical direction changes the highlighted choice.
Escape or controller cancel defers the conversation, returns to the world,
and records no choice, consequence, or history. The contact can be used again
while its conversation remains unsettled.

## History

The existing version-12 save field stores one stable two-bit choice record for
each of the twelve authored conversations, including the finale's compatible
fourth-route representation. The history count is derived without mutation,
is shown as `Hn/12`, survives save/load, and continues to drive later-choice
callbacks. Interrupting a conversation leaves both the completion flags and
choice history unchanged.

## Automated acceptance

Run:

```sh
make test-conversation-ui
```

The native replay covers all twelve speaker records, four portrait mappings,
eight label fallbacks, all four text speeds, eight reveal gates, keyboard and
controller interruption, durable history, and three deterministic captures:

| Capture | Size | Device | CRC-32 |
|---|---:|---|---|
| `conversation-reveal-keyboard` | 640×400 | keyboard | `d9447dff` |
| `conversation-ready-controller` | 960×540 | controller | `a3aacea4` |
| `conversation-fallback-keyboard` | 640×400 | keyboard | `22361ac4` |

The policy in `packaging/conversation-ui-policy.json` locks these counts,
mappings, controls, dimensions, and hashes. The checker also replays the
packaged executable from the release archive.

## Release review

1. Inspect the reveal capture for a partial prompt, Mara's portrait, the
   `REVEAL` state, `FAST`, and `H0/12`.
2. Inspect the controller capture for Cipher's high-stakes portrait, the full
   prompt, selected third choice, `PICK`, `INSTANT`, and `H1/12`.
3. Inspect the fallback capture for Doctor Pale's speaker label, complete
   prompt, readable choices, and no empty portrait reservation.
4. At each non-instant speed, try Enter, a number shortcut, Y/N, controller
   confirm, and a command-strip choice. Each first activation must reveal only.
5. Interrupt once with Escape and once with controller cancel, then reopen the
   contact. No route may have been recorded.
