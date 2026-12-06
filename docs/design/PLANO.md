# Plano do refino visual 0.7 — cápsula que segue o tema, nitidez e acabamento

Pedido: [`PEDIDO.md`](PEDIDO.md) (é a especificação; este plano só a executa).
Sistema visual: [`SISTEMA-VISUAL.md`](SISTEMA-VISUAL.md). Ferramentas e como
medir: [`tools/design/README.md`](../../tools/design/README.md).

**Depois de qualquer resumo de contexto: releia a §2 (regras), a fase em
andamento na §5 e o diário (§6) antes de continuar.**

---

## 1. O que é "pronto" (resumo da §10 do pedido)

1. `./verificar.sh` sai 0, rodado sem pipe; check ou teste novo se provou
   vermelho antes.
2. A matriz renderiza sem aviso do QML, por software e por GPU, nos dois temas.
3. A cápsula segue o tema ao vivo, pode ser fixada, e os dez estilos funcionam
   nos dois temas e nos dois fundos, com contraste medido.
4. Cada pista de nitidez confirmada ou descartada; correções provadas nas
   escalas 1 e 2.
5. Nenhum valor solto onde existe token.
6. Mesa de luz final; toda diferença inesperada explicada.
7. As duas revisões independentes sem nada em aberto.
8. README, ACEITACAO (linha do pedido + caixinha em "Só eu julgo"),
   `docs/learning`, `debian/changelog` e metainfo atualizados.
9. Commits, push, ensaio do pacote verde no branch, PR, merge e release 0.7.0 (a 0.6.0 saiu antes, com os downloads próprios)
   com o `.deb`.

## 2. Regras desta execução

- **O surr em uso e o Plasma do Daniel não são tocados.** Build em `build-dev`,
  XDG isolado, nada instalado por cima do daemon, nada no `surrrc` dele,
  nenhuma configuração do sistema alterada. Tema trocado só em sessão isolada
  (instantâneo com `kdeglobals` próprio ou KWin aninhado). Na sessão real, só
  `surr --preview` por segundos.
- **Acrescentar, nunca tirar:** nenhuma opção, texto, ordem ou comportamento
  muda; a identidade (banner violeta → turquesa com coral nas ondas, aurora com
  grade, estrutura da janela, os dez conceitos com a Clássica padrão) fica.
- **O olho decide, a medida confirma.** Achado que não se vê numa imagem não é
  achado. Toda mudança: claro e escuro renderizados, diff de pixels provando o
  que não devia mudar, 2–3 alternativas quando a escolha é de desenho.
- O retrato `build-design/antes/` nunca é sobrescrito (binário e QML do commit
  `b9d7c59` congelados em `build-design/antes-bin/` e num `git archive`).
- Repositório público: nada de chave, endereço, transcrição real ou caminho com
  nome de usuário em captura, texto ou script.
- Subagentes: `model` e `effort` explícitos, nunca Fable; no máximo 10.
- Commits pequenos, um assunto cada, Conventional Commits em pt-BR, sem rodapé
  de IA. Cada fase deixa a árvore verde.
- Todo comando longo com prazo (`timeout`). Nunca `pgrep -f`/`pkill -f`.

## 3. Fatos medidos (2026-12-02)

| Fato | Valor | Como |
|---|---|---|
| Tela do Daniel | 1 monitor HDMI-A-1, 1920×1080@60, **escala 1** | `kscreen-doctor -o` (leitura) |
| Fontes do sistema | Noto Sans; antialias, hinting **slight**, **rgba=rgb** (subpixel), lcdfilter default; vem de `/etc/fonts/conf.d` (o XDG isolado herda) | `fc-match -v` com e sem XDG isolado |
| Qt / KWin / Plasma | 6.10.2 / 6.6.7 / 6.6.7 | `qmltestrunner`, `kwin_wayland --version` |
| Linha de base | `verificar.sh` 20 de 20, `rc=0` | `$XDG_RUNTIME_DIR/rv-verificar-base.txt` |
| Escala no instantâneo | `QT_SCALE_FACTOR` é honrado: 980×700 → 1960×1400 (2) e 1225×875 (1,25) | `magick identify` |
| Texto por software | tons de cinza: croma máx. 43, 0 % dos pixels de texto acima de 40 | `medir.py croma` |
| Texto por GPU (Xvfb) | subpixel: 45 % acima de 40, máx. 83 — o mesmo que a sessão real (README: 43 %, máx. 139) | `medir.py croma` |
| Sombra por software | o `ShadowedRectangle` do Kirigami não desenha sombra sem GPU | instantâneo sw × gpu |
| Ícone tingido | `Kirigami.Icon` com `color` tinge por shader: por software, ícone colorido sai com as cores originais | lupa sw × gpu |

## 4. Achados da auditoria

Cada achado tem imagem em `build-design/antes/` (ou `build-design/aud/`) e
uma medida. Coluna **F** = fase que resolve.

