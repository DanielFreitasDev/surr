---
name: Um valor calculado no getter nunca vai para o disco pelo rascunho
description: cloudProvider sai do próprio provider quando não está gravado; a janela lia esse cálculo, não via mudança e não gravava, e quem passava pelo Local voltava na Groq. Achado na revisão da 0.8, antes do release.
type: project
category: bug
date: 2026-12-03
---
Se o getter de uma chave do `surrrc` calcula o padrão a partir de outra chave,
o rascunho da janela de configurações lê o valor calculado como "o gravado",
não vê mudança e nunca escreve. Quando a chave de origem muda, o cálculo muda
junto, e o valor se perde. Quem precisa da memória grava no setter da origem.

**Problema/Contexto:** na 0.8, `Settings::cloudProvider()` devolvia o
`provider()` quando ele não era `local`, para quem vinha da 0.7 sem
`Transcription/cloudProvider` gravado. Na janela, com `provider=cepify`,
clicar em Local e aplicar gravava `provider=local` e nada mais: o
`cloudProvider` do rascunho (lido do disco: "cepify") era igual ao "gravado".
Depois, sem a chave e com `provider=local`, o getter caía no padrão `groq`, e
voltar para a Nuvem levava o ditado para a Groq, não para o servidor próprio.

**Por que importa:** o defeito só aparece na sequência Nuvem → Local → aplicar
→ reabrir → Nuvem, e o teste que chamava `setCloudProvider` antes de conferir
não o via. Sai como "o surr trocou meu provedor sozinho".

**Como aplicar:** valor que precisa sobreviver à troca da chave de origem é
gravado no setter dela (`setProvider("local")` guarda o provedor anterior em
`cloudProvider`). O teste parte do `surrrc` como a versão anterior o deixava,
escrito à mão, e relê do disco com outro `Settings`.

**Evidência:** revisão de contexto limpo da 0.8 (2026-12-03);
`CloudSetupTest::localKeepsTheCloudProviderOnDisk` (vermelho sem a correção);
`Settings::setProvider` em `src/platform/Settings.cpp`.
