---
name: Prazo de conexão do LLM para no envio; modelo que pensa precisa de tokens
description: o prazo de 10 s de conexão disparava com o modelo pensando; max_tokens baixo truncava o qwen3 antes da resposta.
type: project
category: gotcha
date: 2026-12-01
---
**Problema/Contexto:** o pós-processamento pelo Ollama (`qwen3:4b`) falhava
sempre: primeiro com `connect_timeout`, depois com `truncated`.

**Causa:** (1) o prazo de "conexão" de 10 s continuava contando depois de a
requisição ir embora, enquanto o modelo pensava; (2) o limite de tokens de saída
era calculado pelo tamanho do texto (1061), e o raciocínio do qwen3 gasta isso
antes de escrever a resposta.

**Solução:** o prazo de conexão para no `requestSent` (daí em diante vale o prazo
total); `maxOutputTokens = qBound(4096, len/2 + 4096, 16000)`.

**Como aplicar:** prazo de conexão mede só conectar e enviar. Modelos com
raciocínio continuam lentos (dezenas de segundos) e às vezes estouram até 4096
— o desenho cola o original nesses casos.

**Evidência:** `LlmClientTest::totalTimeoutAndCancel`; avaliação F8.7 (5 de 26
truncados, todos caindo no original).
