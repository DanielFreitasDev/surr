---
name: A model's license is checked on the original model's repository
description: handy-computer declared apache-2.0 for Whisper Large v3 Turbo until 2026-10-16; OpenAI publishes the Turbo under MIT. surr copied the error from Handy's catalog until 0.5.
type: project
category: gotcha
date: 2026-12-02
---
A model's license is checked on the original model's repository, not on the
converter's: the conversion's metadata may be wrong.

**Problem/Context:** until 0.5, the catalog, the README and
`docs/THIRD-PARTY.md` said that Whisper Large v3 Turbo is Apache 2.0. It is MIT:
`openai/whisper-large-v3-turbo` declares `license: mit`, and the current
`LICENSE` of the `handy-computer` copy is OpenAI's MIT. In the revision that
surr pinned (`5eaf945c`, July 2026), the `handy-computer` page said apache-2.0;
it corrected it on 2026-10-16 ("Correct license metadata", commit `c70af6f8`).
Whisper Large v3, without the Turbo, really is Apache 2.0.

**Why it matters:** the license says what can be redistributed and with what
attribution, and surr has redistributed copies since 0.6. Whoever converts and
quantizes inherits the original's license; the conversion's metadata may be
wrong.

**How to apply:** a new model in the catalog or in a copy is checked on the
original model's page (`model_info(...).card_data.license` through the API, and
the `LICENSE` file), not only on the converter's. A divergence is noted in
THIRD-PARTY.

**Evidence:** on 2026-12-02, through the Hub's API: `openai/whisper-large-v3-turbo`
→ `mit`; `openai/whisper-large-v3` → `apache-2.0`;
`handy-computer/whisper-large-v3-turbo-gguf` → `apache-2.0` at revision
`5eaf945c` and `mit` at `18ada752`. The other four origins match the original
(apache-2.0 and cc-by-4.0).
