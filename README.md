# ELIZA 6617

[![codecov](https://codecov.io/gh/ElenaFri/ELIZA-6617/branch/main/graph/badge.svg)](https://codecov.io/gh/ElenaFri/ELIZA-6617)

A C17 restoration of Joseph Weizenbaum's 1966 ELIZA. The historical
keyword-driven engine is reproduced faithfully and kept structurally separate
from a set of modern extensions: new scripts, additional languages, a terminal
UI and a WebAssembly build.

## Build and run

```sh
make          # build ./eliza
make test     # run the unit tests
./eliza       # built-in 1966 English DOCTOR
```

The engine is script-driven: point `--script` at any `.eliza` file to change
ELIZA's whole vocabulary without touching the code.

```sh
./eliza --script scripts/doctor-extended-fr.eliza
```

Six scripts ship — the historical and the extended DOCTOR, each in English,
French and Russian. Inside a session, `/help` lists the commands.

## Demo

[![Captured xterm session: French extended ELIZA](media/eliza-6617-demo-fr.png)](media/eliza-6617-demo-fr.mp4)

A recording of the real terminal running the French extended script, with
keystroke sound (click to play). Regenerate with
`make all && python3 tools/capture_french_terminal_demo.py`.

## Browser (WebAssembly)

ELIZA 6617 also compiles to a freestanding WebAssembly module that runs entirely
client-side, rebuilt and deployed to GitHub Pages on every push.

- Live demo: <https://elenafri.github.io/ELIZA-6617/>
- Local: `make serve` (serves `./web` at <http://localhost:8000>)

The page ships a web app manifest, so it can be installed and launched without
the browser's address bar.

## Documentation

See [`docs/`](docs/) for the specification, engine algorithm, script format,
architecture, testing strategy, licensing and roadmap.
