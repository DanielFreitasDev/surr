---
name: Desfoque do KWin atrás da janela — alfa antes de existir, e como testar
description: KWindowEffects pede formato com alfa antes da janela nascer; o KWin aninhado prova o efeito e fotografa a tela, com a variável de captura no ambiente dele e a escala posta pelo kscreen-doctor.
type: project
category: gotcha
date: 2026-12-01
updated: 2026-12-02
---
A barra lateral das Configurações deixa ver o papel de parede desfocado pelo
KWin (`KWindowEffects::enableBlurBehind`). Três pegadinhas:

1. **O formato com alfa vem antes de a janela existir** (`QSurfaceFormat` com
   `setAlphaBufferSize(8)` e `setColor(Qt::transparent)` no construtor do
   `SettingsWindow`); depois do `show()` não adianta. Com isso, toda área do
   QML precisa pintar o próprio fundo — o que ficar sem pintar fica
   transparente de verdade.
2. **`isEffectAvailable(BlurBehind)` reflete o efeito "Desfoque" do KWin** e
   pode mudar com a janela aberta: o surr relê a cada ativação e, sem efeito
   (desligado, X11, instantâneos), deixa a barra opaca.
3. **Testar sem a sessão do usuário:** `dbus-run-session` + `kwin_wayland
   --virtual --socket <nome>` + o surr com `WAYLAND_DISPLAY=<nome>`. O caminho
   do socket tem limite de 108 bytes: use um `XDG_RUNTIME_DIR` curto
   (`/run/user/1000/<curto>`), não a pasta temporária longa da sessão.
   **Fotografar esse KWin dá** (corrigido em 2026-12-02): o `ScreenShot2` aceita
   o pedido com `KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1` no ambiente do
   **próprio** `kwin_wayland` aninhado (quem lê é o plugin
   `qt6/plugins/kwin/plugins/screenshot.so`, KWin 6.6.7), nunca no da sessão do
   usuário. O `spectacle` e a `KWIN_WAYLAND_NO_PERMISSION_CHECKS` continuam
   recusados ("The process is not authorized to take a screenshot"). Tudo isso
   está pronto em `tools/design/kwin-aninhado.sh` e `captura.py`.
4. **O `--scale` do `kwin_wayland --virtual` não dá escala aos clientes:** só
   multiplica o tamanho da saída, que o KWin põe em escala 1 (um caso de teste
   lá dentro lia `Screen.devicePixelRatio` 1 numa tela de 2800×1800). A escala
   de verdade vai por dentro, com `kscreen-doctor output.1.scale.2` depois de o
   socket abrir; o `kwin-aninhado.sh --escala 2` faz isso e espera a saída
   confirmar.

**Por que importa:** sem o item 1 o efeito simplesmente não aparece; sem o 2, a
barra fica translúcida sem desfoque e o papel de parede nítido atrapalha a
leitura; sem o 3, a única prova é o log; sem o 4, uma foto "na escala 2" sai
na escala 1, e a nitidez provada nela é falsa.

**Como aplicar:** `QT_LOGGING_RULES="surr.ui.debug=true" surr --settings` mostra
`desfoque atrás da barra lateral: ligado|desligado`. Para ver o vidro sem tocar
na sessão real: `tools/design/kwin-aninhado.sh [--escala 2] -- <roteiro>` com
`tools/design/janela-kwin.sh` (a janela sobre um papel de parede) ou o
`tools/design/readme.sh` (as imagens do README).

**Evidência:** KWin 6.6.7 aninhado em 2026-12-01: `surr.ui: desfoque atrás da
barra lateral: ligado`, nos temas claro e escuro; `spectacle -b -n -f` recusado.
Em 2026-12-02: capturas do `ScreenShot2` no KWin aninhado (F1 e F5.3 do
`docs/design/PLANO.md`), e o caso de teste da escala, 1 antes e 2 depois do
`kscreen-doctor` (`5f252c7`).
