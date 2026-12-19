# ELIZA 6617 — Technical Specification

> **Status:** Draft 1.0 — Phase 1 deliverable (Research & specifications)
> **Standard:** C17 · **Platform:** Linux / POSIX · **Toolchain:** GCC / Clang + Make
> **License:** GPL-3.0-or-later (project) — see [`06-licensing.md`](06-licensing.md)

This document is the master specification for **ELIZA 6617**, a C17 restoration of
Joseph Weizenbaum's 1966 ELIZA conversational program. It is the single source of
truth that ties together the detailed sub-specifications:

| Document | Scope |
|---|---|
| [`01-eliza-engine.md`](01-eliza-engine.md) | The conversational algorithm: tokenizing, keywords, decomposition, reassembly, memory. |
| [`02-script-format.md`](02-script-format.md) | Storage format for scripts (historical + extended), formal grammar. |
| [`03-architecture.md`](03-architecture.md) | C project structure, modules, the `core` / `ext` split, public API, memory model. |
| [`04-coding-conventions.md`](04-coding-conventions.md) | C coding standards, naming, error handling. |
| [`05-testing.md`](05-testing.md) | Test strategy, the golden-transcript fidelity gate, sanitizers, CI. |
| [`06-licensing.md`](06-licensing.md) | License constraints of the sources and scripts reused. |
| [`07-roadmap.md`](07-roadmap.md) | Milestones, acceptance criteria, task tracking. |
| [`08-webassembly.md`](08-webassembly.md) | WebAssembly build and web (GitHub Pages) deployment. |
| [`references.md`](references.md) | Primary and secondary sources. |

---

## 1. Purpose and philosophy

ELIZA 6617 is a **software restoration** first and a toy chatbot second. The goal
is a faithful, auditable reproduction of the ELIZA engine and its DOCTOR script as
published by Weizenbaum in *Communications of the ACM*, January 1966, running as a
modern POSIX terminal application — and then, strictly separately, a sandbox for
modern experiments built on top of that engine.

Two principles govern every technical decision:

1. **Historical fidelity is a hard requirement, not an aspiration.** The engine
   must reproduce the reference conversation from the 1966 CACM paper *exactly*,
   verified by an automated test. Fidelity is a build gate (see §7).
2. **Modern extensions must never contaminate the historical core.** This is
   enforced structurally, not by convention alone: the historical engine lives in
   a `core` module that is forbidden — at the build-graph level — from depending on
   the `ext` (extended) module. See [`03-architecture.md`](03-architecture.md).

