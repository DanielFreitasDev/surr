# Sistema visual do surr

As regras da janela de configurações e da cápsula, com os valores e o porquê.
Os valores moram em código, aqui só o resumo:

- janela: [`src/qml/components/Brand.js`](../../src/qml/components/Brand.js);
- cápsula: [`src/qml/capsules/CapsuleTokens.js`](../../src/qml/capsules/CapsuleTokens.js)
  e o contrato [`CapsuleStyle.qml`](../../src/qml/capsules/CapsuleStyle.qml).

Quem confere: `tools/design/tokens.py` (todo par de cor da janela, nos dois
temas) e `tests/qml/tst_capsulas.qml` (tema, cor no tema, tons de estado e
grade da cápsula). Como medir uma imagem: [`tools/design/README.md`](../../tools/design/README.md).

## Princípios

1. **Claro e escuro são o mesmo desenho em duas luzes.** Mesma hierarquia e
   mesmo peso. Nenhum dos dois é o outro invertido.
2. **O acento é só para ação e estado.** O resto é neutro, e o neutro tem a
   tinta da marca: violeta quase preto no claro, branco no escuro.
3. **Uma luz só, de cima.** Toda sombra cai para baixo e é tingida, nunca
   cinza.
4. **Nada que só exista com GPU carrega informação.** Por software não há
   sombra do `ShadowedRectangle` nem `MultiEffect`, e a borda tem de bastar.
5. **Cor derivada em OKLCH, gravada em hex.** O matiz fica e só a
   luminosidade se move, porque uma mistura em sRGB passa por meios-tons
   apagados.

## Cor

### Superfícies e texto (janela)

| Token | Claro | Escuro | Papel |
|---|---|---|---|
| `windowBg` | `#f6f5fb` | `#121120` | fundo da página |
| `sidebarBg` | `#eeecf6` | `#0d0c18` | barra lateral |
| `card` | `#ffffff` | `#1a1929` | cartão |
| `cardHover` | `#fbfaff` | `#201f31` | cartão sob o mouse |
| `inset` | `#f3f2f9` | `#131222` | campo, trilho, segmentado (um degrau abaixo do cartão) |
| `raised` | `#ffffff` | `#2a2840` | o que flutua sobre o cartão |
| `text` | `#1b1830` | `#f1effa` | texto |
| `text2` | `#5c5873` | `#aaa5c3` | texto secundário |
| `text3` | `#6b697e` | `#8a85a0` | título de seção, dica de campo vazio, ícone de apoio |
| `fieldBorder` | `#1b1640` a 50 % | branco a 35 % | contorno de campo, rádio, interruptor desligado |

### Acento e estados

| Token | Claro | Escuro | Uso |
|---|---|---|---|
| `accent` | `#5b3df0` | `#a48bff` | link, item ativo, refinando |
| `accentFill` | `#6246ea` | `#7656f8` | botão principal (texto branco por cima) |
| `success` | `#0b7a6f` | `#3fd8c8` | pronto |
| `warning` | `#8a5a00` | `#ffc857` | aviso |
| `danger` | `#c0283c` | `#ff7a88` | erro |
| `dangerFill` | `#d4364a` | `#d4364d` | botão de perigo |
| `info` | `#2663c9` | `#60aaf3` | trabalhando (transcrevendo, carregando) |

Os chips usam o tom sobre o mesmo tom a 10–20 % (`*Soft`).

### Contraste medido (WCAG 2.2)

Texto pede 4,5:1; componente e borda de campo, 3:1. Pior caso de cada token em
qualquer superfície onde ele aparece (`tokens.py`, 0 pares reprovados):

