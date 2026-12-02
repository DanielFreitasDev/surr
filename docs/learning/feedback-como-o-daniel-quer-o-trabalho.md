---
name: Como o Daniel quer que se trabalhe no surr
description: regras permanentes ditadas pelo Daniel no pedido da 0.2 — acrescentar sem remover, dizer o óbvio, só parar com tudo entregue.
type: feedback
category: decision
date: 2026-11-30
updated: 2026-12-02
---
O surr é ferramenta de uso diário do Daniel e funciona bem: toda evolução
**acrescenta**, nunca remove, e só termina quando está testada, em commit,
enviada e publicada.

**Problema/Contexto:** em 30/11/2026 o Daniel pediu a versão 0.2 em três
mensagens ditadas por voz (registradas em `docs/plano/PEDIDO.md`) e deixou,
junto do pedido do produto, regras sobre o jeito de trabalhar. Elas valem para
qualquer sessão futura neste repositório, não só para o plano 0.2.

**As regras, nas palavras dele:**

1. **Acrescentar, nunca remover.** "Não quero que remova nada dele. Ele já é
   muito bom. Eu quero apenas que acrescente coisas."
2. **O óbvio precisa ser dito; nada de adivinhar.** "Eu não quero o modelo
   tentando adivinhar as coisas. Eu quero tudo alinhado." O que não estiver
   escrito se verifica no código ou na máquina.
3. **Só parar com tudo entregue.** "Só pare mesmo quando tudo estiver entregue,
   comitado, testado, feito o push… gerado uma nova release, se possível."
4. **Fazer melhor que a referência.** Onde o Handy (ou outra referência) faz algo
   frágil, o surr faz melhor: "a ideia dele é fazer o melhor aplicativo possível,
   estado da arte."
5. **Anotar tudo.** "Tudo anotado, tipo como learning ou então como anotação, pra
   não se perder."
6. **Só marcar feito depois de provar.** "Ele só pode marcar que foi feito quando
   ele testar, validar e garantir."

**Por que importa:** são preferências estáveis de quem usa e mantém o projeto.
Uma sessão nova não as deduz lendo o código, e esquecer qualquer uma delas
produz exatamente o retrabalho que ele quis evitar (uma opção removida "por
limpeza", um item dado por pronto sem prova, uma entrega parada sem release).

**Como aplicar:** valem em toda tarefa no surr. Não revogam a regra de
congelamento (`decision-projeto-congelado.md`): definem como trabalhar quando
há pedido explícito dele.

**Evidência:** `docs/plano/PEDIDO.md` (R1, R11, R14, R19, R20, R21), escrito a
partir das mensagens ditadas em 30/11/2026.

*Confirmação (2026-12-01):* depois da janela nova ("gostei muito do visual"),
ele achou um defeito de poucos pixels: o brilho dos cartões cortado num
quadrado (`bug-brilho-cortado-em-quadrado.md`). O nível de exigência visual é
alto. Efeito novo se confere ampliando os pixels da borda, nos dois fundos e
por software, antes de dar por pronto. No mesmo pedido, sobre a cápsula: "Pode
abstrair, pode aloprar… Estado da arte", com estilos, cor e tamanho à escolha
e a padrão mantida.

*Confirmação (2026-12-02):* medição fica no projeto. Depois da campanha dos
LLMs, cujos dados tinham ficado numa pasta fora do repositório, ele pediu:
"toda informação de medição dos modelos e tudo deveria estar no projeto
documentado, pois é útil; pode dizer a stack da minha máquina usada". Medição
nova entra com os scripts e os dados brutos em `tools/` (sem segredo nem
caminho pessoal; ver `tools/bancada-llm/`), a conclusão na ACHADOS e no
tópico de desempenho, e a máquina e as versões na ACHADOS §20.
