# 01 — The ELIZA Engine Algorithm

> Reference for the script-agnostic conversational engine (`core`). Companion to
> [`02-script-format.md`](02-script-format.md) (data format) and
> [`specification.md`](specification.md) (scope). Primary sources are listed in
> [`references.md`](references.md); this document is the implementable distillation.

The engine is a **deterministic interpreter** of a script. It knows *how* to carry a
conversation; the script supplies *what* to say. Nothing in this document is specific
to DOCTOR — all DOCTOR-specific behaviour is data.

---

## 1. High-level loop

For each line of user input, the engine computes exactly one response:

```
function RESPOND(input) -> response
    text      ← NORMALISE(input)            # §2
    words     ← TOKENISE(text)              # §2
    keystack  ← SCAN(words)                 # §3  (also applies substitutions)
    if keystack is empty
        return FALLBACK(words)              # §6  (memory or NONE)
    return TRANSFORM(words, keystack)       # §4, §5
```

This mirrors the pseudocode in Jurafsky & Martin, *Speech and Language Processing*
(Fig. 15.5), expanded to the full set of control constructs the 1966 engine
supports.

```
function ELIZA GENERATOR(sentence) returns response
   Let w be the word in sentence with the highest keyword rank
   if w exists
       Let r be the highest-ranked rule for w that matches sentence
       response ← Apply the transform in r to sentence
       if w is the memory keyword
           future ← Apply a 'memory' transform to sentence
           Push future onto the memory queue
   else
       Either  response ← Apply the NONE transform
       Or      response ← Pop the oldest response from the memory queue
   return response
```

---

## 2. Input normalisation and tokenisation (F-ENG-02, F-ENG-03)

Historical behaviour (the `core` working alphabet is ASCII uppercase):

1. **Case fold.** Convert letters to uppercase. (The 1966 program worked entirely in
   upper case.)
