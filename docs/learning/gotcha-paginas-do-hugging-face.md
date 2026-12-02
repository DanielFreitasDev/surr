---
name: Páginas de modelo no Hugging Face — o que o Hub faz com o Markdown e o YAML
description: selo sem link empilha (a imagem vira bloco); SHA-256 dentro da tabela estoura a coluna; `> [!NOTE]` vira um destaque azul; SVG pelo resolve aparece como imagem; `no` (norueguês) vira `false` no PyYAML e o validador recusa; o Ollama lê `template`, `params` e `system` do repositório.
type: project
category: gotcha
date: 2026-12-02
---
O Hub desenha o Markdown e lê o YAML de um jeito próprio: uma página que fica
certa no GitHub pode sair torta ou ser recusada. Valide no Hub antes de
publicar e capture a página publicada depois.

**Problema/Contexto:** as páginas das cópias e do surr-ditado-e2b, em
2026-12-02, conferidas numa captura do Chrome sem tela
(`google-chrome --headless=new --window-size=1400,5200 --screenshot`), não só
no Markdown. O que apareceu:

1. **Imagem solta é bloco.** Selos (`<img src="https://img.shields.io/…">`)
   lado a lado dentro de `<p align="center">` saem um embaixo do outro; os
   que estão dentro de `<a>` ficam na mesma linha. A página da NVIDIA contorna
   com um `<style>img{display:inline}</style>`; aqui, todo selo tem link.
2. **A coluna do texto é estreita** (~600 px numa janela de 1400). Um SHA-256
   (64 caracteres) numa tabela empurra as outras colunas e quebra o nome do
   arquivo em quatro linhas. A soma vai num bloco de código abaixo da tabela, e
   comando longo quebra com `\`.
3. **`> [!NOTE]` funciona:** vira um destaque azul, sem o título "Note".
4. **SVG pelo `resolve` aparece como imagem**, inclusive animado: o CDN
   responde `image/svg+xml` (o 307 do Hub diz `text/plain`, mas o navegador
   segue o redirecionamento). A faixa do alto é um SVG no próprio repositório.
5. **O YAML do alto passa por um validador** (`ModelCard(texto).validate()`,
   o mesmo do `git push`). Lendo a página da origem com o `yaml.safe_load`
   (YAML 1.1), o código do norueguês `no` virou `false` e o Hub recusou:
   `"language.29" with value "false" is not valid`. A ferramenta lê com o
   `BaseLoader` (tudo texto) e grava cada idioma entre aspas.
6. **O Hub monta a lateral sozinho** a partir dos metadados e dos arquivos:
   GGUF (parâmetros, arquitetura, cada quantização com o tamanho), árvore do
   modelo (`base_model` e `base_model_relation`), coleções e o artigo citado
   por um link do arXiv no texto.
7. **O botão "Use this model → Ollama"** usa os arquivos `template` (Go, não
   Jinja), `params` (JSON) e `system` do repositório, quando existem; sem
   eles, um molde genérico. Não dá para pedir o `RENDERER` do Ollama por ali
   ([pegadinha do Ollama](gotcha-ollama-no-pos-processamento.md), item 9).

**Por que importa:** nenhum desses defeitos dá erro no envio, menos o do
YAML; a página só fica feia, ou some a lateral. E o Daniel pediu, para todos os
modelos: "Bonito, estado da arte, bem bonito, moderno".

**Como aplicar:** antes de publicar, valide no Hub; depois, capture a página
publicada e olhe. Página nova de cópia segue o molde de
`tools/espelho-hf/paginas/`; imagem de conteúdo (gráfico, diagrama) se desenha
para a coluna estreita, com ~880 de largura e letra de 20 ou mais.

**Evidência:** capturas de 2026-12-02 da página do
`Daniel178452/whisper-large-v3-turbo-gguf` antes e depois dos ajustes; a
mensagem do validador acima; documentação do Hub
(`hub-docs/docs/hub/ollama.md` e `model-cards.md`, lidas no GitHub em
2026-12-02).
