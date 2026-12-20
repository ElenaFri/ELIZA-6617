# Changelog

## v1.0.0

First stable release of **ELIZA 6617** — a C17 restoration of Joseph Weizenbaum's
1966 ELIZA.

### Core
- Deterministic engine: tokeniser, ranked keystack, decomposition (wildcards,
  counts, literals, `(* …)` sets, `(/TAG)` classes), reassembly (`NEWKEY`, `=`,
  `PRE`, round-robin), bounded `MEMORY`, and the `NONE` fallback.
- The historical DOCTOR script is reproduced **byte-for-byte** against the 1966
  CACM conversation (the fidelity gate).
- `core` / `ext` separation enforced by a link-time gate.

### Interface
- Interactive POSIX terminal: banner, REPL, commands (`/help`, `/version`,
  `/script`, `/reset`, `/quit`, plus `/trace`, `/debug`, `/rules`, `/stats`),
  and clean `SIGINT`/`SIGTERM`/EOF handling.
- Freestanding WebAssembly build with a self-contained web page, deployed to
  GitHub Pages on every push and installable as a PWA.

### Extensions (non-historical, kept separate from the core)
- Enriched scripts in English, French, and Russian (two versions × three
  languages).
- UTF-8 tokenisation; a bounded, transient `LAST` context marker; feminine
  ELIZA with gender-aware French and gender-neutral Russian phrasings.

### Quality
- Warning-free on GCC and Clang (`-Wall -Wextra -Wpedantic -Werror`).
- ASan + UBSan clean; Valgrind in CI; ~90% engine-library coverage.
- libFuzzer drivers for the script parser and `elz_session_respond`, which
  found and fixed two malformed-input bugs (integer overflow; a `MEMORY`
  decomposition NULL-deref).

Known limitations are listed in [`docs/10-known-limitations.md`](docs/10-known-limitations.md).
