---
name: O servidor Whisper próprio não tem endereço padrão no código
description: o endereço do servidor próprio não pode estar no repositório público; padrão vazio e isConfigured() falso até o usuário digitar.
type: project
category: decision
date: 2026-10-28
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-10-28 — O servidor Whisper próprio não tem endereço padrão no código

**Categoria:** Decisões de arquitetura

**Problema/Contexto:** O repositório ia virar público, e o endereço do servidor
Whisper próprio não podia aparecer nele. Ele estava como padrão em dois lugares
(`CepifyProvider::defaultBaseUrl()` e o `SURR_GET` de `cepifyBaseUrl`), nos
testes, na documentação e em mensagens de commit antigas.

**Solução ou insight:** O padrão passou a ser vazio. Sem base, o endpoint fica
inválido e `isConfigured()` devolve false, então a bandeja mostra
"Configuração pendente" até o usuário digitar o endereço. O
`surr-probe-transcribe` passou a ler o endereço do `surrrc`
(`Settings().cepifyBaseUrl()`), porque dependia do padrão. Nesta máquina o
endereço foi gravado no `surrrc` com `kwriteconfig6`, para o daemon seguir igual.
Os testes usam `whisper.exemplo.com.br`.

A regra do `CLAUDE.md` ("toda chave nova precisa de um padrão utilizável")
continua valendo: o padrão utilizável é o Groq, que é o serviço padrão.

**Por que importa:** Tirar dos arquivos não basta para um repositório público:
o histórico do Git guarda cada versão antiga. Qualquer valor que não pode ficar
público tem de sair também do histórico (e das mensagens de commit), antes de
publicar.
