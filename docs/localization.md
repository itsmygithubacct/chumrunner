# Localization and layout acceptance

Chumrunner keeps its authoritative English strings in
`locales/en-US.json`. Every entry has a stable ID, a kind (`text`, `format`,
or `plural`), its English source, and a presentation context. Authored
campaign and cinematic IDs are derived from their stable content records;
presentation-layer strings receive deterministic source IDs.

The runtime currently ships `en-US` and the test locale `qps-ploc`.
`qps-ploc` stays inside the embedded font's printable-ASCII repertoire,
substitutes visible characters, adds controlled expansion, and preserves
`printf` placeholders. Strings with a declared `max_columns` budget use a
compact variant so required controls remain visible. It is an acceptance
locale, not player-facing prose.

## Updating strings

After changing campaign text, cinematic text, or a presentation string,
regenerate and validate the catalog:

```sh
python3 tools/generate_locale_catalog.py --project-root .
python3 tools/compile_localization.py locales/en-US.json \
  build/localization_generated.h
make test-localization
```

The generated C header is a build product. The JSON catalog is committed and
reviewed. CI runs the generator in check mode, so an uncatalogued source
change fails rather than silently falling back. Recruitable-runner
`low_tide_callback` fields receive stable authored IDs and a three-line layout
budget, just like the campaign's other human-facing prose.

Format entries retain the complete conversion tokens used by the English
source. Use `game_l10n_snprintf_id` for variable-bearing strings and
`game_l10n_plural` for one/other selection. The pocket terminal demonstrates
both paths with its header and record count.

## Glyph and layout contract

The embedded 8x16 font declares glyphs 32 through 126, all 95 printable ASCII
characters. Catalog compilation rejects text outside that range. The native
acceptance replay draws a locked glyph sheet and renders every one of the 13
game modes at 640x400, 960x540, and 1280x800.

Run the replay directly with:

```sh
./chumrunner --localization-test build/localization
```

It writes locked world, dialogue, terminal, LOW TIDE keyboard-modal,
controller-modal, acknowledged archive, and glyph PPM captures. The dialogue
capture selects Cipher's six-condition Redact
Proof route so pseudolocale expansion exercises the wrapped `HAVE ... // NEED
...` presentation rather than an unconditional opening response. The
safehouse captures exercise a localized runner callback, both modal-control
budgets, and the archive's third-line wrapping path. The callback catalog caps
translations at 105 columns, and the overflow-aware 35-by-3 wrapper guarantees
that every budget-valid translation can render without final-line truncation.
Acceptance requires 39 successful
mode/viewport renders, zero missing IDs, zero
unsupported glyphs, and zero clipped required controls. The catalog policy
checker also verifies placeholder preservation, expansion pressure, stable
authored IDs, capture hashes, and release-archive inclusion.

## Front-end shell

The title screen, attract captions, pause menu, settings, controls reference,
Dossier, credits, confirmations, and toasts are catalogued from
`src/shell.c`, `src/render_shell.c`, `src/settings.c`, and `src/records.c`.
The shell's text helpers localize every string they draw. Word-wrapped help
and confirmation text is localized before it is wrapped, so a translation
wraps at its own length. Only the build version is drawn verbatim.
`make test-shell` checks that every static shell string reaches `qps-ploc`
through the catalog rather than the dynamic fallback. It also renders the
title, pause, settings, and confirmation screens in `qps-ploc` at 640x480 and
960x720 (`build/shell-render/shell-*-qps-ploc-*.ppm`), and requires every
frame to differ from its English render with no unsupported glyphs.

For an interactive visual pass:

```sh
./chumrunner --locale qps-ploc
```

The normal player locale remains `en-US`.
