# tools/design — fotografar, medir e comparar a interface

Ferramentas do refino visual (pedido em `docs/design/PEDIDO.md`, plano em
`docs/design/PLANO.md`, sistema visual em `docs/design/SISTEMA-VISUAL.md`).
Servem para que nenhuma decisão de 1 px ou de contraste seja tomada "a olho":
o olho decide, a medida confirma.

As imagens de trabalho ficam em `build-design/` (fora do git, coberto pelo
`build-*/` do `.gitignore`). O retrato `build-design/antes/` é o estado antes
do refino e **nunca é sobrescrito**.

## retrato.sh — a matriz inteira

```sh
tools/design/retrato.sh build-design/depois            # tudo
tools/design/retrato.sh build-design/depois capsula lab  # só algumas partes
ESCALAS="1" tools/design/retrato.sh build-design/rapido janela
```

Partes: `janela` (11 páginas × claro/escuro × 760×520, 980×700 e 1440×960 ×
software/GPU × escala 1 e 2), `janela-robustez` (escalas 1,25 e 1,5),
`capsula` (todo estilo × as 8 fases, como o daemon a cria), `lab` (o
laboratório `tools/capsulas/tst_laboratorio.qml`), `componentes` (o
laboratório de estados `tools/design/tst_componentes_lab.qml`) e `icones`
(o ícone do app rasterizado e a folha do `icones.sh`, nas escalas 1 e 2).

- **Software** é o renderizador do Qt Quick sem GPU (`QT_QPA_PLATFORM=offscreen`):
  o do `verificar.sh` e o do teste do pacote. `MultiEffect` e shaders somem nele
  sem aviso (`docs/learning/gotcha-instantaneo-sem-gpu.md`).
- **GPU** é o Xvfb com OpenGL por software (llvmpipe), o mesmo caminho de RHI
  da sessão real.
- **Escala** vem de `QT_SCALE_FACTOR`: o PNG sai em pixels de dispositivo
  (980×700 na escala 2 vira 1960×1400; verificado em 2026-12-02). Nos dois
  laboratórios, a foto passa pelo `captura.js`: por software em escala 2, o
  `grabImage` do QtTest sozinho guardava só o quarto de cima à esquerda
  (`docs/learning/gotcha-grabimage-por-software-em-escala-2.md`).
- Tudo roda isolado: o `surr-snapshot` usa XDG temporário e não fala D-Bus;
  nada toca o `surrrc` nem o daemon em uso.

O relatório fica em `<pasta>/retrato.log`; o script sai 1 se alguma parte
falhar (inclusive por aviso do QML).

## mesa.py — a mesa de luz

```sh
python3 -I tools/design/mesa.py build-design/mesa/index.html \
    antes=build-design/antes depois=build-design/depois --diff
python3 -m http.server --bind 127.0.0.1 8765 --directory build-design &
# abra http://127.0.0.1:8765/mesa/ ; depois, mate o servidor pelo PID
```

Uma linha por imagem; na mesma linha, cada retrato (antes, depois) no claro e
no escuro, lado a lado. Ampliação de 1× a 8× sem interpolar
(`image-rendering: pixelated`), troca do fundo sob a cápsula transparente
(xadrez, papel de parede claro, escuro, movimentado, branco, preto), filtro
por texto e "só o que mudou" (com `--diff`, a diferença de pixels entre o
primeiro e o último retrato vira uma coluna).

O Playwright recusa `file://`: sirva por HTTP, e o Playwright nunca abre o
surr em si, só a mesa.

## medir.py — os números

