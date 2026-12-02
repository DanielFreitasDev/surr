# Sistema visual do surr

As regras da janela de configurações e da cápsula, com os valores e o porquê.
Os valores moram em código, aqui só o resumo:

- janela: [`src/qml/components/Brand.js`](../../src/qml/components/Brand.js);
- cápsula: [`src/qml/capsules/CapsuleTokens.js`](../../src/qml/capsules/CapsuleTokens.js)
  e o contrato [`CapsuleStyle.qml`](../../src/qml/capsules/CapsuleStyle.qml).

Quem confere: `tools/design/tokens.py` (todo par de cor da janela, nos dois
temas), `tests/qml/tst_capsulas.qml` (tema, cor no tema, tons de estado,
grade e movimento da cápsula) e `tools/capsulas/tst_contraste.qml` (o
contraste de cada estilo, medido na imagem). Como medir uma imagem: [`tools/design/README.md`](../../tools/design/README.md).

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

**Os tons do botão** (`ActionButton.tone`): `primary` e `danger` cheios, com
texto branco; `dangerQuiet` para o apagar que se repete em cada item de uma
lista (Histórico, catálogo de Modelos): texto na cor dos vizinhos e só a
lixeira em vermelho, que acende inteiro no hover e no foco, para o vermelho
não competir com o conteúdo de cada cartão. O apagar que aparece uma vez só
segue `danger`. **Botão cheio desligado:** a superfície do campo (`inset`)
com o texto em `text3`, sem contorno, igual nos dois temas; o desenho com
contorno parecia um botão secundário ligado (`build-design/f5/botao/`).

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

A ponta escura dos pares vai de L 0,517 (violeta) a 0,708 (âmbar), e o glifo
branco no quadrado do âmbar fica a 1,56–2,71:1. **Fica assim de propósito:**
o quadrado do cabeçalho é enfeite (o título ao lado diz a página), o glifo é
uma forma cheia que lê pela silhueta, e as duas alternativas que subiam o
contraste puxavam o âmbar para o marrom (`build-design/f5/pares/`).

O **brilho atrás do quadrado** (o `Glow`, 2,4 vezes o lado do quadrado) mora
na janela, atrás da página e fora do recorte dela, com a aurora: dentro da
página, a borda de cima (logo abaixo da faixa de título) cortava o círculo
numa reta, num fundo que continua por trás das duas (degrau de 10,6 níveis
no escuro e 14,7 no claro; agora 1,6 e 2,0). A página informa o centro e o
diâmetro; o brilho acompanha a entrada e a rolagem e some nos primeiros
36 px de rolagem. As alternativas que cabiam dentro da página mudavam o
desenho: menor, ele vira um contorno fino; descido, uma sombra colorida
(`build-design/f7/brilho/`).

**Ícone de linha** (`RowText`, o ícone pequeno num quadradinho tingido): a
cor é a da página com a luminosidade movida até o piso
`Brand.rowIconContrast`, **3:1 no claro e 4,5:1 no escuro**, no mesmo matiz
(o `legibleOn` da cápsula). O piso é maior no escuro porque a razão do WCAG 2
superestima a cor escura sobre fundo escuro: a 3:1, o violeta e o orquídea
sumiam. Antes, a ponta escura do par dava de 2,45 a 5,28:1, conforme a página.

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
| `window` | a própria janela (KWin) | 2, 8 | 10, 56 | 0,16 / 0,25 | 0,50 / 0,34 |

A sombra da janela é a única que o KWin desenha, com os ladrilhos do
`WindowShadow.cpp`. A ambiente dela vai a 56 px: é o alcance da sombra do
Breeze nas outras janelas do Plasma, medido no KWin aninhado contra o papel de
parede sem janela (queda de L em OKLab). Com 30 px, a do primeiro desenho
deste sistema, a janela do surr parecia colada no fundo ao lado das outras: a
10 px da borda escurecia 2 a 6 pontos, contra 9 a 14 do Breeze. No escuro, o
Breeze separa a janela com um contorno claro; o surr não tem contorno, então a
camada de contato fica firme (0,50) e faz esse papel. Por dentro da forma da
janela a sombra é zero: a barra lateral é translúcida e a mostraria.

