# 04 — C Coding Conventions

> The programming conventions for ELIZA 6617. Intentionally short and enforceable;
> where a tool can check a rule, the tool is the source of truth.

## 1. Language and portability

- **Standard:** C17 (`-std=c17`), no compiler extensions in `core`/`cli`. `ext` may
  use documented POSIX.1-2008 APIs.
- **No third-party libraries** in v1.0. `core`/`cli` use only the C standard library.
- **No undefined behaviour.** Code must pass UBSan clean. Prefer `size_t` for sizes,
  `unsigned char` for byte access, and explicit casts over implicit narrowing.
- **Fixed-width types** (`<stdint.h>`) where width matters; `bool` from `<stdbool.h>`.

## 2. Formatting

- **Indentation:** 4 spaces, no tabs.
- **Line length:** aim ≤ 90 columns.
- **Braces:** K&R style; braces on all control statements, even one-liners.
- **One declaration per line.** Pointers bind to the name: `char *p;`.
- Formatting is mechanical: a `.clang-format` file is the authority and `make format`
  applies it. Do not hand-argue style that the formatter decides.

```c
elz_status elz_session_respond(elz_session *s, const char *input,
                               const char **reply)
{
    if (s == NULL || input == NULL || reply == NULL) {
        return ELZ_ERR_INVALID;
    }
    /* ... */
}
```

## 3. Naming

| Kind | Convention | Example |
|---|---|---|
| Public API symbols | `elz_` prefix, `snake_case` | `elz_session_respond` |
| Core-internal symbols | `elz_core_` prefix or `static` | `elz_core_match_decomp` |
| Ext-internal symbols | `elz_ext_` prefix or `static` | `elz_ext_trace_emit` |
| Types | `snake_case`, opaque where possible | `elz_script`, `elz_session` |
| Enums / constants | `ELZ_`-prefixed `SCREAMING_SNAKE` | `ELZ_ERR_PARSE` |
| Macros | `SCREAMING_SNAKE` | `ELZ_MAX_LINE` |
| File names | `snake_case.c/.h`, one module each | `decompose.c` |

- Every non-`static` symbol carries a module prefix (`elz_`, `elz_core_`,
  `elz_ext_`). File-local helpers are `static`.
- Names describe intent, not type (`keyword_count`, not `n_int`).

## 4. Headers and modularity

- One header per module; a header declares only that module's public interface.
- **Include-what-you-use;** every file includes exactly what it needs.
- Header guards: `#ifndef ELZ_<MODULE>_H`. No `#pragma once`.
- Keep `core` headers free of `ext`/`cli` includes (enforces §1 of
  [`03-architecture.md`](03-architecture.md)).
- No non-`const` globals in `core`. State is passed explicitly via `elz_session`.

## 5. Functions and control flow

- Small, single-purpose functions; a function does one thing from
  [`01-eliza-engine.md`](01-eliza-engine.md).
- Validate inputs at entry; fail with `ELZ_ERR_INVALID` rather than deref-ing NULL.
- Prefer early returns over deep nesting.
- No `goto` except the common single-label cleanup idiom in functions that acquire
  multiple resources.

## 6. Error handling and resources

- Fallible functions return `elz_status`; never encode errors in-band in a pointer
  that is also a valid result.
- Each allocation has exactly one owner and one free path (see
  [`03-architecture.md`](03-architecture.md) §4).
- Libraries never call `exit()`/`abort()` on input errors — only `cli` may terminate.
- `assert()` guards invariants (programming errors), not user/script input.

## 7. Memory and safety

- Check every allocation; propagate `ELZ_ERR_NOMEM`.
- Never use `strcpy`/`strcat`/`sprintf`/`gets`. Use bounded operations
  (`memcpy` with explicit lengths, `snprintf`) and length-carrying string views.
- Treat all input as untrusted bytes; validate before indexing.
- Zero-initialise structs (`= {0}`); free-then-NULL owning pointers.

## 8. Comments

- Comment **why**, not **what**. The code says what it does; comments explain intent,
  invariants, historical-fidelity constraints, and references to the spec/source.
- Each file begins with a one-paragraph purpose and its spec cross-reference, e.g.
  `/* decompose.c — decomposition matcher; see docs/01-eliza-engine.md §4. */`.
- Mark every deviation from, or faithful reproduction of, quirky original behaviour
  with a comment citing the source (e.g. `/* faithful to CACM 1966: … */`).

## 9. Determinism (hard rule)

- **No randomness in `core`.** No `rand()`, no time-based choices, no hash-of-address
  ordering. All selection is round-robin via explicit counters
  ([`01-eliza-engine.md`](01-eliza-engine.md) §8). This is required by the fidelity
  gate and is checked by review and by the golden tests.
- Any variety feature in `ext` takes an explicit, logged seed.

## 10. Tooling gates

- `-Wall -Wextra -Wpedantic`, `-Werror` in CI.
- Clean under `-fsanitize=address,undefined` and Valgrind.
- `clang-format` (style) and, where available, `clang-tidy` (lint) run in CI.
- Every new module ships with unit tests (see [`05-testing.md`](05-testing.md)).
