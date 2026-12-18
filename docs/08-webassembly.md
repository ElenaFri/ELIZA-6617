# 08 — WebAssembly & Web Deployment

> How ELIZA 6617 runs in the browser and how the page is rebuilt and deployed on
> every push. Design priorities match the rest of the project: **optimisation and
> minimalism**.

## 1. Decision: freestanding `wasm32`, no runtime

The engine compiles to a **freestanding `wasm32` module** with **clang + wasm-ld**
only — no Emscripten, no WASI runtime, no JS framework.

Rationale:

- **Minimal output.** No runtime glue or libc is linked; the `.wasm` is a few
  kilobytes and the JS loader is a single inline `<script>` of ~40 lines. Compare to
  Emscripten, which ships a sizeable JS runtime.
- **Minimal toolchain.** CI installs only `clang lld binaryen` (apt) — no 100 MB+
  SDK download. Faster, smaller, reproducible builds.
- **The exposed code is already libc-free.** The functions the page calls return
  static data (version string, embedded script) or operate on fixed buffers, so the
  module needs essentially no imports. A tiny `src/wasm/wasm_rt.c` provides `mem*`
  shims in case the compiler emits them; unused ones are dropped by `--gc-sections`.
- **Forward-compatible.** The binding (`src/wasm/wasm_api.c`) is shaped for the real
  engine: when Milestone 2 lands, only the body of `elz_wasm_respond()` changes —
  the page, loader, and ABI stay the same. (When the engine starts using the arena,
  `malloc`/`free` come from a small shim or are added then; the I/O contract below
  does not change.)

Trade-off accepted: we write ~40 lines of JS marshaling by hand instead of using
Emscripten's `cwrap`. This is deliberate — it keeps the payload tiny and the
dependency surface at zero.

## 2. Where the logic lives: C, not JavaScript

WebAssembly in a browser **cannot touch the DOM, the keyboard, or the screen** —
it is a pure compute module. So *some* JavaScript is unavoidable in any browser
WASM app: it reads the input box, prints to the page, and marshals strings in and
out of the module's linear memory. The design rule here is that JS does **only**
that — it holds **no application logic**. Every decision (is this line a command?
what does `/help` say? reset the engine? which ELIZA reply?) is made in C and
compiled to WASM.

To achieve that, the module exposes a single high-level entry point and returns a
tiny **tagged-line protocol** the JS renders blindly:

- each output line is either `"<tag>\t<text>"` (tag ∈ `eliza` / `sys` / `err`,
  used as the CSS class) or the bare directive `"clear"` (clear the transcript).

### Exported ABI (`src/wasm/wasm_api.h`)

| Export | Purpose |
|---|---|
| `elz_wasm_input_ptr()` → ptr | address of the fixed input buffer |
| `elz_wasm_input_cap()` → int | capacity of that buffer |
| `elz_wasm_startup()` → ptr | the initial screen, as tagged lines |
| `elz_wasm_submit(len)` → ptr | handle one line (command **or** sentence); returns tagged lines |
| `elz_wasm_script_count()` → int | number of embedded scripts |
| `elz_wasm_script_name(id)` → ptr | stable version name used to group language variants |
| `elz_wasm_script_lang(id)` → ptr | 2-letter language code (`en`, `fr`, or `ru`) |
| `elz_wasm_select_script(id)` → ptr | switch active script; returns tagged lines |
| `memory` | the module's linear memory (exported) |

### Script switching

The browser has no filesystem, so `--script FILE` (the native CLI feature) does
not apply. Instead, a small fixed set of scripts is **embedded in the `.wasm`**
(the historical and extended scripts in English, French, and Russian), each parsed
once into its own session at startup. The page provides a version dropdown and a
visible EN/FR/RU language toggle; selecting either chooses the matching embedded
script through `elz_wasm_select_script(id)`. Switching only changes the active
session (no re-parsing).

No `malloc` is needed for I/O: the page writes UTF-8 into the fixed input buffer
(clamped to `elz_wasm_input_cap()`), calls `elz_wasm_submit(len)`, and renders the
returned tagged string. The lower-level helpers (`elz_wasm_version`,
`elz_wasm_respond`, `elz_wasm_reset`, …) stay in C for unit tests but are **not**
exported to the browser, so `--gc-sections` drops the unused ones.

Exports use `__attribute__((export_name(...)))` guarded by `#ifdef __wasm__`, so
the exact same source compiles **natively**: `tests/unit/test_wasm_api.c` drives
`elz_wasm_submit`/`startup` (commands + engine + the tagged protocol) under the
normal `make test`, GCC/Clang, and ASan.

## 3. Build

```
make wasm            # -> web/eliza.wasm   (needs clang + lld; wasm-opt optional)
make serve           # build + serve ./web at http://localhost:8000 (needs python3)
```

Key flags (see the `Makefile`): `--target=wasm32 -Oz -flto -ffreestanding
-fno-builtin -ffunction-sections -fdata-sections` and link with `-nostdlib
--no-entry --gc-sections --strip-all --export-memory`. If `wasm-opt` (binaryen) is
installed, a final `-Oz --strip-debug` pass shrinks the module further.

`web/eliza.wasm` is a build artifact (git-ignored); `web/index.html` is the only
committed web asset.

## 4. The page (`web/index.html`)

A single self-contained file: inline CSS (retro green-on-black terminal) and an
inline ES-module loader. It uses `WebAssembly.instantiateStreaming` (falling back
to `arrayBuffer`) and satisfies any stray import with a no-op `Proxy`. The script
is a **thin renderer**: `boot()` renders `elz_wasm_startup()`; on submit it echoes
the user's line, calls `elz_wasm_submit()`, and `render()` walks the tagged lines
(apply the tag as a CSS class, or clear the transcript). It contains no commands,
no help text, no reset logic — all of that is in C (§2). No external requests, no
analytics; it runs entirely client-side.

## 5. Deployment (rebuilt on every push)

`.github/workflows/pages.yml` runs on every push to `main`/`master`:

1. `apt-get install clang lld binaryen`
2. `make wasm`
3. upload `web/` as a Pages artifact and deploy with `actions/deploy-pages`.

**One-time setup:** in the repo, *Settings → Pages → Build and deployment → Source:
GitHub Actions*. After that, each push republishes the site at
`https://<user>.github.io/<repo>/`.

## 6. Status and roadmap fit

- **Now (Milestone 1):** the page loads the module and demonstrates the full
  JS↔WASM round trip; `elz_wasm_respond` is a placeholder that echoes the
  upper-cased input.
- **Milestone 2:** swap in the real deterministic engine behind the same ABI — the
  browser gets the authentic DOCTOR behaviour with no web-side changes.
