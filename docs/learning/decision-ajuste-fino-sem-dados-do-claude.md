---
name: O ajuste fino do LLM do pós-processamento não usa nenhum texto do Claude
description: a Política de Uso da Anthropic proíbe treinar modelo com saída do Claude; os dados vêm do gemma4:12b (Apache 2.0) e de um programa que transforma o texto limpo na fala, e o Claude só escreve código e mede.
type: project
category: decision
date: 2026-12-02
---
O treino do modelo pequeno do pós-processamento (`tools/ajuste-fino/`) não
tem nenhum texto escrito pelo Claude, nem do Haiku pela API nem do Claude
Code que conduz o trabalho. Os textos limpos vêm do `gemma4:12b-it-qat` no
Ollama (Apache 2.0, permite treinar outro modelo) e a fala crua sai deles por
regras escritas em código (`fala.py`). A chave da Anthropic que o Daniel deu
serviu só para medir o Haiku 5.5 como referência nos conjuntos de avaliação.

**Por quê:** a Política de Uso da Anthropic, conferida na página em
2026-12-02, proíbe "use outputs to train an AI model (e.g. model
distillation) without prior authorization". Destilar o Haiku seria o
caminho mais curto para "tão bom quanto o Haiku", e é justamente o vedado.
A mesma regra vale para o texto que o Claude Code escreve na conversa: ele
pode escrever o gerador, nunca os exemplos.

**Como funciona sem destilar:** o rótulo é exato por construção. O
gemma4:12b escreve o texto já no formato de saída do "Ditado natural"
(números em algarismos, listas, pontuação), e o `fala.py` desfaz isso:
números por extenso, pontuação falada ou perdida, hesitações, gagueira,
autocorreção inserida ("às nove, quer dizer, às dez"), homófonos e termos do
Vocabulário escritos errado. Só os outros prompts de fábrica (clean, formal,
bullets, short, english) dependem do rótulo do gemma4:12b, com filtro
automático (`rotula_b.py`).

**Como aplicar:** dado de treino novo só sai de modelo com licença que
permita treinar e de transformação por programa. Exemplo escrito à mão pelo
Claude, mesmo "só para completar uma categoria", não entra. Os quatro
conjuntos de avaliação também nunca entram (o `monta.py` recusa o que se
parece com qualquer caso, por n-gramas de caracteres).

**Evidência:** `tools/ajuste-fino/PLANO.md` (restrições e diário);
`tools/ajuste-fino/README.md`.
