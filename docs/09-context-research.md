# 09 — Richer Context Research

## Decision

ELIZA 6617 will not save or restore conversation transcripts or session state in
v1.0. Conversation text can contain sensitive personal information; retaining it
in browser storage or a local file would create persistence and deletion risks that
are unnecessary for the core experience. The browser demo keeps its transcript only
in page memory, and closing/reloading the page discards it. No user text is sent to
a server by the conversation engine.

This decision removes conversation history/session save-restore from the v1.0
requirements. It does not remove ELIZA's existing in-session MEMORY mechanism,
which is part of the historical algorithm and remains bounded to the live session.

## Current context mechanisms

- The engine processes each input independently, using that turn's normalized
  tokens and keyword stack.
- The historical `MEMORY` transform can retain selected fragments and return one
  when a later turn has no matching keyword. Its fixed-capacity queue is cleared
  at reset and is never persisted.
- The engine records the most recent turn's tokens and decision trace for
  observability. These are diagnostics, not semantic context, and do not affect
  replies.
- Scripts can recognize explicit forms and aliases, but the engine has no general
  coreference, topic model, pronoun resolution, or natural-language inference.

## Recommended richer-context direction

Treat richer context as an **opt-in extension**, not as a change to the historical
engine or its script. A future implementation should add a small, explicit
short-term topic state to the extended conversation path. It should:

1. Track only a bounded topic identifier selected by a declared script keyword;
   never retain or replay whole user messages.
2. Use that topic only for a narrow set of unambiguous follow-ups (for example,
   `why?` or `tell me more`) when the current turn contains no substantive topic.
3. Clear or replace the topic on `/reset`, script/language change, or a new
   substantive topic; keep all state in memory and discard it when the session ends.
4. Remain deterministic, allocation-free in the core path, and opt-in for extended
   scripts. The historical DOCTOR script and CACM golden transcript must remain
   byte-for-byte unchanged.
5. Never infer sensitive attributes or claim understanding beyond the explicit
   rule that fired. A generic fallback is preferable to a misleading contextual
   answer.

The current per-script MEMORY transforms do not meet this use case: they retain
selected utterance fragments and are triggered by a designated keyword, rather
than identifying a current topic for follow-up resolution. Reusing them for
implicit topic tracking would conflate two different behaviors.

## Validation criteria for a future implementation

- A follow-up with an established topic is routed to a topic-specific response.
- A follow-up without an established topic keeps the current generic behavior.
- A new substantive keyword replaces the previous topic; reset clears it.
- Irrelevant intervening turns do not cause unbounded state or stale-topic replies.
- Behavior is repeatable across identical input sequences.
- English historical golden tests remain byte-exact; French/Russian and extended
  scripts receive language-specific tests before opting in.
- Long conversations keep constant bounded context storage.
