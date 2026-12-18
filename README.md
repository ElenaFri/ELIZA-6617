# ELIZA 6617

[![codecov](https://codecov.io/gh/ElenaFri/ELIZA-6617/branch/main/graph/badge.svg)](https://codecov.io/gh/ElenaFri/ELIZA-6617)

_Click on the pic below to watch the recap video._

[![ELIZA back then](https://img.youtube.com/vi/RMK9AphfLco/hq3.jpg)](https://youtu.be/RMK9AphfLco?t=8)

ELIZA 6617 is a C implementation inspired by ELIZA, the pioneering conversational program created by Joseph Weizenbaum at MIT in 1966. The project aims to recreate the original rule-based conversational engine while giving it a new life in a modern Unix terminal.

The name is a little tribute: 1966, the year ELIZA was born, and 2017, the year Elisabeth Frison was born.

## Goals

- Recreate ELIZA's original keyword-driven conversation mechanism.
- Preserve the spirit and simplicity of the original program.
- Provide a modular, extensible C implementation.
- Explore new scripts, languages and conversational behaviours.
- Offer a nostalgic terminal experience.

This is a software restoration first: the historical engine must reproduce the
reference conversation from Weizenbaum's 1966 CACM paper exactly, and modern
extensions are kept structurally separate from that core.

## Documentation

The full technical specification lives under [`docs/`](docs/):

- [`docs/specification.md`](docs/specification.md) — master spec, scope, key decisions.
- [`docs/01-eliza-engine.md`](docs/01-eliza-engine.md) — the conversational algorithm.
- [`docs/02-script-format.md`](docs/02-script-format.md) — script storage format.
- [`docs/03-architecture.md`](docs/03-architecture.md) — C17 structure and the `core`/`ext` split.
- [`docs/04-coding-conventions.md`](docs/04-coding-conventions.md) — C conventions.
- [`docs/05-testing.md`](docs/05-testing.md) — test strategy and the fidelity gate.
- [`docs/06-licensing.md`](docs/06-licensing.md) — licence constraints of reused sources.
- [`docs/07-roadmap.md`](docs/07-roadmap.md) — milestones and acceptance criteria.
- [`docs/08-webassembly.md`](docs/08-webassembly.md) — WebAssembly build and web deployment.
- [`docs/references.md`](docs/references.md) — primary and secondary sources.

## Building

Requirements: GCC or Clang and Make.

```sh
make          # build ./eliza
make test     # build and run the unit tests
```

## Running

```sh
./eliza                                         # built-in 1966 English DOCTOR
./eliza --script scripts/doctor-fr.eliza         # French DOCTOR
./eliza --script scripts/doctor-ru.eliza         # Russian DOCTOR
./eliza --script scripts/doctor-extended.eliza   # enriched English vocabulary
```

Inside the session, type `/help` for commands (`/version`, `/script`, `/reset`,
`/quit`). The engine is script-driven, so you can point `--script` at any
`.eliza` file to change ELIZA's whole vocabulary without touching the code. The
historical `scripts/doctor.eliza` is kept verbatim. French and Russian
counterparts are available for both the historical and extended vocabularies; the
web demo exposes the same six scripts through its language toggle and version menu.

## Try it in the browser (WebAssembly)

ELIZA 6617 also compiles to a tiny freestanding WebAssembly module and runs
entirely client-side — no server, no dependencies. The page is rebuilt and
deployed to GitHub Pages on every push.

```sh
make wasm     # build web/eliza.wasm (needs clang + lld)
make serve    # build and serve ./web at http://localhost:8000 (needs python3)
```

Live demo: `https://<user>.github.io/eliza-6617/` (enable *Settings → Pages →
Source: GitHub Actions* once). See [`docs/08-webassembly.md`](docs/08-webassembly.md).
