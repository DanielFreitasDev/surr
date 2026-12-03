---
name: Provedores de transcrição na nuvem, com o formato de cada um
description: Quem transcreve áudio por API em 2026-12, em que formato (multipart da OpenAI, Deepgram, próprio), os modelos e as diferenças de campo que o catálogo da 0.8 descreve; fontes oficiais.
type: reference
category: reference
date: 2026-12-03
---
Quase todo provedor fala o formulário com arquivo do `/audio/transcriptions` da
OpenAI, mas cada um muda algum nome de campo; o catálogo
(`src/core/catalog/transcription.json`) guarda essas diferenças. A Anthropic não
transcreve.

**Problema/Contexto:** a 0.8 abriu a Transcrição para o provedor à escolha
(pedido do Daniel em 2026-12-03, `docs/plano/0.8-NUVEM.md`). Conferido nas
páginas oficiais em 2026-12-03:

| Provedor | Caminho | Diferenças | Modelo padrão no catálogo |
|---|---|---|---|
| OpenAI | `/v1/audio/transcriptions` | `gpt-transcribe` usa `languages[]` no lugar de `language` ("não mande os dois") e termos em `keywords[]` (sem `<`, `>` nem quebra de linha, ou o pedido inteiro volta recusado) | `gpt-transcribe` |
| Groq | `/openai/v1/audio/transcriptions` | igual à OpenAI; `prompt` até 224 tokens | `whisper-large-v3-turbo` |
| OpenRouter | `/api/v1/audio/transcriptions` | aceita o multipart da OpenAI; 25 MB; lista só de transcrição em `/api/v1/audio/transcriptions/models` (31 modelos de 13 fabricantes em 2026-12-03, inclusive Deepgram, ElevenLabs, AssemblyAI e Gemini) | `openai/whisper-large-v3-turbo` |
| Mistral | `/v1/audio/transcriptions` | sem `prompt` nem `response_format`; termos em `context_bias` repetido, até 100 | `voxtral-mini-latest` |
| xAI | `/v1/stt` | `keyterm` repetido (100 × 50 caracteres); `format=true` só com idioma; **o arquivo tem de ser o último campo** | `grok-voice-transcribe-2.0` |
| Together | `/v1/audio/transcriptions` | `prompt` só nos Whisper; 80 MB | `openai/whisper-large-v3` |
| DeepInfra | `/v1/openai/audio/transcriptions` | `prompt` só para termos | `openai/whisper-large-v3-turbo` |
| ElevenLabs | `/v1/speech-to-text` | chave em `xi-api-key`; `model_id`, `language_code`, `keyterms` (até 1000, 50 caracteres, 5 palavras, sem `< > { } [ ] \`, **20% a mais no preço**); `tag_audio_events=false` evita "(risos)" | `scribe_v3` |
| Deepgram | `/v1/listen` | `Authorization: Token`; áudio cru no corpo; parâmetros na URL (`model`, `smart_format`, `language` ou `detect_language=true`, `keyterm` repetido, até 500 tokens); texto em `results.channels[0].alternatives[0].transcript` | `nova-3` (aceita `pt`, `pt-BR`) |

Saem do ar na OpenAI em **2027-02-26**: `whisper-1`, `gpt-4o-transcribe`,
`gpt-4o-mini-transcribe` e `gpt-4o-transcribe-diarize` (o catálogo avisa na
tela). Sem transcrição por API: Anthropic (a API do Claude recebe texto, imagem
e PDF), Cerebras, Moonshot, Nebius e LM Studio. Google Cloud STT e AWS
Transcribe pedem credenciais de nuvem, não uma chave. Gemini tem o
`gemini-3.5-transcribe`, mas pela Interactions API, fora do formato da
OpenAI (pelo OpenRouter, entra). Servidores no próprio computador que falam o
formato: speaches, LocalAI, vLLM, Ollama (modelos com áudio) e o do whisper.cpp
(com `--inference-path /v1/audio/transcriptions`).

**Por que importa:** mandar um campo que o provedor não conhece pode fazer o
pedido inteiro voltar recusado, e o ditado se perde por um detalhe de nome.

**Como aplicar:** provedor novo é uma entrada no catálogo; antes, confira na
documentação oficial os nomes dos campos e mande só os documentados. Mudou um
modelo ou uma data de desligamento? Atualize o catálogo e o `verified`.

**Evidência:** páginas oficiais lidas em 2026-12-03 (developers.openai.com
`speech-to-text` e `deprecations`; openrouter.ai `stt.md` e a lista pública;
docs.mistral.ai `audio/transcriptions`; docs.grok.com `speech-to-text`;
docs.together.ai; docs.deepinfra.com `speech.md`; elevenlabs.io
`speech-to-text/convert` e `models`; developers.deepgram.com
`pre-recorded-audio`, `keyterm`, `language-detection`, `errors`;
platform.claude.com `llms.txt`, sem nenhuma página de áudio). O formato de
cada um é provado em `tests/CloudProviderTest.cpp` contra um servidor falso;
Groq e servidor próprio, também com chamada real (FLEURS pt-BR, 2026-12-03).
