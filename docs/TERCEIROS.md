# Componentes de terceiros

O surr é GPL-3.0-or-later. Isto é o que ele usa de outros, com a licença e a
atribuição de cada um. Nada aqui é baixado sem você pedir: os modelos de
transcrição só chegam pela página **Modelos locais**.

## Código embutido no build

| Componente | Onde | Licença | Atribuição |
|---|---|---|---|
| [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp) v0.5.2 | `third_party/transcribe.cpp` (submódulo, commit `af4ea6d4`) | MIT | © 2026 The transcribe.cpp authors (`third_party/transcribe.cpp/LICENSE`) |
| [ggml](https://github.com/ggml-org/ggml) | dentro da transcribe.cpp (`ggml/`) | MIT | © 2023–2026 The ggml authors (`third_party/transcribe.cpp/ggml/LICENSE`) |

Os dois são compilados só no `surr-engine` (processo à parte), como bibliotecas
estáticas, com o backend Vulkan e o de CPU.

## Modelo embutido

| Modelo | Arquivo | Licença | Atribuição |
|---|---|---|---|
| [Silero VAD](https://github.com/snakers4/silero-vad) v6.2, convertido para GGUF F32 | `data/models/silero-vad-v6.2-F32.gguf` (1,2 MB) | MIT | © 2020-present Silero Team (`data/models/LICENSE.silero-vad`) |

O SHA-256 do arquivo é conferido no build (`data/CMakeLists.txt`) e pelo check
`motor` do `verificar.sh`.

## Modelos baixáveis (catálogo)

Baixados de `huggingface.co`, numa revisão fixa, e conferidos pelo SHA-256
(`src/core/catalog/models.json`). São os mesmos arquivos GGUF que o
[Handy](https://github.com/cjpais/Handy) usa. Desde a 0.6, o surr os baixa de
cópias na conta do projeto (`Daniel178452/<repositório>`), com o mesmo arquivo e
o mesmo SHA-256. Cada cópia leva a página e a licença da origem
(`handy-computer/<repositório>`), e a atribuição abaixo continua valendo.

| Modelo | Licença | Atribuição |
|---|---|---|
| Whisper Large v3 Turbo (Q8_0 e Q5_K_M) | [MIT](https://huggingface.co/openai/whisper-large-v3-turbo) (até a 0.5 o surr dizia Apache 2.0, como a origem dizia na revisão copiada; corrigido na 0.6) | OpenAI (Whisper); quantização de `handy-computer/whisper-large-v3-turbo-gguf` |
| Whisper Large v3 (Q8_0) | Apache 2.0 | OpenAI (Whisper); quantização de `handy-computer/whisper-large-v3-gguf` |
| Parakeet Ultra (Q8_0) | [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/) | NVIDIA (Parakeet TDT 0.6B v3); ajuste da Moondream (`moondream/parakeet-ultra`); quantização de `handy-computer/parakeet-ultra-gguf` |
| Parakeet TDT 0.6B v3 (Q8_0) | [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/) | NVIDIA; quantização de `handy-computer/parakeet-tdt-0.6b-v3-gguf` |
| Qwen3-ASR 1.7B (Q8_0) | Apache 2.0 | Alibaba (Qwen); quantização de `handy-computer/Qwen3-ASR-1.7B-gguf` |
| surr-ditado (Gemma 4 E2B ajustado), do pós-processamento, instalado no Ollama | Apache 2.0 | Google (Gemma 4 E2B, QAT Q4_0 de `google/gemma-4-E2B-it-qat-q4_0-gguf`); ajuste fino do projeto surr, em `Daniel178452/surr-ditado-e2b` (`tools/ajuste-fino/`) |

A CC-BY 4.0 pede atribuição: ela aparece na página **Modelos locais**, ao lado
de cada modelo, e aqui.

## Clipes de áudio

| Arquivo | Licença | Origem |
|---|---|---|
| `data/clips/teste-ptbr.wav` (o "Testar" do modo Local) | [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/) | FLEURS (Conneau et al., Google), item `fleurs_2932522176903992902`, convertido para 16 kHz mono (`data/clips/README.md`) |
| `tests/fixtures/audio/fleurs-ptbr-*.wav` | [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/) | FLEURS pt-BR (`tests/fixtures/README.md`) |
| `tests/fixtures/audio/silencio-2s.wav`, `ruido-2s.wav` | — | gerados pelo próprio projeto |

Os sons de início, fim e erro não são arquivos: são sintetizados pelo surr
(`src/platform/audio/FeedbackSounds.cpp`).

## Ideias vindas do Handy

O [Handy](https://github.com/cjpais/Handy) (© 2025 CJ Pais, licença MIT) foi a
referência da versão 0.2. **Nenhum código foi copiado**: o surr é C++/Qt e o
Handy é Rust/Tauri. Vieram de lá as ideias de:

- transcrever localmente com os GGUF da `handy-computer` e a transcribe.cpp;
- filtrar silêncio com o Silero VAD antes de transcrever;
- guardar o histórico com o áudio, favoritos e retranscrição;
- palavras personalizadas, remoção de hesitações e pós-processamento por LLM
  com perfis por provedor;
- modos de tecla alternar e híbrido, sons de feedback, espaço ao final.

Onde o surr fez diferente para fazer melhor, o motivo está em
`docs/ARQUITETURA.md` e em `docs/learning/` (por exemplo: o motor em processo
separado, para um crash do driver de vídeo não derrubar o app; o endereço de
*loopback* que ignora o proxy, defeito que o Handy teve; e a cadeia que nunca
cola texto de erro).
