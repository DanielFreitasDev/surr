---
name: A janela de configurações tem visual próprio, sobre QtQuick.Templates
description: paleta em Brand.js e controles próprios (Templates) com a identidade do banner; sem FormCard, sem singleton, sem escopo dinâmico.
type: project
category: decision
date: 2026-12-01
updated: 2026-12-02
---
Desde 2026-12-01 a janela de Configurações não usa o visual do Kirigami Addons
(FormCard): tem paleta e controles próprios em `src/qml/components/`, com a
identidade do banner do README, e segue o claro/escuro do sistema.

**Problema/Contexto:** o Daniel achou a janela "muito feia" e pediu algo
"lindo, moderno, estado da arte, delicado, com efeitos", como os apps web que ele
faz. O FormCard só deixa trocar cor e espaçamento; o desenho dos controles é o do
Breeze (`org.kde.desktop`).

**Decisões e por quê:**
- **Controles sobre `QtQuick.Templates` (T.Switch, T.ComboBox, T.SpinBox…):**
  o comportamento, o teclado e a acessibilidade vêm do Qt; o desenho é nosso.
  Um estilo QQC2 inteiro (trocar `QT_QUICK_CONTROLS_STYLE`) mexeria também nos
  controles internos do Kirigami e dos diálogos — risco sem ganho. **Exceção:
  os campos de texto** (`Field.qml`, e por ele senha e busca) herdam o
  `QQC2.TextField` do estilo `org.kde.desktop` e trocam só o desenho: é de lá
  que vêm o menu do botão direito (Colar) e o "desfazer" desligado em campo de
  senha. Um `T.TextField` puro perdia os dois (achado da revisão independente
  de 2026-12-01). `TextArea` idem (`GrowingTextArea`).
- **Paleta em `Brand.js` (`.pragma library`), cada componente com
  `dark: Brand.isDark(Kirigami.Theme.backgroundColor)`:** um singleton QML
  exigiria `import surr`, que o `qmllint` do `verificar.sh` não resolve (roda nos
  fontes, sem o caminho do build); escopo dinâmico (`root.tokens`) quebraria o
  componente fora da janela, como no teste do `GrowingTextArea`. Popups ficam
  certos de graça: cada um calcula o próprio `dark`.
- **2 a 4 opções curtas viram controle segmentado** (idioma, acelerador, modo da
  tecla, filtro do histórico); o serviço de transcrição virou três cartões.
- **A roda do mouse rola a página** sobre combo, número e slider
  (`wheelEnabled` falso, o padrão do template). O `NoWheelComboBox` antigo
  engolia a roda e a página parava de rolar.
- **Filete automático entre linhas** (`RowDivider`): aparece só se houver uma
  linha visível antes; acabou a condição repetida em cada separador.
- **Barra de ações flutuante sobre a página:** por isso a página rola até o item
  que recebe o foco (`SurrPage.revealFocus`) — sem isso o Tab escondia controles
  atrás dela. O vidro dela é quase opaco no claro (0,92): a 0,68, o palco escuro
  da galeria de estilos deixava a barra cinza e manchada (60 níveis de variação
  no fundo; com 0,92, 15). No escuro, 0,72 basta: o que passa por baixo é
  escuro também (`7ac8ee2`).
- **Quebra de linha tipográfica** (`Brand.typeset`) no subtítulo e nas
  descrições: espaço inseparável antes da última palavra e depois de palavra de
  uma letra, para nenhuma palavra ficar sozinha na última linha (`97cc88e`).
- **Animações pelas durações do `Kirigami.Units`** (seguem a velocidade do
  Plasma; em "instantâneo" a longa vale 1 ms). O fundo animado só roda com a
  janela em foco e alguém mexendo nela; 40 s parada, assenta.
- **Anel de foco só com teclado** (como o `:focus-visible` da web): controles
  usam `visualFocus`; a lista lateral, que não é Control, usa a modalidade
  registrada na raiz (Tab sobe até ela; clique zera). Sem isso, o foco que a
  janela dá à lista ao ser ativada acendia o anel ao abrir.
- **A tecla do atalho vem do daemon** (`refreshShortcut`, D-Bus assíncrono,
  `triggerDescription`): nunca um palpite de "Pause". Por isso o
  `surr-snapshot` roda sem barramento de sessão (foto não pode depender de o
  daemon estar rodando) e ganhou `--atalho TECLA` para as capturas.

**Como aplicar:** controle novo na janela vai em `src/qml/components/`, com
`dark` e cores do `Brand.js`; página nova herda de `SurrPage` e usa
`SectionTitle` + `Card` + linhas (`SettingRow`, `SwitchRow`, `ActionRow`). Nada
de `QQC2.ComboBox`/`SpinBox` crus: perdem o visual e voltam a brigar com a roda.

**Evidência:** `tests/qml/tst_componentes.qml` (ctest `qmlcomponents`, 11
casos; cada um ficou vermelho com a mutação correspondente: roda aceita, filete
nunca visível, `onValueChanged` no lugar de `onValueModified`, rótulo no lugar do
valor, clique no texto bloqueado, "Ctrl++" separado ingenuamente, diálogo sempre
focando o Cancelar, segmentado sem setas); `surr-snapshot` sem aviso nos dois
temas; qmllint `-W 0`; revisão independente (opus) sem opção, chave ou ação
perdida em nenhuma das 10 páginas.
