"""Cópias dos modelos de voz do catálogo na conta do projeto no Hugging Face.

    P=~/.local/share/surr-ajuste-fino/venv/bin/python
    $P -I tools/espelho-hf/espelha.py --conta <conta> --cache <pasta vazia>
        [--so-conferir | --so-arquivos] [--gravar]

Roda com o huggingface_hub (2.x) e um login com permissão de escrita
(`hf auth login`). Pedido do Daniel na 0.6 (docs/plano/0.6-DOWNLOADS.md): os
modelos que o surr baixa precisam continuar baixáveis se a origem sair do ar,
e cada cópia tem a página completa, em português.

Para cada repositório de origem do catálogo (o campo `origin` de cada modelo,
ou `repository` e `revision` enquanto o catálogo ainda aponta para a origem):

1. acha cada arquivo numa cópia local (`--locais`, padrão a pasta de modelos
   do surr) com o tamanho e o SHA-256 do catálogo; sem ela, baixa da origem,
   na revisão fixa, para `--cache`, e confere;
2. cria `<conta>/<nome da origem>`, público, e envia num commit os arquivos,
   o SHA256SUMS, a página da origem sem alteração (`ORIGEM.md`, na revisão
   fixa) e a LICENSE e o NOTICE da origem (da revisão mais nova: a fixa ainda
   não os tinha);
3. num segundo commit, a página em português (`paginas/<nome>.md`, com os
   campos `{{…}}` preenchidos) e a faixa do alto (`paginas/faixa.svg`, com
   os dados de `paginas/faixas.json`);
4. confere pelo Hugging Face o tamanho e o SHA-256 de cada arquivo;
5. com `--gravar`, aponta o catálogo para a cópia (`repository` e `revision`,
   a revisão conferida) e guarda a origem em `origin`.

Nada é apagado. Rodar de novo só envia o que mudou: o Hub descarta arquivo
igual e não cria commit vazio. `--so-conferir` faz só o passo 1, sem login;
`--so-arquivos`, os passos 1, 2 e 4.
"""
import argparse
import hashlib
import json
import pathlib
import sys
from xml.sax.saxutils import escape

import yaml
from huggingface_hub import CommitOperationAdd, HfApi, hf_hub_download
from huggingface_hub.errors import RepositoryNotFoundError

RAIZ = pathlib.Path(__file__).resolve().parents[2]
CATALOGO = RAIZ / "src/core/catalog/models.json"
PAGINAS = pathlib.Path(__file__).resolve().parent / "paginas"
PROJETO = "https://github.com/DanielFreitasDev/surr"
# A coleção que junta os modelos do surr na conta do projeto (criada em
# 2026-12-02 pela API; o endereço tem um sufixo que o Hugging Face sorteia).
COLECAO = "https://huggingface.co/collections/Daniel178452/surr-ditado-por-voz-6b107df04369ea85b286266e"


def sha256(caminho):
    h = hashlib.sha256()
    with open(caminho, "rb") as f:
        while bloco := f.read(8 << 20):
            h.update(bloco)
    return h.hexdigest()


def origem(m):
    o = m.get("origin")
    if o:
        return o["repository"], o["revision"]
    return m["repository"], m["revision"]


def grupos(catalogo):
    """{(repositório de origem, revisão): [modelos]}, na ordem do catálogo."""
    saida = {}
    for m in catalogo["models"]:
        saida.setdefault(origem(m), []).append(m)
    return saida


def arquivo_local(m, locais, cache, repo, rev):
    """Um arquivo com o tamanho e a soma do catálogo: o local ou o baixado."""
    candidato = locais / m["file"]
    if candidato.is_file() and candidato.stat().st_size == m["bytes"]:
        if sha256(candidato) == m["sha256"]:
            return candidato, "cópia local"
        print("   %s: a cópia local tem outra soma; baixo da origem" % m["file"])
    destino = cache / repo.replace("/", "__")
    destino.mkdir(parents=True, exist_ok=True)
    baixado = pathlib.Path(hf_hub_download(repo_id=repo, filename=m["file"], revision=rev, local_dir=destino))
    if baixado.stat().st_size != m["bytes"] or sha256(baixado) != m["sha256"]:
        sys.exit("%s: o arquivo baixado da origem não bate com o catálogo" % m["file"])
    return baixado, "baixado da origem"


