"""Monta o conjunto de treino a partir dos textos limpos (e dos rótulos B, se houver).

    venv/bin/python assemble.py --textos dados/textos.jsonl --saida dados/conjunto \
        [--rotulos-b dados/rotulos_b.jsonl] [--variantes 2] [--longos 0] [--curtos 0] [--semente 1]

Cada texto limpo vira `--variantes` falas diferentes pelo speech.py (prompt
"ditado"); os rótulos B trazem os outros prompts de fábrica. Saem
<saida>/treino.jsonl e <saida>/validacao.jsonl, um exemplo por linha:

    {"prompt": "ditado", "termos": [...], "substituicoes": "...",
     "entrada": "<fala crua>", "saida": "<texto limpo>", "meta": {...}}

--longos N acrescenta N ditados longos (300 a 750 palavras de texto limpo), feitos de
vários textos limpos juntos: o r1 só viu falas de até 235 palavras, e um
ditado de ~5 min tem ~820 (tools/llm-bench/long-dictation.txt).

--curtos N acrescenta N ditados curtos: uma ou duas frases de um texto
limpo, faladas sozinhas. No r2, a fala tinha mediana de 36 palavras e só
5,6% dos exemplos tinham até 12; os casos de avaliação, como a maioria dos
ditados de verdade, têm mediana de 9.

Texto que fala de pontuação ("tem ponto de exclamação demais") rende 2 falas
em vez de --variantes: com 4, o r2 teve mais exemplos de "ponto de
exclamação" como palavra (162) que como comando (73); confira com o
balance.py.

Nenhum exemplo parecido com um caso de avaliação entra: compara n-gramas de
5 caracteres da fala e do texto limpo com a entrada de cada caso dos quatro
conjuntos de tools/eval (Jaccard >= 0,5 recusa).
"""
import argparse
import collections
import json
import pathlib
import random
import re
import sys

AQUI = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI))
import fala as fl  # noqa: E402
import surr_comum as sc  # noqa: E402

CONJUNTOS_AVALIACAO = ("dictation.json", "post-processing.json", "dictation-dev.json", "dictation-test.json")


def _gramas(t, n=5):
    t = re.sub(r"[^a-zà-ÿ0-9 ]", "", t.lower())
    t = re.sub(r"\s+", " ", t).strip()
    return {t[i:i + n] for i in range(max(1, len(t) - n + 1))}


