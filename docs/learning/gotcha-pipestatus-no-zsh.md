---
name: PIPESTATUS é do bash; no zsh o veredito do verificar.sh some
description: no zsh o array é pipestatus; canalizar o verificar.sh perde o rc. Redirecione para um arquivo só seu (mktemp) e leia o $? da chamada: o caminho fixo no $XDG_RUNTIME_DIR é dividido com outras sessões.
type: project
category: gotcha
date: 2026-08-31
updated: 2026-12-02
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

### 2026-12-02 — o arquivo de saída fixo é dividido com outras sessões

**Problema/Contexto:** o comando do `AGENTS.md` gravava a saída em
`$XDG_RUNTIME_DIR/verificar.txt`, um caminho igual para todo processo do
usuário. Duas sessões do Claude, em dois checkouts do surr
(`~/desenvolvimento/projetos/cpp/surr` e um temporário), rodaram o juiz ao
mesmo tempo, e as saídas se misturaram: o arquivo terminou com o cabeçalho da
outra sessão (`raiz:` do outro checkout) e a lista de checks dela, com o
começo apagado. O `rc` de cada uma continuou certo, porque é do próprio
processo.

**Como aplicar:** grave a saída num arquivo só seu e confira, no topo dele, a
linha `raiz:`:

```bash
out=$(mktemp "$XDG_RUNTIME_DIR/verificar.XXXXXX"); ./verificar.sh > "$out" 2>&1; rc=$?
```

**Evidência:** rodada de 2026-12-02 por volta das 17:55: a saída lida trazia
`raiz: /home/…/temporarios/surr`, e o `rc=0` era o do processo desta sessão.