A cápsula tem a sua (`CapsuleTokens.shadowContact` e `shadowAmbient`), menor,
porque mora numa janela com só 24 px de folga em volta: claro 1, 3 e 6, 16;
escuro 2, 4 e 5, 16. Todo estilo com corpo em pílula usa as duas camadas;
Aurora, Onda e Espectro tinham uma faixa com gradiente só vertical, de lados
retos, que se lia como uma laje sob a pílula (degrau de 11,6 níveis entre
vizinhos logo abaixo da Aurora clara; com as duas camadas, 3,2). Por baixo
de um corpo translúcido, o `ShadowedRectangle` da sombra é transparente: um
corpo opaco trocaria o fundo que o vidro deixa passar.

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
(`Brand.tabular`, `{ "tnum": 1 }`) onde o número muda ao vivo: o tempo da
cápsula, o "Baixando 42%", o volume, o passo, o progresso do arquivo e o
relógio da prévia não empurram o resto. A Noto Sans já tem algarismos de
mesma largura; a regra protege quem usa outra fonte.

**Seis tamanhos, numa escala.** Abaixo do corpo, a fonte pequena do tema e
o rótulo de grupo; acima, terça maior (×1,25 por degrau):

| Token | × | Onde |
|---|---|---|
| `smallFont` | tema | dica, legenda, metadado |
| `typeOverline` | 0,92 × pequena | rótulo de grupo da barra lateral, em caixa alta |
| corpo | 1 | texto, rótulo, botão |
| `typeHeading` | 1,25 | título de diálogo e de estado vazio |
| `typeDisplay` | 1,55 | o nome do app (barra lateral e página Aplicativo), espaçamento −0,6 |
| `typeTitle` | 1,9 | título da página |

Antes eram cinco multiplicadores soltos, e o mesmo papel saía em dois
tamanhos (`build-design/f5/tipos/`).

**Quebra de linha à moda da tipografia** (`Brand.typeset`), na frase que
quebra (subtítulo da página, descrição de linha, de cartão e de estilo): a
última palavra nunca fica sozinha na última linha, e palavra de uma letra
(o, a, e, é) não termina linha. Só troca espaços por espaços inseparáveis; o
texto é o mesmo. Durante o refino, "lugar." ficava sozinho no subtítulo da
Cápsula a 980×700, "coloridas." na galeria, e "Escolha o" terminava a linha a
760×520 (`build-design/f7/tipografia/`).

## Ritmo

Espaçamento pelas unidades do Kirigami: `smallSpacing` 4, `mediumSpacing` 6,
`largeSpacing` 8 e `gridUnit` (18 px na fonte padrão; acompanha a fonte).
A mesma relação tem a mesma distância em todas as páginas.

**Um passo só dentro de uma caixa:** o diálogo tem o mesmo recuo (22 px, o
`padding` dele) no topo, nos lados, no vão até os botões e embaixo deles. O
rodapé de um `T.Dialog` fica colado na borda de baixo, fora do recuo; antes
da 0.7 o espaço ia todo para cima dos botões, e o botão encostava na borda.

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

**Cápsula:** os dez estilos falam a mesma língua: a tabela
`CapsuleTokens.motion`, que cada estilo lê como `s.motion` na velocidade de
animação do Plasma (`motionAt(Kirigami.Units.longDuration)`: o dobro no
Plasma lento, zero com as animações desligadas). A cápsula aparece, troca de
fase e some como um objeto que muda:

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
subpixel é o mesmo de todo app do KDE na tela.

A franja de cor medida no "3.2 s" da miniatura (|R−B| 136) é esse subpixel, e
em 1:1 ela é a mesma: 136 antes e depois, 171 no título da página. Ampliado,
o texto escalado de antes e o de agora quase não diferem (pixels cheios do
"3.2 s" no tamanho Grande: 14 % antes, 17 % agora). O que a escala estragava
de verdade era a geometria (veja "Grade de pixels", abaixo).

As imagens do README saem de um KWin aninhado, que entrega texto em tons de
cinza e por isso fica bom em qualquer tela.

## O que fica em volta: ícone e imagens do README