```sh
M() { python3 -I tools/design/medir.py "$@"; }
M lupa captura.png 450 220 160 80 -z 8 -o lupa.png   # ampliar sem interpolar
M pixel captura.png 12 34                            # cor de um pixel
M contraste '#5c5873' '#ffffff'                      # razão WCAG 2.2
M contraste '#ffffff99' '#121120'                    # frente com alfa, composta
M croma captura.png 296 314 250 18                   # franja colorida no texto
M corrida captura.png --linha 257 --limiar 60        # larguras e passos (barras)
M coluna captura.png --x 300 --y0 10 --y1 80         # o mesmo na vertical
M oklch '#7c5cff' '#a48bff'                          # L, C, H perceptuais
M dooklch 0.62 0.20 290                              # um ponto OKLCH em hex
M mistura '#e05252' '#ffffff' 0.3                    # mistura OKLab × sRGB
M diferenca antes.png depois.png -o mascara.png      # pixels que mudam
M lente captura.png -o lente.png                     # 25 % e desfocado
M lente captura.png -o cinza.png --cinza             # só valores
```

- `croma` separa os pixels de texto (os que fogem da cor de fundo) e conta
  quantos têm cor própria. Texto cinza com suavização em tons de cinza tem
  croma perto de zero; a suavização subpixel (RGB) deixa |R−B| alto nas bordas
  das hastes.
- `corrida` mede marcas ao longo de uma linha: com barras na grade, larguras e
  passos são constantes; fora da grade, alternam (5, 5, 6, 5…) e as bordas
  mudam de cor de uma barra para a outra (`--perfil` mostra).
- Cores de 8 dígitos são `#rrggbbaa` (CSS); com `--qml`, `#aarrggbb` (QML).
- Só depende de Pillow e numpy. Rode com `python3 -I`.

## tokens.py — o contraste dos tokens

```sh
python3 -I tools/design/tokens.py            # matriz de contraste, sai 1 se algo reprova
python3 -I tools/design/tokens.py --tabela   # cada token em hex e OKLCH, nos dois temas
python3 -I tools/design/tokens.py --falhas   # só o que fica abaixo do mínimo
```

Lê as funções `d ? escuro : claro` do `Brand.js` (e sai 1 se aparecer uma forma
que não sabe ler) e mede cada par "o que se lê sobre o quê": texto ≥ 4,5:1,
componente ≥ 3:1 (WCAG 2.2). Cor com alfa é composta sobre a superfície.

## folha.py — folhas de contato

```sh
python3 -I tools/design/folha.py folha.png a.png b.png -- c.png d.png \
    --colunas 6 --zoom 2 --recorte auto --titulo "Botão principal"
```

Junta capturas lado a lado, com o nome de cada uma. `--recorte auto` corta o
laboratório de componentes em volta do controle; `--` começa outra linha.

## tst_contraste.qml — o contraste de cada estilo da cápsula

```sh
cd build-design/x && QT_QPA_PLATFORM=offscreen /usr/lib/qt6/bin/qmltestrunner \
    -input ../../tools/capsulas/tst_contraste.qml [Contraste::test_estilo:terminal]
```

Cada estilo × tema (claro, escuro) × papel de parede (o escuro e o claro do
laboratório, preto e branco puros) × fase com texto. A cor do texto é a
declarada (com a opacidade); o fundo é o desenhado de verdade atrás das
letras, fileira por fileira (vidro sobre o papel de parede e listras do
Terminal incluídos). Texto pede 4,5:1; sinal de 1 ou 2 caracteres (✓, i),
3:1. Cada medida sai numa linha `CONTRASTE` (estilo, tema, fundo, fase, o
tamanho do texto, as duas cores e a razão); a reprovação salva a cena em PNG.
~3 min por renderizador; com GPU, dentro do `xvfb-run` como o laboratório.

## tst_componentes_lab.qml — os estados de cada componente

```sh
cd build-design/x && QT_QPA_PLATFORM=offscreen /usr/lib/qt6/bin/qmltestrunner \
    -input ../../tools/design/tst_componentes_lab.qml [Componentes::test_estado:lista]
```

Cada componente de `src/qml/components` sobre um cartão da janela, em cada
estado que ele tem (repouso, hover, pressionado, foco por teclado, desligado,
selecionado, aberto), nos dois temas: `<componente>-<estado>-tema-<tema>.png`.

