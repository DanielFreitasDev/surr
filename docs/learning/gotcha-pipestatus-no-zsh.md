---
name: PIPESTATUS é do bash; no zsh o veredito do verificar.sh some
description: no zsh o array é pipestatus; canalizar o verificar.sh perde o rc. Redirecione para arquivo e leia o $? da chamada.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — `PIPESTATUS` é do bash; no zsh o veredito do `verificar.sh` some

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** O contrato do `ACEITACAO.md` diz que "pronto" é o
**código de saída** do `verificar.sh`. Numa rodada de verificação, o script foi
executado assim, para ver a saída e guardar o log ao mesmo tempo:

```
$ ./verificar.sh 2>&1 | tee rodada.txt; echo "rc=${PIPESTATUS[0]}"
[...]
PASSOU — 12 de 12 checks
rc=
```

Os 12 checks passaram, mas o `rc` voltou **vazio**. O shell padrão desta máquina
é o zsh, e no zsh o array se chama `pipestatus` (minúsculo); `PIPESTATUS` não
existe e, sem `set -u`, expande para nada. O `$?` puro também não serviria: num
pipe ele é o status do `tee`, que é sempre 0.

**Solução ou insight:** Numa rodada de verificação, **não canalize o
`verificar.sh`**. Redirecione para arquivo e leia o `$?` da própria chamada:

```bash
./verificar.sh > rodada.txt 2>&1
rc=$?
cat rodada.txt
echo "rc=$rc"
```

O script já imprime `PASSOU`/`FALHOU` na última linha, mas o texto é
confirmação — quem decide é o `rc`.

**Por que importa:** É a única forma de a mecânica do contrato falhar em
silêncio. Um `rc` vazio se parece com sucesso: ninguém vê `✘`, a última linha
diz `PASSOU`, e a rodada seria dada por boa sem nunca ter lido o veredito. O
projeto inteiro trocou "opinião" por "código de saída" justamente para não
depender de leitura — perder esse número no pipe desfaz a troca.
