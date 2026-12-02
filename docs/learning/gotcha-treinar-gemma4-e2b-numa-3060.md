---
name: Treinar o Gemma 4 E2B numa RTX 3060 de 12 GB
description: a tabela PLE fica na CPU, várias falas por sequência com o prompt uma vez só e máscara própria (inclusive a janela de 512), K/V compartilhado só nas posições da resposta; o áudio impede o sdpa no carregamento.
type: project
category: gotcha
date: 2026-12-02
---
O LoRA no Gemma 4 E2B (`tools/ajuste-fino/treina.py`) cabe na RTX 3060 com
sequências de 6.144 tokens, pico de 7,9 GiB e ~840 tokens/s. Sem os quatro
cuidados abaixo, ou não cabe, ou o treino ensina outra coisa.

1. **A tabela de embeddings por camada (PLE) fica na CPU.** São 2,35 B
   parâmetros (4,7 GB em bf16), mais que o resto do modelo. Ela só é
   consultada; o `PLENaCPU` faz a consulta na CPU e manda o resultado para a
   placa. As torres de visão e de áudio saem do modelo depois de carregar.
2. **O prompt do "Ditado natural" tem 2.274 tokens** e dominaria o custo de
   cada exemplo. Várias falas vão numa sequência com o prompt uma vez só,
   mas cada fala precisa ver exatamente o que veria num pedido isolado do
   surr: o prompt e ela mesma. As posições de cada fala recomeçam logo
   depois do prompt, e a máscara é um dicionário com as duas atenções do
   Gemma 4, a cheia e a deslizante (janela de 512, medida pela diferença de
   posição, não de índice). O `--conferir` compara a perda de cada exemplo
   empacotado com a do mesmo exemplo sozinho: médias 0,0981/0,0944,
   0,1068/0,1075, 0,0463/0,0422, 0,0814/0,0814, 0,2705/0,2689, diferença do
   tamanho do arredondamento em bf16.
3. **As 20 camadas finais reaproveitam K/V das anteriores.** O transformers
   só fatia a entrada delas por um inteiro; um remendo em
   `_maybe_slice_kv_shared_inputs` aceita o tensor de posições, e só as
   posições que preveem um token da resposta passam por essas camadas.
4. **O `sdpa` falha no carregamento** ("Gemma4AudioModel does not support
   … sdpa"): carregue com a atenção padrão e troque só a do modelo de texto
   (`language_model.config._attn_implementation = "sdpa"`).

Mais dois detalhes: a cabeça de saída tem 262.144 tokens e passa por pedaços
de 512 posições com o softcap de 30 em fp32 (o transformers o aplica em bf16;
a diferença para a cabeça dele é 0,07 no logit); e o formato de chat do
modelo do Hugging Face é idêntico ao do renderizador `gemma4` do Ollama para
os modelos pequenos (sem bloco de raciocínio vazio), então o treino e o
Ollama veem o mesmo texto.

**Como aplicar:** num modelo com prompt longo e fixo, empacote com o prompt
compartilhado e prove a equivalência com um pedido isolado antes de treinar.
Em arquitetura com janela deslizante, a máscara deslizante também precisa
respeitar a fronteira entre exemplos.

**Evidência:** `tools/ajuste-fino/treina.py` (`PLENaCPU`,
`_fatia_kv_compartilhado`, `monta_sequencia`, `conferir`);
`tools/ajuste-fino/PLANO.md`, diário de 2026-12-02 09:35.
