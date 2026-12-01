---
name: Daemon, janela e linha de comando montam os serviços pelo mesmo código
description: Services::makeTranscriber e Services::postProcessConfig; a chave é lida do cofre na hora de cada uso.
type: project
category: decision
date: 2026-12-01
---
**Problema/Contexto:** na 0.2, três processos precisam montar um serviço de
transcrição ou de LLM a partir do `surrrc` e do KWallet: o daemon, a janela
(Histórico, Arquivo, Pós-processamento) e `surr --transcribe`.

**Decisão:** um ponto só (`src/platform/Services.*`). A chave do LLM é lida na
hora de cada uso (com `SecretStore::refresh()`), nunca guardada em cópia:
quem salvou a chave na janela não depende de o daemon ter recebido o aviso.
Prompts editados e chaves gravam na hora, fora do rascunho Aplicar/OK, como as
chaves de transcrição já faziam.

**Por que importa:** é o mesmo defeito da 0.1.0 com a chave da Groq
(`bug-chave-nao-chegava-ao-daemon.md`) esperando para voltar em cada cópia.

**Evidência:** `LlmKeysTest`, ciclo com pós-processamento na instância de teste
(F8.6).
