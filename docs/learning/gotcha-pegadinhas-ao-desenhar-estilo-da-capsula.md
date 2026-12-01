---
name: Pegadinhas ao desenhar um estilo da cápsula
description: medidas fracionárias e formas pequenas no renderizador por software, borda do ShadowedRectangle, propriedade FINAL, contornos de ondas e espectro sem compressão.
type: project
category: gotcha
date: 2026-12-01
---
O que custou tempo aos dez estilos da 0.4. A cápsula roda na GPU no daemon,
mas o `surr-snapshot` e o teste do pacote desenham **por software**, e um
estilo tem de ficar certo nos dois.

- **`font.pixelSize` só aceita inteiro.** Com 13.5, o estilo inteiro não
  carrega ("int expected"), e o erro só aparece ao carregar.
- **Medida fracionária por software cai na grade de pixels.** Barras de 2,5 px
  saíam com 2 e 3 px. Um glifo montado com `Rectangle` menor que 1 px virava
  outra letra: o "i" virava "l". Use medidas inteiras, e glifos com `Shape`.
- **Círculo pequeno com gradiente sai octogonal por software** quando é um
  `Rectangle` com `gradient` e `radius`. Use `Shape` com
  `PathRectangle { radius }`.
- **O `Kirigami.ShadowedRectangle` pinta a borda por cima da sombra**, não do
  corpo. Uma borda translúcida deixa o fundo vazar num anel claro. Use cor de
  borda já misturada com o corpo; a Clássica usa `rgba(0.225, 0.225, 0.243, 0.99)`.
- **`left` é propriedade FINAL do `Item`.** `property real left` dá "Cannot
  override FINAL property", e o `qmllint` não acusa.
- **Ondas com contorno, sobrepostas, viram um "arame" branco** onde se cruzam,
  na linha do meio. O volume vem de gradiente, sem contorno (estilo Onda).
- **Espectro sintetizado com graves mais altos** precisa de compressão
  (potência 0,8), senão os agudos ficam com 2 a 3 px.
- **Largura que depende do `implicitWidth` do texto** pode dar laço de ligação
  quando a fonte muda entre fases: dê largura fixa ao tempo (estilo Vidro).
- **Relógio parado na miniatura:** com `live: false`, zere o relógio de passos.
  Senão o quadro parado pega um instante feio, como o cursor apagado do
  Terminal.

**Como aplicar:** desenhe com medidas inteiras e rode o laboratório por
software antes de dar o estilo por pronto (`AGENTS.md`, comandos).

**Evidência:** relatos dos quatro agentes que escreveram os estilos e as
folhas de contato do laboratório, na GPU e por software (2026-12-01).
