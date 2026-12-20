# 10 — Known Limitations

> Honest list of what ELIZA 6617 does **not** do, as of v1.0. None of these affect
> the historical fidelity gate (the 1966 CACM DOCTOR conversation is reproduced
> byte-for-byte); they concern the engine's scope and the non-historical extensions.

## Engine

- **No learning or real understanding.** This is the 1966 keyword/decomposition/
  reassembly design on purpose — pattern substitution, not comprehension.
- **Deterministic, bounded state.** The memory FIFO holds at most 24 items and the
  transient `LAST` context is capped at 255 bytes and one antecedent. Long
  conversations stay bounded (tested to 15 000 turns) but ELIZA cannot recall
  arbitrarily far back.
- **Oversized tokens/lines are clamped**, not grown unbounded, to keep memory fixed.
- **Numbers in scripts saturate at `INT_MAX`** rather than overflowing; absurd ranks
  or reassembly indices are accepted and simply never match.

## Language / scripts

- **No morphological engine.** Nouns are not declined or conjugated dynamically.
  French and Russian scripts recognise inflected forms by listing them as keyword
  aliases, and reassemblies are written to avoid agreement where possible.
- **Gender of the patient is unknown.** ELIZA speaks of herself in the feminine, and
  replies to the patient avoid masculine-only adjectives: the French extended script
  lists feminine emotion forms and uses gender-neutral phrasings; the Russian script
  relies on impersonal/dative constructions and plural `вы` agreement, which are
  gender-neutral by nature.
- **Elision is not split.** `l'argent`, `d'amis` tokenise as single words, so some
  keywords are matched only in their bare form (`argent`, `amis`). This is why the
  French scripts prefer phrasings that expose the bare noun.
- **Case folding covers ASCII, Latin-1 accents, and Russian Cyrillic only.** Other
  alphabets are treated byte-wise (tokenised, not case-folded).

## Interface / platform

- **No session persistence.** Conversation text is never written to browser storage
  or local files — a deliberate privacy decision (see
  [`09-context-research.md`](09-context-research.md)), not an oversight.
- **POSIX terminal only.** The CLI uses `sigaction` and line-based (canonical) input;
  it targets Linux/POSIX and is built strictly as C17 (`-Wall -Wextra -Wpedantic
  -Werror`, GCC and Clang). No Windows console port.
- **WebAssembly build needs `clang` + `wasm-ld`.** The native build only needs
  GCC **or** Clang and Make.

## Verification gaps (tracked)

- **MAD-SLIP cross-check pending.** A handful of selection details are tuned to the
  CACM transcript and flagged `[FIDELITY]` in `engine.c`; they are to be confirmed
  against the recovered MAD-SLIP source (does not affect the byte-exact CACM gate).
- **Valgrind runs in CI**, not necessarily in every local dev environment; ASan +
  UBSan are the local gate (`make asan`).
