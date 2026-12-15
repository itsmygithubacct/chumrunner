# Controller Device Matrix

Chumrunner accepts keyboard and Linux joystick input through one semantic
action map. Every game mode uses the same navigation, confirmation, cancel,
save, load, and quit actions. Mode-specific actions are available from a
controller command strip, so no keyboard-only command blocks progress.
While a safehouse response card is open, directional, confirm, cancel, option,
and command-cycle shoulder inputs acknowledge it before changing the services
menu or command-strip cursor.

The runtime discovers up to four devices at `/dev/input/js0` through
`/dev/input/js3`. It checks the device set every input frame. Connecting a
controller makes controller prompts active after its first action;
disconnecting it releases held actions and returns prompts to keyboard.

## Default layout

| Game action | Keyboard | Controller input |
|---|---|---|
| Move or select | Arrows or WASD | Left stick A0/A1 or D-pad A6/A7 |
| Confirm or primary action | Enter or Space | B0 / south face button |
| Pause in the field | Escape | B1 / east face button |
| Pause in an encounter or the Matrix | Escape | Use the keyboard |
| Cancel aim, retreat or disconnect | Backspace | B1 / east face button |
| Back in a panel | Escape | B1 / east face button |
| Execute selected command | Context key | B2 or B3 / west or north face button |
| Previous command | Context key | B4 / left shoulder |
| Next command | Context key | B5 / right shoulder |
| Save | F5 | Select `SAVE` in the command strip |
| Load | F9 | Select `LOAD` in the command strip |
| Quit | Ctrl+Q | Select `QUIT` in the command strip |

The default analog dead-zone is 12000. A held direction starts repeating
after 320 ms and repeats every 85 ms. These values and every binding are
versioned in `controls.cfg`. Start with `./chumrunner --controls FILE` to use
another complete mapping, or validate it without starting a session with
`./chumrunner --controls-check FILE`. Invalid or incomplete files are rejected
without partially changing the active map.

Raw Linux joystick button ordinals differ on unusual devices. The three
common dual-stick layouts below use the same default ordinal family; if a
device reports another order, remap its `controller.*` entries in a copied
controls file.

## Layout coverage

| Layout | Navigation expectation | Face buttons | Shoulder buttons | Adjustment |
|---|---|---|---|---|
| Xbox-style USB | A0/A1 stick, A6/A7 D-pad | B0/B1/B2/B3 | B4/B5 | None for the common Linux order |
| PlayStation-style USB | A0/A1 stick, A6/A7 D-pad | B0/B1/B2/B3 | B4/B5 | Remap only if the device reports another order |
| Generic dual-stick | A0/A1 stick; D-pad may vary | B0/B1 plus two command buttons | Two command-cycle buttons | Record reported axes/buttons and edit `controller.*` |
| Keyboard-only fallback | Arrows or WASD | Enter/Space and Escape | Context keys | No controller device required |

## Manual release checklist

Run `make test-controller-input` first. It walks keyboard and controller
cancel actions through all 13 modes and verifies hot-plug state transitions,
remapping, prompts, dead-zone boundaries, repeat timing, and both command-cycle
shoulder gates on the safehouse modal with backend event fixtures.
Physical-device checks remain a release checklist because connected
hardware and its reported ordinal layout are properties of the release host.

For each available controller layout, record device name, connection type,
reported mapping, result, and tester date beside these rows:

| Scenario | Procedure | Passing result |
|---|---|---|
| Launch connected | Connect before launch and use one direction | One navigation step; controller prompt appears |
| Hot-plug connect | Launch with keyboard, connect, then press B0 | Session continues; first controller action works |
| Hot-plug disconnect | Hold a direction and disconnect | Held action releases; keyboard prompt returns |
| Navigation | Visit world, encounter, Matrix, dialogue, cinematic, journal, interlude, onboarding, character, inventory, vendor, services, and terminal modes | Directional selection works in every mode |
| Confirm and cancel | Use B0 and B1 in every visited mode | B0 confirms. B1 cancels locally in encounters and the Matrix. In dialogue B0 reveals unfinished text before choosing and B1 records no route. |
| Command strip | Cycle with B4/B5 and execute with B2 or B3 | Label and executed contextual action agree |
| Analog boundary and repeat | Move slowly through neutral, then hold past the threshold | No drift inside the dead-zone; repeat begins after the configured delay |
| Prompt switch and remap | Alternate keyboard/controller actions, then launch with a copied remap | Prompts follow the last device; replacement binding works and removed binding does not |

The automated gate is the reproducible acceptance record. A release operator
adds any physical-device observations to the release notes without changing
the locked behavior contract.
