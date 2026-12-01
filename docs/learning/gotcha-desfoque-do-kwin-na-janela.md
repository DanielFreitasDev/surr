---
name: Desfoque do KWin atrás da janela — alfa antes de existir, e como testar
description: KWindowEffects pede formato com alfa antes da janela nascer; KWin aninhado em dbus-run-session prova o "ligado", mas o spectacle não captura.
type: project
category: gotcha
date: 2026-12-01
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
   (`/run/user/1000/<curto>`), não a pasta temporária longa da sessão. O
   `spectacle` não captura esse KWin ("The process is not authorized to take a
   screenshot"), nem com `KWIN_WAYLAND_NO_PERMISSION_CHECKS=1` nem com o
   `kbuildsycoca6` refeito; a prova possível é o log.

**Por que importa:** sem o item 1 o efeito simplesmente não aparece; sem o 2, a
barra fica translúcida sem desfoque e o papel de parede nítido atrapalha a
leitura; sem o 3, perde-se tempo tentando uma captura que o KWin recusa.

**Como aplicar:** `QT_LOGGING_RULES="surr.ui.debug=true" surr --settings` mostra
`desfoque atrás da barra lateral: ligado|desligado`. A conferência visual do
vidro é na sessão real.

**Evidência:** KWin 6.6.7 aninhado em 2026-12-01: `surr.ui: desfoque atrás da
barra lateral: ligado`, nos temas claro e escuro; `spectacle -b -n -f` recusado.