## kwin-aninhado.sh, captura.py e papel_de_parede.qml — o compositor de verdade

Sombra e desfoque do KWin, e o texto como o Wayland o desenha, só aparecem
com um compositor. O `kwin-aninhado.sh` sobe um KWin no framebuffer virtual
(nada aparece na tela), com D-Bus e XDG próprios, e roda um roteiro lá dentro:

```sh
tools/design/kwin-aninhado.sh [--escala 2] [--tamanho 1400x900] -- ./meu-roteiro.sh saida/
# dentro do roteiro:
( /usr/lib/qt6/bin/qmltestrunner -input tools/design/papel_de_parede.qml Papel::test_claro ) &
build-dev/bin/surr --preview --capsule-style aurora &
sleep 2.4; $KN_CAPTURA saida/aurora.png      # a tela inteira, em PNG
```

- A captura usa o `ScreenShot2` do KWin, liberada por
  `KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1` no ambiente do **próprio** KWin
  aninhado (o script cuida disso; nunca ponha isso na sessão do usuário).
- O `papel_de_parede.qml` põe um fundo claro, escuro ou movimentado em tela
  cheia por 45 s, para a cápsula ter o que cobrir. Os modos `palco_claro` e
  `palco_escuro` são o palco do laboratório da cápsula em tela cheia, com as
  manchas em gradiente radial (sem o contorno de círculo dos outros): o fundo
  das imagens do README.
- `--escala 2` dá escala 2 de verdade aos clientes: o `--scale` do
  `kwin_wayland --virtual` só aumentava a saída (2800×1800 em escala 1,
  `Screen.devicePixelRatio` 1, medido em 2026-12-02), e o script aplica a
  escala por dentro, com o `kscreen-doctor`, antes do roteiro. O `--tamanho` é
  o da tela lógica.
- A saída virtual do KWin não informa subpixel: o texto sai em tons de cinza,
  o que serve às imagens do README (ficam limpas em qualquer tela). A franja
  RGB da tela do Daniel não se reproduz aqui (medido em 2026-12-02).
- A janela de Configurações precisa do tema do KDE no XDG temporário
  (`kdeglobals` com o esquema de cor e `QT_QPA_PLATFORMTHEME=kde`, como faz o
  `surr-snapshot`); sem isso, sai sem ícones e com fontes desencontradas.

## janela-kwin.sh — a janela de Configurações no compositor

Roteiro para o `kwin-aninhado.sh`: abre a janela de um build num tema, sobre um
papel de parede, e salva a tela. É a foto que mostra a sombra da janela
(KWindowShadow) e o desfoque da barra lateral.

```sh
tools/design/kwin-aninhado.sh --tamanho 1400x900 -- tools/design/janela-kwin.sh \
    saida/claro.png claro [--binario build-dev/bin/surr] [--pagina historico] \
    [--papel escuro] [--trocar-tema saida/trocado.png]
```

- A janela fala com um barramento D-Bus só dela, sem ativação de serviços:
  KWallet, portal e daemon falham na hora (o aviso do KWallet aparece na foto).
- `--trocar-tema` troca o esquema de cores ao vivo como o painel do Plasma
  (`kdeglobals` + `KGlobalSettings.notifyChange(0, 0)`) e tira a segunda foto.
- Com 1400 × 900 a janela (980 × 700) fica em (210, 100). Para medir a sombra,
  capture também o papel sem janela e compare pixel a pixel (queda de L em
  OKLab); a referência de peso é uma janela comum do Breeze no mesmo KWin.

## icone.py — o ícone do aplicativo, na grade de cada tamanho

```sh
python3 -I tools/design/icone.py data/icons
```