class Vigia:
    """Recusa o que se parece com um caso de avaliação (índice invertido de n-gramas)."""

    def __init__(self):
        self.casos = []
        self.indice = collections.defaultdict(set)
        for nome in CONJUNTOS_AVALIACAO:
            for caso in sc.load_cases(sc.RAIZ / "tools/eval" / nome):
                g = _gramas(caso["input"])
                if len(g) < 4:
                    continue
                k = len(self.casos)
                self.casos.append((nome, caso["id"], g))
                for x in g:
                    self.indice[x].add(k)

    def parecido(self, *textos, limite=0.5):
        for t in textos:
            g = _gramas(t)
            conta = collections.Counter()
            for x in g:
                for k in self.indice.get(x, ()):
                    conta[k] += 1
            for k, comum in conta.items():
                outro = self.casos[k][2]
                if comum / (len(g) + len(outro) - comum) >= limite:
                    return self.casos[k][:2]
        return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--textos", required=True)
    ap.add_argument("--saida", required=True)
    ap.add_argument("--rotulos-b")
    ap.add_argument("--variantes", type=int, default=2)
    ap.add_argument("--longos", type=int, default=0)
    ap.add_argument("--curtos", type=int, default=0)
    ap.add_argument("--semente", type=int, default=1)
    ap.add_argument("--validacao", type=int, default=300)
    a = ap.parse_args()
    rng = random.Random(a.semente)
    textos = [json.loads(x) for x in open(a.textos, encoding="utf-8")]
    vistos, unicos = set(), []
    for t in textos:
        chave = re.sub(r"\W+", " ", t["texto"].lower()).strip()
        if chave not in vistos:
            vistos.add(chave)
            unicos.append(t)
    # Termos para distrair: siglas e nomes que aparecem nos próprios textos.
    pool = collections.Counter()
    for t in unicos:
        for termo in fl.termos_do_texto(t["texto"]):
            pool[termo] += 1
    pool = [t for t, _ in pool.most_common(3000)]
    vigia = Vigia()
    exemplos, recusas = [], collections.Counter()
    for t in unicos:
        fala_de_pontuacao = re.search(r"(?i)\b(ponto de (exclamação|interrogação)|aspas|parênteses)\b", t["texto"])
        for _ in range(min(2, a.variantes) if fala_de_pontuacao else a.variantes):
            ex = fl.fala(t["texto"], rng, pool)
            if ex is None:
                recusas["fala recusou o texto"] += 1
                continue
            if not sc.acceptable(ex["entrada"], ex["saida"]):
                recusas["fora da guarda de tamanho"] += 1
                continue
            achado = vigia.parecido(ex["entrada"], ex["saida"])
            if achado:
                recusas["parecido com " + achado[0]] += 1
                continue
            ex["prompt"] = "ditado"
            ex["meta"]["categoria"] = t.get("categoria")
            exemplos.append(ex)
    # Ditados longos: vários textos limpos viram um só, e a fala sai dele inteiro.
    feitos = tentativas = 0
    while feitos < a.longos and tentativas < a.longos * 5:
        tentativas += 1
        meta_palavras, partes, n = rng.randint(300, 750), [], 0
        while n < meta_palavras:
            texto = rng.choice(unicos)["texto"]
            partes.append(texto)
            n += len(texto.split())
        ex = fl.fala("\n\n".join(partes), rng, pool)
        if ex is None or not sc.acceptable(ex["entrada"], ex["saida"]) or vigia.parecido(ex["entrada"], ex["saida"]):
            recusas["longo recusado"] += 1
            continue
        ex["prompt"] = "ditado"
        ex["meta"]["longo"] = True
        exemplos.append(ex)
        feitos += 1
    # Ditados curtos: uma ou duas frases de um texto, fora das listas.
    feitos = tentativas = 0
    while feitos < a.curtos and tentativas < a.curtos * 5:
        tentativas += 1
        linhas = [ln.strip() for ln in rng.choice(unicos)["texto"].split("\n")
                  if ln.strip() and not re.match(r"^(- |\d+\. )", ln) and not ln.rstrip().endswith(":")]
        if not linhas:
            continue
        # Das frases sorteadas, a mais curta: frase avulsa de texto gerado tem
        # mediana de 13 palavras, e os ditados curtos de verdade, menos.
        frases = re.split(r"(?<=[.?!])\s+", rng.choice(linhas))
        i = min(rng.sample(range(len(frases)), min(3, len(frases))), key=lambda j: len(frases[j].split()))
        curto = " ".join(frases[i:i + (2 if rng.random() < 0.1 else 1)]).strip()
        if len(curto.split()) < 3 or not re.search(r"[.?!]$", curto):
            recusas["curto recusado"] += 1
            continue
        ex = fl.fala(curto, rng, pool)
        if ex is None or not sc.acceptable(ex["entrada"], ex["saida"]) or vigia.parecido(ex["entrada"], ex["saida"]):
            recusas["curto recusado"] += 1
            continue
        ex["prompt"] = "ditado"
        ex["meta"]["curto"] = True
        exemplos.append(ex)
        feitos += 1
    # Transcrição vazia: devolve vazio (o surr cai no original).
    for vazio in ("", " ", "   "):
        for _ in range(max(1, len(exemplos) // 900)):
            exemplos.append({"prompt": "ditado", "termos": [], "substituicoes": "", "entrada": vazio, "saida": "",
                             "meta": {"vazio": True}})
    n_b = 0
    if a.rotulos_b:
        for linha in open(a.rotulos_b, encoding="utf-8"):
            b = json.loads(linha)
            if b.get("recusado"):
                continue
            achado = vigia.parecido(b["entrada"], b["saida"])
            if achado:
                recusas["B parecido com " + achado[0]] += 1
                continue
            exemplos.append({"prompt": b["prompt"], "termos": [], "substituicoes": "", "entrada": b["entrada"],
                             "saida": b["saida"], "meta": {"fonte": "B"}})
            n_b += 1
    rng.shuffle(exemplos)
    val = [e for e in exemplos if e["prompt"] == "ditado" and not e["meta"].get("vazio")][:a.validacao]
    ids_val = {id(e) for e in val}
    treino = [e for e in exemplos if id(e) not in ids_val]
    pasta = pathlib.Path(a.saida)
    pasta.mkdir(parents=True, exist_ok=True)
    for nome, lista in (("treino", treino), ("validacao", val)):
        with open(pasta / f"{nome}.jsonl", "w", encoding="utf-8") as f:
            for e in lista:
                f.write(json.dumps(e, ensure_ascii=False) + "\n")
    # Resumo do que entrou, para conferir a mistura.
    resumo = collections.Counter()
    for e in treino:
        m = e["meta"]
        resumo["prompt " + e["prompt"]] += 1
        for k in ("correcao", "homofonos", "vocab", "subst", "termos_ausentes", "quase_termo", "muletas", "gagueira", "vazio",
                  "pontuacao_errada", "longo", "marca_parecida", "quebra_inserida", "lista_sem_abertura", "curto",
                  "exclamacao"):
            if m.get(k):
                resumo[k] += 1
        if m.get("modo"):
            resumo["modo " + m["modo"]] += 1
        if m.get("correcao"):
            resumo["correção " + m["correcao"]["tipo"]] += 1
        if "\n- " in e["saida"] or e["saida"].startswith("- "):
            resumo["lista com -"] += 1
        if re.search(r"(^|\n)1\. ", e["saida"]):
            resumo["lista numerada"] += 1
    print(f"textos: {len(textos)} ({len(unicos)} únicos); exemplos: {len(treino)} treino, {len(val)} validação; "
          f"B: {n_b}")
    print("recusas:", dict(recusas))
    for k, v in sorted(resumo.items()):
        print(f"  {k}: {v} ({100 * v / max(1, len(treino)):.1f}%)")


if __name__ == "__main__":
    main()
