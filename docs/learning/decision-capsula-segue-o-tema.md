---
name: A cápsula segue o tema do Plasma, com as duas versões desenhadas
description: chave Capsule/theme (auto, light, dark; padrão auto), relida a cada gravação; os dez estilos têm versão clara e escura desenhadas; tokens comuns no CapsuleTokens.js, com os tons de estado da janela.
type: project
category: decision
date: 2026-12-02
updated: 2026-12-02
---
Desde a 0.7 a cápsula segue o tema do Plasma (ou fica fixa no claro ou no
escuro, na página Cápsula). Cada estilo tem as duas versões desenhadas; a escura
nunca é invertida para virar a clara.

**Problema/Contexto:** até a 0.5 a cápsula era escura em qualquer tema (A01 do
`docs/design/PLANO.md`), e as cores de estado dela não tinham parentesco com as
da janela (A10).

**Por que importa:** a cápsula flutua sobre o que o usuário tiver na tela e
conversa com a janela; escura sobre um Plasma claro, ela destoava do resto.

**Como aplicar:**
- chave `Capsule/theme` ("auto", "light", "dark"; padrão "auto"). No automático,
  o daemon relê o tema a cada gravação, como a cor de destaque: trocar o tema do
  Plasma vale no ditado seguinte. A regra de "escuro" é a da janela (luminância
  do fundo da paleta abaixo de 0,5), para as duas nunca discordarem;
- o comum aos dez estilos mora no `CapsuleTokens.js`: corpo, texto, sombra em
  duas camadas tingidas e os tons de estado iguais aos da janela (erro =
  `danger`, pronto = `success`, aviso = `warning`, refinando = `accent`,
  transcrevendo e carregando = `info`). A cor escolhida é adaptada em OKLCH
  (mesmo matiz, só a luminosidade, até 3,2:1 sobre o corpo; o Branco vira
  grafite na clara);
- duas exceções aos tons da janela, achadas na revisão "olho fresco": o
  pronto numa cápsula da família do turquesa (cor a menos de 30° do
  `success` no OKLCH, como o ciano do Neon) vai para o verde irmão, senão
  teria a cor de gravando; e o aviso no claro usa um âmbar de forma
  (`Tokens.notice`, `#be8104`, 3,2:1), porque o `warning` da janela é tom de
  texto (5,7:1) e numa forma grande virava bronze;
- o sinal pintado sobre o tom (✓, !, i) é a tinta que mais lê sobre ele
  (`Tokens.onTone(dark, tone)`): a escura nos tons do escuro e no âmbar do
  claro, o branco nos outros tons do claro. Estilo de corpo translúcido leva
  o tom ao piso contra o pior fundo onde ele é desenhado (no Vidro, o selo
  tingido no papel preto, que só a GPU mostra);
- estilo novo segue o contrato do `CapsuleStyle.qml` (as duas versões,
  contraste ≥ 4,5:1 no texto e ≥ 3:1 nas formas de estado, nos dois fundos) e
  se prova no laboratório e no `tools/capsulas/tst_contraste.qml`.

**Evidência:** `50e07b6` (contrato com `dark` e tokens), `3274d23` (a chave e a
releitura, teste vermelho sem ela), `17e51e0` (a escolha na página), as
versões claras de `23debbc` a `4ef90de`; tabela de contraste no
`docs/design/SISTEMA-VISUAL.md`. As exceções: `798cd5a` (pronto) e `3b68ab3`
(aviso e sinal), com testes vermelhos sem elas.