| Par | Claro | Escuro | Antes |
|---|---|---|---|
| `text3` sobre a pior superfície | 4,55 (barra lateral) | 4,89 (cartão) | 2,96–4,42 |
| texto branco sobre `accentFill` | 5,86 | 4,71 | 4,35 no escuro |
| texto branco sobre `dangerFill` | 4,74 | 4,74 | 3,88 no escuro |
| `fieldBorder` sobre cartão / inset / barra lateral | 3,35 / 3,27 / 3,22 | 3,21 / 3,20 / 3,16 | 1,8–2,0 |
| `success` / `warning` / `danger` / `info` sobre o cartão | 5,21 / 5,93 / 5,82 / 5,66 | 9,77 / 11,24 / 6,91 / 7,03 | — |
| tom do chip sobre o próprio fundo suave | ≥ 4,53 | ≥ 5,06 | — |

### Pares das páginas

Cada página tem um par de cores do espectro do banner (`Brand.hues`), usado
no quadrado do ícone e nos destaques dela. São 11 páginas para 10 pares: o
Aplicativo volta ao violeta da marca, porque é a página do próprio surr.

## Sombra e elevação

Cinco degraus com nome. Cada um tem duas camadas: **contato** (curta, colada,
mais firme) e **ambiente** (larga e leve). A cor é a tinta do texto: `#2a2060`
no claro e `#05040c` no escuro. No escuro a sombra quase some, então o degrau
sobe também pela cor da superfície e por um fio de luz no topo (`sheen`:
branco a 7 %).

| Degrau | Onde | Contato [y, tamanho] | Ambiente [y, tamanho] | Alfa claro | Alfa escuro |
|---|---|---|---|---|---|
| `flat` | linhas, campos, chips | — | — | — | — |
| `card` | cartões das páginas | 1, 3 | 4, 14 | 0,07 / 0,05 | 0,34 / 0,22 |
| `floating` | barra de ações, menu, dica, aviso | 2, 6 | 8, 24 | 0,10 / 0,09 | 0,40 / 0,30 |
| `overlay` | diálogos | 4, 10 | 16, 40 | 0,14 / 0,12 | 0,48 / 0,38 |
| `window` | a própria janela (KWin) | 2, 8 | 10, 30 | 0,16 / 0,12 | 0,50 / 0,40 |

A cápsula tem a sua (`CapsuleTokens.shadowContact` e `shadowAmbient`), menor,
porque mora numa janela com só 24 px de folga em volta: claro 1, 3 e 6, 16;
escuro 2, 4 e 5, 16.

## Forma

- **Raios por nível:** cartão 14, controle 10, pequeno 7 (chip, tecla). O de
  dentro é o de fora menos o recuo, para as curvas ficarem concêntricas.
- **Fios de 1 px físico**, em posição inteira. Um fio fracionário vira 2 px
  borrados.
- **Borda opaca** quando ela encosta no papel de parede ou numa sombra: borda
  translúcida se mistura com o que está atrás e vira um anel sujo.

## Tipo

Fonte do sistema (Noto Sans no Plasma), sempre pelos tamanhos do tema do
Kirigami (`defaultFont`, `smallFont`), para acompanhar a fonte do usuário.
Peso: regular, com negrito para título e seleção. **Algarismos tabulares**
(`font.features: { "tnum": 1 }`) onde o número muda ao vivo: o tempo da
cápsula não empurra o resto.

## Ritmo

Espaçamento pelas unidades do Kirigami: `smallSpacing` 4, `mediumSpacing` 6,
`largeSpacing` 8 e `gridUnit` (18 px na fonte padrão; acompanha a fonte).
A mesma relação tem a mesma distância em todas as páginas.

## Movimento

**Janela:** uma tabela em múltiplos das durações do Kirigami, que seguem a
velocidade de animação do Plasma (zero desliga):

| Papel | Duração | Curva |
|---|---|---|
| micro: hover, pressionado, foco | `shortDuration` | OutCubic |
| estado: cor, borda, troca de estado | `longDuration` | OutCubic |
| deslocamento ou mudança de tamanho | `longDuration` × 1,5 | OutCubic |
| ambiente: papel de parede, troca de página | `longDuration` × 2 | OutCubic |

