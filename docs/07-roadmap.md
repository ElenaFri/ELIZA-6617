# 07 — Roadmap and Milestones

> The delivery plan, restructured from the original roadmap with acceptance criteria
> and cross-references to requirements (see [`specification.md`](specification.md) §4)
> and the other specs. Checkboxes track progress.

## Milestone status

| # | Milestone | Deliverable | Gate |
|---|---|---|---|
| 0 | Research & specifications | `docs/*` (this set) | Specs reviewed & accepted |
| 1 | Project foundation | Compilable, structured, testable C project | `make` + `make test` run |
| 2 | ELIZA core | Working conversational engine | Unit tests green |
| 3 | DOCTOR script | Reproduces historical conversations | **`cacm-1966.txt` byte-exact** |
| 4 | Terminal interface | Interactive CLI app | REPL + commands + signals |
| 5 | Modern extensions | Experimental platform on the engine | Context tests green; `core-only` links |
| 6 | Quality & portability | Stable, portable version | ASan/UBSan/Valgrind clean, CI green |
| 7 | Release 1.0 | Published v1.0.0 | All acceptance criteria (spec §7) |

---

## Milestone 0 — Research & specifications ✅

- [x] Study Weizenbaum's description (CACM 1966) — see [`01`](01-eliza-engine.md),
      [`references.md`](references.md).
- [x] Study Anthony Hay's reconstruction (behaviour oracle) — see
      [`05`](05-testing.md) §3, [`06`](06-licensing.md).
- [x] Identify differences original vs. reimplementations — version decision in
      [`specification.md`](specification.md) §3.1.
- [x] Study how the DOCTOR script works — [`01`](01-eliza-engine.md).
- [x] Document decomposition/reassembly rules — [`01`](01-eliza-engine.md) §4–5,
      [`02`](02-script-format.md).
- [x] Define features to reproduce — [`specification.md`](specification.md) §4.
- [x] Identify licence constraints — [`06-licensing.md`](06-licensing.md).
- [x] Write a first technical specification — this set.
- [ ] **Open items to verify during Milestone 2/3** (flagged ⚠️ in
      [`01`](01-eliza-engine.md)): exact punctuation/delimiter semantics; memory queue
      capacity; the exact deterministic memory-vs-`NONE` selection; the original
      `HASH` behaviour if needed for bit-exact fidelity.

## Milestone 1 — Project foundation ✅

- [x] Lay out the tree per [`03-architecture.md`](03-architecture.md) §2.
- [x] Adopt the conventions in [`04-coding-conventions.md`](04-coding-conventions.md)
      (`.clang-format` added).
- [x] Write the `Makefile` ([`03`](03-architecture.md) §6) with `all/debug/asan/
      test/core-only/valgrind/embed/clean` targets.
- [x] Wire up GCC and Clang builds (GCC validated locally; Clang covered in CI).
- [x] Enable `-Wall -Wextra -Wpedantic` (and `-Werror` in CI).
- [x] Configure ASan + UBSan builds (`make asan`).
- [x] Stand up the minimal C test harness ([`05`](05-testing.md) §1).
- [x] Keep `LICENSE`; add SPDX headers ([`06`](06-licensing.md) §5).
- [x] Expand the README (build/run/status).
- **Gate:** an empty-but-wired project where `make` and `make test` succeed. **Met.**

Foundation delivered so far: public headers (`include/eliza/`), a tested region
allocator (`src/core/arena.c`), version/status strings, the build-time
script-embedding pipeline (`tools/bin2c.c` → `build/gen/scripts_embedded.c`), an
`ext` placeholder library, a minimal `cli` (`./eliza`), a header-only test harness
with 3 unit suites, the `core-only` separation gate, and a GitHub Actions workflow.
The deeper `core` modules listed in [`03`](03-architecture.md) §2 (tokenizer,
parser, keystack, decompose, reassemble, memory, engine) are intentionally deferred
to Milestone 2.

## Milestone 2 — ELIZA core (F-ENG-*) ✅

- [x] Input reading + normalisation (F-ENG-01/02) — `engine.c` scan.
- [x] Tokenizer (F-ENG-03).
- [x] Keyword recognition + ranking + substitution (F-ENG-04/05).
- [x] Decomposition matcher (F-ENG-06) — wildcard/count/literal/set/tag with backtracking.
- [x] Reassembly + control constructs (F-ENG-07/08) — `NEWKEY`, `=`, `PRE`, round-robin.
- [x] MEMORY mechanism (F-ENG-09) — bounded FIFO.
- [x] `NONE` fallback + round-robin (F-ENG-10, F-ENG-07).
- [x] Greeting (F-ENG-11); error/empty-input handling (N-03).
- [x] Determinism (F-ENG-12) — no RNG.
- **Gate:** unit tests green (`test_parser`, `test_engine`), build warning-free. **Met.**

