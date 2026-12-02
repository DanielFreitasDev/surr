---
name: A janela de Configurações não seguia a troca de tema do Plasma
description: o nome do app mudava depois do QApplication ("surr" → "Surr"); o Kirigami lia as cores de uma configuração que o tema do Plasma não relê. Nome definitivo antes do QApplication.
type: project
category: bug
date: 2026-12-02
---
**Sintoma.** Com a janela de Configurações aberta, trocar o esquema de cores do
Plasma (claro ↔ escuro) não mudava nada nela: ficava no tema antigo até ser
fechada e aberta de novo. A cápsula seguia normalmente.

**Como apareceu.** Ao provar que a sombra da janela (KWindowShadow) troca de
cor com o tema, no KWin aninhado (F5.3 do refino visual, 0.7). O sinal de
troca chegava à janela (`dbus-monitor` mostrou a inscrição em
`/KGlobalSettings notifyChange` e a emissão), e um log temporário no QML
mostrou o ponto exato: depois do sinal, o `SystemPalette` ia para `#202326`
(escuro) e o `Kirigami.Theme.backgroundColor` ficava em `#eff0f1` (claro).

**Causa.** O tema de plataforma do Plasma (KDEPlasmaPlatformTheme6) nasce com
o `QApplication` e abre a configuração principal do aplicativo (com o
`kdeglobals` por baixo) pelo nome que o aplicativo tem **nessa hora**: o do
`argv[0]`, `surr`. Depois, o `main.cpp` põe o nome `Surr` (o `S` maiúsculo
compõe `br.com.cepify.Surr` no barramento). Daí em diante o `KColorScheme`
padrão, que o Kirigami (`org.kde.desktop`) usa, abre **outra** configuração
principal (`Surrrc`), lida uma vez quando a janela carrega. Na troca de tema o
tema do Plasma relê a dele (`surrrc`) e monta a paleta nova; a do Kirigami
ninguém relê.

**Prova causal, num programa mínimo** (QApplication + QQuickView com um
retângulo na paleta e outro no `Kirigami.Theme.backgroundColor`):

| Nome do app | Paleta depois do sinal | Kirigami depois do sinal |
|---|---|---|
| muda depois do QApplication | escuro (32, 35, 38) | **claro (239, 240, 241)** |
| definido antes do QApplication | escuro (32, 35, 38) | escuro (32, 35, 38) |

**Correção.** `QCoreApplication::setOrganizationDomain` e
`setApplicationName("Surr")` antes de criar o `QApplication`
(`src/main.cpp`). As linhas depois do `KAboutData::setApplicationData`
continuam, porque ele reescreve os dois. O `surrrc` não muda: o `Settings` o
abre por nome fixo. O check `nome-do-app` do `verificar.sh` exige a ordem
(provado vermelho com `tools/plano/vermelhos.sh nome-do-app`).

**Depois da correção, no KWin aninhado**, a janela trocada ao vivo sai igual à
aberta já no tema novo, sobre o mesmo papel de parede: 0 de 200 704 pixels da
faixa da sombra diferem, e nenhum pixel da janela muda mais de 24 níveis, nos
dois sentidos (`build-design/f5/sombra-janela/tema-ao-vivo/`).

**Como reproduzir a troca de tema sem tocar na sessão do usuário:**

```sh
tools/design/kwin-aninhado.sh --tamanho 1400x900 -- tools/design/janela-kwin.sh \
    saida/claro.png claro --trocar-tema saida/trocado.png
```

O roteiro dá à janela um barramento D-Bus só dela, **sem `<servicedir>`** (nada
é ativado: KWallet, portal e daemon falham na hora), grava o outro esquema no
`kdeglobals` do XDG temporário e emite o que o painel de cores do Plasma emite:
`KGlobalSettings.notifyChange(0, 0)` (0 = PaletteChanged).

**Aplicabilidade.** Qualquer aplicativo KDE que mude `applicationName` depois
de criar o `QApplication`: a troca de tema ao vivo quebra só no que vem do
Kirigami/KColorScheme, e a paleta do Qt continua certa — por isso parece
funcionar em parte. O `surr-snapshot` não sofre (o nome que ele põe é o mesmo
do `argv[0]`).
