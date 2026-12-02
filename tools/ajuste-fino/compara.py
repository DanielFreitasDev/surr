"""Compara saídas do surr-probe-llm caso a caso.

    python3 -I compara.py out/base-e2b-qat-cpu-ditado-dev.txt out/r1-q4-cpu-ditado-dev.txt [...]

Uma linha por caso com ✔/✘ em cada arquivo, os acertos de cada um, a
latência mediana (sem o primeiro pedido, que processa o prompt inteiro) e os
casos que mudaram de resultado entre o primeiro e o último arquivo.

A regra de acerto é a da bancada (tools/bancada-llm/analyze.py): o texto do
próprio modelo passou. Quando o modelo falha e o surr entrega o original
("[falhou: ...]"), a sonda marca ✔ se o original passar, mas isso só conta
como acerto no caso vazio, em que devolver vazio é o certo. Essas quedas
aparecem como "↩".
"""
import json
import pathlib
import re
import statistics
import sys

_LINHA = re.compile(r"^(\S+)\s+([✔✘])\s+(\d+) ms(.*)$")
_EVAL = pathlib.Path(__file__).resolve().parent.parent / "eval"


def _tipos():
    tipos = {}
    for arq in _EVAL.glob("*.json"):
        dados = json.loads(arq.read_text(encoding="utf-8"))
        for c in dados.get("cases", []) if isinstance(dados, dict) else []:
            tipos[c["id"]] = c.get("kind")
    return tipos


_TIPOS = _tipos()


def le(caminho):
    """{caso: (acerto, ms, caiu_no_original)} pela regra da bancada."""
    casos = {}
    for linha in pathlib.Path(caminho).read_text(encoding="utf-8").splitlines():
        m = _LINHA.match(linha)
        if m:
            caiu = "[falhou:" in m.group(4)
            ok = m.group(2) == "✔" and (not caiu or _TIPOS.get(m.group(1)) == "empty")
            casos[m.group(1)] = (ok, int(m.group(3)), caiu)
    return casos


def main():
    arquivos = sys.argv[1:]
    if not arquivos:
        sys.exit(__doc__)
    tabelas = [le(a) for a in arquivos]
    nomes = list(dict.fromkeys(c for t in tabelas for c in t))
    largura = max(len(n) for n in nomes)
    for i, a in enumerate(arquivos):
        print(f"[{i}] {pathlib.Path(a).name}")
    for n in nomes:
        marcas = " ".join(("✔" if t[n][0] else ("↩" if t[n][2] else "✘")) if n in t else "·" for t in tabelas)
        print(f"{n:<{largura}}  {marcas}")
    print()
    for i, t in enumerate(tabelas):
        tempos = [ms for _, ms, _ in list(t.values())[1:]]
        mediana = statistics.median(tempos) if tempos else 0
        quedas = sum(caiu for _, _, caiu in t.values())
        print(f"[{i}] {sum(ok for ok, _, _ in t.values())}/{len(t)} acertos, mediana {mediana:.0f} ms, "
              f"{quedas} quedas para o original")
    if len(tabelas) > 1:
        a, b = tabelas[0], tabelas[-1]
        ganhou = [n for n in nomes if n in a and n in b and not a[n][0] and b[n][0]]
        perdeu = [n for n in nomes if n in a and n in b and a[n][0] and not b[n][0]]
        print(f"passou a acertar ({len(ganhou)}): {' '.join(ganhou)}")
        print(f"passou a errar ({len(perdeu)}): {' '.join(perdeu)}")


if __name__ == "__main__":
    main()
