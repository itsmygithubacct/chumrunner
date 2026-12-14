# Release readiness

## Declared package

The release archive targets Linux x86-64 with the little-endian System V
ELF64 ABI and the glibc x86-64 loader. The executable is a position-independent
`DYN` object with RELRO, immediate binding, and a non-executable stack. Its
complete dynamic-library allowlist is `libc.so.6`, `libm.so.6`, and
`libz.so.1`; RPATH and RUNPATH are prohibited. No imported symbol may need
a glibc version newer than 2.34, so the executable still loads on Ubuntu
22.04 LTS (glibc 2.35) when it is built on a newer host. The default symbol
versions changed for `fmodf` in glibc 2.38 and `sqrtf` in glibc 2.43.
The linker wraps both functions for the game and its static libraries.
`src/glibc_baseline.c` binds them to the original x86-64 symbols.
The archived executable is stripped. Debug/static-symbol sections, private
build paths, and credential markers are prohibited.

The executable does not depend on where the tree is checked out. The game
objects and the SDK libraries all compile with
`-ffile-prefix-map=$(CURDIR)=.`, so the debug info that the linker hashes
into the GNU build ID names no checkout path, and stripping leaves the same
bytes from any directory. The release build refuses an unstripped
executable that still records the checkout path. Before the SDK libraries
took the map, two clones of one revision built the same executable except
for its 20-byte build ID.

Extract `chumrunner-0.66.0.tar.gz`, enter its top-level directory, and run
`./chumrunner`. The archive is self-contained and requires no network access.
When a launcher starts the executable from another working directory, it sets
`CHUMRUNNER_ASSET_ROOT` to the extracted package root. Missing optional
controls, accessibility, and audio configuration files select the compiled
defaults.

## Writable state and diagnostics

Mutable files live below `$XDG_DATA_HOME/chumrunner`. If XDG data storage is
unset, the state library uses `$HOME/.local/share/chumrunner`. The application
directory is mode `0700`; saves and logs are mode `0600`. The release package
never writes into its installation or working directory.

`campaign.save` is the interactive campaign. Writes use a unique
same-directory temporary, file synchronization, atomic replacement, and
directory synchronization. An interrupted write therefore leaves the last
committed campaign intact. Removing the extracted game directory does not
remove or alter the separate private save directory.

`runtime.log` is a bounded 16 KiB ASCII diagnostic stream. Each record uses
the fixed form:

```text
CHUM1 seq=N event=E result=R code=N campaign=XXXXXXXX save=N
```

Events and results come from closed enums. The log contains no timestamp,
hostname, filesystem path, player name, dialogue, or free text. A complete
`rotate` record starts a new stream before the bound would be exceeded.
Malformed prior logs are replaced by a fixed recovery record.

Interactive startup records graphics, save loading, controls, accessibility,
audio, terminal, renderer, and clock results. SIGINT, SIGTERM, SIGHUP, and
SIGQUIT request orderly shutdown. The main loop then commits the campaign,
restores the terminal and signal handlers, closes subsystems, and records the
fixed stop result.

## Automated clean-machine checklist

`make test-release-readiness` runs a 36,000-update native replay in a fresh
private directory. It checks exact directory/file permissions, bounded-log
grammar, loading a valid save beside an incomplete atomic-write temporary,
SIGTERM followed by an exact durable reload, invariants after every update,
four canonical codec round trips, and two atomic disk round trips. The locked
result is 571 world updates, 35,429 encounter updates, 15 mode transitions,
and CRC `62636da9`.

`make test-package` additionally:

1. validates the declared ELF header, loader, hardening, library allowlist,
   stripped state, and absence of private build paths;
2. extracts only safe regular archive members;
3. makes the installation and an unrelated working directory read-only;
4. starts version, self-test, graphics, audio, campaign-route, and readiness
   commands under a minimal environment;
5. proves neither read-only tree changes and only the private XDG root gains
   the two expected readiness files; and
6. removes the extracted installation and proves the save and log bytes remain
   unchanged.

The package replay is the release-blocking clean-machine checklist. A physical
release review still opens the game in a Kitty-graphics terminal, confirms
keyboard/controller prompts and audio-device fallback, sends SIGTERM during
play, restarts into the committed campaign, and verifies that uninstalling and
re-extracting the archive preserves that campaign.
