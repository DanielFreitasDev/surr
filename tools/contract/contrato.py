#!/usr/bin/env python3
"""contrato.py — retrato da superfície pública do surr e conferência contra ele.

Dois modos:

  contrato.py gerar <ref>          imprime o retrato JSON da versão <ref> do git
  contrato.py conferir <json> [bin] confere a árvore atual contra o retrato

O retrato guarda o que a 0.1.0 prometeu a quem já usa o surr:

  - as chaves do ~/.config/surrrc com o padrão de cada uma (Settings.cpp);
  - as opções de linha de comando (main.cpp);
  - os métodos D-Bus exportados em /Control (Q_SCRIPTABLE);
  - os nomes dos casos de teste, por arquivo;
  - o SHA-256 dos arquivos de teste que o plano manda manter intactos.

"Conferir" falha se qualquer coisa do retrato sumiu ou mudou de padrão.
Acrescentar é livre: o retrato é um piso, não um teto. Quando o caminho de um
binário é passado, as opções são conferidas também no `--help` de verdade.
"""

import hashlib
import json
import os
import pathlib
import re
import subprocess
import sys

INTACTOS = ["tests/DictationStateMachineTest.cpp", "tests/TextReplacerTest.cpp"]


def ler_ref(ref, caminho):
    return subprocess.run(["git", "show", f"{ref}:{caminho}"], check=True,
                          capture_output=True, text=True).stdout


def ler_arvore(caminho):
    return pathlib.Path(caminho).read_text(encoding="utf-8")


def listar_ref(ref, padrao):
    saida = subprocess.run(["git", "ls-tree", "-r", "--name-only", ref], check=True,
                           capture_output=True, text=True).stdout.split()
    return [s for s in saida if re.fullmatch(padrao, s)]


def listar_arvore(padrao):
    return sorted(str(p) for p in pathlib.Path(".").rglob("*")
                  if p.is_file() and re.fullmatch(padrao, str(p)))


def normaliza_padrao(expr):
    expr = expr.strip()
    m = re.fullmatch(r'QStringLiteral\("((?:[^"\\]|\\.)*)"\)', expr)
    if m:
        return m.group(1)
    if expr in ("QString()", "QString{}"):
        return ""
    return expr


def chaves(settings_cpp):
    achadas = {}
    for g, k, padrao in re.findall(
            r'SURR_GET\(\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*(.+?)\)\s*;', settings_cpp):
        achadas[f"{g}/{k}"] = normaliza_padrao(padrao)
    return achadas


def opcoes(main_cpp):
    nomes = set(re.findall(r'QCommandLineOption\s+\w+\s*\(\s*(?:QStringList\s*\{\s*)?'
                           r'QStringLiteral\("([^"]+)"\)', main_cpp))
    if "addHelpOption" in main_cpp:
        nomes.add("help")
    if "addVersionOption" in main_cpp:
        nomes.add("version")
    return sorted(nomes)


def metodos_dbus(cabecalhos):
    nomes = set()
    for texto in cabecalhos:
        nomes.update(re.findall(r'Q_SCRIPTABLE\s+[\w:<>,\s\*&]*?\b(\w+)\s*\(', texto))
    return sorted(nomes)


def casos(texto):
    """Funções de teste: os slots privados, sem init/cleanup e sem *_data."""
    nomes = []
    partes = re.split(r'(\n\s*(?:private|public|protected)\s*(?:Q_SLOTS|slots)?\s*:)', texto)
    dentro = False
    for parte in partes:
        if re.fullmatch(r'\n\s*private\s*(?:Q_SLOTS|slots)\s*:', parte):
            dentro = True
            continue
        if re.fullmatch(r'\n\s*(?:private|public|protected)\s*(?:Q_SLOTS|slots)?\s*:', parte):
            dentro = False
            continue
        if dentro:
            for nome in re.findall(r'^\s*void\s+(\w+)\s*\(\s*\)', parte, re.M):
                if nome in ("init", "cleanup", "initTestCase", "cleanupTestCase") \
                        or nome.endswith("_data"):
                    continue
                nomes.append(nome)
    return nomes


def retrato(ler, listar):
    testes = {}
    for arq in listar(r"tests/[^/]+Test\.cpp"):
        testes[arq] = casos(ler(arq))
    cabecalhos = [ler(a) for a in listar(r"src/.+\.h")]
    return {
        "surrrc": chaves(ler("src/platform/Settings.cpp")),
        "linha_de_comando": opcoes(ler("src/main.cpp")),
        "dbus_control": metodos_dbus(cabecalhos),
        "testes": testes,
        "intactos": {a: hashlib.sha256(ler(a).encode("utf-8")).hexdigest()
                     for a in INTACTOS},
    }


def gerar(ref):
    r = retrato(lambda c: ler_ref(ref, c), lambda p: listar_ref(ref, p))
    r = {"versao": ref, **r}
    print(json.dumps(r, ensure_ascii=False, indent=2, sort_keys=False))


def conferir(arquivo, binario=None):
    base = json.loads(pathlib.Path(arquivo).read_text(encoding="utf-8"))
    agora = retrato(ler_arvore, listar_arvore)
    erros = []

    for chave, padrao in base["surrrc"].items():
        if chave not in agora["surrrc"]:
            erros.append(f"chave do surrrc sumiu: {chave}")
        elif agora["surrrc"][chave] != padrao:
            erros.append(f"padrão mudou em {chave}: era {padrao!r}, agora "
                         f"{agora['surrrc'][chave]!r}")

    for opcao in base["linha_de_comando"]:
        if opcao not in agora["linha_de_comando"]:
            erros.append(f"opção de linha de comando sumiu do main.cpp: --{opcao}")

    if binario:
        ajuda = subprocess.run([binario, "--help"], capture_output=True, text=True,
                               timeout=20, env={**os.environ,
                                                "QT_QPA_PLATFORM": "offscreen"})
        for opcao in base["linha_de_comando"]:
            if f"--{opcao}" not in ajuda.stdout:
                erros.append(f"--help do binário não lista --{opcao}")

    for metodo in base["dbus_control"]:
        if metodo not in agora["dbus_control"]:
            erros.append(f"método D-Bus sumiu de /Control: {metodo}")

    for arq, nomes in base["testes"].items():
        atuais = agora["testes"].get(arq)
        if atuais is None:
            erros.append(f"arquivo de teste sumiu: {arq}")
            continue
        for nome in nomes:
            if nome not in atuais:
                erros.append(f"caso de teste sumiu: {arq}::{nome}")

    for arq, soma in base["intactos"].items():
        p = pathlib.Path(arq)
        if not p.exists():
            erros.append(f"arquivo que devia ficar intacto sumiu: {arq}")
        elif hashlib.sha256(p.read_text(encoding="utf-8").encode("utf-8")).hexdigest() != soma:
            erros.append(f"arquivo que devia ficar intacto mudou: {arq}")

    for e in erros:
        print(e)
    if not erros:
        print(f"contrato {base['versao']} preservado: {len(base['surrrc'])} chaves, "
              f"{len(base['linha_de_comando'])} opções, {len(base['dbus_control'])} "
              f"métodos D-Bus, {sum(len(v) for v in base['testes'].values())} casos de teste")
    return 1 if erros else 0


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "gerar":
        gerar(sys.argv[2])
    elif len(sys.argv) >= 3 and sys.argv[1] == "conferir":
        sys.exit(conferir(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None))
    else:
        print(__doc__)
        sys.exit(2)
