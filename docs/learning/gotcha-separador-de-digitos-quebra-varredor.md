---
name: O separador de dígitos do C++ quebra varredores de código
description: 90'000 abre um falso literal de caractere num varredor ingênuo, que fica verde sem ler nada; teste o check nos dois sentidos.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — O separador de dígitos do C++ quebra varredores de código

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** Ao escrever o check `log-limpo` do `verificar.sh` — um
varredor que remove strings e comentários antes de procurar segredos nos
`qCDebug` — ele voltou verde num arquivo onde o vazamento tinha sido plantado
de propósito. O varredor não estava achando **nenhuma** das três chamadas de
log do `OpenAiCompatibleProvider.cpp`.

A causa não era a regex: era `constexpr int kDefaultTimeoutMs = 90'000;` na
linha 20. O varredor tratava `'` como início de literal de caractere e engolia
tudo até a próxima aspa simples — no caso, a da linha 128 (`, 'f', 1`). Cento e
oito linhas do arquivo, incluindo os logs, sumiam antes da análise.

**Solução ou insight:** `'` só abre literal de caractere quando o caractere
anterior **não** é alfanumérico nem `_`. Com essa guarda, `90'000` é separador
de dígito e `'f'` continua sendo literal:

```python
elif c == "'" and not (i and (txt[i - 1].isalnum() or txt[i - 1] == "_")):
```

A falha foi detectada porque o check foi testado nos **dois** sentidos: verde no
código real e vermelho numa cópia com o defeito plantado. Só o segundo teste a
revelou — o primeiro passava por motivo errado.

**Por que importa:** Vale para qualquer ferramenta que varra este código
(linter caseiro, contador, extrator de strings): o projeto usa separador de
dígitos, e um varredor ingênuo falha **em silêncio**, dando verde por não ter
lido nada. E é o argumento geral: um check que nunca foi visto ficar vermelho
não é um check, é decoração.