Gera o ícone do app (a marca: o quadrado violeta com o microfone branco) em
um SVG por tamanho em que o Plasma o pede, 16, 22, 24 e 32 (`data/icons/<N>x<N>/`),
e o escalável de 48 (`data/icons/`). Cada tamanho tem as medidas inteiras
dele, e o gerador recusa borda reta fora do pixel inteiro. O
`data/icons/` versionado é a saída: o check `icone` do `verificar.sh` gera de
novo e compara. Para mudar o desenho, mude a tabela `TAMANHOS` e gere.

## icones.sh e tst_icones.qml — os ícones como o Plasma os mostra

```sh
tools/design/icones.sh saida/ [--fonte <árvore de outro commit>] [--escala 2]
```

Folha com o ícone do app e os quatro da bandeja (pronto, gravando,
transcrevendo, erro) em 16, 22, 24, 32 e 48 px, sobre a cor de fundo de cada
tema (`icones-tema-claro.png`, `icones-tema-escuro.png`). Carrega pelo tema
de plataforma do KDE, como o menu e o painel: escolhe o arquivo do tamanho e
pinta as classes `ColorScheme-*`. O `XDG_DATA_HOME` também é temporário,
senão o ícone instalado na máquina (pacote ou `~/.local`) vence o da árvore.
O `retrato.sh` (parte `icones`) chama este roteiro.

## readme.sh, readme.py e tst_readme.qml — as imagens do README

```sh
tools/design/readme.sh build-design/readme [--binario build-dev/bin/surr-snapshot]
# olhe as imagens; depois: cp build-design/readme/*.png docs/assets/
```

Gera as cinco imagens do README de uma vez, na escala 2, dentro do KWin
aninhado (1 min 18 s nesta máquina, medido em 2026-12-02): o texto sai em
tons de cinza, porque a saída virtual não informa subpixel, e fica limpo em
qualquer tela. Duas rodadas dão a mesma cápsula (no máximo 1 nível de
diferença); na janela, mudam a hora dos registros de exemplo e a onda do
cartão do atalho.

- `capsula-estados.png` e `capsulas.png` saem do `tst_readme.qml`: o QML da
  própria cápsula em cartões com o palco do laboratório, o tema escuro e o
  claro de cada estilo. Cada composição é fotografada sobre preto e sobre
  branco, e o `readme.py fundo` tira dali o fundo transparente exato (recusa
  se as duas fotos diferem além do fundo); por isso as cápsulas ficam paradas
  (`live: false`, o quadro da galeria das Configurações).
- `configuracoes.png`, `capsula-pagina.png` e `historico.png` são a janela do
  `surr-snapshot --exemplos --sem-aviso --atalho Pause` (dados inventados),
  segurada na tela pelo `--segurar` enquanto o KWin fotografa: com a sombra e
  o desfoque do compositor, sobre o palco. O `readme.py confere` prova que a
  janela está onde o recorte espera (a faixa do título comparada com a foto
  que a janela tira de si), e o `readme.py cartao` recorta o cartão de cantos
  redondos, com o mesmo raio e o mesmo fio dos cartões da cápsula. A janela
  leva o próprio fundo porque a barra lateral é translúcida: sem ele, a página
  do GitHub apareceria através dela.
- A tabela `JANELAS` do script diz qual página e qual tema vai para cada
  arquivo; as três páginas nos dois temas ficam em `<pasta>/janelas/`.
- `readme.py vitrine saida.png imagem.png…` põe cada imagem sobre o fundo do
  GitHub claro e do escuro, lado a lado.

## O que medir em cada captura (seção 4 do pedido)

1. O que salta primeiro é o que mais importa? (lente de 25 %)
2. Bordas alinham, e a mesma relação tem a mesma distância? (`corrida`/`coluna`)
3. Quantas cores competem; o acento está só em ação ou estado? (lente cinza)
4. A sombra conta uma luz só, de cima?
5. Ampliado, toda borda, linha, ícone e letra está limpa? (`lupa`, `croma`)
6. Claro e escuro são o mesmo desenho, com o mesmo peso? (mesa, lado a lado)
