---
name: Os modelos vêm de cópias na conta do projeto no Hugging Face
description: desde a 0.6 o catálogo aponta para cópias (mesmo arquivo, mesmo SHA-256) na conta do projeto, com a origem em `origin`; o modelo do surr mora ali e se instala no Ollama por um botão.
type: project
category: decision
date: 2026-12-02
---
Desde a 0.6, os seis modelos de voz do catálogo vêm de cópias na conta do
projeto no Hugging Face (`Daniel178452/<nome da origem>`), com o mesmo arquivo e
o mesmo SHA-256 da origem (`handy-computer`). O modelo de pós-processamento
do surr (`Daniel178452/surr-ditado-e2b`) mora na mesma conta, e um botão da
página Pós-processamento o instala no Ollama.

**Problema/Contexto:** pedido do Daniel em 2026-12-02, por voz: "um
repositório meu, um link de download para cada um, sendo meu, em vez de
depender de terceiros". Se a origem sumir, quem instala o surr não consegue
baixar modelo nenhum. Perguntado, ele escolheu o Hugging Face na conta dele
(não o R2 da Cloudflare) e o botão no surr mais o README.

**Por que assim:**

- **Mesmo arquivo, mesma soma.** O catálogo só troca `repository` e
  `revision`; nenhum código de download muda, e o check `catalogo` continua
  valendo. A origem fica em `origin` (repositório e revisão fixa), para a
  atribuição e para refazer a cópia (`tools/espelho-hf/espelha.py`).
- **Hugging Face, não GitHub Releases.** O GitHub limita cada arquivo de
  release a 2 GiB: o Qwen3-ASR tem 2,19 GB e o E2B, 3,35 GB. O Hugging Face
  já era o host do catálogo. Os downloads redirecionam para `*.hf.co`
  (`us.aws.cdn.hf.co` em 2026-12-02), que o `hf.co` dos hosts padrão cobre.
- **Só o que o surr baixa.** As outras quantizações da origem somam 32,9 GB
  sem uso; a cópia leva 6,84 GB de modelos de voz, mais os 3,35 GB do E2B.
- **Licenças.** Apache 2.0 (Whisper, Qwen3-ASR, Gemma 4) e CC-BY 4.0
  (Parakeet) permitem redistribuir com atribuição. Cada cópia leva a página
  da origem, na revisão copiada, com um aviso de cópia no alto. Na revisão,
  o crédito do Parakeet Ultra foi corrigido: o ajuste é da Moondream
  (`moondream/parakeet-ultra`); a `handy-computer` só quantizou.
- **O botão instala pela API do Ollama**, não pelo `ollama pull hf.co/…`:
  baixa pelo `ModelDownloader` (SHA-256, retomada, progresso) e cria com o
  `RENDERER gemma4`, o da medição. O `pull` também serve desde que o
  repositório traz `template`, `params` e `system`: sem eles, o Hub entregava o
  Gemma 4 sem a receita medida
  ([pegadinha](gotcha-ollama-no-pos-processamento.md), item 9;
  [arquitetura](../ARQUITETURA.md)).
- **Cada repositório tem a página completa, em português** (pedido do Daniel,
  "tudo que tiver direito"): faixa, ficha técnica, desempenho medido, licença,
  `NOTICE`, `SHA256SUMS`, a página da origem guardada (`ORIGEM.md`) e a
  coleção que junta os seis. As páginas das cópias saem de
  `tools/espelho-hf/paginas/`; a do modelo do surr, de
  `tools/ajuste-fino/publicacao/` ([o que o Hub faz com elas](gotcha-paginas-do-hugging-face.md)).

**Alternativas descartadas:** o R2 da Cloudflare, que é infraestrutura da
empresa; copiar o repositório inteiro da origem; e o `ollama pull hf.co/…`
no botão.

**Como aplicar:** modelo novo no catálogo entra pela ferramenta
([`tools/espelho-hf/`](../../tools/espelho-hf/README.md)). Para trocar de
conta, rode a ferramenta com a conta nova e `--gravar`. A origem nunca sai do
catálogo nem do `docs/TERCEIROS.md`.

**Evidência:** em 2026-12-02, `tools/espelho-hf/espelha.py` criou as cinco
cópias (`Daniel178452/whisper-large-v3-turbo-gguf`, `parakeet-ultra-gguf`,
`parakeet-tdt-0.6b-v3-gguf`, `Qwen3-ASR-1.7B-gguf`, `whisper-large-v3-gguf`)
e conferiu, pela API do Hub, o tamanho e o SHA-256 de cada um dos seis
arquivos. O `--gravar` fixou as revisões no catálogo, com a origem em
`origin`, e cada cópia ganhou a etiqueta `surr-0.6.0` nessa revisão. O
`surr-probe-models download`, com o catálogo novo, baixou os seis numa pasta
temporária e conferiu o SHA-256 (886 MB em 23 s); os downloads redirecionam
para `us.aws.cdn.hf.co`. O `Daniel178452/surr-ditado-e2b` tem o GGUF conferido
pelo Hub (`134fe565…`), e o `tools/e2e/modelo-pos.sh` instalou o modelo dali
num Ollama isolado pelo botão (D-Bus).
