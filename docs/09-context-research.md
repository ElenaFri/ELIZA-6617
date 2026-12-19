# 09 — Richer Context

## Privacy decision

ELIZA 6617 does not save or restore conversation transcripts or session state.
Conversation text can contain sensitive personal information; retaining it in browser
storage or local files would create persistence and deletion risks that are not
needed for the core experience. The browser transcript exists only in page memory
and is discarded when the page is closed or reset. User messages are processed by
the local engine and are not sent to a server.

When a script uses the `LAST` marker, the engine retains one bounded, normalized
input phrase in the live session. It is not a transcript or persistent history: it
is limited to 255 bytes, kept only in session memory, cleared by reset, and
discarded when the session ends. Scripts without `LAST` neither allocate nor
retain this context. The historical `MEMORY` mechanism remains separate and bounded
as well.

## Existing and new context behavior

- Every input is still matched independently against the active script's keywords
  and decomposition rules.
- The historical `MEMORY` transform can retain selected fragments and return one
  when a later turn has no matching keyword. Its fixed-capacity queue is cleared
  at reset and is never persisted.
- The engine records the most recent turn's tokens and decision trace for
  observability. These diagnostics do not affect replies.
- Extended scripts may use the `LAST` reassembly marker to insert the previous
  normalized input phrase, surrounded by quotation marks. This gives a deliberately
  narrow way to make a short follow-up (such as “why?”) refer to what the user just
  said. It performs no coreference resolution or inference.
- A context-bearing rule preserves the prior context so consecutive short
  follow-ups continue to refer to the same phrase. A new turn replaces it; reset
  clears it. If there is no prior phrase, rules requiring `LAST` are skipped in
  favor of the script's generic response.
- Context is normalized to the engine's uppercase token form before storage. It is
  captured before ELIZA's pronoun substitutions, so a quoted turn reflects the
  user's wording rather than the engine's reflected tokens. It is truncated only
  at complete token boundaries.

The feature is opt-in through the marker in a script response template. The
historical DOCTOR script does not use it, and its CACM golden transcript remains
byte-for-byte unchanged. The English, French, and Russian extended scripts use it
in their generic WHY follow-up handling.

## Limits and safety properties

- Context storage has a fixed 256-byte buffer per live session; there is no
  allocation per turn and no unbounded growth during long conversations.
- Only one normalized turn is retained; the engine does not store a conversation
  history or infer sensitive attributes.
- Quoted context is emitted as plain text by the front ends, not interpreted as
  markup.
- Context handling is deterministic and script-driven. A generic fallback remains
  available when there is no prior turn.
- This is not a natural-language understanding system. Context is only reused when
  a script explicitly places `LAST` in a response template.

## Validation

- Extended English, French, and Russian tests verify that “why?” refers to the
  preceding statement and that the user's pronouns are not rewritten in the quote.
- Repeated follow-ups retain the same antecedent; a new turn replaces it; reset
  clears it.
- The historical CACM transcript remains a byte-exact regression gate.
- Fixed-size storage bounds context independently of conversation length.
