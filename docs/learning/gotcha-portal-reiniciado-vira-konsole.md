---
name: Reinício do portal apaga o app-id registrado; do terminal ele vira org.kde.konsole
description: depois de reiniciar o portal, um surr lançado do terminal vira org.kde.konsole; teste de portal se faz pela unidade do autostart.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — Reinício do portal apaga o app-id registrado; do terminal ele vira `org.kde.konsole`

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** Testando um reinício do portal com o surr lançado **do
terminal**, o KDE abriu dois diálogos dizendo *"Konsole deseja registrar o
seguinte atalho"* e *"Konsole está solicitando privilégios especiais"*, e o
`Start` voltou recusado. O log do portal mostra a identidade trocando no meio
do caminho:

```
xdp-kde-GlobalShortcuts:  app_id: "br.com.cepify.Surr"   (antes do reinício)
xdp-kde-GlobalShortcuts:  app_id: "org.kde.konsole"      (depois)
```

O `Registry.Register` do `main.cpp` amarra o app-id à conexão **dentro do
processo do portal**. O portal reiniciado não sabe mais quem somos e cai na
dedução por cgroup — que, para um processo lançado do terminal, é o terminal.
Sob a unidade do autostart a dedução acerta: testado o mesmo reinício com
`systemctl --user restart app-br.com.cepify.Surr@autostart.service`, o app_id
seguiu `br.com.cepify.Surr`, sem diálogo nenhum e restaurando em silêncio.

O estrago fica gravado sob o nome errado. Para limpar:

```bash
kwriteconfig6 --file kglobalshortcutsrc --group org.kde.konsole --key dictate --delete

# permissões de entrada concedidas ao app-id errado:
dbus-send --session --print-reply --dest=org.freedesktop.impl.portal.PermissionStore \
  /org/freedesktop/impl/portal/PermissionStore \
  org.freedesktop.impl.portal.PermissionStore.List string:"remote-desktop"
# ...Lookup em cada id para ver o app-id, e Delete nos que não são br.com.cepify.Surr
```

**Solução ou insight:** Teste de portal se faz com o daemon na unidade do
autostart, não com `surr` solto no terminal. O terminal serve para o cenário de
boot (portal parado, surr antes) — ali nada reinicia no meio e o app-id
registrado na partida vale a sessão inteira.

**Por que importa:** Já tinha acontecido de a permissão parar em
`org.kde.konsole` por rodar de `build/` sem instalar (está no `CLAUDE.md`). O
mecanismo agora é outro e o binário instalado não protege: basta o portal
reiniciar. O efeito é o mesmo — `kglobalshortcutsrc` e o armazém de permissões
guardam concessões sob o nome de quem lançou o processo, e ninguém percebe até
um diálogo aparecer com o nome errado.
