---
name: Transcription has Local and Cloud, and the Cloud is a catalog
description: Since 0.8, a cloud provider is data (transcription.json) and only two formats are code; a key borrowed between Transcription and Post-processing only at the official address; a local server enters as Custom.
type: project
category: decision
date: 2026-12-03
---
Transcription has two modes: **Local** (`surr-engine`) and **Cloud** (provider,
key and model of your choice). A provider is an entry in
`src/core/catalog/transcription.json`; the code only knows OpenAI's multipart
format and Deepgram's (`CloudProvider`).

**Problem/Context:** until 0.7 there were three fixed cards (Groq, Own Whisper
server, Local), made for Daniel's personal use. With the project public, he
asked on 2026-12-03 for a "generic, flexible and extensible" structure, without
limiting providers or models (`docs/plan/0.8-CLOUD.md`). His choices, when
asked: phases 1 and 2 (catalog and providers in OpenAI's format; Deepgram and
ElevenLabs directly), **borrowed key with the option to separate it**,
**a server on the computer itself inside Cloud, as "Custom"**.

**Why this way:**
- A catalog in data: a new provider does not touch the structure; ElevenLabs,
  xAI and Mistral deviate from the standard only in names, and became data, not
  a class.
- One class per provider was discarded: it would repeat the same sending, the
  deadline and the error translation in each one.
- A catalog downloaded from the internet was discarded: a remote list could
  divert the user's key to another host.
- Merging the Transcription and Post-processing catalogs into one was left for
  later: Post-processing works and did not need to change; the borrowed key
  gives the same gain (typing once) without redoing Post-processing.

**How to apply:**
- Key: each screen's own key wins; without it, the same provider's key on the
  other screen, **only** if Post-processing is on the official address. A
  borrowed key never comes back borrowed; Custom and the own server never lend.
  A key only over https, or http to the computer itself.
- Contract: `Transcription/provider` keeps the `groq` default; Groq and the own
  server stay in `groqModel`, `cepifyBaseUrl`, `groq.apiKey` and
  `cepify.apiKey`; the new ones in `Transcription.<id>/model|baseUrl` and
  `stt.<id>.apiKey`.
- File and retranscription use the model and the Vocabulary from the
  configuration, like dictation (before they went on the default model and
  without Vocabulary).

**Evidence:** `tests/CloudProviderTest.cpp` (each provider's request against a
fake server) and `tests/CloudSetupTest.cpp` (keys and configuration), both
proved red with the defect planted; end-to-end dictation with Custom on a local
fake server (`'copied'`, WER 0%); real calls to Groq and the own server with
the FLEURS pt-BR clips, on 2026-12-03.
