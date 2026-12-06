---
name: The daemon, the window and the command line assemble the services through the same code
description: Services::makeTranscriber and Services::postProcessConfig; the key is read from the vault at the moment of each use.
type: project
category: decision
date: 2026-12-01
---
**Problem/Context:** in 0.2, three processes need to assemble a transcription or
LLM service from the `surrrc` and KWallet: the daemon, the window (History,
File, Post-processing) and `surr --transcribe`.

**Decision:** a single point (`src/platform/Services.*`). The LLM key is read at
the moment of each use (with `SecretStore::refresh()`), never kept in a copy:
whoever saved the key in the window does not depend on the daemon having
received the notice. Edited prompts and keys are written on the spot, outside
the Apply/OK draft, as the transcription keys already did.

**Why it matters:** it is the same defect as 0.1.0 with the Groq key
(`bug-key-never-reached-daemon.md`), waiting to come back in each copy.

**Evidence:** `LlmKeysTest`, a cycle with post-processing on the test instance
(F8.6).
