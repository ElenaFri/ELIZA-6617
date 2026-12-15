# 03 — Architecture

> C17 structure, module boundaries, the `core`/`ext` separation, the public API, and
> the memory model. Companion to [`01`](01-eliza-engine.md) (algorithm) and
> [`02`](02-script-format.md) (data).

## 1. Layering

Four layers, with a strict one-way dependency rule:

```
            ┌──────────────────────────────────────────┐
            │  cli  (terminal app: REPL, commands)      │
            └───────────────┬───────────────┬──────────┘
                            │               │
                    depends on          may depend on
                            │               │
                     ┌──────▼─────┐   ┌──────▼─────┐
                     │   core     │◄──┤    ext     │
                     │ historical │   │  extended  │
                     │  engine    │   │  features  │
                     └──────┬─────┘   └────────────┘
                            │
                     ┌──────▼─────┐
                     │   libc     │
                     └────────────┘
```

**The load-bearing rule (realises the roadmap's two-namespaces recommendation):**

> `core` depends only on libc. `core` **must not** depend on `ext`. `ext` may depend
> on `core`. `cli` depends on `core` and (optionally, behind build flags) `ext`.

This is enforced structurally, not by discipline:

- `core` and `ext` compile to **separate static libraries**, `libeliza_core.a` and
  `libeliza_ext.a`.
- The build has a target that links a minimal program against `libeliza_core.a`
  **alone**; if any `core` object references an `ext` symbol, that link fails. CI runs
  it (see [`05-testing.md`](05-testing.md)), so the separation can never silently rot.
- Symbol prefixes make the boundary legible: `elz_` for public API, `elz_core_*`
  internal to core, `elz_ext_*` internal to ext.

---

## 2. Directory layout

```
eliza-6617/
├── Makefile
├── README.md
├── LICENSE
├── .github/workflows/ci.yml
├── docs/                      # this specification set
├── include/
│   └── eliza/
│       ├── eliza.h            # public engine API (stable)
│       └── version.h          # ELIZA_6617_VERSION_*
├── src/
│   ├── core/                  # HISTORICAL — libc only, deterministic
│   │   ├── arena.c/.h         # region allocator for script data
│   │   ├── sexpr.c/.h         # S-expression tokenizer/reader
│   │   ├── script.c/.h        # in-memory script model (02 §9)
│   │   ├── parser.c/.h        # script text -> script model + validation
│   │   ├── tokenizer.c/.h     # user input normalise + tokenise (01 §2)
│   │   ├── keystack.c/.h      # keyword scan + ranking + substitution (01 §3)
│   │   ├── decompose.c/.h     # decomposition matcher (01 §4)
│   │   ├── reassemble.c/.h    # reassembly + control constructs (01 §5)
│   │   ├── memory.c/.h        # MEMORY queue + NONE fallback (01 §6)
│   │   └── engine.c/.h        # orchestration (01 §1) + public API impl
│   ├── ext/                   # EXTENDED — opt-in, may use more POSIX
│   │   ├── utf8.c/.h          # UTF-8 folding/matching (F-EXT-02)
│   │   ├── trace.c/.h         # pipeline tracing (/trace, /debug)
│   │   ├── rules.c/.h         # rule inspection (/rules)
│   │   ├── stats.c/.h         # runtime stats (/stats)
│   │   ├── history.c/.h       # conversation history
│   │   └── session.c/.h       # save/restore (F-EXT-05)
│   ├── cli/                   # TERMINAL APP
│   │   ├── main.c             # entry; arg parsing
│   │   ├── repl.c/.h          # read-eval-print loop
│   │   ├── commands.c/.h      # slash-commands (/help…)
│   │   ├── banner.c/.h        # ELIZA 6617 banner (F-CLI-01)
│   │   ├── term.c/.h          # terminal setup/teardown
│   │   └── signals.c/.h       # SIGINT/SIGTERM/EOF (F-CLI-04)
│   └── (scripts_embedded.c)   # GENERATED into build/gen/ from scripts/doctor.eliza
├── scripts/
│   ├── doctor.eliza           # historical English DOCTOR (verbatim, CC0)
│   └── doctor_fr.eliza        # extended French DOCTOR
├── tests/
│   ├── harness/               # minimal C test harness (libc only)
│   ├── unit/                  # per-module unit tests
│   ├── golden/                # transcript fixtures (cacm-1966.txt, …)
│   └── fuzz/                   # fuzz drivers + seed corpus
├── tools/
│   └── bin2c.c                # embeds a file as a C array (codegen)
└── build/                     # out-of-tree objects (git-ignored)
```

---

## 3. Public API (`include/eliza/eliza.h`)

Minimal, stable, C17, no global state — a session is an opaque handle. Proposed
surface (subject to refinement during Milestone 2):

```c
#ifndef ELIZA_H
#define ELIZA_H
#include <stddef.h>

typedef struct elz_script  elz_script;   /* parsed, immutable script   */
typedef struct elz_session elz_session;  /* one conversation's state   */

typedef enum {
    ELZ_OK = 0,
    ELZ_ERR_IO,       /* file read failure                 */
    ELZ_ERR_PARSE,    /* malformed script                  */
    ELZ_ERR_NOMEM,    /* allocation failure                */
    ELZ_ERR_INVALID   /* bad argument / invalid state      */
} elz_status;

/* --- Scripts ----------------------------------------------------------- */

/* The built-in, verbatim DOCTOR script. Never NULL; owned by the library. */
const elz_script *elz_script_builtin_doctor(void);

/* Parse a script from memory or a file. On ELZ_ERR_PARSE, 'err' (if non-NULL)
 * receives a human-readable "line:col: message". Caller owns *out on success. */
elz_status elz_script_parse(const char *text, size_t len,
                            elz_script **out, char *err, size_t errlen);
elz_status elz_script_load_file(const char *path,
                                elz_script **out, char *err, size_t errlen);
void       elz_script_free(elz_script *s);

/* --- Sessions ---------------------------------------------------------- */

elz_status  elz_session_create(const elz_script *s, elz_session **out);
void        elz_session_destroy(elz_session *s);

/* The greeting to print on start / after reset. Owned by the session. */
const char *elz_session_greeting(const elz_session *s);

/* Compute the reply to one line of input. *reply points to a session-owned
 * buffer valid until the next call on this session. Deterministic. */
elz_status  elz_session_respond(elz_session *s, const char *input,
                                const char **reply);

/* Clear conversation state (memory queue, round-robin cursors). */
void        elz_session_reset(elz_session *s);

#endif /* ELIZA_H */
```

Design choices:

- **Script vs. session split** lets one immutable script back many sessions and makes
  `/reset` a cheap session-only operation.
- **Caller-owned error buffer** avoids allocating on the failure path.
- **Session-owned reply buffer** keeps the hot path allocation-free after warm-up.
- **No varargs, no callbacks** in the core API; tracing hooks live in `ext` and are
  attached via a separate `ext` header so `core` stays dependency-free.

---

## 4. Memory model (N-02, N-06; "allocation dynamique contrôlée")

Two clearly separated lifetimes:

### 4.1 Script data — arena / region allocator

A parsed script is a large graph of small immutable nodes (keywords, rules, elements,
words). Managing each with its own `malloc`/`free` is error-prone and leak-prone.
Instead:

- All script nodes and interned strings are bump-allocated from an **arena** owned by
  the `elz_script`.
- `elz_script_free` frees the whole arena in O(1) — no graph walk, impossible to leak
  a node, impossible to double-free.
- The arena grows in page-sized blocks; it never moves live data (pointers stay
  stable), so nodes can point at each other freely.

### 4.2 Session data — bounded, reused buffers

- Per-session state: the memory FIFO (fixed capacity), round-robin cursors (one per
  rule — stored compactly), and a couple of reusable text buffers for the working
  sentence and the reply.
- Working buffers grow on demand to the longest line seen and are then reused, so the
  steady-state hot path performs **zero allocations**.
- Hard caps: maximum input line length and maximum token count are documented
  constants; input beyond them is safely truncated with a note rather than allowed to
  drive unbounded allocation (N-03).

### 4.3 Rules

- Every allocation has exactly one owner and one free path.
- No ownership crosses the C API except the documented `*out` handles.
- `core` uses only `malloc`/`realloc`/`free`; custom allocators (arena) are built on
  top, never replacing libc globally.

---

## 5. Error handling

- Functions that can fail return `elz_status`; outputs go through pointer parameters.
- No `exit()` inside `core`/`ext` libraries — only `cli` may terminate the process.
- Parser never aborts on bad data: it reports and unwinds (freeing its partial arena).
- Assertions guard *programming* errors (invariants), not *input* errors; they are
  compiled out in release but on in debug/asan builds.

---

## 6. Build system (Make)

Non-recursive, out-of-tree, with explicit variants. Representative targets:

| Target | Purpose |
|---|---|
| `make` / `make all` | Release build of `eliza` (core + ext + cli). |
| `make debug` | `-O0 -g` with assertions. |
| `make asan` | `-fsanitize=address,undefined -g`. |
| `make core-only` | Links a probe against `libeliza_core.a` **alone** (separation gate, §1). |
| `make test` | Builds + runs unit, golden, and edge-case tests. |
| `make valgrind` | Runs the suite under Valgrind. |
| `make embed` | Regenerates `src/scripts_embedded.c` from `scripts/doctor.eliza`. |
| `make clean` | Removes `build/`. |

Flags are centralised: `CSTD = -std=c17`, `WARN = -Wall -Wextra -Wpedantic`
(treated as the baseline; `-Werror` in CI). Compiler selectable via `CC=gcc` /
`CC=clang`. Dependency files (`*.d`) are auto-generated so headers trigger rebuilds.

---

## 7. How the architecture guarantees the three framing decisions

- **Which ELIZA (§3.1 of spec):** the engine is script-driven and the DOCTOR script
  is a verbatim embedded transcription; targeting a different version is a data
  change, not a code change.
- **Engine vs. script boundary (§3.2):** encoded directly as the `core` module (pure
  mechanism) + `scripts/*.eliza` (pure data).
- **Verification (§3.3):** the deterministic engine + session-owned reply buffer make
  the golden-transcript harness a straightforward byte comparison.

And the roadmap's "two namespaces" becomes a build-enforced invariant via §1.