Also delivered: the `sexpr` reader, the immutable script model, and the
`elz_script_parse` / `elz_session_*` public API; the engine is wired into the
native CLI (`./eliza` converses) and the WebAssembly binding.

## Milestone 3 — DOCTOR script (F-SCR-*) ✅ 

- [x] Transcribe the historical script to `scripts/doctor.eliza` (verbatim, CC0).
- [x] Define/confirm the storage format ([`02`](02-script-format.md)).
- [x] Implement script loading + validation (F-SCR-01/02/03) — basic validation;
      hardening (strict mode, richer diagnostics) can continue.
- [x] Verify keyword priorities, decomposition, reassembly, transformations.
- [x] **Reproduce Weizenbaum's reference dialogue — byte-for-byte** (`test_engine.c`).
- [x] Resolve and document the ⚠️ open items from Milestone 0 (see note below).
- [x] Embed the script at build time (F-SCR-04, `make embed`).
- **Gate:** the CACM 1966 conversation (`tests/golden/cacm-1966.txt`) reproduced
      byte-for-byte by the embedded DOCTOR script. **Met** (spec §7.1).

Resolved ⚠️ fidelity details (confirmed against the CACM transcript; to be
double-checked against the MAD-SLIP source — all flagged `[FIDELITY]` in
`engine.c`): delimiters are `, . ! ?` **and the word `BUT`**; the memory FIFO
cursor starts at the last transform; an empty keystack prefers a memory recall
over `NONE`. Remaining M3 polish (optional): file loading via `/script`, strict
validation mode, and documenting any divergences from the original beyond CACM.

## Milestone 4 — Terminal interface (F-CLI-*) ✅

- [x] ELIZA 6617 banner + retro TUI (F-CLI-01) — `cli/banner.c`.
- [x] REPL with clean input handling (F-CLI-02) — `cli/repl.c` (trim, empty-line
      skip, prompt).
- [x] `/help`, `/quit` (+`/exit`), `/version`, `/script`, `/reset` (F-CLI-03) —
      `cli/commands.c`; plus `--version` / `--help` flags.
- [x] Clean `SIGINT`/`SIGTERM`/EOF handling (F-CLI-04) — `cli/signals.c`
      (`sigaction`, no `SA_RESTART`); SIGINT returns to a fresh prompt, SIGTERM/EOF
      exit cleanly. The REPL is line-based (canonical mode), so no terminal state
      needs restoring.
- **Gate:** interactive app usable end-to-end (verified); all exit paths free the
      session and script; command dispatcher unit-tested (`test_commands`) and
      ASan/UBSan-clean. **Met.**

## Milestone 5 — Modern extensions (F-EXT-*) ✅

- [x] External script support (F-EXT-01) — `elz_ext_load_script_file`
      (`src/ext/script_loader.c`) + `./eliza --script FILE`.
- [x] Enriched English vocabulary — `scripts/doctor-extended.eliza`, a
      non-historical superset (bigger emotion sets + FAMILY class; new keywords
      WORK/FRIEND/LOVE/HATE/MONEY/SLEEP/SCHOOL/LONELY). No engine change — pure data.
