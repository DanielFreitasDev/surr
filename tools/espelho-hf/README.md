# Cópias dos modelos no Hugging Face

Os modelos de voz do catálogo (`src/core/catalog/models.json`) vêm de
repositórios de terceiros (`handy-computer` no Hugging Face). Desde a 0.6, o
surr os baixa de cópias na conta do projeto, com os mesmos arquivos e o mesmo
SHA-256. Pedido do Daniel: se a origem sair do ar, quem instala o surr
continua conseguindo baixar os modelos. E cada cópia tem uma página completa,
em português, com faixa, ficha técnica, desempenho medido, licença e citação
([plano](../../docs/plano/0.6-DOWNLOADS.md),
[decisão](../../docs/learning/decision-copias-dos-modelos-no-hugging-face.md)).

O modelo de pós-processamento (`surr-ditado-e2b`) não é cópia: é do próprio
projeto, e a publicação dele está em
[`tools/ajuste-fino/`](../ajuste-fino/README.md#8-publicação-no-hugging-face).

## Como rodar

Precisa do `huggingface_hub` 2.x e de um login com permissão de escrita.
O ambiente do ajuste fino já tem os dois:

```sh
~/.local/share/surr-ajuste-fino/venv/bin/hf auth login     # token do tipo Write, uma vez
P=~/.local/share/surr-ajuste-fino/venv/bin/python
C=$(mktemp -d)                                             # pasta vazia para os downloads
$P -I tools/espelho-hf/espelha.py --conta <conta> --cache "$C" --so-conferir   # sem login: só confere
$P -I tools/espelho-hf/espelha.py --conta <conta> --cache "$C" --gravar
```

Para cada repositório de origem, a ferramenta:

1. usa o arquivo que a cópia já tem, quando o Hub informa o tamanho e o
   SHA-256 do catálogo; senão, a cópia local (a pasta de modelos do surr) ou o
   download da origem, na revisão fixa, conferido;
2. cria `<conta>/<nome da origem>`, público, e envia num commit os arquivos,
   o `SHA256SUMS`, a página da origem sem alteração (`ORIGEM.md`) e a
   `LICENSE` e o `NOTICE` da origem (da revisão mais nova: a fixa ainda não
   os tinha);
3. num segundo commit, a página em português (`paginas/<nome>.md`) e a faixa
   do alto (`assets/faixa.svg`, desenhada de `paginas/faixa.svg` com os dados
   de `paginas/faixas.json`);
4. confere pelo próprio Hugging Face o tamanho e o SHA-256 de cada arquivo;
5. com `--gravar`, troca no catálogo o `repository` e a `revision` pelos da
   cópia conferida e guarda a origem no campo `origin`.

Nada é apagado. Rodar de novo só envia o que mudou: o Hub descarta arquivo
igual e não cria commit vazio. `--so-arquivos` para depois do passo 2.

## As páginas

Cada página em `paginas/` é o texto inteiro, escrito à mão a partir da
página original (a da OpenAI, da NVIDIA, da Moondream ou da Qwen) e das
medições do surr. Os dados que precisam ser exatos entram pelos campos
`{{…}}`, preenchidos pela ferramenta: `{{arquivos}}` (tabela e SHA-256),
`{{aviso_copia}}`, `{{no_surr}}`, `{{baixar}}`, `{{idiomas}}` (da página da
origem), `{{revisao_origem}}`, `{{colecao}}` e outros. Campo sem valor para a
ferramenta.

Antes de publicar, gere e valide no próprio Hub (o validador recusa, por
exemplo, código de idioma que não existe):

```python
from huggingface_hub import ModelCard
ModelCard(texto).validate()
```

O que se aprendeu olhando as páginas publicadas está em
[`docs/learning/gotcha-paginas-do-hugging-face.md`](../../docs/learning/gotcha-paginas-do-hugging-face.md):
selo solto empilha, SHA-256 dentro da tabela estoura a coluna, `no`
(norueguês) vira `false` no YAML, e o `> [!NOTE]` vira um destaque.

A coleção que junta os modelos do surr na conta
([`COLECAO`](espelha.py)) foi criada pela API, com uma nota por modelo.

## Depois de rodar

- `./verificar.sh` (o check `catalogo` confere revisão, soma e origem).
- Baixe um modelo pelo surr, ou pelo `ModelDownloader`, num `XDG_DATA_HOME`
  temporário, para provar o endereço novo.
- Os links de download do README e do `docs/TERCEIROS.md` apontam para
  `<conta>/<nome>`.

## Modelo novo no catálogo

Ponha a entrada com o `repository` e a `revision` da origem, escreva a página
em `paginas/<nome>.md` e a faixa em `paginas/faixas.json`, rode a ferramenta
com `--gravar` e confira o diff: a entrada passa a apontar para a cópia, com a
origem em `origin`. As licenças precisam permitir redistribuir (Apache 2.0,
MIT, CC-BY 4.0 com atribuição): confira na página do **modelo original**, não
só na de quem converteu
([pegadinha](../../docs/learning/gotcha-licenca-se-confere-no-modelo-original.md)).
