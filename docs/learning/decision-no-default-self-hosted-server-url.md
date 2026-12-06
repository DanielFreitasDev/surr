---
name: The own Whisper server has no default address in the code
description: the own server's address cannot be in the public repository; empty default and isConfigured() false until the user types it.
type: project
category: decision
date: 2026-10-28
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-10-28 — The own Whisper server has no default address in the code

**Category:** Architecture decisions

**Problem/Context:** The repository was going public, and the own Whisper
server's address could not appear in it. It was the default in two places
(`CepifyProvider::defaultBaseUrl()` and the `SURR_GET` of `cepifyBaseUrl`), in
the tests, in the documentation and in old commit messages.

**Solution or insight:** The default became empty. With no base, the endpoint is
invalid and `isConfigured()` returns false, so the tray shows "Setup required"
until the user types the address. `surr-probe-transcribe` now reads the address
from the `surrrc` (`Settings().cepifyBaseUrl()`), because it depended on the
default. On this machine the address was written to the `surrrc` with
`kwriteconfig6`, so the daemon stays the same. The tests use
`whisper.exemplo.com.br`.

The `CLAUDE.md` rule ("every new key needs a usable default") still holds: the
usable default is Groq, which is the default service.

**Why it matters:** Removing it from the files is not enough for a public
repository: Git history keeps every old version. Any value that cannot be public
has to leave the history too (and the commit messages), before publishing.
