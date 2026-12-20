# ELIZA 6617

[![codecov](https://codecov.io/gh/ElenaFri/ELIZA-6617/branch/main/graph/badge.svg)](https://codecov.io/gh/ElenaFri/ELIZA-6617)

A C17 restoration of Joseph Weizenbaum's 1966 ELIZA: the historical
keyword-driven engine, reproduced faithfully and kept separate from modern
extensions (extra scripts, languages, a terminal UI, a WebAssembly build).

[![ELIZA 6617 — French extended DOCTOR in the terminal](media/eliza-6617-demo-fr.png)](media/eliza-6617-demo-fr.mp4)

## Build and run

```sh
make          # build ./eliza
make test     # run the unit tests
```

```sh
./eliza                                             # built-in 1966 DOCTOR
./eliza --script scripts/doctor-extended-fr.eliza   # any .eliza script
```

Six scripts ship (the historical and extended DOCTOR, each in English, French
and Russian); `/help` lists the in-session commands. `make install` copies the
self-contained binary into `$PREFIX/bin` (honours `PREFIX`/`DESTDIR`).

See [example conversations](docs/examples.md).

## In the browser

Compiles to a freestanding WebAssembly module that runs entirely client-side —
deployed to GitHub Pages on every push (<https://elenafri.github.io/ELIZA-6617/>),
or served locally:

```sh
make serve    # build the WASM and serve ./web at http://localhost:8000
```

(`make wasm` needs clang + wasm-ld; `make serve` also needs python3.)

## Documentation

See [`docs/`](docs/) — specification, engine, script format, architecture,
testing, licensing, roadmap.
