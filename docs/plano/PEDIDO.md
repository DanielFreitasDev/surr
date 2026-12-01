# O pedido do Daniel — plano 0.2 do surr

Registro do que o Daniel pediu, em 30/11/2026, em três mensagens ditadas por voz.
Existe para o pedido não se perder entre sessões e para ninguém ter de adivinhar a
intenção. É a fonte do `docs/plano/PLANO.md`: se o plano e este arquivo
divergirem, vale este arquivo, e a divergência deve ser registrada.

**Não reescreva este arquivo.** O executor só preenche a coluna "Situação" da
tabela do fim, no fechamento.

---

## 1. O que foi pedido

### Sobre o produto

| # | Pedido | Nas palavras dele (ditado, com os nomes corrigidos) |
|---|---|---|
| R1 | **Acrescentar, nunca remover.** O surr já é usado e funciona muito bem | "Não quero que remova nada dele. Ele já é muito bom. Eu quero apenas que acrescente coisas." |
| R2 | Modelo local como opção, mantendo o uso por chave de API | "O surr pode continuar usando chave de API, porém eu quero que tenha a opção de usar modelo local, igual como o Handy faz." |
| R3 | O mesmo modelo do Handy: Whisper Large v3 Turbo, na versão quantizada, de origem oficial ou a mesma que o Handy usa | "O Whisper é o Large 3 Turbo… obviamente, a versão quantizada… a maneira oficial, ou então a maneira quantizada que seja correta, a mesma que o Handy usa." |
| R4 | Avaliar se existe outro modelo que rode em CPU tão bom quanto o Whisper ou melhor, e oferecê-lo como segunda opção. O Parakeet foi citado: incluir se for bom | "Queria que você analisasse se outro modelo que rodasse em CPU fosse bom, tão bom quanto o Whisper ou até melhor… Se você julgar que é bom, ponha também para ser baixado." |
| R5 | Histórico de transcrições com as gravações, podendo ouvi-las | "Eu vou ter o histórico das gravações, inclusive poder ouvir as gravações." |
| R6 | Filtro de silêncio (VAD) | "Eu quero o filtro de silêncio, o VAD." |
| R7 | Transcrição de arquivo | "Transcrição de arquivo também eu queria que tivesse essa opção." |
| R8 | Palavras personalizadas, atendendo tão bem quanto o Handy | "Você consegue colocar palavras personalizadas e o Handy atende muito bem. Então eu quero que tenha isso." |
| R9 | Pós-processamento, podendo escolher modelo e chave, com **qualquer** provedor pago (OpenAI, Anthropic, Moonshot AI, GLM, OpenRouter e outros) e com os locais (Ollama, LM Studio, llama.cpp e outros) | "Qualquer modelo que eu quiser de chave de API pago hoje que existe atualmente, inclusive também o OpenRouter… inclusive os locais, como o Ollama, como LM Studio, como llama.cpp, entre outros." |
| R10 | Analisar o que mais o Handy tem de muito bom e o surr não tem, e acrescentar | "Você pode ver alguma coisa que eu não citei de recurso que o Handy tem e o surr não tem, que seja uma coisa muito boa." |
| R11 | Onde o Handy poderia ter sido feito melhor, fazer melhor no surr | "Você pode fazer sempre o melhor no surr… a ideia dele é fazer o melhor aplicativo possível, estado da arte." |
| R12 | Moderno, bonito, bem feito | "Eu quero algo moderno, bonito, algo perfeito, estado da arte, muito bem feito." |
| R13 | Aplicar todos os guias e políticas na versão atual (engenharia, *learning*, `AGENTS.md`, `CLAUDE.md`), mesmo o que já tinha sido aplicado | "Leia todos os guias, aplique os guias no surr… Mesmo que já tenha sido aplicado, aplique o mais atual, corrija." |

### Sobre o jeito de trabalhar