def texto_da_origem(repo, nome, rev, cache):
    """Um arquivo de texto da origem, numa revisão, pela pasta de cache."""
    destino = cache / ("%s@%s" % (repo.replace("/", "__"), rev[:12]))
    destino.mkdir(parents=True, exist_ok=True)
    caminho = hf_hub_download(repo_id=repo, filename=nome, revision=rev, local_dir=destino)
    return pathlib.Path(caminho).read_text(encoding="utf-8")


def metadados(texto):
    """O YAML do alto de uma página do Hugging Face, como dicionário de textos.

    Com o BaseLoader, todo valor fica texto: no YAML 1.1 do PyYAML, o código do
    norueguês (`no`) viraria `false`, e o Hub recusa a página (visto em
    2026-12-02 no validador, com as listas de idiomas do Whisper).
    """
    if not texto.startswith("---\n"):
        return {}
    return yaml.load(texto[4:texto.index("\n---\n", 4)], Loader=yaml.BaseLoader) or {}


def tamanho(n):
    """Como a lateral do Hub mostra (base 1000), com a base 1024 do surr entre
    parênteses: "886 MB (845 MiB)". Só uma das duas confundia quem compara."""
    if n >= 10 ** 9:
        return ("%.2f GB (%.2f GiB)" % (n / 1e9, n / (1 << 30))).replace(".", ",")
    return "%d MB (%d MiB)" % (round(n / 1e6), round(n / (1 << 20)))


def quantizacao(arquivo):
    return arquivo.rsplit("-", 1)[1].removesuffix(".gguf")


def campos_da_pagina(conta, repo_id, repo, rev, modelos, meta_origem, colecao):
    # O SHA-256 fica fora da tabela: com 64 caracteres, ele estoura a coluna
    # estreita da página do Hub (visto na captura de 2026-12-02).
    linhas = ["| Arquivo | Quantização | Tamanho |", "|---|---|---|"]
    for m in modelos:
        url = "https://huggingface.co/%s/resolve/main/%s?download=true" % (repo_id, m["file"])
        linhas.append("| [`%s`](%s) | %s | %s |" % (m["file"], url, quantizacao(m["file"]), tamanho(m["bytes"])))
    linhas += ["", "SHA-256 (o mesmo do `SHA256SUMS`):", "", "```text"]
    linhas += ["%s  %s" % (m["sha256"], m["file"]) for m in modelos]
    linhas += ["```"]
    idiomas = meta_origem.get("language") or []
    aviso = ("> [!NOTE]\n"
             "> **Cópia fiel, sem nenhuma alteração.** Os arquivos são os de "
             "[`%s`](https://huggingface.co/%s/tree/%s), na revisão `%s`, com o mesmo SHA-256. A cópia existe "
             "para o [surr](%s) continuar baixando o modelo se a origem mudar ou sair do ar. O mérito é de quem "
             "treinou e de quem converteu o modelo: veja **Origem e licença**, no fim da página."
             % (repo, repo, rev, rev[:7], PROJETO))
    nomes = " ou no ".join("**%s**" % m["name"] for m in modelos)
    no_surr = (
        "1. Instale o surr: [instruções no GitHub](%s#-instalação) (pacote `.deb` para o Kubuntu).\n"
        "2. Em **Configurações → Modelos locais**, no **Catálogo**, clique em **Baixar** no %s. O surr 0.6 ou mais "
        "novo baixa deste repositório, confere o SHA-256 e guarda o arquivo em `~/.local/share/surr/models/`. O "
        "download continua com a janela fechada e retoma de onde parou.\n"
        "3. Em **Configurações → Transcrição**, escolha **Local**. Em **Modelos locais → Modelo em uso**, escolha o "
        "mesmo modelo e clique em **Aplicar**.\n"
        "4. Segure **Pause**, fale e solte: o texto é colado onde estava o cursor, e o áudio não sai do computador.\n\n"
        "Para um arquivo de áudio ou vídeo, pelo terminal:\n\n"
        "```bash\nsurr --transcribe reuniao.mp3 --provider local --model %s \\\n     --language pt --output reuniao.srt\n```"
        % (PROJETO, nomes, modelos[0]["id"]))
    arquivos = "".join("  %s \\\n" % m["file"] for m in modelos)
    baixar = (
        "Pela CLI do Hugging Face (`pip install -U huggingface_hub`):\n\n"
        "```bash\nhf download %s \\\n%s  SHA256SUMS --local-dir .\nsha256sum -c SHA256SUMS\n```\n\n"
        "Ou só com o `curl`:\n\n```bash\nR=https://huggingface.co/%s/resolve/main\n%s\ncurl -L -O $R/SHA256SUMS\n"
        "sha256sum -c SHA256SUMS --ignore-missing\n```"
        % (repo_id, arquivos, repo_id, "\n".join("curl -L -O $R/%s" % m["file"] for m in modelos)))
    return {
        "conta": conta,
        "repo": repo_id,
        "origem": repo,
        "revisao_origem": rev,
        "revisao_origem_curta": rev[:7],
        "idiomas": "\n".join('  - "%s"' % i for i in idiomas),
        "n_idiomas": str(len(idiomas)),
        "arquivos": "\n".join(linhas),
        "aviso_copia": aviso,
        "no_surr": no_surr,
        "baixar": baixar,
        "faixa": "https://huggingface.co/%s/resolve/main/assets/faixa.svg" % repo_id,
        "colecao": colecao,
    }


