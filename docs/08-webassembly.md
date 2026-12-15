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

## 2. The ABI (`src/wasm/wasm_api.h`)

The page and module exchange NUL-terminated strings in linear memory. No `malloc`
is needed for I/O: the module exposes a fixed input buffer the page writes into.

| Export | Purpose |
|---|---|
| `elz_wasm_version()` → ptr | `"ELIZA 6617 x.y.z"` |
| `elz_wasm_greeting()` → ptr | opening line |
| `elz_wasm_doctor_script()` → ptr | full embedded script text |
| `elz_wasm_input_ptr()` → ptr | address of the fixed input buffer |
| `elz_wasm_input_cap()` → int | capacity of that buffer |
| `elz_wasm_respond(len)` → ptr | reply to `len` bytes now in the input buffer |
| `memory` | the module's linear memory (exported) |

Round trip: the page encodes the user's text (UTF-8), writes it at
`elz_wasm_input_ptr()` (clamped to `elz_wasm_input_cap()`), calls
`elz_wasm_respond(len)`, and decodes the returned NUL-terminated string.

Functions are exported with `__attribute__((export_name(...)))`, guarded by
`#ifdef __wasm__` so the exact same source compiles **natively** for testing
(`tests/unit/test_wasm_api.c` runs under the normal `make test`, GCC/Clang, ASan).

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
inline ES-module loader. It uses `WebAssembly.instantiateStreaming` (falling back to
`arrayBuffer`), satisfies any stray import with a no-op `Proxy`, prints the version
and greeting, then wires the input box through the ABI. No external requests, no
analytics — it runs entirely client-side.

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