| # | Superfície | O que se vê | Medida | F |
|---|---|---|---|---|
| A01 | Cápsula (todas) | No tema claro a cápsula continua escura: palco, galeria e tela | `janela/gpu-x1/04-capsula-claro-980x700.png` | 3–4 |
| A02 | Cápsula, tamanhos P e G | O `Loader` escala 0,85/1,2: tudo fora da grade | barras da miniatura com passo 5,5,6,5… (`medir.py corrida` no README) | 3–4 |
| A03 | Miniaturas (galeria) | `transform: Scale` fracionário nas miniaturas | barras 3,2,2,2 px; passo irregular | 3 |
| A04 | Palco da Cápsula | `scale: min(1, …)` fracionário quando o palco estreita | idem A03 | 3 |
| A05 | Texto da miniatura e dos tamanhos P/G | texto com subpixel **escalado** depois de desenhado (`transform: Scale`, `Loader.scale`): o subpixel só é certo em 1:1, escalado vira halo colorido e borrão | "3.2 s" da miniatura |R−B| até 136 | 3 |
| A06 | Texto da janela | subpixel do sistema (rgb) em 1:1: é o mesmo de todo app do KDE nesta tela; só incomoda nas imagens do README, vistas em outras telas | `historico.png` |R−B| até 151, 78 % dos pixels | 6 |
| ~~A07~~ | Mínima (transcrevendo, erro) | **descartado:** a pílula menor que o texto era o instantâneo capturando 350 ms depois da troca, no meio da animação de largura; no laboratório (650 ms) cabe certo | `aud/caps-suspeitas.png` × `aud/lab-minima-ilha.png` | 3 (espera maior no `surr-snapshot`) |
| ~~A08~~ | Ilha (erro) | **descartado:** idem (mola da largura) | idem | 3 |
| ~~A09~~ | Onda e Espectro | **descartado:** idem; assentados, linha e selo têm folga | `aud/lab-onda-espectro.png` | 3 |
| A10 | Cores de estado da cápsula | conjunto próprio (#e05252, #4caf72, #c9a227, #9b7fd4, #5a9fd4) sem parentesco com os da janela | `CapsuleView.qml` | 3 |
| A11 | `text3` (títulos da barra lateral, placeholders) | abaixo de 4,5:1 nos dois temas | 2,96–4,42:1 (`tokens.py`) | 3 |
| A12 | Botão principal e de perigo (escuro) | branco sobre o preenchimento abaixo de 4,5:1 | 4,35:1 e 3,88:1 | 3 |
| A13 | Bordas de campo, trilho do interruptor desligado, anel do rádio | abaixo de 3:1 contra o cartão | campo 1,8–2,0:1 | 5 |
| A14 | Ícone da Cápsula (barra lateral e cabeçalho) | por software sai vermelho (`media-record` colorido, tingido só por shader) | `aud/icone-capsula-sw-gpu.png` | 5 |
| A15 | Pares de cor das páginas | 10 pares para 11 páginas; comentários defasados desde a Cápsula (índice 3); Aplicativo repete o violeta; ponta escura vai de L 0,517 a 0,708 | `Brand.js`, `medir.py oklch` | 3 · 5 (paleta mantida) |
| A16 | Sombras | seis receitas soltas; a da janela (KWin) é preto puro; nenhuma em duas camadas | `SettingsWindow.cpp`, `grep shadow.` | 3/5 |
| A17 | Chips "Fixar uma fase" (Ciclo, Gravando…) | não aparecem: `T.AbstractButton` sem `implicitWidth` dá 0×0 | `antes/janela/*/04-capsula-*`: faixa vazia entre o palco e "Estilo" | 5 |
| A18 | Arquivo, "Transcrever" desligado | apagado no claro, quase ativo no escuro: o mesmo estado com pesos diferentes | `aud/paginas-*.png` | 5 |
| A20 | Marca e ícone do cabeçalho de cada página | borda branca translúcida em volta do quadrado colorido: na borda, o branco se mistura ao fundo e forma um anel acinzentado ("anel sujo" da §6) | `aud/marca-x1-x2.png` | 5 |
| A21 | Histórico | "Apagar" em vermelho em todo cartão compete com o texto ditado na lente de 25 % | `aud/lentes.png` | 5 |
| A19 | Valores soltos | 69 cores literais fora do `Brand.js` (componentes e páginas); `ToggleTrack` com cores próprias | `grep` | 3/5 |
| A22 | Ícone de cada linha (`RowText`) | a ponta escura do par nos dois temas: no escuro, violeta e orquídea somem no quadradinho; no claro, o âmbar | 2,45–5,28:1 conforme a página | 5 |
| A23 | Tamanhos de texto | cinco multiplicadores soltos; o mesmo papel em dois tamanhos (nome do app 1,55× e 1,6×; título de diálogo 1,2×, de estado vazio 1,25×) | `f5/tipos/nome-antes-depois.png` | 5 |
| A24 | Diálogo de confirmação | o botão de baixo encosta na borda: 36 px de vão acima dos botões, nenhum abaixo | recuo de baixo −1 px (`f5/dialogo-alternativas.png`) | 5 |
| A25 | Sombra da janela (KWin) | quadrado escuro de 12 px nos dois cantos da esquerda, através da barra translúcida; lateral mais clara perto do canto de baixo | `f5/sombra-janela/lupa-antes-cantos.png` | 5 |
| A26 | Sombra da janela (KWin) | leve demais: a janela parece colada no fundo | a 10 px da borda, 2–6 pontos de L contra 9–14 do Breeze (`f5/sombra-janela/breeze-par.png`) | 5 |
| A27 | Janela inteira | não acompanha a troca de tema do Plasma com a janela aberta: o Kirigami fica no tema antigo | `f5/sombra-janela/tema-ao-vivo/seis.png` | 5 |

(Os achados continuam a ser acrescentados conforme a matriz é olhada; cada um
ganha linha aqui antes de ser corrigido.)

## 5. Fases e checklist

Marcação: `[ ]` a fazer · `[x]` feito e provado (commit + prova vista) · `[~]`
feito, prova depende do Daniel (vira caixinha em "Só eu julgo") · `[!]`
bloqueado, com motivo no diário.

### F0 — Preparação
- [x] F0.1 Branch `feat/refino-visual`; pedido em `docs/design/PEDIDO.md` (`b9d7c59`).
- [x] F0.2 `verificar.sh` verde antes de qualquer mudança (20/20, `rc=0`).
- [x] F0.3 Tela, fontes e renderizadores medidos (§3); Playwright disponível.

### F1 — Retrato do antes
- [x] F1.1 Ferramentas: `retrato.sh`, `medir.py`, `mesa.py`, `folha.py`,
  `tokens.py`, laboratório de componentes; README em `tools/design/`.
- [x] F1.2 Matriz inteira em `build-design/antes/` (janela 11 páginas × tema ×
  3 tamanhos × sw/gpu × escala 1/2, robustez 1,25/1,5, cápsula, laboratório,
  componentes, ícones), sem aviso do QML: 52 partes ok + 41 componentes ×
  estados × 2 temas × 4 retratos; 3.084 imagens.
- [x] F1.3 Primeira mesa de luz servida por HTTP e vista no Playwright
  (`build-design/aud/mesa-antes-classica.png`).

### F2 — Auditoria
- [x] F2.1 Achados da §4 completos, cada um com imagem e medida.
- [x] F2.2 Nota curta ao Daniel (achados e plano), sem esperar resposta.

### F3 — Fundação
- [x] F3.1 Tokens no `Brand.js` (contraste ≥ 4,5:1 texto, ≥ 3:1 componentes,
  escala de elevação nomeada, sombras tingidas em duas camadas, pares das
  páginas equilibrados, durações) + `tokens.py` verde.
- [x] F3.2 `src/qml/capsules/CapsuleTokens.js`: paletas clara e escura, cores de
  estado em pares aparentados com a janela, a cor escolhida adaptada em OKLCH
  (matiz fixo, luminosidade por tema; Branco na clara é o caso-limite).
- [x] F3.3 `docs/design/SISTEMA-VISUAL.md` (cresce com a F4 e a F5).
- [x] F3.4 Tema da cápsula: chave `Capsule/theme` (auto, light, dark; padrão
  auto), `--capsule-theme`, `previewCapsule`, `OverlayController` (relê o tema
  do sistema a cada `beginRecording()`), `CapsuleView`/`CapsuleStyle.dark`;
  escolha na página Cápsula; palco, galeria e "Ver na tela" seguem o rascunho.
- [x] F3.5 Nitidez: medidas inteiras por tamanho (`unit` no contrato, sem
  `scale` no `Loader`, na miniatura nem no palco); renderizador de texto
  decidido por superfície e provado nas escalas 1 e 2.
- [x] F3.6 Ferramentas de prova: laboratório da cápsula tema × fundo;
  `surr-snapshot --capsula` honra `--tema` e os tamanhos; `tst_capsulas` nos
  dois temas; checks novos provados vermelhos.

### F4 — Cápsula
- [x] F4.1 Clássica: versão clara desenhada, escura refinada, grade inteira.
- [x] F4.2 Aurora: idem.
- [x] F4.3 Ilha, Onda, Orbe, Mínima, Neon, Vidro claro, Terminal, Espectro
  (Neon, Terminal, Ilha e Vidro claro com releitura registrada no diário).
- [x] F4.4 Contraste medido de cada estilo × tema × fundo; A07–A09 corrigidos.

### F5 — Janela
- [x] F5.1 Componentes (estados sem salto de layout, sombras da escala,
  bordas a 3:1, chips de fase visíveis, ícone da Cápsula por software).
- [x] F5.2 Páginas, uma a uma, claro e escuro lado a lado.
- [x] F5.3 Sombra da janela (KWin) tingida em duas camadas, provada num KWin
  aninhado.

### F6 — Coerência
- [x] F6.1 Ícone do aplicativo e da bandeja conferidos nos tamanhos reais.
- [x] F6.2 Imagens do README refeitas nos dois temas, na escala 2 (gerador
  pronto e imagens conferidas; a cópia para `docs/assets/` entra com a versão).
- [x] F6.3 Tópicos em `docs/learning/`.

### F7 — Revisões independentes
- [x] F7.1 "Nada sumiu" (opção a opção, chave a chave, comando a comando,
  contra o `main`).
- [x] F7.2 "Olho fresco" (só a §1 do pedido e as folhas de contato).

### F8 — Entrega
- [x] F8.1 README, ACEITACAO, `debian/changelog`, metainfo.
- [x] F8.2 `verificar.sh` verde; mesa de luz final.
- [x] F8.3 Push, ensaio do pacote no branch, PR, merge, release 0.7.0 com `.deb`.
- [x] F8.4 Relatório final (§12 do pedido).

## 6. Diário

- **2026-12-02 · F0.** Submódulo do motor não estava iniciado (o configure
  falhou); `git submodule update --init third_party/transcribe.cpp` resolveu.
  Linha de base 20/20.
- **2026-12-02 · F1.** O retrato do antes roda com o binário copiado para
  `build-design/antes-bin/` e o QML de um `git archive` de `b9d7c59`, para
  nenhuma mudança minha contaminá-lo. Componentes capturados à parte
  (`build-design/antes-componentes/`) e juntados depois.
- **2026-12-02 · decisão (texto), revista pela medida.** A hipótese era pôr
  a cápsula em tons de cinza com `QFont::NoSubpixelAntialias` na fonte da
  aplicação. Medido: não muda nada no Xvfb (269 px com croma > 40 antes e
  depois), nem `QT_SUBPIXEL_AA_TYPE`, nem fontconfig `rgba=none`; no KWin
  aninhado (Wayland), tudo já sai em cinza (croma máx. 17 a 28), com ou sem a
  mudança, porque a saída virtual não informa subpixel. Sem prova, a mudança
  foi desfeita. Decisão: **renderizador nativo e o antialias do sistema nas
  duas superfícies, sempre em 1:1** (nenhum texto passa por `scale`): o
  subpixel em 1:1 é o mesmo de todo app do KDE na tela do Daniel; o que era
  defeito (A05) é o texto escalado depois de desenhado, e a F3.5 acaba com
  isso. As imagens do README saem do KWin aninhado, em cinza (A06).
- **2026-12-02 · KWin aninhado captura.** `KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1`
  no ambiente do próprio `kwin_wayland` libera o `ScreenShot2` (o plugin
  `screenshot.so` lê essa; a `KWIN_WAYLAND_NO_PERMISSION_CHECKS` não serve).
  No dbus-python, o `UnixFd` guarda uma cópia do descritor: sem fechá-la, o
  pipe nunca termina. Ferramentas em `tools/design/kwin-aninhado.sh` e
  `captura.py`; o tópico de aprendizado do desfoque será corrigido.
- **2026-12-02 · F3 (fundação).** `Brand.js`: `text3`, `accentFill`,
  `dangerFill`, `fieldBorder` e o tom novo `info` passam no contraste; escala
  de elevação nomeada (flat, card, floating, overlay, window) com sombra
  tingida em duas camadas; tabela de movimento. `tokens.py`: nenhum par
  reprovado. A11 e A12 resolvidos no token; A13 resolvido no token, falta
  aplicar nos componentes (F5). A15: comentários dos pares corrigidos.
- **decisão (Aplicativo).** São 11 páginas para 10 pares: o Aplicativo volta
  ao violeta da marca de propósito, porque é a página do próprio surr.
  Equilibrar a ponta escura dos pares (L de 0,517 a 0,708) fica para a F5,
  com alternativas lado a lado.
- **decisão (tons de estado).** A cápsula usa os tons da janela: erro =
  `danger`, pronto = `success`, aviso = `warning`, refinando = `accent`,
  transcrevendo e carregando = `info` (azul novo, da família do Histórico).
  Gravando e preparando usam a cor da cápsula. No escuro, o erro passa a
  `#ff7a88` (antes `#e05252`) e o pronto ao turquesa (antes o verde
  `#4caf72`): é o parentesco com a janela que a §5 do pedido exige.
- **decisão (cor escolhida no tema).** `accent` continua sendo a cor crua
  escolhida: é a que a página mostra e a que os testes conferem. Os estilos
  desenham com `styleAccent = Tokens.adapt(accent, dark)`, que mantém o matiz
  OKLCH (deriva abaixo de 4°, conferida no teste) e move só a luminosidade até
  3,2:1 sobre o corpo. Branco no claro vira grafite `#3d3a4f`; preto no escuro
  vira `#c9c8d2`.
- **decisão (onde mora o Tema).** Na última linha do cartão "Cor" da página
  Cápsula, para nenhuma opção mudar de lugar; o subtítulo ganha "o tema".
  Ícone `color-mode-invert-text-symbolic` (desenhado em 16 px; o
  `contrast-symbolic` só existe em 22 e 24).
- **F3.5 (grade), em andamento.** O contrato ganhou `unit`,
  `designWidth`/`designHeight`, `scalesItself`, `px()` e `even()`. O
  `CapsuleView` não escala estilo convertido, e o palco e a miniatura passam
  `unit` em vez de `scale`. Medido na Clássica (`corrida` na linha do meio): no
  Grande, larguras 3, 4, 4, 4, 3 e passos 7, 7, 7, 8 passam a 4 e 8 fixos; no
  Pequeno, larguras 3, 3, 2, 2 e passos 5, 6, 5 passam a 3 e 6.
  `test_medidasInteiras` foi provado vermelho por mutação. O recurso
  `scalesItself` sai quando os dez estilos estiverem convertidos, com um teste
  que exige isso.
- **F4.1 Clássica.** Escura: o corpo `#212126` de sempre (identidade), sombra
  em duas camadas tingidas e linha de luz no topo. Clara: corpo `#fbfaff`,
  borda opaca `#d6d3e3`, que separa a cápsula de papel branco mesmo sem sombra
  (software), e texto `#1b1830`. Imagens em `build-design/f4/`
  (`classica-folha.png`, `classica-gpu.png`, `lupa-cl.png`).
- **F4.2 Aurora.** A clara é vidro branco fosco com o mesmo anel que gira; o
  coral e o turquesa da marca escurecem até 3,2:1 sobre o branco. Achado e
  corrigido: sobre papel escuro aparecia uma cunha clara no canto superior
  esquerdo. O reflexo de meia altura tinha o raio do canto cortado pelo
  `PathRectangle` (que limita o raio à metade do lado menor) e vazava da curva
  da pílula; agora a forma é a pílula inteira e o gradiente é que para na
  metade (`f4/lupa-au.png` antes, `f4/lupa-au2.png` depois). O diff do quadro
  parado escuro contra o antes, com tolerância 6, mostra que só mudaram o
  contorno (anel na grade) e a onda (barras de altura par)
  (`f4/diffs-escuras.png`).
- **decisão (movimento da cápsula).** Tabela `motion` no `CapsuleTokens.js`:
  fade 170, subida 240, pop 260 (OutBack 1,3), morph 300 e nível 90 ms. Antes,
  cada estilo tinha a sua (de 120 a 180 ms para aparecer, de 160 a 320 ms para
  crescer). As exceções são a identidade do estilo: a mola da Ilha, o tubo do
  Terminal e o piscar do Neon.
- **achado (qmllint).** A propriedade nova `info` da miniatura colidia com o id
  `info` da coluna de texto, e o id vence a busca de nomes: a conta do tamanho
  usava a largura da coluna. Renomeada para `drawn` (`7c32936`).
- **orquestração F4.3 (N2).** Declarada com atraso: os quatro agentes foram
  lançados antes de a tabela ser escrita (desvio da política, registrado). Os
  quatro rodam em opus com effort high, cada um dono de dois estilos e de
  nenhum outro arquivo: Ilha e Mínima; Onda e Espectro; Orbe e Neon; Vidro e
  Terminal. Nenhum faz git nem build. Cada relatório é conferido pelas
  imagens, pela lupa e pelos testes antes do commit.
- **fora do escopo (vai para o relatório).** Avisos de compilação que já
  existiam: `FileTranscriber.cpp:72/81` (`-Wmissing-field-initializers`) e
  `main.cpp:316` (`useLayerShell` obsoleto).
- **F4.3 (oito estilos), com as releituras.** Feitos pelos quatro agentes e
  conferidos por mim antes de cada commit (`057836c`, `c8428b6`, `bb07642`,
  `4ef90de`): testes, qmllint, folhas por software e na GPU
  (`build-design/f4/<par>/`) e lupas (`f4/ref/`).
  - Ilha clara, "porcelana": marfim `#faf9f6`, esmalte sutil no lugar do
    brilho do vidro preto, fio quente por dentro (é ele que separa a ilha do
    papel branco sem sombra). A mola fica nos dois temas.
  - Mínima clara: vidro branco fosco a 86 % (a 76 %, o texto de apoio caía a
    3,9:1 no azul-noite do laboratório); o contraste é medido no corpo já
    composto sobre o pior papel. Ponto escuro `#e05252` → `#f56664`
    (`legible()`, 3:1 sobre o vidro no branco); erro claro `#a51d31`.
  - Onda e Espectro claros: pílula branca opaca; as ondas e o arco-íris
    passam pela regra da cápsula clara (mesmo matiz, até 3,2:1 sobre o
    branco); reflexo a 0,32; no Espectro, o pico vira tampa mais escura.
  - Orbe claro: luz difusa sobre o branco vira mancha, então o halo vira uma
    sombra colorida curta embaixo da esfera, que acende com a voz.
  - Neon de dia: tubo sólido de croma alto com um fio claro dentro; o halo
    vira duas cópias que caem para baixo. Cor quase sem croma não ganha
    saturação de neon: o corte é 0,2 porque o Branco do catálogo, que tem que
    virar grafite, tem saturação HSL 0,155.
  - Vidro: o desenho de hoje já é o claro (opacidade 0,87 → 0,91). A releitura
    é a escura, "vidro fumê": vidro escuro a 93 %, filete e linha de luz em
    branco baixo, acento `#6f57fc`.
  - Terminal claro, "LCD": cristal refletivo `#e2e8d8`, tinta `#005619` a 7:1,
    sem aura, clarão nem halo (LCD não emite luz).
  - Achado na conferência: glifo branco sobre tom claro, no escuro (turquesa
    1,77:1, âmbar 1,54:1), na Aurora, no Orbe, na Onda e no Espectro. Virou
    `Tokens.onTone` (`90c2172`, `4ef90de`). A cunha do reflexo de meia altura
    (F4.2) também aparecia no Espectro e no Orbe; mesma correção.
- **relatório da orquestração (F4.3).** Quatro agentes, todos opus com
  effort high, cada um dono de dois estilos e de nenhum outro arquivo; nenhum
  fez git nem build. Verificado por mim: 51 testes de pé a cada entrega,
  qmllint 0, folhas e lupas vistas, e dois refatoramentos de helper provados
  neutros (0 px de diferença com tolerância 6 nos quadros parados). Desvio:
  a tabela de orquestração foi declarada depois do lançamento (registrado
  acima).
- **F3.5 concluída.** Sem estilo pendente, o `scalesItself` saiu e o teste
  exige `designWidth`/`designHeight` de todo estilo (`fb5e69a`, provado
  vermelho zerando a largura da Clássica). Medido no palco da janela de
  760 px: as barras da Clássica, de 3 px a cada 4, 5, 5, 4 px, passam a 2 px
  a cada 4 (`f5/lupa-palco-760.png`). Texto, revisto pela medida: a franja do
  "3.2 s" da miniatura é o subpixel do sistema e não muda em 1:1 (|R−B| 136
  antes e depois; 171 no título da página, `f5/x1-mini.png`); ampliado no
  tamanho Grande, o texto escalado de antes quase não difere do de agora
  (pixels cheios 14 % → 17 %, `f5/lupa-grande-texto.png`). O A05 era menor do
  que a auditoria supôs; o ganho visível da grade é a geometria. Escala 2
  conferida na miniatura (`f5/x2/lupa-mini.png`). O SISTEMA-VISUAL foi
  corrigido: dizia que a franja era o defeito.
- **decisão (movimento no Plasma).** O contrato expõe `s.motion =
  Tokens.motionAt(Kirigami.Units.longDuration)`: a tabela na velocidade de
  animação do Plasma (o dobro no lento, zero com as animações desligadas).
  Teste novo, vermelho antes do `motionAt` existir.
- **F4.4 (contraste medido).** `tools/capsulas/tst_contraste.qml`
  (`4cab75b`): a cor declarada do texto contra o que está desenhado atrás
  dele, fileira por fileira, em 10 estilos × 2 temas × 4 papéis (os do
  laboratório e os extremos preto e branco, onde um corpo translúcido mais
  perde) × as fases com texto, por software e na GPU: 1552 medidas, tabela no
  SISTEMA-VISUAL. Pior texto 4,58:1 (Vidro claro sobre preto, erro), pior
  sinal 3,49:1 (Aurora clara). Achou um defeito: no Terminal claro, as linhas
  do cristal escureciam a fileira atrás das etiquetas e das mensagens de
  erro e aviso (4,3–4,4:1); corrigido (`723001b`) e provado vermelho com a
  ferramenta. Medir texto em imagem tem quatro armadilhas, todas no
  cabeçalho da ferramenta: borda suavizada e franja de subpixel parecem
  fundo, cópias de brilho parecem texto apagado, e um piscar captura a
  metade apagada. A07–A09: resolvidos pela espera de 650 ms por estado no
  `surr-snapshot` (F3.6).
- **F5 até aqui.** Elevação na escala nomeada (`e9e61b2`): cartão, cartão do
  atalho e miniaturas no degrau "card"; barra de ações, aviso e lista no
  "floating"; diálogo no "overlay". Contato na superfície, ambiente no
  `ShadowLayer` novo, fio de luz no escuro pelo `Sheen` novo
  (`f5/lupa-elevacao-janela.png`: no claro, contato nítido e ambiente mais
  leve, no lugar da mancha difusa). Borda de campo sob o mouse
  (`b21ef54`): o hover usava o `borderStrong`, mais fraco que o repouso desde
  antes do refino (18 % contra 22 %), e a borda clareava quando o mouse
  chegava; agora `fieldBorderHover`, 5,5:1 nos dois temas. Interruptor
  desligado (`ee6808e`), entre três desenhos (`f5/interruptor-alternativas.png`):
  A, contorno só no trilho (a bolinha branca continua a 1,45:1 no claro);
  B, contorno no trilho e um fio na bolinha; C, bolinha escura sobre trilho
  claro, à moda do Material. Fica o B: lê sem sombra (software) e mantém a
  cara do controle; o C trocava a identidade.
- **F5.1 concluída.** Chips "Fixar uma fase" (A17, `b53980e`): o
  `T.AbstractButton` não tira tamanho do conteúdo, e os chips mediam 0×0;
  agora declaram `implicitWidth`/`implicitHeight` (`f5/chips/chips-par.png`).
  Estado sem salto (`ced617f`): marcar um chip ou o "Só favoritos" engrossava
  o texto e alargava a pílula 3–4 px, empurrando as vizinhas; o
  `ToggleLabel` reserva a largura do negrito (teste novo, provado vermelho).
  Os outros negritos de estado (barra lateral, combo, segmentado, botão)
  não mudam a largura de ninguém. Ícone da Cápsula (A14, `5458fd6`): o
  `media-record-symbolic` do Breeze é o colorido, sem classe de cor; o
  `PageGlyph` desenha o mesmo disco na cor pedida (`f5/marca/antes-depois.png`,
  última linha). Borda dos quadrados de cor (A20, `977e3e6`), entre três
  desenhos (`f5/marca/alternativas.png`): sem borda; o fio 1 px para dentro;
  luz só no alto. Fica a luz do alto, a regra de uma luz só do `Sheen`.
  Botão cheio desligado (A18, `013a85d`), entre quatro
  (`f5/botao/alternativas.png`): neutro com contorno parecia um secundário
  ligado, o acento suave parecia o botão tonal do Material, e a opacidade
  por tema não resolvia o peso; fica o neutro sem contorno, a superfície do
  campo com o texto em `text3`. Apagar de cada item (A21, `3258163`), entre
  três (`f5/apagar/alternativas.png`): fica o tom `dangerQuiet`, texto dos
  vizinhos e lixeira vermelha, todo vermelho no hover e no foco; vale para
  o Histórico e o catálogo de Modelos, e os apagar que aparecem uma vez só
  seguem `danger`. O laboratório de componentes não carrega o tema de
  ícones: os ícones se conferem nas páginas.
- **F5.2 (páginas).** As 11 páginas, claro e escuro lado a lado na GPU
  (`f5/paginas/`), e a janela no tamanho mínimo (`f5/paginas/min-a.png`: a
  barra de ações flutua sobre o conteúdo que rola, nada se sobrepõe).
  - A19 (`bf47ae5`): 87 cores escritas à mão em 21 arquivos viram tokens com
    nome no `Brand.js`, com o mesmo valor (nas 11 páginas, nos dois temas,
    nenhum pixel muda mais de 2 níveis). Ficam três "cor fixa:" com o motivo:
    o plano HSV do seletor e a máscara da janela. O check `cores` (`0bf5dde`,
    o 21º) reprova cor solta; provado vermelho com dois defeitos plantados.
  - A23, escala de texto (`c28e0af`): a fonte pequena e o rótulo de grupo
    abaixo do corpo; acima, terça maior (1,25, 1,55 e 1,9, que são 1,25¹,
    1,25² e 1,25³ arredondados). O nome do app fica igual nos dois lugares e o
    título do diálogo sobe meio ponto (`f5/tipos/`). Número que muda na tela
    usa algarismos de mesma largura (`tnum`): a Noto Sans já os tem, nada muda
    nela; a regra protege quem usa outra fonte de sistema.
  - A22, ícone de linha (`889eae7`), entre três regras
    (`f5/icone-linha/alternativas.png`): piso de 3:1 no claro e de 4,5:1 no
    escuro, mesmo matiz, só a luminosidade movida (o `legibleOn` da
    cápsula). Com 3:1 nos dois, o escuro seguia apagado; com 4,5:1 nos dois,
    o claro escurecia sem precisar. No claro, só o âmbar muda.
  - A24, diálogo (`c763d93`), entre três (`f5/dialogo-alternativas.png`): A,
    o de antes; B, um passo só (o `padding` do diálogo, 22 px, no topo, nos
    lados, no vão até os botões e embaixo); C, o B com mais um
    `largeSpacing` embaixo. Fica o B: recuos iguais são a regra de um passo
    da escala de espaçamento, e o diálogo não ganha área vazia. Na imagem da
    GPU, 21 px embaixo e 20 px à direita até a borda (a borda suavizada come
    1 a 2 px dos 22), nos dois temas; antes, −1 px. O teste novo mede os três
    recuos com o diálogo aberto e ficou vermelho na versão antiga.
  - Ferramenta (`2babc96`): o laboratório fotografava o estado "aberto"
    depois de 400 ms fixos e, no Xvfb, às vezes pegava o diálogo no meio da
    entrada: duas fotos da mesma versão diferiam em 67 % dos pixels, e uma
    medida de recuo saiu errada por isso. Agora espera o `opened`; duas fotos
    seguidas saem idênticas (0 pixel).
- **decisão (A15, ponta escura dos pares): fica a paleta.** A ponta escura
  vai de L 0,517 a 0,708, e o âmbar da Cápsula é o mais claro: o glifo branco
  fica a 1,56:1 no alto do quadrado e a 2,71:1 embaixo. Alternativas na
  página (`f5/pares/quadrados.png`, `f5/pares/capsula-alternativas.png`): B,
  ponta escura `#cc7202` (L 0,640); C, o par inteiro mais quente, `#f7ac4d` →
  `#ca6802` (L 0,800 → 0,620). As duas puxam o âmbar para o marrom e o tiram
  da família dos vizinhos (coral e verde), e o pedido manda não trocar a
  paleta. O quadrado do cabeçalho é enfeite (o título ao lado diz a página;
  o WCAG 1.4.11 cobra 3:1 só do gráfico necessário para entender), e o
  glifo da Cápsula é um disco cheio, que lê pela forma. Onde a cor precisava
  ler, o ícone de linha da Cápsula a 2,45:1 no claro, a regra do A22
  resolveu sem mexer no par.
- **F5.3 (sombra da janela).** Roteiro `tools/design/janela-kwin.sh`
  (`43b1f3b`): a janela de um build, num tema, sobre um papel de parede,
  dentro do KWin aninhado, com um barramento D-Bus só dela e sem ativação de
  serviço (KWallet, portal e daemon falham na hora). A lupa da captura
  mostrou o A25: o ladrilho de canto entra por baixo da janela, e a barra
  lateral, translúcida, o deixava ver; e a linha que o KWin estica para a
  lateral caía dentro do arco da camada deslocada. Medida contra uma janela
  do Breeze no mesmo KWin (escurecimento em pontos de L do OKLab, captura
  menos o papel puro): com o ambiente a 30 px, a 10 px da borda a sombra
  dava 2 a 6 pontos, e o Breeze 9 a 14 (A26). Três alcances lado a lado
  (`f5/sombra-janela/alternativas-canto-100.png`, `alt-B-inteira.png`): fica
  o de 56 px, o do Breeze. Agora (`ba85b52`) a sombra é o degrau `window` do
  `Brand.js` (contato 2/8, ambiente 10/56), na tinta do tema, zero por dentro
  da forma da janela, refeita quando o tema ou a escala mudam
  (`f5/sombra-janela/lupa-cantos-antes-depois.png`). O teste `windowshadow`
  monta os oito ladrilhos como o KWin e os compara à sombra inteira (no
  máximo 1 nível, escalas 1 e 2); ficou vermelho com a linha do meio antiga
  (8 a 10 níveis) e sem a máscara. Tópico:
  `docs/learning/gotcha-sombra-do-kwin-atraves-da-barra-translucida.md`.
- **achado (A27, tema ao vivo).** Ao provar que a sombra troca de cor com o
  tema, a janela inteira não trocava: o Kirigami ficava no tema antigo até a
  janela ser reaberta. O nome do app mudava depois do `QApplication` ("surr"
  → "Surr"), e o `KColorScheme` do Kirigami passava a ler outra
  configuração, que ninguém relê. Correção (`f7e2375`): nome e domínio antes
  do `QApplication`; check `nome-do-app` (o 22º), provado vermelho com
  `tools/plano/vermelhos.sh nome-do-app`. No KWin aninhado, a janela trocada
  ao vivo sai igual à aberta já no tema novo: 0 de 200 704 pixels da sombra
  diferem, nos dois sentidos (`f5/sombra-janela/tema-ao-vivo/seis.png`).
  Tópico: `docs/learning/bug-janela-nao-seguia-o-tema-ao-vivo.md`.
- **F5 concluída.** ctest 100 %, testes QML 74 de 74, laboratório de
  componentes 45 de 45 por software e na GPU, nenhum aviso de QML.
- **F6.1 (ícones).** Folha dos ícones nos tamanhos em que o Plasma os pede
  (16, 22, 24, 32 e 48), carregados como o Plasma carrega (tema de plataforma
  do KDE, hicolor por tamanho), nos dois temas e nas escalas 1 e 2
  (`tools/design/icones.sh`, `3a81926`). Dois achados:
  - o ícone do app era o microfone em `currentColor` sem a folha
    `current-color-scheme`: o KIconLoader só pinta as classes `ColorScheme-*`,
    e ele saía preto nos dois temas (1,33:1 sobre o painel escuro);
  - a janela mandava ao gerenciador de tarefas e ao Alt+Tab o microfone do
    Breeze, outro desenho (sonda com `WAYLAND_DEBUG=client` no KWin aninhado:
    `xdg_toplevel_icon_v1.set_name("audio-input-microphone")`).

  Três desenhos (`f6/icone/alternativas-x4.png`): A, o mesmo traço com a
  classe `ColorScheme-Text` (segue o tema, mas é glifo, não ícone de app); B,
  a marca do banner e da janela, o quadrado violeta com o microfone branco;
  C, o microfone violeta sem o quadrado, fraco no escuro. Fica o B: é a
  identidade aprovada, e o banner já o chama de "o mesmo microfone do app".
  Desenhado na grade de cada tamanho por `tools/design/icone.py`
  (`3c67f2b`), com o microfone maior nos pequenos (tamanho óptico). Pixels
  de meia-tinta nos cortes das bordas retas, escalado → na grade: 16: 12 → 6,
  22: 11 → 4, 24: 13 → 4, 32: 11 → 2, 48: 9 → 1
  (`f6/icone/escalado-grade-x6.png`, `f6/icone/escala2-antes-depois.png`). A
  janela passa a mandar o ícone do app (`b49c04b`; a mesma sonda:
  `set_name("br.com.cepify.Surr")`). Os ícones da bandeja ficam os do Breeze,
  monocromáticos, como pede o Plasma: na folha, legíveis nos dois temas. O
  check `icone` (o 23º) gera de novo e compara com o `data/icons/`; o
  `instala` exige os quatro tamanhos. Os dois provados vermelhos
  (`tools/plano/vermelhos.sh icone instala`: provas `icone` e
  `instala-icones`, `rc=0`).
- **ferramenta (escala do KWin aninhado).** O `--escala 2` do
  `kwin-aninhado.sh` não dava escala 2 a ninguém: o `--scale` do
  `kwin_wayland --virtual` só aumentava a saída, e o KWin a punha em escala 1
  (um caso de teste lá dentro lia `Screen.devicePixelRatio` 1 numa tela de
  2800×1800). Nenhuma prova anterior dependia disso (o diário não cita foto
  do KWin aninhado na escala 2). Agora a escala vai por dentro, pelo
  `kscreen-doctor`, e o mesmo caso de teste lê 2 numa tela de 1400×900
  (`2205fa6`). O `surr-snapshot --segurar` (`5308680`) deixa a janela na
  tela para o KWin fotografá-la com a sombra e o desfoque.
- **F6.2 (imagens do README).** Um comando gera as cinco
  (`tools/design/readme.sh`), tudo no KWin aninhado na escala 2, com o texto
  em tons de cinza (A06). Decisões, cada uma vista em imagem:
  - Cápsula (`capsula-estados`, `capsulas`): o QML da própria cápsula em
    cartões com o palco do laboratório, o tema escuro e o claro de cada
    estilo, parada (`live: false`, o quadro da galeria das Configurações,
    igual ao animado: `f6/readme/proto/vivo-x-parado.png`). Fundo
    transparente tirado de duas fotos, sobre preto e sobre branco: os três
    canais concordam até 3 níveis, e a imagem recomposta volta às duas fotos
    com erro de até 1,8 nível. Assenta no GitHub claro e no escuro
    (`f6/readme/proto/vitrine-estados.png`).
  - Galeria, entre dois arranjos (`f6/readme/alternativas-galeria-720.png`):
    A, duas colunas de estilos, cada um com o escuro em cima do claro; B, um
    estilo por linha, o escuro à esquerda e o claro à direita. Fica o B: o
    tema é a coluna e o estilo é a linha; no A, as faixas escuras e claras se
    alternam pela largura toda e o par se confunde com o vizinho. Rótulo de
    18 px, que vira ~11 px no README, o da galeria da 0.4.
  - Janela, entre duas saídas (`f6/readme/alternativas-janela-720.png`): A,
    fundo transparente; B, cartão com o palco atrás. Fica o B: a barra
    lateral é translúcida (alfa 0,70 e 0,74), e no A a página do GitHub
    aparece através dela, cinza no tema oposto. Para o B, o
    `papel_de_parede.qml` ganhou o palco suave (manchas em gradiente radial):
    os modos de antes têm o contorno de círculo à mostra. A conferência do
    recorte compara a faixa do título com a foto que a janela tira de si:
    0,10 a 0,34 nível de diferença média, a janela está onde o recorte
    espera.
  - Temas das três janelas: escuro, claro, escuro (Modelos locais, Cápsula,
    Histórico). Os dois aparecem e cada imagem contrasta com a vizinha; a
    primeira conversa com o banner escuro, e a Cápsula no claro mostra a
    cápsula clara seguindo o tema dentro da janela
    (`f6/readme/v1/folha-janelas-800.png`, as seis).

  Os números do pedido (§6), refeitos nas imagens novas
  (`f6/readme/lupa-readme-antes-depois.png`): na linha "O processo está
  parado desde segunda.", 959 de 1222 pixels de texto (78 %) com croma acima
  de 40 e |R−B| até 151 → 0 de 3331, |R−B| até 21; as barras da Clássica na
  miniatura da galeria, larguras 3, 3, 4, 3… e passos 5, 5, 6, 5… → 18
  barras de 6 px a cada 12 px. Peso: as cinco somam 4,7 MB em PNG, contra
  0,83 MB na 0.4 (quatro vezes os pixels, e gradientes); WebP sem perda
  daria a metade, mas o PNG serve em todo lugar. A cópia para `docs/assets/`
  fica para a F8.1, depois de subir a versão: a janela mostra "0.5.0", e as
  imagens entrariam duas vezes no histórico do git.
- **F6.3 (aprendizado).** Dez tópicos novos e dois corrigidos, todos com
  commit ou teste de evidência (o `build-design/` fica fora do git): o
  `T.AbstractButton` sem tamanho, o negrito que alarga, o `media-record`
  colorido, as armadilhas de medir contraste em imagem, o rodapé do
  `T.Dialog` e a foto de popup, as três pegadinhas do ícone do app, o zsh que
  não separa palavras, e as decisões da cápsula que segue o tema, que desenha
  em cada tamanho e do ícone que é a marca. Corrigidos: o do desfoque (o KWin
  aninhado fotografa, e a escala vai pelo `kscreen-doctor`) e o das capturas
  do README (o `readme.sh`; o texto da 0.4 fica embaixo). Índice com 100
  linhas, nenhum link quebrado. O `SISTEMA-VISUAL.md` fecha com o ícone do
  app e as imagens do README.
- **F6 concluída.**
- **F7.1 ("Nada sumiu").** Plano declarado: N1 por verificação independente
  (R3), dois revisores em série, só leitura; git e correções no fio
  principal. Desvio: a tabela do plano saiu depois de lançado o primeiro.
  Revisor 1 em sonnet/high, de contexto limpo, com o diff `main...HEAD` e as
  oito categorias do que não pode sumir (27 chamadas, ~2 min). Nenhuma opção,
  chave, comando, estilo, teste ou check sumiu; a cadeia de entrega, a
  bandeja, o `Styles.js` e o `debian/` estão fora do diff. Triagem do que ele
  levantou, cada item conferido no repositório:
  - **Ícone do app trocado ("violação provável", §7 "não trocar os
    ícones").** Mantido. O §3 põe o ícone do aplicativo entre as superfícies
    a refinar, "que precisa conversar com as duas"; o desenho novo é o mesmo
    microfone do ícone antigo (os mesmos caminhos, conferidos no
    `docs/assets/banner.svg`, cujo comentário diz "o mesmo microfone do
    app") sobre o quadrado da identidade aprovada do banner. O antigo saía
    preto nos dois temas (1,33:1 no painel escuro). Vai em destaque no "Só eu
    julgo", com a alternativa A (o microfone de antes, na cor do tema) como
    volta de um commit.
  - **Ícone da janela na barra de tarefas** (era o `audio-input-microphone` do
    Breeze, que o próprio surr mandava): consequência do item acima; o da
    bandeja não mudou.
  - **Padrão "auto" muda a cápsula de quem usa o Plasma claro:** é a decisão
    do §5 ("automática, que é o padrão"); quem quiser a escura de sempre fixa
    "Escuro".
  - **"Vidro claro" vira fumê no tema escuro:** pedido no §5 ("…ou o claro
    (Vidro claro), reinterprete o material no outro tema"). Vai no "Só eu
    julgo", com a saída "Tema: Claro" para quem quiser o de antes.
  - **"Pronto" de verde para turquesa, erro de `#e05252` para o `danger`:**
    no `main`, o `success` da janela já era `#3fd8c8`/`#0b7a6f` e o `danger`
    já era `#ff7a88`/`#c0283c` (conferido com `git show main:…/Brand.js`): a
    cápsula passou a usar os tons que a janela já tinha, como pede o §5
    ("viram parentes das da janela"). Nenhuma cor nova na paleta.
  - **Subtítulo da página Cápsula ganhou "o tema"** (`17e51e0`): acréscimo que
    acompanha a opção nova; nenhuma palavra saiu. Fica no relatório.
  - **"Apagar" do Histórico e dos Modelos em `dangerQuiet`, botão cheio
    desligado sem os 45 %, rodapé do diálogo:** refinos de estado e cor
    (`3258163`, `013a85d`, `c763d93`); a função não mudou.
  - **Lacuna do `contrato-preservado`:** não cobre texto visível, ordem de
    páginas e controles, catálogo de estilos nem ícones. Fora do escopo do
    refino; vai como sugestão no relatório final.
- **2026-12-02 · F7.2, triagem e correções do revisor 2 ("olho fresco", opus,
  high; leu só a §1 do pedido e as folhas de contato).** Onze achados; cada
  escolha de desenho com alternativas vistas em imagem, nos dois temas, e
  medida. Antes e depois de cada um em `build-design/f7/`.
  - **Neon: "pronto" com a cor de gravando** (`798cd5a`). O `success` (184°
    no OKLCH) está a 25° do ciano do Neon e a 0° da Turquesa da paleta.
    Nesses casos o pronto vai para o verde irmão do `success` (mesma L e C,
    matiz 154°): 9,0:1 e 5,0:1 sobre o corpo. Teste vermelho antes ("neon:
    pronto a 25° de gravando").
  - **Sombra em "laje" na Aurora, na Onda e no Espectro** (`f31d753`). A,
    as duas camadas dos tokens (a da Clássica e da Ilha), com corpo
    transparente sob o vidro; B, só a ambiente, deixava a pílula solta. Fica
    A: degrau logo abaixo da pílula de 11,6 para 3,2 níveis (claro) e de 6,5
    para 3,4 (escuro); a sombra se apaga dentro da folga. No software, o anel
    e os fios separam do papel, como na Clássica.
  - **Brilho do cabeçalho cortado em reta** (`7ba3816`). A, menor (vira um
    contorno fino); B, descido (vira sombra colorida); F, o mesmo brilho
    desenhado pela janela atrás da página, fora do recorte. Fica F: degrau na
    borda de cima de 10,6 para 1,6 (escuro) e de 14,7 para 2,0 (claro).
    Teste do contrato de posição, vermelho sem a mudança.
  - **Barra de ações suja no claro** (`7ac8ee2`). A 0,86; B 0,92; C 0,68 com
    o fundo clareado e dessaturado. Variação do fundo da barra sobre o palco
    escuro: 59,6 níveis hoje, 26,2 (A), 14,9 (B), 39,9 (C, e a cápsula
    branca brilhava). Fica B, só no claro.
  - **Âmbar do aviso vira bronze no claro** (`3b68ab3`). A `#9f6b06` (4,4:1,
    sinal branco) quase não mudava; B `#be8104`, o mesmo matiz no piso de
    forma (3,2:1), com o sinal na tinta escura (5,5:1). Fica B. A medição de
    contraste achou o sinal do Vidro a 2,69:1 (selo tingido no papel preto,
    na GPU): o tom vai ao piso contra o pior fundo do selo (3,05:1). Tabela de
    contraste refeita (1552 medidas, as duas passam).
  - **Hover e foco do segmentado iguais ao repouso** (`2949594`): era o
    laboratório (mouse na opção marcada, foco na raiz). Corrigido o
    laboratório; o componente mostra os dois.
  - **Palavra sozinha na última linha** (`97cc88e`): `Brand.typeset`
    (espaço inseparável antes da última palavra e depois de palavra de uma
    letra) no subtítulo e nas descrições; "lugar." e "coloridas." não ficam
    mais sozinhas.
  - **Mantidos, com o porquê:** "Vidro claro" fumê no escuro (decisão do §5,
    no "Só eu julgo"); o disco da página Cápsula, os glifos pequenos, o erro
    da Clássica só com o ponto e a Ilha creme (gosto, sem defeito medido).
  - **Fora do escopo, para o relatório:** o ícone da bandeja vira o
    microfone colorido do Breeze em 48 e 64 px (a bandeja usa os pequenos, e
    o pedido não troca ícones); "3.2 s" com ponto na cápsula e "4,2 s" com
    vírgula na janela (texto, já era assim no `main`).
- **F8.1 (documentação).** A versão sobe para 0.6.0 em `52c85d2`: README
  (o `.deb` da 0.6.0 e o tema da cápsula), ACEITACAO (a linha do pedido, os
  três checks novos e a caixa da 0.6 em "Só eu julgo"), changelog, metainfo
  (nota da versão; `appstreamcli validate` passa, com a mesma nota pedante
  do `main`) e as cinco imagens do README. Depois da F7.2: as quatro imagens
  que mudaram (`9dc9cdf`; a `capsula-estados` saiu idêntica); "parentes das
  da janela" no changelog e no metainfo, e as duas exceções de cor no item
  da cápsula do "Só eu julgo" (`525d5b3`); o aprendizado da revisão, um
  tópico novo e seis atualizados, índice com 101 linhas e 70 links, nenhum
  quebrado, e o AGENTS com 23 checks e ~7 min (`cf62347`).
- **F8.2 (verificar e mesa de luz).**
  - Retrato depois sobre `9dc9cdf` (depois dele, só documentação): 48
    partes, nenhuma falha e nenhum aviso do QML, em 48 min 34 s. Os ícones
    são os das 16:10, porque nenhum arquivo de ícone mudou depois.
  - `verificar.sh`: 23 de 23, rc 0, em 7 min 22 s, sobre `6a0cd12`. Os
    commits seguintes mexem só em ferramentas e documentação, fora do que
    ele checa.
  - O `main` andou: o PR #14 (ajuste fino do E2B, só documentação e
    ferramentas) entrou depois que o branch saiu e veio em `6a0cd12`; o
    conflito do índice do LEARNING.md se resolveu juntando os dois lados.
    Ensaio do pacote verde antes (46960323211, `525d5b3`) e depois
    (46963805724, `6a0cd12`). README do branch renderizado pelo GitHub: os
    33 links internos têm destino.
  - `tools/design/papel_de_parede.qml` tinha aviso do qmllint (acesso não
    qualificado no delegate): corrigido em `d325595`, fotografado nos cinco
    tipos, nenhum pixel muda.
  - **Achado do resumo da mesa:** por software em escala 2, os dois
    laboratórios guardavam só o quarto de cima à esquerda da cena (o
    `grabImage` do QtTest sem a razão de pixels), no antes e no depois; 55
    pares pareciam iguais porque a cápsula ficava fora da foto. Corrigido em
    `96700d2` (`tools/design/captura.js`): 1520 × 480 com a cápsula
    inteira, e em escala 1 as fotos saem idênticas. O depois foi refeito
    nessa variante (`build-design/depois/retrato-sw-x2.log`); o antes não se
    sobrescreve e fica recortado nela. A cápsula por software em escala 2 se
    compara pelo `surr-snapshot` (160 pares, tamanho certo dos dois lados).
    Tópico: `gotcha-grabimage-por-software-em-escala-2.md` (`a0f3ce4`).
  - **Mesa final:** `build-design/mesa/index.html`, 2112 linhas (antes,
    depois e diferença, no claro e no escuro; o laboratório de antes, sempre
    escuro, na coluna do escuro), vista no Playwright
    (`build-design/aud/mesa-final-*.png`). Toda diferença explicada:
    - janela, 308 pares, todos mudam: tokens de texto, borda, sombra e tipo;
      "0.5.0" vira "0.6.0" na barra lateral; na Cápsula, a linha Tema, os
      chips de volta e o subtítulo que cita o tema empurram o resto para
      baixo;
    - cápsula, 960 pares, todos mudam: versão clara, sombra em duas camadas,
      cores de estado e grade;
    - laboratório, 600 pares comparáveis (GPU e software em escala 1): mudam
      todos menos 2, a Mínima escura em "preparando" por software, que não
      tem cor de estado e cuja sombra nova não se desenha por software;
    - componentes, 726 pares comparáveis: 243 iguais, todos no tema claro
      (botões, chips, faixas, amostras de cor, controles da janela,
      deslizante e segmentado em repouso), onde esses controles já passavam
      nas medidas; os defeitos de botão (A12) eram do escuro, e no claro
      mudaram campo, interruptor e rádio (A13);
    - ícones: 8 de 8 mudam (a marca);
    - de um lado só: 920 imagens da versão clara do laboratório, 80 casos
      novos de erro nos tamanhos Pequeno e Grande, o erro longo que mudou de
      nome em `b2f44fb` (40 de cada lado: antes só no fundo escuro, agora
      por tema), 48 componentes novos (o botão de perigo discreto e o
      diálogo de apagar, A21) e 4 folhas de ícone no Plasma.
- **F8.3 (entrega), até o PR.**
  - O `main` publicou a 0.6.0 às 18:21 (PR #15: cópias dos modelos no
    Hugging Face e o modelo do surr instalado no Ollama por um botão)
    enquanto este branch estava em revisão. Pela regra do pedido (§10.9, a
    próxima versão menor), o refino sai como **0.7.0**. O `main` veio em
    `2eef133`: nos conflitos (changelog, metainfo, ACEITACAO e LEARNING), a
    0.6.0 publicada ficou intacta e o refino entrou como 0.7.0 por cima. Em
    `e5e9b9c`, a versão passa a 0.7.0, e o que o refino chamava de "0.6"
    passa a "0.7"; o que fala da 0.6.0 publicada fica.
  - A seção nova do Pós-processamento ("Modelo treinado para o surr") usa só
    componentes do sistema (cartão, linha, chip, barra de progresso, faixa,
    texto de apoio e botões) e sai no visual do refino, nos dois temas, por
    software e na GPU, sem aviso (`surr-snapshot --exemplos`). `ctest`: 31
    de 31, com o teste novo do instalador.
  - `verificar.sh`: 23 de 23, rc 0, em 7 min 5 s, sobre `e5e9b9c`, num
    arquivo próprio, como pede a regra nova do AGENTS.
  - Ensaio do pacote sobre `e5e9b9c`: verde (46977934238), como os dois
    anteriores, sobre `525d5b3` e `6a0cd12`.
  - Imagens do README de novo, com a 0.7.0 (`c762e65`): mudam só a versão na
    barra lateral, o quadro das animações e os horários dos exemplos; a
    galeria e a faixa de estados saem idênticas. No README do branch
    renderizado pelo GitHub, os 33 links internos têm destino, e o download
    aponta para a v0.7.0.
  - Retrato da janela refeito sobre a 0.7.0 (`c762e65`): 28 partes, nenhuma
    falha, em 6 min 16 s; o log da rodada anterior fica em
    `build-design/depois/retrato-9dc9cdf.log`. Mesa refeita, 2112 linhas, com
    o mesmo resumo; na janela, além do refino, aparecem a versão 0.7.0 e o
    que veio do `main` no Pós-processamento (o texto do modelo e a seção
    nova).
  - O `main` andou mais uma vez (PR #16, só `docs/plano/0.6-DOWNLOADS.md`),
    sem conflito; entra no merge do PR #17.
- **F8.3 (release).** PR #17 com merge em `f558ddc`. Release v0.7.0
  publicada nesse commit e marcada como a mais recente; o fluxo do pacote
  (46982886334) passou nos dois jobs e anexou o `.deb` (8,1 MB), o fonte
  (46,5 MB) e o `SHA256SUMS`. Baixados numa pasta à parte, sem instalar: a
  soma confere, e o `gh attestation verify` aceita o `.deb` com duas
  atestações, a da tag v0.7.0 (`f558ddc`) e a do ensaio no branch
  (`e5e9b9c`). O pacote saiu idêntico byte a byte nos dois builds, porque
  entre um commit e o outro só mudou documentação. A instalação fica com o
  Daniel.
- **F8.4.** Relatório final do §12 entregue na conversa, com as mudanças por
  impacto e os pares antes e depois, as decisões, a tabela de medidas, os
  comandos para o olho do Daniel, o que ficou fora do escopo e a
  orquestração. **Plano concluído.**
