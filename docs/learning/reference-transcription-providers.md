---
name: Cloud transcription providers, with each one's format
description: Who transcribes audio through an API in 2026-12, in what format (OpenAI multipart, Deepgram, own), the models and the field differences that the 0.8 catalog describes; official sources.
type: reference
category: reference
date: 2026-12-03
---
Almost every provider speaks OpenAI's `/audio/transcriptions` form with a file,
but each changes some field name; the catalog
(`src/core/catalog/transcription.json`) keeps those differences. Anthropic does
not transcribe.

**Problem/Context:** 0.8 opened Transcription to the provider of your choice
(Daniel's request on 2026-12-03, `docs/plan/0.8-CLOUD.md`). Checked on the
official pages on 2026-12-03:

| Provider | Path | Differences | Default model in the catalog |
|---|---|---|---|
| OpenAI | `/v1/audio/transcriptions` | `gpt-transcribe` uses `languages[]` in place of `language` ("do not send both") and terms in `keywords[]` (without `<`, `>` or line break, or the whole request comes back refused) | `gpt-transcribe` |
| Groq | `/openai/v1/audio/transcriptions` | same as OpenAI; `prompt` up to 224 tokens | `whisper-large-v3-turbo` |
| OpenRouter | `/api/v1/audio/transcriptions` | accepts OpenAI's multipart; 25 MB; transcription-only list at `/api/v1/audio/transcriptions/models` (31 models from 13 makers on 2026-12-03, including Deepgram, ElevenLabs, AssemblyAI and Gemini) | `openai/whisper-large-v3-turbo` |
| Mistral | `/v1/audio/transcriptions` | no `prompt` or `response_format`; terms in repeated `context_bias`, up to 100 | `voxtral-mini-latest` |
| xAI | `/v1/stt` | repeated `keyterm` (100 × 50 characters); `format=true` only with a language; **the file must be the last field** | `grok-voice-transcribe-2.0` |
| Together | `/v1/audio/transcriptions` | `prompt` only on Whisper; 80 MB | `openai/whisper-large-v3` |
| DeepInfra | `/v1/openai/audio/transcriptions` | `prompt` only for terms | `openai/whisper-large-v3-turbo` |
| ElevenLabs | `/v1/speech-to-text` | key in `xi-api-key`; `model_id`, `language_code`, `keyterms` (up to 1000, 50 characters, 5 words, without `< > { } [ ] \`, **20% more on the price**); `tag_audio_events=false` avoids "(laughs)" | `scribe_v3` |
| Deepgram | `/v1/listen` | `Authorization: Token`; raw audio in the body; parameters in the URL (`model`, `smart_format`, `language` or `detect_language=true`, repeated `keyterm`, up to 500 tokens); text in `results.channels[0].alternatives[0].transcript` | `nova-3` (accepts `pt`, `pt-BR`) |

Going off the air at OpenAI on **2027-02-26**: `whisper-1`, `gpt-4o-transcribe`,
`gpt-4o-mini-transcribe` and `gpt-4o-transcribe-diarize` (the catalog warns on
screen). Without transcription through an API: Anthropic (Claude's API takes
text, image and PDF), Cerebras, Moonshot, Nebius and LM Studio. Google Cloud STT
and AWS Transcribe ask for cloud credentials, not a key. Gemini has
`gemini-3.5-transcribe`, but through the Interactions API, outside OpenAI's
format (through OpenRouter, it fits). Servers on the computer itself that speak
the format: speaches, LocalAI, vLLM, Ollama (models with audio) and whisper.cpp's
(with `--inference-path /v1/audio/transcriptions`).

**Why it matters:** sending a field the provider does not know can make the whole
request come back refused, and the dictation is lost over a name detail.

**How to apply:** a new provider is an entry in the catalog; first, check the
field names in the official documentation and send only the documented ones. Did
a model or a shutdown date change? Update the catalog and the `verified`.

**Evidence:** official pages read on 2026-12-03 (developers.openai.com
`speech-to-text` and `deprecations`; openrouter.ai `stt.md` and the public list;
docs.mistral.ai `audio/transcriptions`; docs.grok.com `speech-to-text`;
docs.together.ai; docs.deepinfra.com `speech.md`; elevenlabs.io
`speech-to-text/convert` and `models`; developers.deepgram.com
`pre-recorded-audio`, `keyterm`, `language-detection`, `errors`;
platform.claude.com `llms.txt`, without any audio page). Each one's format is
proven in `tests/CloudProviderTest.cpp` against a fake server; Groq and an own
server, also with a real call (FLEURS pt-BR, 2026-12-03).