- **O ícone do app é a marca**: o quadrado com o gradiente violeta
  (`violetSoft` → `violetDeep`) e o microfone branco, com a luz só no alto (a
  regra do `Sheen`), o mesmo da `BrandMark` e do banner. Colorido de propósito:
  o Plasma pinta só os ícones simbólicos. Cada tamanho em que o Plasma o pede
  (16, 22, 24, 32 e o escalável de 48) tem o desenho dele, com as bordas retas
  em pixel inteiro e o microfone maior nos pequenos (tamanho óptico), gerado
  pelo `tools/design/icone.py`. Os ícones da bandeja seguem os do Breeze,
  monocromáticos.
- **As imagens do README** (`tools/design/readme.sh`) são da escala 2, nos dois
  temas, sobre o palco do laboratório (gradiente e as manchas violeta e
  turquesa da marca), em cartões de raio 14 com o fio de contorno de 1 px: o
  escuro, branco a 10 %; o claro, tinta a 12 %. A cápsula tem fundo
  transparente; a janela leva o palco atrás, porque a barra lateral é
  translúcida. Nas três janelas os temas se alternam (escuro, claro, escuro).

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
  texto e forma próprios. A exceção é o pronto numa cápsula da família do
  turquesa (cor a menos de 30° do `success` no OKLCH: o ciano do Neon a 25°,
  a Turquesa da paleta a 0°): ali ele teria a cor de gravando, e vai para o
  verde irmão do `success`, com a mesma luminosidade e o mesmo croma no matiz
  do verde de antes (`#76d698` no escuro, `#3b7951` no claro).
- **O aviso no claro tem um âmbar de forma.** O `warning` claro da janela
  (`#8a5a00`, 5,7:1) é tom de texto, e numa forma grande (a esfera do Orbe, o
  tubo do Neon, o anel da Aurora) virava bronze. A cápsula usa `#be8104`: o
  mesmo matiz (75° no OKLCH) no piso de forma, 3,2:1 sobre o corpo. O texto do
  aviso segue no tom de texto (`inkNotice`), e quem desenha sobre vidro
  (Vidro) leva o tom ao piso sobre o pior corpo, como faz com a cor
  escolhida. A alternativa a 4,4:1 (`#9f6b06`, que ainda aceitava o sinal
  branco) quase não mudava nada (`build-design/f7/aviso/`).
- **O sinal sobre o tom é a tinta que mais lê** (`Tokens.onTone`): a escura
  `#16141f` sobre os tons do escuro e sobre o âmbar do aviso no claro (5,5:1;
  o branco daria 3,3:1), o branco sobre os outros tons do claro. Teste: todo
  sinal lê a 4,5:1 sobre todo tom de estado, nos dois temas.
- **A cor escolhida, no tema.** Ela passa por `Tokens.adapt`: mantém o matiz
  OKLCH e move a luminosidade só até 3,2:1 sobre o corpo. No escuro, as cores
  do catálogo já passam e saem iguais. No claro, as luminosas escurecem (âmbar,
  turquesa, o verde do Terminal). Cor sem croma é o caso-limite: Branco na
  clara vira grafite `#3d3a4f`, preto na escura vira `#c9c8d2`.
- **Grade de pixels.** O estilo se desenha no tamanho escolhido
  (`unit` = 0,85, 1 ou 1,2; o palco e a miniatura passam o deles): toda
  medida passa por `px()`, e as barras paradas por `even()` (altura par,
  simétrica em volta do meio). Nenhum `scale` dá tamanho. Animado a cada
  quadro pode ser contínuo; parado, cai na grade. Medido nas barras da
  Clássica: no Grande, larguras 3, 4, 4, 4, 3 a cada 7, 7, 7, 8 px viram 4 px
  a cada 8; no palco da janela de 760 px, 3 px a cada 4, 5, 5, 4 viram 2 px a
  cada 4.
- **Folga de 24 px.** Brilho e sombra se apagam dentro dela.
- **A borda separa.** No software não há sombra; a borda opaca (claro
  `#d6d3e3`, escuro `#39393e`) é o que separa a pílula do papel de parede.

### Clara e escura, estilo a estilo

A escura é a de sempre, refinada (sombra em duas camadas tingidas, grade de
pixels). A clara é desenhada para a luz, com o mesmo conceito:

