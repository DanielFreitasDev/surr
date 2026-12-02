---
name: Link para título com emoji no GitHub
description: emoji com seletor de variação (⚙️, 🎛️) deixa um U+FE0F invisível no id que o GitHub gera para o título; o link #-como-funciona do README não tinha destino. Confira os links no HTML que o gh api devolve.
type: project
category: gotcha
date: 2026-12-01
---
No GitHub, o id de um título que começa com emoji de seletor de variação
começa com esse seletor, que é invisível. Um link escrito pelo padrão dos
outros títulos (`#-como-funciona`) não leva a lugar nenhum.

**Problema/Contexto:** o link "Como funciona" do sumário do README apontava
para `#-como-funciona`, um id que o README renderizado não tem. Os outros
links do sumário levavam ao título certo. Achado em 2026-12-01, ao conferir
o README renderizado da 0.5.0; o link já estava assim na `main`.

**Causa:** alguns emojis são dois caracteres: o símbolo e o seletor de
variação U+FE0F, invisível, que pede o desenho colorido. No README, são o ⚙️
(U+2699 U+FE0F) e o 🎛️ (U+1F39B U+FE0F). Ao gerar o id, o GitHub descarta o
símbolo, mas guarda o U+FE0F: `## ⚙️ Como funciona` vira
`%EF%B8%8F-como-funciona`. Emoji de um caractere só (📦, 🚀, 🏆) não deixa
nada, e o id começa em `-` (`#-instalação`).

**Como aplicar:** num link para título com emoji, copie o id do HTML
renderizado; para o ⚙️ e o 🎛️, escreva `#%EF%B8%8F-…`. Para conferir todos
os links internos de uma vez, peça ao GitHub o README de um branch já
enviado e compare os `href="#…"` com os `id="user-content-…"`:

```bash
gh api -H "Accept: application/vnd.github.html+json" \
  "repos/DanielFreitasDev/surr/readme?ref=<branch>" > readme.html
python3 -I - readme.html <<'EOF'
import re, sys, urllib.parse
h = open(sys.argv[1], encoding="utf-8").read()
ids = set(re.findall(r'id="user-content-([^"]+)"', h))
links = {urllib.parse.unquote(l) for l in re.findall(r'href="#([^"]+)"', h)}
print(sorted(l for l in links if l not in ids) or "todo link tem destino")
EOF
```

Decodifique o `href` antes de comparar: os acentos chegam como `%C3%A7`, e
sem o `unquote` todo link com acento parece quebrado. O `verificar.sh` não
faz essa conferência, porque ela depende da rede e do GitHub.

**Evidência:** o HTML que o GitHub devolveu para o README do branch
`feat/pos-modelo-local` tem os ids `️-como-funciona` e `️-mais-controles`,
com o U+FE0F na frente (`%EF%B8%8F` codificado). Antes do conserto, só o
`#-como-funciona` não tinha destino; depois de a7904e1
(`docs(readme): conserta o link do sumário para Como funciona`), nenhum dos
32 destinos internos ficou sem título.
