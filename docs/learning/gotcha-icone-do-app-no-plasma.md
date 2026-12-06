---
name: Ícone do app no Plasma — currentColor sai preto, e a janela manda o dela
description: SVG em currentColor sem a folha current-color-scheme sai preto nos dois temas; o Qt 6.10 manda o ícone da janela ao KWin pelo Wayland; folha de ícones em teste isola também o XDG_DATA_HOME.
type: project
category: gotcha
date: 2026-12-02
---
Três pegadinhas de ícone, achadas ao conferir o do surr nos tamanhos reais:

1. **O KIconLoader só pinta as classes `ColorScheme-*`** de um SVG com
   `<style id="current-color-scheme">`. Um `fill="currentColor"` sozinho sai
   preto, nos dois temas: o ícone antigo do surr ficava a 1,33:1 sobre o painel
   escuro.
2. **O ícone da janela vai ao KWin pelo Wayland.** O plugin xdg-shell do Qt 6.10
   implementa o `xdg_toplevel_icon_v1`: o `QApplication::setWindowIcon` (nome e
   imagens) é o que a barra de tarefas e o Alt+Tab mostram. Quem mandava o
   microfone do Breeze era o próprio surr, não o `.desktop`.
3. **Folha de ícones em teste isola também o `XDG_DATA_HOME`:** o ícone
   instalado (pacote em `/usr/share`, ou `~/.local`) vence o da árvore, e três
   desenhos diferentes saíam iguais.

**Por que importa:** os três enganam sem aviso: o ícone parece certo no
arquivo, e o Plasma mostra outra coisa.

**Como aplicar:** ícone que deve seguir o tema leva a folha
`current-color-scheme`; o do app é colorido de propósito
(`decision-icone-do-app-e-a-marca.md`). Para ver como o Plasma mostra, use
`tools/design/icones.sh`. Para saber o que a janela manda, `WAYLAND_DEBUG=client`
num KWin aninhado (`tools/design/kwin-aninhado.sh`).

**Evidência:** sonda no KWin aninhado (2026-12-02):
`set_name("audio-input-microphone")` antes e `set_name("br.com.cepify.Surr")`
depois de `b49c04b`; folhas antes e depois em `3a81926` e `3c67f2b`.