The project name is a tribute: **66** for 1966 (ELIZA's birth) and **17** for 2017.

---

## 2. Scope

### 2.1 In scope (v1.0)

- A reusable C17 engine library implementing the 1966 ELIZA algorithm.
- A loader/parser for the historical Lisp-like script format.
- The canonical DOCTOR script, transcribed verbatim and embedded in the binary.
- An interactive POSIX terminal application (REPL) with slash-commands and clean
  signal handling.
- Extended, opt-in features (external scripts, localized scripts, UTF-8, tracing,
  stats) built in a separate module. Conversation transcripts/session state are not
  persisted in v1.0 for privacy.
- A test suite whose centrepiece is a golden-transcript fidelity gate.
- Portability across Linux with both GCC and Clang, validated under
  AddressSanitizer, UndefinedBehaviorSanitizer, and Valgrind.

### 2.2 Out of scope (v1.0)

- Machine learning, statistical NLP, or any non-rule-based behaviour.
- Networking, GUI, or persistence of conversation history/session state.
- Bit-exact emulation of the IBM 7094 / CTSS runtime (we reproduce *observable
  behaviour*, not instruction-level timing or the MAD-SLIP memory layout).
- Windows/macOS support as a guarantee (code stays POSIX-clean and should port,
  but only Linux is a tested target for v1.0).

---

## 3. The three framing decisions

The roadmap raised three questions that must be settled before any engine code is
written. These are the specification's load-bearing decisions.

### 3.1 Which exact ELIZA do we reproduce?

**Decision: target the ELIZA described in the CACM January 1966 paper, running the
DOCTOR script printed in that paper's appendix.**

Rationale and supporting references:

- The 1966 CACM paper is the canonical, citable description of the algorithm and
  the only version with a *published reference conversation* we can test against.
- The DOCTOR script is transcribed verbatim from the CACM appendix (see
  [`02-script-format.md`](02-script-format.md) and `scripts/doctor.eliza`).
- **Reference oracle:** Anthony Hay's C++ reconstruction (public domain, CC0) is a
  well-documented, executable implementation of exactly this version and reproduces
  the CACM conversation. We use it as an oracle to generate additional golden
  transcripts beyond the single published dialogue.
- **Ground-truth tie-breaker:** the original MAD-SLIP source code, rediscovered in
  the MIT archives in 2021 and released under CC0 (the "ELIZA Reanimated" work),
  is the authority for resolving ambiguities in the paper. Note it is a *slightly
  earlier* version than the 1966 paper; where it diverges from the published 1966
  behaviour, the **1966 paper wins** for our fidelity target. Divergences we
  discover are documented, not silently adopted.

We explicitly do **not** target the many later derivatives (Cosell's Lisp, the
1977 Creative Computing BASIC, the Emacs `doctor`, etc.); they diverge from the
original and would compromise the restoration goal.

### 3.2 What belongs to the engine vs. the DOCTOR script?

This boundary is the backbone of the architecture. The engine is a fixed,
script-agnostic interpreter; the script is pure data.

| Concern | Belongs to the **engine** (`core`) | Belongs to the **script** (data) |
|---|---|---|
| Reading/normalising a line of input | ✅ | |
| Tokenising into words, punctuation handling | ✅ | |
| Looking words up, building the ranked keystack | ✅ (mechanism) | keyword list + ranks (data) |
| Applying word substitutions (e.g. I↔YOU) | ✅ (mechanism) | substitution pairs (data) |
| Matching decomposition patterns (`0`, `(* …)`, `(/TAG)`) | ✅ | the patterns themselves |
| Cycling reassembly rules round-robin | ✅ | the reassembly templates |
| `NEWKEY`, `=KEYWORD` redirection, `PRE` | ✅ (mechanism) | which rules use them |
| The MEMORY mechanism (push/pop queue) | ✅ (mechanism) | which keyword triggers it (`MY`) + templates |
| Fallback when no keyword matches | ✅ (mechanism) | the `NONE` responses |
| Tag/DLIST classes (e.g. `FAMILY`, `BELIEF`) | ✅ (mechanism) | class membership (data) |
| The greeting / opening line | ✅ (prints it) | the text |

Consequence: swapping `doctor.eliza` for another script changes *all* observable
personality with zero engine changes. This is Weizenbaum's own central claim — "a
script is data; it is not part of the program itself" — and we treat it as an
architectural invariant.

### 3.3 How do we verify the C version reproduces expected responses?

**Decision: a deterministic golden-transcript test is the primary fidelity gate.**

- The engine is **fully deterministic**: reassembly selection is strict round-robin
  (per-rule counters), the memory queue is FIFO, and there is **no RNG anywhere in
  `core`**. Identical input sequences always produce identical output. This makes
  byte-for-byte transcript comparison possible.
- **Golden corpus:**
  1. The published CACM 1966 conversation (the canonical fidelity test — see
     [`05-testing.md`](05-testing.md), reproduced in `tests/golden/cacm-1966.txt`).
  2. Additional transcripts generated from the reference oracle (Hay's
     implementation) to exercise keywords and rules not covered by the paper.
  3. Hand-authored edge-case transcripts (empty input, punctuation, unknown words,
     memory recall, `NEWKEY` fall-through, `=`-redirection, `PRE`).
- A test harness feeds each transcript's user turns to the engine and asserts the
  responses match exactly. Any mismatch fails the build.
- Unit tests cover each engine stage in isolation (tokenizer, keystack ordering,
  decomposition matcher, reassembly, memory) so failures localise quickly.

See [`05-testing.md`](05-testing.md) for the full strategy.

---

## 4. Functional requirements

Requirement IDs are referenced from the roadmap and tests.

### 4.1 Engine (`core`)

- **F-ENG-01** Read a line of user input (UTF-8 bytes; historical mode folds to the
  ASCII uppercase working alphabet).
- **F-ENG-02** Normalise input: uppercase, collapse whitespace, strip/relocate
  punctuation per the historical rules (delimiters split the sentence).
- **F-ENG-03** Tokenise normalised input into words.
- **F-ENG-04** Detect keywords and build a keystack ordered by rank (desc), ties
  broken by first appearance (left-to-right).
- **F-ENG-05** Apply word substitutions while preserving the originating keyword's
  rank and rules.
- **F-ENG-06** Match decomposition rules in declared order, supporting: literal
  words, `0` (0+ word wildcard), `n` (exactly *n* words), `(* a b …)` inline
  synonym sets, and `(/TAG …)` DLIST class matches.
- **F-ENG-07** Select reassembly rules round-robin per decomposition rule.
- **F-ENG-08** Support control reassemblies: `NEWKEY`, `(=KEYWORD)` redirection,
  and `PRE (…) (=KEYWORD)` pre-transformation.
- **F-ENG-09** Implement the MEMORY mechanism: when the memory-trigger keyword
  fires, push a transformed copy of the input onto a bounded FIFO; when no keyword
  is found, optionally emit a memory response instead of a `NONE` response.
- **F-ENG-10** Emit a `NONE` fallback response (round-robin) when no keyword
  applies and no memory response is produced.
- **F-ENG-11** Produce the script's greeting on session start.
- **F-ENG-12** Be deterministic: no RNG; reproducible across runs and platforms.

### 4.2 Script subsystem

- **F-SCR-01** Parse the historical Lisp-like script format
  ([`02-script-format.md`](02-script-format.md)), including comments (`;`).
- **F-SCR-02** Report parse errors with line/column and a human-readable message;
  never crash on malformed input.
- **F-SCR-03** Validate referential integrity (every `=KEYWORD` redirect resolves;
  every `(/TAG)` is populated) and warn on dangling references.
- **F-SCR-04** Provide the DOCTOR script embedded in the binary so `./eliza` runs
  with no external files.
- **F-SCR-05** (ext) Load an alternative script from a file path.

### 4.3 Terminal application (`cli`)

- **F-CLI-01** Display an ELIZA 6617 banner and a retro text interface.
- **F-CLI-02** Run a read-eval-print loop; print the greeting first.
- **F-CLI-03** Commands: `/help`, `/quit`, `/version`, `/script`, `/reset`.
- **F-CLI-04** Handle `SIGINT`/`SIGTERM`/EOF (Ctrl-D) gracefully (clean exit, no
  leaks, restore terminal state).
- **F-CLI-05** (ext) Commands: `/debug`, `/trace`, `/rules`, `/stats`.

### 4.4 Extended features (`ext`, opt-in)

- **F-EXT-01** External script support and a French DOCTOR script.
- **F-EXT-02** UTF-8 handling for extended scripts/interfaces.
- **F-EXT-03** Tracing/debugging of the match pipeline (`/trace`, `/debug`).
- **F-EXT-04** Rule inspection (`/rules`) and runtime statistics (`/stats`).
- **F-EXT-05** Optional richer short-term context in extended scripts via the
  `LAST` response-template marker. Context is bounded and transient; historical
  script behavior must remain unchanged. See [`09-context-research.md`](09-context-research.md).

---

## 5. Non-functional requirements

- **N-01 Portability:** POSIX.1-2008 only; no GNU/BSD-specific APIs in `core`.
  Compiles clean with `-std=c17 -Wall -Wextra -Wpedantic` on GCC and Clang.
- **N-02 Memory safety:** Zero leaks and zero sanitizer findings on the full test
  suite under ASan+UBSan and under Valgrind.
- **N-03 Robustness:** No crash, hang, or UB on arbitrary byte input, pathological
  lengths, deeply/incorrectly nested scripts, or truncated scripts.
- **N-04 Determinism:** See F-ENG-12; required for the fidelity gate.
- **N-05 Dependencies:** `core` and `cli` depend on the C standard library only.
  `ext` may use additional POSIX APIs but no third-party libraries in v1.0.
- **N-06 Resource bounds:** Bounded memory for arbitrarily long live sessions,
  including the historical memory queue and the 255-byte short-term context
  (see [`01-eliza-engine.md`](01-eliza-engine.md) and
  [`09-context-research.md`](09-context-research.md)). Conversation history is not
  persisted.
- **N-07 Build hygiene:** Reproducible `make` build; separate debug/release/asan
  targets; out-of-tree object files.

---

## 6. Key technical decisions (summary)

| Topic | Decision | Notes |
|---|---|---|
| Language standard | C17 | As per roadmap. |
| Compilers | GCC and Clang | Both are CI gates. |
| Build system | Make | Hand-written, non-recursive Makefile. |
| Initial dependencies | libc only (`core`, `cli`) | No third-party libs in v1.0. |
| Interface | POSIX terminal REPL | Line-oriented; no curses dependency required. |
| Memory management | Arena/region allocator for script data; bounded runtime state | "Allocation dynamique contrôlée." See [`03`](03-architecture.md). |
| Randomness | None in `core` (deterministic) | Optional, seeded, ext-only. |
| Namespaces | `core` (historical) vs `ext` (extended), separate static libs | Build graph forbids `core → ext`. |
| Script format | Verbatim historical Lisp-like S-expressions | Parsed at load; DOCTOR embedded via codegen. |
| Tests | Custom minimal C harness + golden transcripts | libc-only; see [`05`](05-testing.md). |
| Quality | `-Wall -Wextra -Wpedantic`, ASan, UBSan, Valgrind, GitHub Actions | |
| Web target | Freestanding `wasm32` (clang + wasm-ld), no runtime | Tiny module + inline JS loader; auto-deployed to Pages. See [`08`](08-webassembly.md). |
| Documentation | Markdown under `docs/` | This set. |

### Proposed improvements over the initial plan

These are additions I recommend beyond the roadmap as written; each is justified:

1. **Compile-time embedding of the DOCTOR script** (`F-SCR-04`) via a tiny
   `bin2c`-style codegen step, so the historical binary is self-contained and the
   fidelity test needs no filesystem. External scripts remain supported in `ext`.
2. **Structural enforcement of the `core`/`ext` split** by compiling them into
   separate static libraries with a one-way dependency, turning the roadmap's
   "two namespaces" recommendation into a guarantee the build can verify.
3. **Determinism as a first-class requirement** (`N-04`) to make the fidelity gate
   possible; any "variety" features live in `ext` behind an explicit seed.
4. **A reference-oracle-driven golden corpus** (§3.3) so coverage extends well
   beyond the single published dialogue.
5. **An arena allocator for immutable script data**, which collapses the lifetime
   of thousands of small nodes into a single free and eliminates a whole class of
   leak/UAF bugs.

---

## 7. Acceptance criteria for v1.0

The release is acceptable when **all** hold:

1. **Fidelity:** `tests/golden/cacm-1966.txt` is reproduced byte-for-byte by the
   embedded DOCTOR script.
2. **Coverage:** Every DOCTOR keyword is exercised by at least one golden or unit
   test; every engine control path (`NEWKEY`, `=`, `PRE`, memory push/pop, `NONE`)
   is covered.
3. **Cleanliness:** `make` with `-Wall -Wextra -Wpedantic` is warning-free on GCC
   and Clang.
4. **Safety:** The full suite passes under ASan+UBSan and reports zero leaks under
   Valgrind.
5. **Robustness:** Fuzz/edge-case tests (empty input, binary input, malformed and
   truncated scripts, very long sessions) pass without crash, hang, or UB.
6. **Separation:** The build proves `core` links without `ext`.
7. **Docs:** README, architecture, script format, install instructions, and
   example conversations are complete; `v1.0.0` tag and Release published.

---

## 8. Glossary

- **Keyword** — a word the script marks as significant, carrying a numeric **rank**.
- **Keystack** — the rank-ordered set of keywords found in the current input.
- **Substitution** — a script-declared word replacement (e.g. `YOU → I`) applied to
  the working text while keeping the originating keyword's rules.
- **Decomposition rule** — a pattern (literals + wildcards + sets + tags) that
  splits the input into numbered components.
- **Reassembly rule** — a template that builds a response from those components.
- **DLIST / tag** — a named class of words (e.g. `FAMILY`) usable in decomposition.
- **MEMORY** — the mechanism that stores transformed inputs for later recall when no
  keyword is found.
- **NONE** — the keyword whose reassemblies are the contentless fallbacks.
- **`core` / `ext`** — the historical engine vs. the modern-extensions module.