| # | Pedido | Nas palavras dele |
|---|---|---|
| R14 | Um plano com visão geral, detalhado, com checklist. Um item só é marcado depois de testado, validado e garantido | "Ele só pode marcar que foi feito quando ele testar, validar e garantir que o que tem no plano foi feito." |
| R15 | Uma auditoria que outro modelo, em outra sessão, possa fazer para validar o que foi feito | "Eu possa, em uma outra sessão, pedir para outro modelo fazer a auditoria do que foi feito." |
| R16 | Execução por outra sessão, com Opus 5.5 em effort alto, **sem ele**, tomando as decisões que ele tomaria | "A ideia é ele executar sem mim… Precisa tomar decisões por mim, as melhores decisões com o que eu faria. Eu sou uma pessoa que gosta de desbravar." |
| R17 | A máquina inteira à disposição: GPU, `sudo`, até sete subagentes, skills e MCPs à vontade | "A minha máquina vai estar à disposição dele completa… Você pode usar até sete subagentes." |
| R18 | Não ficar travado: sempre com prazo, conferindo a cada dez minutos | "Cuidado para você não ficar travado no meio da noite esperando uma resposta… Use sempre o timeout… ficar acordando você a cada dez minutos." |
| R19 | **O óbvio precisa ser dito.** Nada de o modelo adivinhar; tudo alinhado | "O óbvio precisa ser dito… porque eu não quero o modelo tentando adivinhar as coisas. Eu quero tudo alinhado." |
| R20 | **Só parar quando tudo estiver entregue:** testado, validado, em commit, com push e, se possível, com uma release nova | "Eu quero que ele só pare mesmo quando tudo estiver entregue, comitado, testado, feito o push… Gerado uma nova release, se possível… Entregou, validou, pronto. Pode parar." |
| R21 | Tudo anotado, como aprendizado ou anotação, para criar a memória do que foi pedido | "Tudo anotado, tipo como learning ou então como anotação pra não se perder, pra criar a memória do que foi pedido." |
| R22 | A autorização dele vale acima das regras e políticas lidas, para fazer da melhor forma possível | "Qualquer regra, política que você leu, o que eu estou falando agora está acima. Eu autorizo você a ter tudo disponível." |

---

## 2. Como o ditado foi interpretado

O pedido veio por voz e a transcrição trocou alguns nomes. Leituras adotadas:

| No ditado | Entendido como |
|---|---|
| "Randy", "Rende" | o aplicativo **Handy** |
| "Sur" | o **surr** |
| "Paracatch" | o modelo **Parakeet**, da NVIDIA |
| "Ollama CPP" | **llama.cpp** |
| "outro da Range quantizado" | outro modelo quantizado do catálogo do Handy |
| "Opus 5.5 no Hi" | Claude Opus 5.5 com effort `high` |
| "crie o plano no ponto" | o plano num arquivo `.md` |
| "cloud.md" | `CLAUDE.md` |

---

## 3. Decisões tomadas em nome dele

Tomadas no planejamento, com o motivo no `PLANO.md` §5. Qualquer uma pode ser
revertida por ele.

1. **Quantização Q8_0 para o Whisper Turbo.** É a que o Handy usa por padrão e,
   medida nesta máquina em português, perde 0,05 ponto de erro em relação ao
   modelo sem quantizar.
2. **Parakeet Ultra como a segunda opção (R4).** Na bancada local, em português
   do Brasil, ele empatou ou superou o Whisper, e é muito mais rápido em CPU. O
   Parakeet v3 original e o Qwen3-ASR também entram no catálogo.
3. **O mesmo motor do Handy**, a `transcribe.cpp`, com a `whisper.cpp` de reserva.
4. **Padrões que não mudam o que já funciona:** o serviço Local nasce desligado; o
   pós-processamento nasce desligado; os atalhos novos nascem desligados.
5. **Dois padrões que mudam o comportamento, porque foram pedidos:** o VAD nasce
   ligado, e o histórico nasce ligado **guardando o áudio**. Até a 0.1.0 o áudio
   era apagado logo após o envio.
6. **Janela nova no visual do Plasma** (Kirigami), com navegação lateral.
7. **Versão 0.2.0**, com release no GitHub.
8. **Extras escolhidos (R10):** controle por linha de comando, modo alternar,
   cancelar, pré-carga e descarregamento do modelo, sons opcionais, bandeja mais
   rica, gancho de script, remoção de hesitações.
9. **Ficou de fora, registrado como ideia:** restaurar a área de transferência
   depois de colar e Enter após colar. Mexem na cadeia de colagem, que não pode
   ser testada sem uma pessoa presente.

## 4. Limites mantidos, mesmo com a autorização ampla (R22)

A autorização foi usada para descongelar o projeto, instalar o que for preciso,
fazer commit, push e release. Estes limites foram mantidos, porque protegem o uso
diário dele e não atrapalham o resultado:

1. **Nenhum subagente no modelo Fable.** A regra dele diz "nem com confirmação", e
   o pedido não a revogou de forma específica.
2. **Nenhuma tecla injetada sem ele presente.** A colagem iria para a janela que
   estivesse em foco na máquina dele.
3. **Nenhum serviço dele é parado**, e nenhuma chave de outro projeto é lida.
4. **Nada de reescrever histórico publicado** nem de afrouxar teste para passar.
5. **Sem rodapé de atribuição a IA nos commits**, como manda o guia de commits
   dele.

---

## 5. Rastreio: cada pedido, onde é atendido, e como ficou

O executor preenche a última coluna no fechamento (`PLANO.md`, F12.6): atendido,
atendido em parte (com o que falta) ou não atendido (com o motivo).

