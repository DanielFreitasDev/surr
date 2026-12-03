---
name: A Transcrição tem Local e Nuvem, e a Nuvem é um catálogo
description: Desde a 0.8, provedor da nuvem é dado (transcription.json) e só dois formatos são código; chave emprestada entre Transcrição e Pós só no endereço oficial; servidor local entra como Personalizado.
type: project
category: decision
date: 2026-12-03
---
A Transcrição tem duas modalidades: **Local** (o `surr-engine`) e **Nuvem**
(provedor, chave e modelo à escolha). Provedor é uma entrada no
`src/core/catalog/transcription.json`; o código só conhece o formato
multipart da OpenAI e o da Deepgram (`CloudProvider`).

**Problema/Contexto:** até a 0.7 havia três cartões fixos (Groq, Whisper
próprio, Local), feitos para o uso pessoal do Daniel. Com o projeto público, ele
pediu em 2026-12-03 uma estrutura "genérica, flexível e extensível", sem
limitar provedores nem modelos (`docs/plano/0.8-NUVEM.md`). Escolhas dele,
perguntadas: fases 1 e 2 (catálogo e provedores no formato da OpenAI;
Deepgram e ElevenLabs direto), **chave emprestada com a opção de separar**,
**servidor no próprio computador dentro de Nuvem, como "Personalizado"**.

**Por que assim:**
- Catálogo em dados: provedor novo não mexe na estrutura; a ElevenLabs, a
  xAI e a Mistral fogem do padrão só em nomes, e viraram dado, não classe.
- Uma classe por provedor foi descartada: repetiria o mesmo envio, o prazo e
  a tradução de erros em cada uma.
- Catálogo baixado da internet foi descartado: uma lista remota poderia
  desviar a chave do usuário para outro host.
- Juntar os catálogos da Transcrição e do Pós-processamento num só ficou para
  depois: o Pós funciona e não precisava mudar; a chave emprestada dá o
  mesmo ganho (digitar uma vez) sem refazer o Pós.

**Como aplicar:**
- Chave: a própria de cada tela vence; sem ela, a do mesmo provedor na outra
  tela, **só** se o Pós-processamento estiver no endereço oficial. A
  emprestada nunca volta emprestada; Personalizado e servidor próprio nunca
  emprestam. Chave só por https, ou http para o próprio computador.
- Contrato: `Transcription/provider` segue com padrão `groq`; Groq e servidor
  próprio seguem em `groqModel`, `cepifyBaseUrl`, `groq.apiKey` e
  `cepify.apiKey`; os novos em `Transcription.<id>/model|baseUrl` e
  `stt.<id>.apiKey`.
- Arquivo e retranscrição usam o modelo e o Vocabulário da configuração,
  como o ditado (antes iam no modelo padrão e sem Vocabulário).

**Evidência:** `tests/CloudProviderTest.cpp` (o pedido de cada provedor contra
um servidor falso) e `tests/CloudSetupTest.cpp` (chaves e configuração), os
dois provados vermelhos com o defeito plantado; ditado de ponta a ponta com o
Personalizado num servidor falso local (`'copied'`, WER 0%); chamadas reais na
Groq e no servidor próprio com os clipes FLEURS pt-BR, em 2026-12-03.
