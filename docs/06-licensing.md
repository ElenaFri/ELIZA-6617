# 06 — Licensing and Attribution

> Addresses the Milestone 0 task "Identify the licence constraints of the sources and
> scripts used." Summarises what we reuse, under what terms, and how it combines with
> the project's own licence. This is an engineering summary, not legal advice.

## 1. The project's own licence

ELIZA 6617 is licensed **GPL-3.0-or-later** (`LICENSE` at the repo root). All
first-party code and documentation in this repository are under that licence unless a
file states otherwise.

## 2. Reused material and its terms

| Material | Origin | Licence | How we use it |
|---|---|---|---|
| ELIZA algorithm description | Weizenbaum, CACM Jan 1966 (paper) | Idea/algorithm (not copyrightable as such); paper text © ACM | We implement the described algorithm from scratch in C. We do not copy the paper's prose. |
| Original MAD-SLIP ELIZA source + DOCTOR script | Rediscovered 2021, MIT archives; released by the Weizenbaum estate (ELIZAGEN / "ELIZA Reanimated") | **CC0-1.0** (public domain dedication) | Ground-truth reference for behaviour; the DOCTOR script content is public domain. |
| DOCTOR script transcription (CACM appendix) | Anthony Hay, 2020 (`scripts/…CACM-appendix.txt`) | **CC0-1.0** (repo is CC0) | `scripts/doctor.eliza` is a verbatim copy of this transcription. |
| Reference C++ implementation (behaviour oracle) | Anthony Hay, `anthay/ELIZA` | **CC0-1.0** | Used only as an executable oracle to generate golden transcripts; **no code is copied** into this project. |
| French DOCTOR script (if adopted) | `ELIZA-script-DOCTOR-French-Jeu-de-Paume.txt` (Hay repo) | **CC0-1.0** | Candidate basis for `scripts/doctor_fr.eliza` (F-EXT-01). Verify provenance before shipping. |
| Russian DOCTOR scripts | Original ELIZA 6617 script text (`scripts/doctor-ru.eliza`, `scripts/doctor-extended-ru.eliza`) | **GPL-3.0-or-later** | First-party scripts; they are language-specific extensions, not historical source material. |
| Reference conversation text | Weizenbaum CACM 1966 paper | Short factual/historical excerpt | Used as the golden transcript `tests/golden/cacm-1966.txt`. |

## 3. Compatibility analysis

- **CC0-1.0 → GPL-3.0 project: compatible.** CC0 is a public-domain dedication; CC0
  material can be incorporated into a GPL-3.0 project without conflict. The combined
  work (and our additions) is distributed under GPL-3.0; the CC0 portions remain
  freely reusable by others under CC0 upstream.
- **The DOCTOR script is public domain (CC0).** Shipping `scripts/doctor.eliza`
  verbatim is unproblematic. We keep it a faithful copy precisely so it stays a
  public-domain transcription of the historical artifact.
- **The reference C++ implementation is used as an oracle only.** We generate
  transcripts from it; we do not translate or copy its source. Even though it is CC0
  (which would permit copying), keeping a clean-room boundary strengthens the "from
  scratch C17 implementation" claim and avoids importing C++ design assumptions.
- **The CACM paper's prose is © ACM.** We rely on the *algorithm* (not protectable)
  and quote only the short historical reference conversation, with attribution, as a
  test fixture — a limited, transformative, factual use. We do not reproduce the
  paper's explanatory text.

## 4. Attribution we provide

Even where licences do not require attribution (CC0 waives it), we attribute as a
matter of academic honesty and because this is a restoration:

- `scripts/doctor.eliza` header: credit Weizenbaum (author), the CACM 1966 appendix
  (source), and Anthony Hay (transcriber, CC0), noting the script is public domain.
- `tests/golden/cacm-1966.txt` header: cite the CACM 1966 paper.
- `README.md` / `docs/references.md`: credit the ELIZAGEN / ELIZA Reanimated project
  for the rediscovered source, and Anthony Hay's reconstruction used as the oracle.
- `NOTICE` (optional): a short file listing third-party-origin public-domain material
  and its provenance.

## 5. Obligations checklist

- [ ] Keep `LICENSE` (GPL-3.0) at the root; add SPDX headers
      (`SPDX-License-Identifier: GPL-3.0-or-later`) to first-party source files.
- [ ] Add a provenance/attribution header to `scripts/doctor.eliza` (CC0 source).
- [ ] Add a provenance header to each golden fixture.
- [ ] Record oracle provenance (exact commit of `anthay/ELIZA`) when regenerating
      oracle-derived transcripts, so they are reproducible and auditable.
- [ ] Verify the French script's provenance/licence before shipping it.
- [ ] (Optional) Add a `NOTICE` file enumerating public-domain third-party content.

## 6. Open question to confirm

- The ACM holds copyright on the 1966 paper's *text*. Our use is limited to the
  algorithm and a short historical dialogue excerpt used as a conformance fixture
  with attribution. If the project later wants to reproduce larger portions of the
  paper (e.g. its full script listing) rather than the CC0 transcription, prefer the
  **CC0** transcription/source as the provenance to avoid any ACM-text question.