| # | Onde no plano | Situação |
|---|---|---|
| R1 | §1 "O que não muda"; F0.7; check `contrato-preservado`; F11.6 | **Atendido.** Nada removido: `contrato-preservado` verde (15 chaves, 4 opções, 4 métodos D-Bus, 56 casos); cadeia de entrega sem nenhuma linha alterada; Groq e servidor próprio iguais (F12.4 iii). |
| R2 | F3, F4 | **Atendido.** Serviço Local ao lado da Groq e do servidor próprio; provado no daemon instalado na GPU e na CPU (F12.4 i e ii). |
| R3 | F4.1, F4.4; Apêndice A | **Atendido.** Whisper Large v3 Turbo Q8_0, o mesmo GGUF do Handy (`handy-computer`), revisão fixa e SHA conferido; download real interrompido e retomado (F4.4). |
| R4 | §4 (medição); F3.6; F4.1; Apêndice A | **Atendido.** Parakeet Ultra medido: melhor média de erro em pt-BR (12,95%) e 15× mais rápido que o Turbo na CPU; está no catálogo como recomendado para CPU, ao lado do Parakeet TDT v3, Qwen3-ASR e Whisper Large v3. |
| R5 | F6 | **Atendido.** Histórico com a gravação: ouvir, buscar, favoritar, copiar, comparar, retranscrever, refinar, exportar, apagar. |
| R6 | F3.3, F5.2 | **Atendido.** Silero VAD v6.2 embutido, ligado por padrão, com falha aberta. |
| R7 | F9 | **Atendido.** Pela janela e por `surr --transcribe` (txt, md, srt, vtt); 5 min em 6,9 s na GPU. |
| R8 | F7.2; Apêndice F.9 | **Atendido.** Palavras personalizadas por som (95% de acerto, 0 falso positivo no conjunto fixo). Limite: palavra comum curta cadastrada como sigla ("IA") troca só a caixa — use a Substituição exata (DIARIO). |
| R9 | F8; Apêndice B | **Atendido em parte.** Todos os provedores pedidos e os locais estão prontos; o Ollama foi provado de verdade (avaliação e ponta a ponta). Os que exigem chave foram provados só contra servidor simulado, porque não há chave deles nesta máquina — caixinha em "Só eu julgo". |
| R10 | F5.3, F5.1, F4.5, F4.6, F7.3, F7.5, F10 | **Atendido.** Controle por linha de comando, modos alternar e híbrido, cancelar, pré-carga, descarregamento ocioso, sons, hesitações, gancho, espaço final, bandeja mais rica. |
| R11 | §5 (cada decisão diz onde o surr faz melhor) | **Atendido.** Motor em processo separado (crash do driver não derruba o app), recuo para a CPU por ditado, loopback sem proxy, nenhuma falha colada, download retomável e conferido; detalhes em `docs/TERCEIROS.md` e `docs/learning/`. |
| R12 | F2, e as páginas de F4 a F9 | **Atendido** (o "bonito" é dele: caixinha em "Só eu julgo"). Janela nova em Kirigami, temas claro e escuro, 10 páginas, instantâneos sem aviso. |
| R13 | F1; §3.8 | **Atendido.** `AGENTS.md`, `CLAUDE.md` ponte, `LEARNING.md` índice com 35 tópicos, commits no padrão do guia. |
| R14 | §6.0 e as fases | **Atendido.** Plano com caixinhas; cada uma marcada só depois da prova, registrada em `EVIDENCIAS.md`. |
| R15 | `docs/plano/AUDITORIA.md` | **Atendido.** `docs/plano/AUDITORIA.md`. |
| R16 | §2, §3 | **Atendido.** Executado sem ele, com as decisões registradas no `DIARIO.md`. |
| R17 | §2, §3.5 | **Atendido.** GPU, `sudo -n` para dependências e 4 subagentes (nenhum em Fable). |
| R18 | §3.1 | **Atendido.** Prazo em todo comando; o longo em segundo plano com log; nada travou. |
| R19 | §0 item 6; §4; Apêndice F | **Atendido.** Suposições e limites escritos no `DIARIO.md`, nas evidências e no relatório. |
| R20 | §9; F12.6 a F12.9 | **Atendido.** Testado, em commit, enviado, release v0.2.0 publicada e 0.2.0 instalada e funcionando (ver `RELATORIO.md`). |
| R21 | este arquivo; F1.7; F11.5 | **Atendido.** Pedido, plano, diário, evidências, relatório e aprendizados em `docs/`. |
| R22 | §2; a seção 4 deste arquivo | **Atendido.** A autorização foi usada dentro dos limites que ele mesmo escreveu (§2 e §3 do plano). |