def preenche(texto, campos, onde):
    for k, v in campos.items():
        texto = texto.replace("{{%s}}" % k, v)
    if "{{" in texto:
        resto = texto[texto.index("{{"):][:40]
        sys.exit("%s: campo sem valor: %s" % (onde, resto))
    return texto


# A cápsula do surr gravando, como no docs/assets/banner.svg: (x, y, altura)
# de cada barra e o atraso da animação.
BARRAS = [(56, 18, 24, -0.10), (66, 14, 32, -0.30), (76, 10, 40, -0.55), (86, 16, 28, -0.20), (96, 8, 44, -0.70),
          (106, 12, 36, -0.40), (116, 6, 48, -0.95), (126, 12, 36, -0.15), (136, 8, 44, -0.60), (146, 16, 28, -0.35),
          (156, 10, 40, -0.85), (166, 14, 32, -0.25), (176, 18, 24, -0.50), (186, 20, 20, -0.05)]


def lado_direito(dados):
    """A cápsula gravando ou, com "antes" e "depois", a transcrição e o texto pronto."""
    if "antes" not in dados:
        barras = "".join('<rect class="bar" x="%d" y="%d" width="5" height="%d" rx="2.5" style="animation-delay:%.2fs"/>'
                         % b for b in BARRAS)
        return ('<g transform="translate(948 100)">'
                '<rect width="260" height="60" rx="30" fill="#212126" fill-opacity="0.95" stroke="#ffffff" stroke-opacity="0.12"/>'
                '<circle class="dot" cx="34" cy="30" r="6" fill="#e05252"/>'
                '<g fill="url(#bars)">%s</g>'
                '<text x="224" y="36" class="t" font-size="16" text-anchor="middle" fill="#f2f2f4">3,3 s</text></g>\n'
                '  <text x="1078" y="196" class="t" font-size="15" text-anchor="middle" fill="#a9a6c9">'
                'Segure Pause, fale, solte.</text>' % barras)
    linhas = []
    for i, texto in enumerate(dados["antes"]):
        linhas.append('<text x="18" y="%d" font-size="15" fill="#c9c6e3">%s</text>' % (52 + 22 * i, escape(texto)))
    for i, texto in enumerate(dados["depois"]):
        linhas.append('<text x="18" y="%d" font-size="15" fill="#f2f2f4">%s</text>' % (184 + 22 * i, escape(texto)))
    return ('<g transform="translate(900 66)" class="t">'
            '<rect width="320" height="96" rx="16" fill="#ffffff" fill-opacity="0.05" stroke="#ffffff" stroke-opacity="0.12"/>'
            '<text x="18" y="27" font-size="12" font-weight="700" letter-spacing="2" fill="#ff8f9b">TRANSCRIÇÃO CRUA</text>'
            '<path d="M160 104v18m-7-7 7 7 7-7" fill="none" stroke="#b9b2ff" stroke-width="2.5" stroke-linecap="round" '
            'stroke-linejoin="round"/>'
            '<rect y="130" width="320" height="96" rx="16" fill="#1fd1c1" fill-opacity="0.08" stroke="#3fd8c8" '
            'stroke-opacity="0.35"/>'
            '<text x="18" y="159" font-size="12" font-weight="700" letter-spacing="2" fill="#5ce0d2">TEXTO PRONTO</text>'
            '%s</g>' % "".join(linhas))


