---
name: The LLM connection timeout stops at send; a thinking model needs tokens
description: the 10 s connection timeout fired while the model was thinking; a low max_tokens truncated qwen3 before the answer.
type: project
category: gotcha
date: 2026-12-01
---
**Problem/Context:** post-processing through Ollama (`qwen3:4b`) always failed:
first with `connect_timeout`, then with `truncated`.

**Cause:** (1) the 10 s "connection" timeout kept counting after the request
left, while the model was thinking; (2) the output token limit was computed from
the text size (1061), and qwen3's reasoning spends that before writing the
answer.

**Solution:** the connection timeout stops at `requestSent` (from then on the
total timeout applies); `maxOutputTokens = qBound(4096, len/2 + 4096, 16000)`.

**How to apply:** the connection timeout measures only connecting and sending.
Reasoning models are still slow (tens of seconds) and sometimes overflow even
4096 — the design pastes the original in those cases.

**Evidence:** `LlmClientTest::totalTimeoutAndCancel`; F8.7 evaluation (5 of 26
truncated, all falling back to the original).