Só o que "pousa" (selo, marcação) usa OutBack.

**Cápsula:** os dez estilos falam a mesma língua (`CapsuleTokens.motion`). A
cápsula aparece, troca de fase e some como um objeto que muda:

| Papel | Na velocidade padrão | Curva |
|---|---|---|
| `fade`: aparecer, sumir, texto ou ícone que troca | 170 ms | OutCubic |
| `rise`: subir ao aparecer | 240 ms | OutCubic |
| `pop`: o corpo cresce ao aparecer, selo que pousa | 260 ms | OutBack 1,3 |
| `morph`: largura e posição entre fases | 300 ms | OutCubic |
| `level`: barras seguindo o microfone | 90 ms | OutQuad |

Ficam de fora só as exceções que são a identidade de um estilo: a mola da Ilha,
o tubo que liga do Terminal e o piscar do Neon. Animação contínua (pulso, onda,
anel) só roda com `animating`.

## Texto

O renderizador é o nativo, com a suavização do sistema, nas duas superfícies, e
**sempre em 1:1**: nenhum texto passa por `scale` depois de desenhado. Em 1:1 o
subpixel é o mesmo de todo app do KDE na tela. Escalado, ele vira halo
colorido, e esse era o defeito: o "3.2 s" da miniatura chegava a |R−B| 136.
As imagens do README saem de um KWin aninhado, que entrega texto em tons de
cinza e por isso fica bom em qualquer tela.

## A cápsula

- **Segue o tema.** A fonte da verdade é a mesma da janela: a luminância da cor
  de fundo do sistema, relida a cada gravação. A chave `Capsule/theme`
  (`auto`, `light`, `dark`; padrão `auto`) permite fixar um tema.
- **A clara é desenhada, não invertida.** Cada estilo tem o par
  `s.dark ? escuro : claro` em toda cor própria.
- **Corpo opaco ou quase.** O contraste do texto não pode depender do papel de
  parede. Texto ≥ 4,5:1 sobre o corpo; ponto, barras e selo ≥ 3:1.

  | Corpo | Texto | Texto de apoio | Erro | Aviso |
  |---|---|---|---|---|
  | claro `#fbfaff` | `#1b1830` 16,6:1 | `#5c5873` 6,5:1 | `#c0283c` 5,6:1 | `#8a5a00` 5,7:1 |
  | escuro `#212126` | `#f2f2f4` 14,3:1 | `#b3b2bd` 7,7:1 | `#ffb4b4` 9,5:1 | `#ffe2a6` 12,7:1 |

- **Os tons de estado são os da janela.** Erro, pronto, aviso e refinando
  usam o mesmo par dos chips e avisos; trabalhando usa o `info`; gravando usa
  a cor da cápsula. O estado nunca depende só da cor, porque cada fase tem
  texto e forma próprios.
- **A cor escolhida, no tema.** Ela passa por `Tokens.adapt`: mantém o matiz
  OKLCH e move a luminosidade só até 3,2:1 sobre o corpo. No escuro, as cores
  do catálogo já passam e saem iguais. No claro, as luminosas escurecem (âmbar,
  turquesa, o verde do Terminal). Cor sem croma é o caso-limite: Branco na
  clara vira grafite `#3d3a4f`, preto na escura vira `#c9c8d2`.
- **Grade de pixels.** O estilo se desenha no tamanho escolhido
  (`unit` = 0,85, 1 ou 1,2): toda medida passa por `px()`, e as barras paradas
  por `even()` (altura par, simétrica em volta do meio). Nenhum `scale` dá
  tamanho. Animado a cada quadro pode ser contínuo; parado, cai na grade.
- **Folga de 24 px.** Brilho e sombra se apagam dentro dela.
- **A borda separa.** No software não há sombra; a borda opaca (claro
  `#d6d3e3`, escuro `#39393e`) é o que separa a pílula do papel de parede.
