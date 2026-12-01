---
name: A cápsula tem estilos, e o daemon e a janela desenham a mesma
description: CapsuleView traduz o estado e carrega o estilo; cada estilo só desenha; a janela da cápsula é maior que ela, com folga de 24 px e margem descontada.
type: project
category: decision
date: 2026-12-01
---
A cápsula da 0.4 tem dez estilos, cor, tamanho e posição. A arquitetura:

- `src/qml/capsules/CapsuleView.qml` traduz o estado do C++ (inteiro) em fase,
  texto e cor, e carrega o estilo por `Loader`. O `Overlay.qml` (raiz da janela
  do daemon) é só um `CapsuleView`.
- Cada estilo (`Capsule*.qml`) só desenha e herda o contrato do
  `CapsuleStyle.qml`. O catálogo mora no `Styles.js`.
- A página Cápsula das Configurações usa o mesmo `CapsuleView`, com uma voz
  simulada. "Ver na tela" roda `surr --preview --capsule-*` noutro processo,
  porque o layer-shell vale para o processo inteiro.

**Por quê:** uma prévia feita à parte mentiria. Com o mesmo item, o que o
usuário escolhe na janela é o que aparece na tela, e o `surr-snapshot` e o
laboratório testam exatamente o que o daemon mostra.

**A janela é maior que a cápsula** (560 × 144 no médio):
- **Folga:** a cápsula fica a 24 px da borda da janela do lado da tela, e o
  brilho e a sombra se apagam ali dentro. Com os 8 px de antes, todo brilho
  maior batia na borda da janela e virava corte reto.
- **Margem:** o layer-shell recebe a margem menos a folga. A cápsula fica
  sempre a 74 px da borda de baixo (ou 48 da de cima), em qualquer tamanho.
- **Tamanho e posição:** recriam a superfície, então só mudam com a cápsula
  escondida. Estilo e cor valem na hora.
- **Os tamanhos são escala:** texto e formas ficam nítidos. Por isso texto nunca
  passa por `layer`/`MultiEffect`, que ficaria borrado no Grande.
- **Sombra:** a Clássica trocou a sombra de `MultiEffect` (que copiava o texto
  numa textura) pelo `Kirigami.ShadowedRectangle`. Ficou igual à antiga, porque
  a opacidade e a borda reproduzem a dupla pintura da técnica velha.

**Como aplicar:** estilo novo segue o `AGENTS.md` (convenções) e as regras do
`CapsuleStyle.qml`. Antes de compilar, prove no laboratório
(`tools/capsulas/tst_laboratorio.qml`), na GPU e por software, nos dois fundos.
As armadilhas já pagas estão em `gotcha-pegadinhas-ao-desenhar-estilo-da-capsula.md`.

**Evidência:** `tests/qml/tst_capsulas.qml` (10 estilos × 9 estados, sem aviso);
`tests/OverlayAppearanceTest.cpp` (margem + folga = 74 em todo tamanho; tamanho
espera a cápsula sumir, inclusive numa segunda mudança só de cor, achado da
revisão independente); comparação pixel a pixel da Clássica com a antiga nos
fundos claro e escuro (2026-12-01).
