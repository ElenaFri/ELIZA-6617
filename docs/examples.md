# Example Conversations

Real, reproducible transcripts (the engine is deterministic). Lines after `>` are
what you type; the rest are ELIZA's replies.

## Historical DOCTOR (1966)

The canonical opening of Weizenbaum's CACM conversation — reproduced
byte-for-byte (this is the fidelity gate, `tests/golden/cacm-1966.txt`).

```
HOW DO YOU DO. PLEASE TELL ME YOUR PROBLEM
> Men are all alike.
IN WHAT WAY
> They're always bugging us about something or other.
CAN YOU THINK OF A SPECIFIC EXAMPLE
> Well, my boyfriend made me come here.
YOUR BOYFRIEND MADE YOU COME HERE
```

Run: `./eliza`

## Extended English

Enriched vocabulary (`scripts/doctor-extended.eliza`): extra topics, nuanced
replies, and the context-aware "why" that quotes your previous line.

```
HOW DO YOU DO. PLEASE TELL ME YOUR PROBLEM
> i feel lonely
WHY DO YOU FEEL LONELY
> my work is stressful
WHAT ABOUT YOUR WORK
> i am exhausted
IS IT BECAUSE YOU ARE EXHAUSTED THAT YOU CAME TO ME
> why?
YOU SAID "I AM EXHAUSTED" - WHAT WOULD YOU LIKE TO EXPLORE ABOUT THAT
> thank you
YOU'RE WELCOME
```

Run: `./eliza --script scripts/doctor-extended.eliza`

## French (extended)

`scripts/doctor-extended-fr.eliza`: ELIZA speaks of herself in the feminine,
reflects emotions, and handles work/family vocabulary.

```
BONJOUR. DITES-MOI CE QUI VOUS PRÉOCCUPE
> je cherche du travail depuis mon diplôme
CHERCHER UN EMPLOI PEUT ÊTRE ÉPROUVANT
> mes parents ne me soutiennent pas
PARLEZ-MOI DAVANTAGE DE VOTRE FAMILLE
> je suis complètement épuisée
JE SUIS DÉSOLÉE D'APPRENDRE QUE VOUS ÊTES ÉPUISÉE
> pourquoi est-ce si dur pour moi
VOUS AVEZ DIT "JE SUIS COMPLÈTEMENT ÉPUISÉE" - QU'EST-CE QUE CELA ÉVOQUE POUR VOUS
```

Run: `./eliza --script scripts/doctor-extended-fr.eliza`

The Russian scripts (`doctor-ru.eliza`, `doctor-extended-ru.eliza`) behave the
same way. Any `.eliza` file can be loaded with `--script`.
