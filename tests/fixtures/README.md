# Arquivos de teste

## `audio/`

| Arquivo | O que é | Origem e licença |
|---|---|---|
| `fleurs-ptbr-1.wav` | fala lida em pt-BR, 7,1 s | FLEURS, item `fleurs_2932522176903992902` |
| `fleurs-ptbr-2.wav` | fala lida em pt-BR, 6,8 s | FLEURS, item `fleurs_5749381395454330053` |
| `fleurs-ptbr-3.wav` | fala lida em pt-BR, 6,7 s | FLEURS, item `fleurs_6145986351404589809` |
| `silencio-2s.wav` | 2 s de zeros | gerado por este projeto |
| `ruido-2s.wav` | 2 s de ruído branco fraco (semente 42) | gerado por este projeto |

Todos em WAV PCM 16 bits, 16 kHz, mono. As transcrições de referência estão em
`audio/referencias.json`.

**Atribuição.** Os três clipes `fleurs-ptbr-*` vêm do conjunto FLEURS
(*Few-shot Learning Evaluation of Universal Representations of Speech*), de
Conneau et al., Google, distribuído sob a licença
[Creative Commons Atribuição 4.0 (CC-BY 4.0)](https://creativecommons.org/licenses/by/4.0/),
em `huggingface.co/datasets/google/fleurs`, partição `pt_br`. Foram convertidos
para 16 kHz mono; o conteúdo não foi alterado.