- [x] Observability commands (F-EXT-03/04): `/trace` (which keyword /
      decomposition / reassembly fired), `/debug` (normalised tokens + ranked
      keystack), `/rules` (dump the active script's keyword table), `/stats`
      (turns, memory depth, keyword count). Backed by a new engine introspection
      API (`elz_session_trace/turns/memory_count/last_tokens/keystack/script`,
      `elz_script_keyword_count/info`) — observability only, no behaviour change
      and freestanding-safe, so the web demo offers the same commands.
- [x] UTF-8 handling (F-EXT-02) — high-bit bytes stay within tokens and
      `elz_fold()` upper-cases Latin-1 accents and Russian Cyrillic (`а..я`, `ё`);
      the hyphen also joins French forms (peut-être). The historical ASCII script
      is folded exactly as before, so the CACM fidelity gate is unaffected.
- [x] French scripts (F-EXT-01) for **both** versions: `scripts/doctor-fr.eliza`
      (French counterpart of the original DOCTOR) and
      `scripts/doctor-extended-fr.eliza` (counterpart of the extended script,
      with larger emotion sets, a bigger FAMILLE class, and TRAVAIL/AMI/AMOUR/
      HAINE/ARGENT/SOMMEIL/ÉCOLE/SOLITUDE). Both reflect je↔vous / possessifs,
      handle émotions, famille, croyances, oui/non/pourquoi, mémoire — proving
      the engine is language-neutral. Known refinements: elision (j'/m'/c'),
      gender/number agreement, verb inversion.
- [x] Russian scripts for **both** versions: `scripts/doctor-ru.eliza` and
      `scripts/doctor-extended-ru.eliza`, with Cyrillic input case folding and
      localized CLI messages.
- [x] **Language toggle (web):** the demo exposes *version* as a menu and
      *language* (EN/FR/RU) as a visible segmented toggle. The active script is
      version × language; the WASM reports each script's stable version name and
      2-letter `lang` code (`elz_wasm_script_lang`), and the page derives the
      available choices from that data.
- [x] Conversation history + session save/restore explicitly excluded from v1.0
      (privacy decision: chat text is not retained in browser storage or local files;
      see [`09-context-research.md`](09-context-research.md)).
- [x] Richer context handling — bounded, transient `LAST` context marker in reply
      templates, exercised by the English, French, and Russian extended scripts.
      Historical DOCTOR does not use this extension; the CACM fidelity test remains
      byte-exact.
- **Gate:** `make core-only` still links (separation preserved,
      [`03`](03-architecture.md) §1) — **verified**; historical golden test
      unchanged (the enriched vocabulary lives only in the external script).

## Milestone 6 — Quality & portability (N-*) ✅

- [x] Test on Linux, with GCC and with Clang — both build and pass the suite with
      `-Wall -Wextra -Wpedantic -Werror`; CI runs the `{gcc, clang}` matrix.
- [x] Valgrind leak-clean — CI `valgrind` job over the suite; locally ASan + UBSan
      (`make asan`) are the equivalent gate and are clean (Valgrind not installed in
      every dev environment).
- [x] Malformed-input, long-conversation, incomplete-script tests
      ([`05`](05-testing.md) §4) — `test_errors` (malformed scripts), `test_edge`
      (edge inputs + a 15 000-turn bounded-memory conversation), `test_faults` (OOM).
- [x] Fuzzing — `tests/fuzz/` libFuzzer drivers for the parser and
      `elz_session_respond` (`make fuzz`), wired into CI as a bounded smoke run.
      **This surfaced and fixed two real parser bugs on malformed input** (a signed
      integer overflow in number parsing and a NULL-deref crash on a list inside a
      `MEMORY` decomposition); both are now regression-tested in `test_errors`.
- [x] POSIX portability review (N-01) — `core` is pure C17 (freestanding-capable,
      no POSIX, no GNU extensions); the CLI adds only documented POSIX (`sigaction`,
      canonical stdio); the sole compiler attribute is wasm-only (`#ifdef __wasm__`).
      Clean under `-Wpedantic` on both GCC and Clang.
- [x] Document known limitations — [`10-known-limitations.md`](10-known-limitations.md).
- [x] GitHub Actions CI ([`05`](05-testing.md) §7) — `{gcc, clang}` × build/test/
      core-only/ASan+UBSan, plus Valgrind, coverage (Codecov), and a bounded fuzz job.
- **Gate:** CI matrix green; sanitizers/Valgrind clean — **confirmed on push.**

## Milestone 7 — Release 1.0 — ready to tag

- [x] Finalise README (concise) with a terminal screenshot
      (`media/eliza-6617-demo-fr.png`) + demo video (`media/eliza-6617-demo-fr.mp4`).
- [x] Document architecture ([`03`](03-architecture.md)), script format
      ([`02`](02-script-format.md)), example conversations
      ([`examples.md`](examples.md)), and install steps (`make install`; README).
- [x] Version bumped to **1.0.0** (`include/eliza/version.h`); `CHANGELOG.md` added.
- [ ] Tag `v1.0.0` and publish the GitHub Release — manual step on the release
      commit: `git tag -a v1.0.0 -m "ELIZA 6617 1.0.0"`, then draft the Release
      from `CHANGELOG.md`.
- **Gate:** all acceptance criteria in [`specification.md`](specification.md) §7 —
      met except the final tag/publish action above.

---

## Cross-cutting infrastructure

### Web demo (WebAssembly) — live from Milestone 1

- [x] Freestanding `wasm32` build target (`make wasm`) — clang + wasm-ld, no runtime.
- [x] Forward-compatible JS↔WASM binding (`src/wasm/`), validated natively
      (`tests/unit/test_wasm_api.c`).
- [x] Minimal self-contained web page (`web/index.html`).
- [x] Auto-build + deploy to GitHub Pages on every push
      (`.github/workflows/pages.yml`).
- [x] Point the page at the real engine (the binding drives the deterministic
      engine over the embedded DOCTOR script; ABI unchanged).

See [`08-webassembly.md`](08-webassembly.md). The browser build tracks the native
engine automatically: only `elz_wasm_respond()` changes at Milestone 2.

---

## Critical path

`M0 (specs) → M1 (foundation) → M2 (engine) → M3 (fidelity gate)` is the spine; M3's
byte-exact reproduction is the project's defining success criterion. M4 can proceed
in parallel with late M2/M3. **M5 must not start until M3's gate is green** (spec
principle: extensions never precede a validated historical core).