| Estilo | A clara |
|---|---|
| Clássica | a mesma pílula em `#fbfaff`, borda opaca `#d6d3e3` (separa do papel branco sem sombra), texto da janela |
| Aurora | vidro branco fosco com o mesmo anel que gira; coral e turquesa da marca escurecidos até 3,2:1 sobre o branco |
| Ilha | "porcelana": marfim `#faf9f6`, esmalte sutil no lugar do brilho do vidro preto e um fio quente por dentro; a mesma mola |
| Onda | pílula branca opaca; as ondas em tons mais fundos da mesma família (no claro, o brilho vira cor) |
| Orbe | a esfera numa pílula quase branca; o halo vira uma sombra colorida curta embaixo da esfera, que acende com a voz |
| Mínima | vidro branco fosco a 86 % (a 76 %, o texto de apoio caía a 3,9:1); erro `#a51d31` |
| Neon | "neon de dia": tubo sólido de croma alto com um fio claro dentro; o halo vira duas cópias que caem para baixo |
| Vidro | é o tema dele (opacidade 0,87 → 0,91). A releitura é a escura, "vidro fumê": vidro escuro a 93 %, filete e linha de luz em branco baixo |
| Terminal | "LCD": cristal `#e2e8d8`, tinta `#005619` (7:1), sem brilho; as linhas viram as fileiras do cristal |
| Espectro | pílula branca opaca; cada matiz do arco-íris passa pela regra da cápsula clara, e o pico vira tampa mais escura |

Cor quase sem croma (Branco escolhido, saturação abaixo de 0,2) não ganha
saturação de neon: no Neon de dia, o Branco vira grafite.

### Contraste medido, estilo a estilo

Medido na imagem por `tools/capsulas/tst_contraste.qml`: a cor declarada do
texto contra o que está desenhado atrás dele, fileira por fileira, em cada
fase com texto, sobre quatro papéis de parede (o escuro e o claro do
laboratório, preto e branco puros), por software e na GPU. São 1552 medidas.
A tabela mostra o pior caso de cada estilo e tema, com o fundo e a fase onde
ele acontece. Texto pede 4,5:1; sinal de 1 ou 2 caracteres (✓, i), 3:1.

| Estilo | Claro: texto | Claro: sinal | Escuro: texto | Escuro: sinal |
|---|---|---|---|---|
| Clássica | 5,59 (erro) | 3,19 (aviso) | 9,48 (erro) | 9,06 (pronto) |
| Aurora | 4,96 (preto, erro) | 3,49 (pronto) | 9,50 (branco, erro) | 13,00 (escuro, pronto) |
| Ilha | 5,39 (erro) | — | 12,29 (preparando) | — |
| Onda | 5,65 (erro) | 4,28 (pronto) | 8,53 (branco, erro) | 10,68 (erro) |
| Orbe | 5,60 (erro) | — | 11,89 (erro) | — |
| Mínima | 4,71 (preto, preparando) | — | 4,72 (branco, preparando) | — |
| Neon | 5,00 (aviso) | — | 11,02 (refinando) | — |
| Vidro | 4,58 (preto, erro) | 3,05 (preto, aviso) | 6,39 (branco, preparando) | 4,07 (branco, erro) |
| Terminal | 4,67 (aviso) | 4,69 (transcrevendo) | 5,90 (branco, erro) | 5,71 (branco, refinando) |
| Espectro | 5,65 (erro) | 4,35 (pronto) | 8,18 (branco, gravando) | 11,74 (pronto) |

Refeita na F7.2, depois do âmbar de forma do aviso no claro (os sinais do
aviso passam a ser o pior caso da Clássica e do Vidro, ainda acima de 3:1) e
da sombra em duas camadas na Aurora, na Onda e no Espectro (o texto do
escuro sobre papel branco perde até 0,33, ainda acima de 8:1).

Sem fundo indicado, o pior caso é igual nos quatro (corpo opaco). Os estilos
de corpo translúcido (Aurora, Mínima, Vidro) perdem no papel do tema oposto,
como previsto: a cor do texto deles é calculada contra o corpo composto sobre
esse papel. Na Ilha, no Orbe e na Mínima os sinais (✓, !, i) são traços, não
fonte, e ficam fora desta medida: a forma de estado deles usa os tons de
estado da janela ou o `legible()` da Mínima (≥ 3:1 sobre o corpo), e o traço
sobre um selo cheio usa `Tokens.onTone` (tinta escura sobre tom claro, branco
sobre tom fundo).