2. **Punctuation and delimiters.** The original treats a small set of characters as
   sentence **delimiters** — notably comma `,` and period `.`. The rule we implement:

   - Scan words left to right building the keystack (§3).
   - When a delimiter is reached **after at least one keyword has already been
     found**, the remainder of the line is discarded for the purpose of building the
     response. In other words, ELIZA responds to the clause containing its best
     keyword, not the whole multi-clause line.
   - Other punctuation that is not a delimiter is dropped.

   > ✅ **Resolved (Milestone 2/3), `[FIDELITY]` in `engine.c`.** The delimiter set
   > is `, . ! ?` **and the word `BUT`**. On a delimiter: if a keyword has already
   > been found, stop (discard the rest); otherwise discard the words scanned so far
   > and continue. This reproduces the CACM transcript (e.g. "You are not very
   > aggressive but I think…" → "WHAT MAKES YOU THINK I AM NOT VERY AGGRESSIVE").
   > Still to double-check against the MAD-SLIP source.

3. **Whitespace.** Collapse runs of whitespace; words are maximal non-space,
   non-delimiter runs.
4. **Tokenise.** Produce an ordered list of word tokens, each remembering its index.

The engine preserves the historical ASCII behaviour while also folding the UTF-8
Latin-1 accents and Russian Cyrillic used by the bundled French and Russian scripts.
This byte-oriented support is deliberately limited to known case mappings; it is not
a general Unicode normalizer or tokenizer.

---

## 3. Keyword scan, ranking, and substitution (F-ENG-04, F-ENG-05)

Walk the token list once. For each word, look it up in the script dictionary:

- **Not a dictionary word:** leave it in the working text, move on.
- **Has a substitution** (e.g. `(YOU = I …)`): replace the word *in the working
  text* with its substitute (`YOU` → `I`). Substitutions are how person-swapping
  (I↔YOU, MY↔YOUR, AM↔ARE, …) happens *before* matching, so decomposition rules see
  the reflected text.
- **Is a keyword** (has a rank, explicit or default `0`): record it on the
  **keystack**.

Crucial detail — **substitution vs. keyword identity are independent:**

> When a word has both a substitution and rules (e.g. `(YOU = I ((0 I ARE 0) …))`),
> the working text gets the **substitute** (`I`), but the keystack entry and the
> rules to apply are those of the **original keyword** (`YOU`). The decomposition
> `(0 I ARE 0)` then matches the substituted text. Getting this wrong breaks the
> canonical dialogue.

**Keystack ordering (F-ENG-04):**

- Ordered by **rank descending**.
- **Ties** are broken by **first appearance** (earlier word in the sentence ranks
  higher). An equal-rank keyword found later does **not** displace one found earlier.
- Default rank is `0` for keywords declared without a number.

Only keywords are stacked. At most one keyword's rules fire per response, except that
`NEWKEY` (§5) lets the engine fall through to the next keyword on the stack.

---

## 4. Decomposition matching (F-ENG-06)

Each keyword owns an ordered list of **transformation rules**; each rule is a
decomposition pattern plus one or more reassembly templates. The engine tries the
keyword's decomposition patterns **in declared order** and uses the first that
matches the working text.

A decomposition pattern is a sequence of elements matched against the word list:

| Element | Matches | Notes |
|---|---|---|
| `0` | **zero or more** consecutive words | The wildcard. Requires backtracking. |
| `n` (positive integer) | **exactly `n`** consecutive words | Supported by the engine; unused by DOCTOR. |
| `WORD` (a literal) | that exact word | After substitution has been applied. |
| `(* A B …)` | **any one** word equal to `A`, `B`, … | Inline synonym set. |
| `(/TAG …)` | **any one** word tagged with any listed tag | DLIST class match (e.g. `(/FAMILY)`). |

Matching produces **numbered components** (1-indexed), one per decomposition
element, each capturing the span of words that element consumed. A `0` may capture
the empty span. These components are what reassembly templates reference.

**Example** (from DOCTOR, keyword `I` after substitution of `YOU`):

```
working text : I ARE 0 (DEPRESSED) ...    ; user said "I am depressed", I→you? see note
decomposition: (0 YOU ARE 0 (*SAD UNHAPPY DEPRESSED SICK) 0)
components   : 1=⟨…⟩ 2=YOU 3=ARE 4=⟨…⟩ 5=DEPRESSED 6=⟨…⟩
```

> Implementation note: the `0` wildcard makes matching a backtracking search —
> each `0` must be able to give back words so a following literal/set/tag can match.
> A clean recursive matcher (pattern index, word index) is the simplest correct
> approach; see [`03-architecture.md`](03-architecture.md).

If **no** decomposition for the chosen keyword matches, the engine moves to the next
keyword on the keystack (as if `NEWKEY`); if the keystack is exhausted, it falls back
(§6).

---

## 5. Reassembly and control constructs (F-ENG-07, F-ENG-08)

Each decomposition rule carries a list of reassembly templates and a **per-rule
cursor**. When the rule matches, the engine takes the template at the cursor, then
advances the cursor (wrapping to 0). This round-robin is what gives ELIZA its
non-repeating feel and **must be deterministic** (F-ENG-12) — no randomness.

Template element semantics:

| Template | Produces |
|---|---|
| `WORD` (literal) | the literal word |
| `n` (integer) | the text captured by decomposition component `n` |

Four **control** reassemblies change flow instead of (or before) producing text:

1. **`NEWKEY`** — abandon the current keyword and retry with the next keyword on the
   keystack. If none remain, fall back (§6). Used to say "this keyword had nothing
   useful here, try the next idea."

2. **`(=KEYWORD)`** — **redirection.** Discard the current keyword's rules and
   reprocess the *same* working text using `KEYWORD`'s rules. Example: `(HOW (=WHAT))`
   makes `HOW` behave like `WHAT`. A keyword may be *only* a redirect.

3. **`PRE (template) (=KEYWORD)`** — **pre-transformation.** Build an intermediate
   phrase from `template` (using the current components), then reprocess that phrase
   as if it were fresh input, under `KEYWORD`. Example from DOCTOR:
   ```
   (YOU'RE = I'M ((0 I'M 0) (PRE (I ARE 3) (=YOU))))
   ```
   "YOU'RE X" → substitute to "I'M X" → PRE builds "I ARE X" → reprocess under `YOU`.

4. A template may itself be the redirect `(=KEYWORD)` with no preceding decomposition
   match work — handled as case 2.

**Response construction** for a normal (non-control) template: concatenate literal
words and the captured component texts in template order, with single-space joins,
and emit the result. Trailing/duplicated spaces are normalised.

---

## 6. Fallback: MEMORY and NONE (F-ENG-09, F-ENG-10)

### 6.1 The MEMORY mechanism

The script names one **memory-trigger keyword** (in DOCTOR: `MY`) and a small list of
**memory transforms** (decomposition `=` reassembly pairs). The mechanism:

- **On trigger:** whenever an input is processed in which the memory keyword appears,
  the engine *additionally* applies one memory transform (selected round-robin) to
  the input and **pushes** the resulting sentence onto a bounded **FIFO queue**. This
  happens alongside the keyword's normal response — the user sees the normal
  response; the memory is stored silently for later.
- **On empty keystack:** before resorting to `NONE`, if the memory queue is
  non-empty the engine may **pop the oldest** stored sentence and emit it. This is
  what lets ELIZA say, several turns later and apparently out of nowhere, "DOES THAT
  HAVE ANYTHING TO DO WITH THE FACT THAT YOUR BOYFRIEND MADE YOU COME HERE".

Bounds and selection:

- The queue has a **fixed capacity** (the historical size is small — on the order of
  a handful of entries). When full, the oldest entry is dropped on push.
- Whether an empty-keystack turn uses memory **or** `NONE` is governed by a
  deterministic rule in the original (a counter/limit, not a random choice).

  > ✅ **Resolved (Milestone 2/3), `[FIDELITY]` in `engine.c`.** The memory queue is
  > a bounded FIFO; its rotation cursor **starts at the last transform** (so the
  > first stored memory uses the 4th DOCTOR transform), and an empty keystack
  > **prefers a memory recall over `NONE`** when the queue is non-empty. These
  > reproduce the CACM transcript exactly, including the final "Bullies." → "DOES
  > THAT HAVE ANYTHING TO DO WITH THE FACT THAT YOUR BOYFRIEND MADE YOU COME HERE".
  > The exact queue capacity and the reason the cursor starts at the last transform
  > remain to be confirmed against the MAD-SLIP source (and Anthony Hay's "Part 3"
  > notes on the original `HASH` function).

### 6.2 NONE

When the keystack is empty and no memory response is produced, emit the next `NONE`
reassembly (round-robin): "I AM NOT SURE I UNDERSTAND YOU FULLY", "PLEASE GO ON", etc.

---

## 7. Greeting (F-ENG-11)

On session start the engine emits the script's opening line (the first list in the
script file, e.g. "HOW DO YOU DO. PLEASE TELL ME YOUR PROBLEM"). `/reset` re-emits it.

