# 02 — Script Storage Format

> Defines the on-disk format ELIZA 6617 loads. Companion to
> [`01-eliza-engine.md`](01-eliza-engine.md) (how the data is interpreted).

## 1. Decision: keep the historical format

**We store scripts in the original Lisp-like S-expression format, verbatim.**

Rationale:

- It is the format Weizenbaum published and the format the rediscovered MAD-SLIP
  source and the reference implementations (Anthony Hay's C++/JS) use. Reusing it
  makes our DOCTOR script a line-for-line transcription that can be *diffed against
  the primary source* — exactly what a restoration needs.
- It is already expressive enough for every construct in [`01`](01-eliza-engine.md):
  ranks, substitutions, decomposition, reassembly, tags, memory, redirection.
- A single parser then serves both the historical script and extended scripts, so
  there is no second format to maintain.

We add only two non-behavioural conveniences, both backward compatible with the
historical files:

1. **Comments:** lines beginning with `;` (and inline `;` to end of line) are
   ignored. The CACM transcription already uses this convention.
2. **Free whitespace / newlines** between tokens, for readability.

File extension: **`.eliza`**. Encoding: ASCII for `core`/historical scripts; UTF-8
permitted for `ext` scripts (see §6).

---

## 2. Lexical structure

- **Atoms:** maximal runs of non-whitespace, non-parenthesis characters. Atoms
  include words (`YOUR`), contractions (`DON'T`), numbers (`10`), and the markers
  `=`, `*`, `/`, `START`, `NEWKEY`, `PRE`, `MEMORY`, `DLIST`, `GOODBYE`.
- **Lists:** `( … )`, nestable.
- **Comments:** `;` to end of line.
- **Whitespace:** spaces, tabs, newlines separate atoms and are otherwise
  insignificant.
- Scripts are conventionally written in **upper case** (the engine's working
  alphabet); the parser folds atoms to the engine alphabet in `core`.

---

## 3. Top-level structure

```
script       := greeting [ "START" ] { entry } "(" ")"
greeting     := "(" text ")"                 ; opening message, printed on start
entry        := keyword-entry | memory-entry | farewell-entry | lang-entry
farewell-entry := "(" ("GOODBYE" | "ПРОЩАНИЕ") text ")" ; optional closing line
lang-entry   := "(" "LANG" code ")"         ; optional language code (extension)
```

- The **first** list is the greeting/opening line (e.g.
  `(HOW DO YOU DO.  PLEASE TELL ME YOUR PROBLEM)`).
- An optional `(GOODBYE …)` line (or `(ПРОЩАНИЕ …)` in a Russian script; an
  ELIZA 6617 extension, conventionally placed
  right after the greeting) supplies the closing line printed on `/quit`; when a
  script omits it the CLI prints a default farewell matching the declared
  language. This keeps the language entirely in the script — e.g. the French scripts say
  `(GOODBYE AU REVOIR. PRENEZ SOIN DE VOUS.)` and the Russian scripts say
  `(ПРОЩАНИЕ ДО СВИДАНИЯ. БЕРЕГИТЕ СЕБЯ.)`. The historical DOCTOR script has none,
  so it is unaffected.
- An optional `(LANG …)` line (also an extension) declares the script's language
  (e.g. `(LANG FR)` or `(LANG RU)`; the code is upper-cased like every atom). The
  engine stays language-neutral, but a localised front-end (the terminal
  banner/`/help`, the web page's chrome) reads it to match its furniture to the
  script's language.
  Absent ⇒ treated as English.
- An optional bare `START` token may follow (present in the CACM script); it is a
  no-op marker the parser accepts and ignores.
- Entries follow, in source order (order matters only where the engine says so —
  decomposition order, reassembly order).
- A final **empty list `()`** marks end-of-script.

---

## 4. Keyword entries

A keyword entry is a list whose head is the keyword, followed by optional modifiers
and then its rule body. Formally:

```
keyword-entry := "(" keyword
                     [ "=" substitution ]        ; word replacement
                     [ rank ]                     ; precedence integer
                     [ "DLIST" "(" tags ")" ]     ; tag membership
                     rule-body
                 ")"

rank          := integer                          ; default 0 if omitted
substitution  := word
tags          := { ["/"] tag }                    ; '/' is a historical separator, tolerated
rule-body     := { transform-rule } | redirect | ε
```

All modifiers are optional and appear in the order shown. The combinations that occur
in the DOCTOR script (and are therefore all required to parse):

| Form | Example | Meaning |
|---|---|---|
| keyword + rules | `(SORRY ((0) …))` | plain keyword, rank 0 |
| keyword + rank + rules | `(REMEMBER 5 ((0 YOU REMEMBER 0) …))` | ranked keyword |
| keyword + substitution | `(DONT = DON'T)` | pure substitution, no rules |
| keyword + substitution + rules | `(AM = ARE ((0 ARE YOU 0) …) …)` | substitute then apply rules |
| keyword + substitution + rank + rules | `(MY = YOUR 2 (…))` | substitute + rank + rules |
| keyword + substitution + rank + redirect | `(DREAMED = DREAMT 4 (=DREAMT))` | substitute + rank + redirect |
| keyword + substitution + redirect | `(WERE = WAS (=WAS))` | substitute + redirect |
| keyword + redirect | `(HOW (=WHAT))` | behave as another keyword |
| keyword + rank + redirect | `(ALIKE 10 (=DIT))` | ranked redirect |
| keyword + DLIST | `(MOTHER DLIST(/NOUN FAMILY))` | tag-only (class member) |
| keyword + substitution + DLIST | `(MOM = MOTHER DLIST(/ FAMILY))` | substitute + tag |

Notes:

- `DLIST(/NOUN FAMILY)` assigns the keyword to tag classes `NOUN` and `FAMILY`. The
  `/` is a historical list-name marker; the parser tolerates it attached (`/BELIEF`)
  or spaced (`/ FAMILY`). Class membership is what decomposition `(/TAG)` tests.
- A keyword can be a memory trigger **and** an ordinary keyword: `MY` appears both in
  the `MEMORY` entry and as `(MY = YOUR 2 …)`.

---

## 5. Rules: decomposition and reassembly

```
transform-rule := "(" decomposition reassembly { reassembly } ")"
                | redirect                          ; a bare "(=KEYWORD)" rule

redirect       := "(" "=" keyword ")"

decomposition  := "(" { decomp-elem } ")"
decomp-elem    := "0"                                ; 0+ words (wildcard)
                | integer                            ; exactly n words (engine supports; DOCTOR unused)
                | word                               ; literal
                | "(" "*" word { word } ")"          ; any one of these words
                | "(" "/" tag { tag } ")"            ; any word tagged with these

reassembly     := "(" { reasm-elem } ")"             ; normal response template
                | "(" "NEWKEY" ")"                   ; try next keyword
                | redirect                           ; "(=KEYWORD)"
                | "(" "PRE" "(" { reasm-elem } ")" redirect ")"  ; pre-transform then redirect
reasm-elem     := word                               ; literal
                | integer                            ; text of decomposition component n
                | "LAST"                             ; quoted previous user turn (extension)
```

Semantics are defined in [`01-eliza-engine.md`](01-eliza-engine.md) §4–§5. Key points:

- Reassembly integers are **1-indexed** references to decomposition components.
- `LAST` inserts the previous normalized input phrase, surrounded by double quotes.
  It is available only in normal response templates (not `PRE` templates or
  `MEMORY` transforms); if no prior non-empty turn exists, that reassembly is skipped. A rule using `LAST` preserves
  the previous context so a chain of follow-up replies keeps the same antecedent.
  This ELIZA 6617 extension stores at most 255 bytes per live session and is not
  used by the historical DOCTOR script.
- `(* …)` and `(/ …)` may appear only in **decomposition**; they are a single element
  capturing a single word.
- Spacing inside sets may be tight (`(*AM IS ARE WAS)`) or loose
  (`(* WANT NEED)`); both must parse.

**Annotated example** (DOCTOR keyword `MY`):

```
(MY = YOUR 2                         ; keyword MY, substitute YOUR, rank 2
    ((0 YOUR 0 (/FAMILY) 0)          ; decomposition: …YOUR…<family word>…
        (TELL ME MORE ABOUT YOUR FAMILY)
        (WHO ELSE IN YOUR FAMILY 5)  ; 5 = the 5th component
        (YOUR 4)
        (WHAT ELSE COMES TO MIND WHEN YOU THINK OF YOUR 4))
    ((0 YOUR 0)                      ; fallback decomposition
        (YOUR 3)
        (WHY DO YOU SAY YOUR 3)
        (DOES THAT SUGGEST ANYTHING ELSE WHICH BELONGS TO YOU)
        (IS IT IMPORTANT TO YOU THAT 2 3)))
```

---

## 6. Memory entry

```
memory-entry  := "(" "MEMORY" keyword { mem-transform } ")"
mem-transform := decomp-pattern "=" reasm-pattern      ; '=' separates the two halves
```

Unlike keyword rules, memory transforms are written *without* inner parentheses
around the decomposition and reassembly; a single `=` token divides them. From
DOCTOR:

```
(MEMORY MY
    (0 YOUR 0 = LETS DISCUSS FURTHER WHY YOUR 3)
    (0 YOUR 0 = EARLIER YOU SAID YOUR 3)
    (0 YOUR 0 = BUT YOUR 3)
    (0 YOUR 0 = DOES THAT HAVE ANYTHING TO DO WITH THE FACT THAT YOUR 3))
```

`MEMORY MY` declares `MY` as the trigger keyword; each line is a decomposition
(`0 YOUR 0`) `=` reassembly (`… YOUR 3`). See [`01`](01-eliza-engine.md) §6.1.

---

## 7. Special keywords

| Keyword | Role |
|---|---|
| `NONE` | Reassemblies used when no keyword is found (contentless fallbacks). **Required.** |
| `MEMORY` | Declares the memory trigger keyword and transforms. **Required** for recall. |
| `START` | Optional no-op marker after the greeting. |
| `GOODBYE` | Optional closing line shown on `/quit` (ELIZA 6617 extension; not in the historical script). If absent, the CLI uses a default farewell in the declared language (English if no language is declared). |
| `LANG` | Optional language code, e.g. `(LANG FR)` or `(LANG RU)` (extension). Lets a front-end localise its chrome to the script's language. Absent ⇒ English. |

The parser must accept a script lacking `MEMORY` (recall simply disabled) and should
**warn** if `NONE` is missing, since the engine then has no fallback.

---

## 8. Parser requirements (F-SCR-01…03)

- **Tolerant tokeniser:** handle comments, arbitrary whitespace/newlines, tight and
  loose set spacing, and both `/TAG` attachments.
- **Diagnostics:** on malformed input, report `line:col: message` and fail the load
  cleanly — never crash, never partially apply (N-03).
- **Validation pass** after parse:
  - every `(=KEYWORD)` / redirect target exists;
  - every `(/TAG)` used in a decomposition has at least one member;
  - every reassembly component index is within the decomposition's arity;
  - the greeting and a final `()` are present.
  Unresolved references are **warnings** by default (the historical script must still
  load) and can be promoted to errors with a strict flag for extended scripts.
- **Immutability:** parsed scripts are read-only at runtime and allocated in a single
  arena (see [`03-architecture.md`](03-architecture.md)) for O(1) teardown.

---

## 9. In-memory data model (informative)

A faithful, minimal model the parser targets (see `03` for the actual headers):

```
script  = { greeting, memory_keyword, memory_rules[], keywords[], tags[] }
keyword = { word, substitution?, rank, tags[], rules[] }
rule    = { decomposition: elem[], reassembly: template[], cursor }
elem    = WILDCARD | COUNT(n) | LITERAL(word) | SET(word[]) | TAG(name[])
template= NORMAL(part[]) | NEWKEY | REDIRECT(keyword) | PRE(part[], keyword)
part    = LITERAL(word) | REF(n)
```

---

## 10. Embedded vs. external scripts

- **Embedded (historical, default):** `scripts/doctor.eliza` is converted at build
  time into a C byte array (`src/scripts_embedded.c`) by a small codegen step
  (`tools/`), so `./eliza` needs no files and the fidelity test is hermetic
  (F-SCR-04).
- **External (`ext`):** `--script PATH` / `/script PATH` loads any `.eliza` file at
  runtime (F-SCR-05). French and Russian scripts ship as examples of
  language-specific scripts (F-EXT-01).

---

## 11. Reference: the DOCTOR script

The authoritative transcription lives at `scripts/doctor.eliza`, copied verbatim from
Anthony Hay's CC0 transcription of the CACM 1966 appendix (see
[`06-licensing.md`](06-licensing.md)). It defines, among others, the keywords
`SORRY, REMEMBER, IF, DREAM(T/ED/S), ALIKE/SAME (→DIT), FEEL/THINK/BELIEVE/WISH
(/BELIEF), COMPUTER, AM/ARE/WAS/WERE, I, YOU, MY, YOUR, ME, CAN, WHAT, BECAUSE, WHY,
EVERYONE, ALWAYS, LIKE, DIT, NONE` and the `MEMORY MY` block. Do not edit it to
change behaviour; changes to historical behaviour are made only to match the primary
source, and are recorded in the Milestone 3 notes.
