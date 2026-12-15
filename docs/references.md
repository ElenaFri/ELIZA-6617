# References

Primary and secondary sources for the ELIZA 6617 restoration. Cited throughout the
specification set.

## Primary sources

- **Weizenbaum, Joseph (1966).** "ELIZA — A Computer Program For the Study of Natural
  Language Communication Between Man and Machine." *Communications of the ACM*,
  9(1), 36–45. DOI: 10.1145/365153.365168.
  The canonical description of the algorithm, the DOCTOR script appendix, and the
  reference conversation. **This is the version ELIZA 6617 targets.**

- **Original ELIZA source (MAD-SLIP), rediscovered 2021.** MIT archives; released by
  the Weizenbaum estate under **CC0-1.0**. Hosted via ELIZAGEN / Internet Archive.
  Ground-truth for resolving ambiguities (note: a slightly earlier version than the
  1966 paper).

- **Weizenbaum, Joseph (1976).** *Computer Power and Human Reason: From Judgment to
  Calculation.* W. H. Freeman. Context on intent and the "ELIZA effect."

## Reconstructions and reference implementations

- **Hay, Anthony.** `anthay/ELIZA` — "A Simulation in C++ of Joseph Weizenbaum's 1966
  ELIZA." **CC0-1.0.** <https://github.com/anthay/ELIZA>
  Used as the **behaviour oracle** (not copied). Includes:
  - `scripts/ELIZA-script-DOCTOR-original-1966-CACM-appendix.txt` — the verbatim CACM
    script transcription that becomes `scripts/doctor.eliza`.
  - `scripts/ELIZA-script-DOCTOR-French-Jeu-de-Paume.txt` — candidate French script.
  - Hay's write-ups: "Part 1" (pre-source reconstruction), "Part 2" (changes after
    the source was found), "Part 3" (the original `HASH` function) — consult Part 3
    for the ⚠️ selection/determinism open items in [`01`](01-eliza-engine.md) §6.

- **ELIZA Reanimated** (Rupert Lane, Jeff Shrager, David Berry, Myles Crowley, Arthur
  Schwarz, Anthony Hay, Peter Millican, et al., 2024–2025). Restoration of the
  original MAD-SLIP ELIZA on a CTSS/IBM-7094 emulator; reproduces the published 1966
  conversations from ~96% of the recovered source. See elizagen.org.

- **Cosell, Bernie (c.1966)** Lisp ELIZA; **Shrager, Jeff (1973/1977)** BASIC ELIZA
  (*Creative Computing*); **GNU Emacs `M-x doctor`.** Later derivatives — noted for
  context; **not** targets (they diverge from the original).

## Secondary / pedagogical

- **Jurafsky, Daniel & Martin, James H.** *Speech and Language Processing* (3rd ed.),
  ch. 15, Fig. 15.5 — concise ELIZA-generator pseudocode (basis for
  [`01`](01-eliza-engine.md) §1).

- **Norvig, Peter (1992).** *Paradigms of Artificial Intelligence Programming*,
  pp. 151–169 — an ELIZA implementation and discussion (Lisp).

- **Shrager, J.; Berry, D. M.; Hay, A.; Millican, P. (2022).** "Finding ELIZA —
  Rediscovering Weizenbaum's Source Code, Comments and Faksimiles."

- **Wikipedia: ELIZA.** <https://en.wikipedia.org/wiki/ELIZA> — overview, history of
  the 2021 rediscovery, and the pseudocode reproduction; convenient entry point,
  corroborate specifics against primary sources.

## Project collections

- **ELIZAGEN** (Jeff Shrager) — hub for original ELIZA materials. elizagen.org
- **Inventing ELIZA / Finding ELIZA** — inventingeliza.com / findingeliza.org.

## Licence note

Reuse terms for all of the above are analysed in [`06-licensing.md`](06-licensing.md).
In short: the original source and Hay's materials are **CC0** (public domain); the
CACM paper *text* is © ACM and is not reproduced beyond the short reference dialogue
used as a conformance fixture.
