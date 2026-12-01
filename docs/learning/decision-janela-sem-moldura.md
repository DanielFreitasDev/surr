---
name: A janela de configurações não tem a moldura do sistema
description: Qt::FramelessWindowHint; o QML arrasta (startSystemMove), maximiza e redimensiona; o KWin desenha a sombra (KWindowShadow) e o desfoque.
type: project
category: decision
date: 2026-12-01
---
A janela de Configurações abre sem a barra de título do sistema. A faixa de
cima é do próprio QML. O que a moldura fazia continua igual: arrastar, o
encaixe do KWin, maximizar com clique duplo, minimizar, fechar e redimensionar
pelas bordas.

**Problema/Contexto:** depois do redesenho, o Daniel aprovou o visual, mas
apontou a barra de título do Breeze, em cinza do tema, como "uma barra meio
feia" que destoava. Pintar a moldura com as cores do surr deixaria a barra lá.
Tirar a moldura é o que apps como Spotify e VS Code fazem.

**Como foi feito e por quê:**
- **`Qt::FramelessWindowHint`** no `SettingsWindow`, antes de a janela existir.
- **Movimento e tamanho são do compositor.** `WindowDragArea` chama
  `startSystemMove()` e `WindowResizeFrame` chama `startSystemResize(bordas)`.
  No Wayland só o compositor move janela, e assim o KWin mantém o encaixe nas
  bordas e o "arrastar ao topo maximiza". O clique simples passa para o que
  está embaixo; só o arrasto vira movimento.
- **Botões desenhados com traços (`WindowButton`).** O "fechar" fica vermelho.
  Eles ficam fora do Tab, como os da moldura; Alt+F4 continua valendo. Fechar é
  `window.close()`, o mesmo caminho do X antigo, que não aplica nada.
- **Cantos de 12 px por máscara (`MultiEffect`) sobre a janela inteira, só com
  GPU.** No software dos instantâneos, um efeito sem GPU sumiria com a janela;
  ali o canto fica reto.
- **Sombra pelo `KWindowShadow`.** Sem moldura, o KWin não desenha sombra.
  Os 8 ladrilhos saem de uma imagem calculada à mão: a opacidade cai com a
  distância a um retângulo de raio 12. Os cantos entram 12 px por baixo da
  janela: é o que aparece no canto transparente.
- **Desfoque com os cantos da esquerda arredondados.** Use união de `QRegion`,
  não de `QPainterPath`: dois caminhos sobrepostos viram um buraco no
  preenchimento par-ímpar do polígono.
- **Maximizada:** canto reto, sem sombra, desfoque retangular e sem bordas de
  redimensionar.

**Como aplicar:** controle novo no topo da página não pode ficar sob a faixa de
título: a página começa abaixo dela (`titleStrip`). Mexeu no raio, mude os dois
lados: `windowRadius` no Settings.qml e `kWindowRadius` no SettingsWindow.cpp.

**Evidência:** KWin 6.6.7 aninhado em 2026-12-01 registrou `desfoque … ligado`
e nenhum `sombra da janela indisponível`, ou seja, `create()` aceito. Os
instantâneos no Xvfb mostram os cantos transparentes e os botões, sem aviso.
O arrasto real só se confere com mouse, na sessão do Daniel.