def faixa(nome):
    """A faixa do alto da página: o modelo `faixa.svg` com os dados do modelo."""
    dados = json.loads((PAGINAS / "faixas.json").read_text(encoding="utf-8"))[nome]
    svg = (PAGINAS / "faixa.svg").read_text(encoding="utf-8")
    # Etiquetas com largura estimada: ~8,6 px por caractere no corpo 15,
    # seminegrito (conferido no Chromium, que é o que desenha a página).
    x, grupos_svg = 0, []
    for etiqueta in dados["etiquetas"]:
        largura = round(30 + 8.6 * len(etiqueta))
        grupos_svg.append(
            '<g transform="translate(%d 0)"><rect width="%d" height="32" rx="16" fill="#ffffff" fill-opacity="0.08" '
            'stroke="#ffffff" stroke-opacity="0.14"/><text x="%d" y="21" text-anchor="middle" fill="#d9d5ff">%s</text></g>'
            % (x, largura, largura // 2, escape(etiqueta)))
        x += largura + 10
    campos = {k: escape(v) for k, v in dados.items() if isinstance(v, str)}
    campos["etiquetas"] = "\n      ".join(grupos_svg)
    # O título ocupa até ~640 px, para não encostar no desenho da direita.
    campos["tamanho_titulo"] = str(min(64, int(640 / (0.58 * len(dados["titulo"])))))
    campos["direita"] = lado_direito(dados)
    return preenche(svg, campos, "faixa.svg (%s)" % nome)


def no_hub(api, repo_id):
    """{arquivo: (tamanho, sha256)} do que já está na cópia, e a revisão."""
    try:
        info = api.model_info(repo_id, files_metadata=True)
    except RepositoryNotFoundError:
        return {}, None
    arquivos = {}
    for s in info.siblings or []:
        lfs = s.lfs
        arquivos[s.rfilename] = (lfs.size if lfs else s.size, lfs.sha256 if lfs else None)
    return arquivos, info.sha


def grava_catalogo(catalogo, apontar):
    for m in catalogo["models"]:
        chave = origem(m)
        if chave not in apontar:
            continue
        repo_copia, rev_copia = apontar[chave]
        novo = {}
        for k, v in m.items():
            if k == "origin":
                continue
            if k == "repository":
                v = repo_copia
            elif k == "revision":
                v = rev_copia
            novo[k] = v
            if k == "revision":
                novo["origin"] = {"repository": chave[0], "revision": chave[1]}
        m.clear()
        m.update(novo)
    CATALOGO.write_text(json.dumps(catalogo, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--conta", required=True, help="conta ou organização do Hugging Face que recebe as cópias")
    ap.add_argument("--locais", type=pathlib.Path, default=pathlib.Path.home() / ".local/share/surr/models")
    ap.add_argument("--cache", type=pathlib.Path, required=True, help="pasta vazia para os downloads da origem")
    ap.add_argument("--gravar", action="store_true", help="aponta o catálogo para as cópias conferidas")
    ap.add_argument("--colecao", default=COLECAO, help="endereço da coleção citada nas páginas")
    so = ap.add_mutually_exclusive_group()
    so.add_argument("--so-conferir", action="store_true", help="só o passo 1, sem login e sem enviar nada")
    so.add_argument("--so-arquivos", action="store_true", help="envia os arquivos, sem a página em português")
    a = ap.parse_args()

    catalogo = json.loads(CATALOGO.read_text(encoding="utf-8"))
    api = HfApi()
    if not a.so_conferir:
        eu = api.whoami()
        contas = [eu["name"]] + [o["name"] for o in eu.get("orgs", [])]
        if a.conta not in contas:
            sys.exit("o login é de %s, que não pode escrever em %s" % (eu["name"], a.conta))

    apontar = {}
    for (repo, rev), modelos in grupos(catalogo).items():
        nome = repo.split("/", 1)[1]
        repo_id = "%s/%s" % (a.conta, nome)
        print("== %s @ %s -> %s" % (repo, rev[:12], repo_id))
        # O que a cópia já tem, com o tamanho e a soma certos, não precisa de
        # arquivo local: atualizar a página não baixa nada.
        ja = {} if a.so_conferir else no_hub(api, repo_id)[0]
        locais = {}
        for m in modelos:
            if ja.get(m["file"]) == (m["bytes"], m["sha256"]):
                print("   %s: já está na cópia, conferido pelo Hub" % m["file"])
                continue
            caminho, de_onde = arquivo_local(m, a.locais, a.cache, repo, rev)
            locais[m["file"]] = caminho
            print("   %s: %s, soma conferida" % (m["file"], de_onde))
        if a.so_conferir:
            continue

        # Passo 2: os arquivos, a página da origem e a licença.
        pagina_origem = texto_da_origem(repo, "README.md", rev, a.cache)
        cabeca = api.model_info(repo).sha
        licenca = texto_da_origem(repo, "LICENSE", cabeca, a.cache)
        aviso = texto_da_origem(repo, "NOTICE", cabeca, a.cache)
        somas = "".join("%s  %s\n" % (m["sha256"], m["file"]) for m in modelos)
        ops = [CommitOperationAdd(path_in_repo="ORIGEM.md", path_or_fileobj=pagina_origem.encode("utf-8")),
               CommitOperationAdd(path_in_repo="LICENSE", path_or_fileobj=licenca.encode("utf-8")),
               CommitOperationAdd(path_in_repo="NOTICE", path_or_fileobj=aviso.encode("utf-8")),
               CommitOperationAdd(path_in_repo="SHA256SUMS", path_or_fileobj=somas.encode("utf-8"))]
        for arquivo, caminho in locais.items():
            ops.append(CommitOperationAdd(path_in_repo=arquivo, path_or_fileobj=str(caminho)))
        api.create_repo(repo_id, repo_type="model", private=False, exist_ok=True)
        api.create_commit(repo_id, operations=ops,
                          commit_message="Copia %s de %s" % (", ".join(m["file"] for m in modelos), repo),
                          commit_description="Arquivos e página da origem na revisão %s, sem alteração. LICENSE e "
                                             "NOTICE da revisão %s da origem (a %s ainda não os tinha)."
                                             % (rev, cabeca, rev[:12]))

        # Passo 3: a página em português e a faixa.
        if not a.so_arquivos:
            campos = campos_da_pagina(a.conta, repo_id, repo, rev, modelos, metadados(pagina_origem), a.colecao)
            texto = preenche((PAGINAS / ("%s.md" % nome)).read_text(encoding="utf-8"), campos, "%s.md" % nome)
            # Mensagem distinta quando a página já existe: o histórico ("Files and
            # versions") mostra cada mudança pelo que ela é.
            ja_tem = "assets/faixa.svg" in no_hub(api, repo_id)[0]
            mensagem = "Atualiza a página em português" if ja_tem else "Escreve a página em português"
            api.create_commit(repo_id, commit_message=mensagem, operations=[
                CommitOperationAdd(path_in_repo="README.md", path_or_fileobj=texto.encode("utf-8")),
                CommitOperationAdd(path_in_repo="assets/faixa.svg", path_or_fileobj=faixa(nome).encode("utf-8"))])

        # Passo 4: conferência pelo próprio Hugging Face.
        ja, revisao = no_hub(api, repo_id)
        for m in modelos:
            if ja.get(m["file"]) != (m["bytes"], m["sha256"]):
                sys.exit("%s/%s: o Hugging Face informa %r, o catálogo pede %r"
                         % (repo_id, m["file"], ja.get(m["file"]), (m["bytes"], m["sha256"])))
        print("   conferido no Hugging Face: revisão %s" % revisao)
        apontar[(repo, rev)] = (repo_id, revisao)

    if a.gravar and apontar:
        grava_catalogo(catalogo, apontar)
        print("catálogo apontado para as cópias: %s" % CATALOGO.relative_to(RAIZ))


if __name__ == "__main__":
    main()