---

## 8. Determinism and resource bounds (F-ENG-12, N-06)

- **No RNG in `core`.** All "choice" is round-robin via per-rule and global counters.
  Given a script and an input sequence, output is fixed. Any variety/shuffle feature
  is `ext`-only and must take an explicit seed so it too is reproducible.
- **Bounded state.** Runtime state is O(1) in the number of turns except for the
  (capped) memory queue and the (capped, `ext`) history. Per-turn working buffers are
  sized to the input; reject or safely truncate pathologically long lines with a
  documented limit rather than unbounded allocation.

---

## 9. Worked example — the canonical dialogue

This is the behaviour the fidelity gate asserts (see
[`05-testing.md`](05-testing.md), `tests/golden/cacm-1966.txt`). It demonstrates most
engine features: substitution, decomposition/reassembly, synonym sets, DLIST
`FAMILY`, `=`-redirection to `DIT`, and a final MEMORY recall.

```
YOU : Men are all alike.
ELIZA: IN WHAT WAY
YOU : They're always bugging us about something or other.
ELIZA: CAN YOU THINK OF A SPECIFIC EXAMPLE
YOU : Well, my boyfriend made me come here.
ELIZA: YOUR BOYFRIEND MADE YOU COME HERE
YOU : He says I'm depressed much of the time.
ELIZA: I AM SORRY TO HEAR YOU ARE DEPRESSED
YOU : It's true. I am unhappy.
ELIZA: DO YOU THINK COMING HERE WILL HELP YOU NOT TO BE UNHAPPY
YOU : I need some help, that much seems certain.
ELIZA: WHAT WOULD IT MEAN TO YOU IF YOU GOT SOME HELP
YOU : Perhaps I could learn to get along with my mother.
ELIZA: TELL ME MORE ABOUT YOUR FAMILY
YOU : My mother takes care of me.
ELIZA: WHO ELSE IN YOUR FAMILY TAKES CARE OF YOU
YOU : My father.
ELIZA: YOUR FATHER
YOU : You are like my father in some ways.
ELIZA: WHAT RESEMBLANCE DO YOU SEE
YOU : You are not very aggressive but I think you don't want me to notice that.
ELIZA: WHAT MAKES YOU THINK I AM NOT VERY AGGRESSIVE
YOU : You don't argue with me.
ELIZA: WHY DO YOU THINK I DON'T ARGUE WITH YOU
YOU : You are afraid of me.
ELIZA: DOES IT PLEASE YOU TO BELIEVE I AM AFRAID OF YOU
YOU : My father is afraid of everybody.
ELIZA: WHAT ELSE COMES TO MIND WHEN YOU THINK OF YOUR FATHER
YOU : Bullies.
ELIZA: DOES THAT HAVE ANYTHING TO DO WITH THE FACT THAT YOUR BOYFRIEND MADE YOU COME HERE
```

The final turn ("Bullies.") contains no keyword, so the engine pops the sentence
stored when the user earlier said "my boyfriend made me come here" (the `MY` memory
trigger), demonstrating §6.1.
