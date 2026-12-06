"""Rótulos B: o gemma4:12b aplica os outros prompts de fábrica às falas do speech.py.

    venv/bin/python label_b.py --textos dados/textos.jsonl --saida dados/rotulos_b.jsonl \
        [--n 2500] [--paralelo 1] [--modelo gemma4:12b-it-qat]

O treino do "Ditado natural" sozinho ensinaria o modelo a ignorar o prompt de
sistema; com estes exemplos ele continua seguindo "clean", "formal",
"bullets", "short" e "english" (os outros prompts de fábrica do surr). O
rótulo vem de um modelo aberto (Gemma 4, Apache 2.0), nunca do Claude.

Cada texto limpo vira uma fala nova (semente própria, diferente da do
treino), um prompt sorteado e o mesmo pedido que o surr faz (system_prompt +
user_message), sem raciocínio e com temperatura 0. Só fica o que passa no
filtro: guarda de tamanho do surr, idioma certo, sem Markdown (fora o "- " do
bullets), sem preâmbulo e, fora o english, com as palavras do texto limpo
(fração das palavras de conteúdo do texto limpo presentes na resposta).
Retoma de onde parou (pula os textos já rotulados).
"""
import argparse
import concurrent.futures as cf
import json
import pathlib
import random
import re
import sys
import urllib.request

AQUI = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI))
import fala as fl  # noqa: E402
import surr_comum as sc  # noqa: E402

PESOS = [(45, "clean"), (15, "english"), (15, "formal"), (10, "bullets"), (15, "short")]
LIMIAR = {"clean": 0.8, "formal": 0.45, "bullets": 0.6, "short": 0.4}
_PARADAS = set("""para pela pelo pelos pelas como mais mas que isso essa esse este esta aqui ali então
também quando onde porque sobre entre depois antes ainda muito muita muitos muitas outro outra
nosso nossa seus suas meus minhas dele dela eles elas você vocês gente está estão estou tava tá
foram será seria fazer feito pode podem preciso precisa vamos vai vou""".split())


def _conteudo(t):
    return {w for w in re.findall(r"[a-zà-ÿ]{4,}", t.lower()) if w not in _PARADAS}


def confere(prompt, entrada, limpo, saida):
    s = saida.strip()
    if not sc.acceptable(entrada, s):
        return "tamanho"
    if re.search(r"\*\*|^#|```|^\s*\*", s, re.M):
        return "markdown"
    if re.match(r"(?i)(aqui está|claro|segue (o|a) texto|here is|sure)", s):
        return "preâmbulo"
    if re.search(r"(?i)\b(hum|éé|ahn|hã|tipo assim)\b", s):
        return "hesitação"
    if prompt == "english":
        return None if not sc.looks_portuguese(s) else "idioma"
    if not sc.looks_portuguese(s):
        return "idioma"
    if prompt == "bullets" and not re.search(r"(?m)^- ", s):
        return "sem tópicos"
    alvo = _conteudo(limpo)
    if alvo and len(alvo & _conteudo(s)) / len(alvo) < LIMIAR[prompt]:
        return "palavras"
    return None


def pede(base, modelo, sistema, usuario):
    corpo = {"model": modelo, "stream": False, "think": False, "keep_alive": -1,
             "messages": [{"role": "system", "content": sistema}, {"role": "user", "content": usuario}],
             "options": {"temperature": 0, "num_predict": 2048, "num_ctx": 8192}}
    req = urllib.request.Request(base.rstrip("/") + "/api/chat", data=json.dumps(corpo).encode(),
                                 headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=600) as r:
        return sc.strip_reasoning(json.load(r)["message"]["content"])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--textos", required=True)
    ap.add_argument("--saida", required=True)
    ap.add_argument("--n", type=int, default=2500)
    ap.add_argument("--paralelo", type=int, default=1)
    ap.add_argument("--modelo", default="gemma4:12b-it-qat")
    ap.add_argument("--base", default="http://127.0.0.1:11434")
    ap.add_argument("--semente", type=int, default=99)
    a = ap.parse_args()
    tabela = sc.prompts()
    saida = pathlib.Path(a.saida)
    feitos = set()
    if saida.exists():
        for linha in open(saida, encoding="utf-8"):
            feitos.add(json.loads(linha)["indice"])
    textos = [json.loads(x) for x in open(a.textos, encoding="utf-8")]
    tarefas = []
    for i, t in enumerate(textos):
        if i in feitos:
            continue
        rng = random.Random(a.semente * 100003 + i)
        ex = fl.fala(t["texto"], rng)
        if ex is None or not ex["entrada"].strip():
            continue
        tarefas.append((i, fl._escolhe(rng, PESOS), ex))
    falta = max(0, a.n - len(feitos))
    tarefas = tarefas[:falta]
    recusas, aceitos = {}, 0

    def faz(tarefa):
        i, prompt, ex = tarefa
        resp = pede(a.base, a.modelo, sc.system_prompt(tabela[prompt]), sc.user_message(ex["entrada"]))
        return i, prompt, ex, resp

    with open(saida, "a", encoding="utf-8") as f, cf.ThreadPoolExecutor(a.paralelo) as pool:
        for n, (i, prompt, ex, resp) in enumerate(pool.map(faz, tarefas), start=1):
            motivo = confere(prompt, ex["entrada"], ex["saida"], resp)
            if motivo:
                recusas[f"{prompt}: {motivo}"] = recusas.get(f"{prompt}: {motivo}", 0) + 1
                # Recusado também conta como feito, para a retomada não repetir.
                f.write(json.dumps({"indice": i, "recusado": motivo}, ensure_ascii=False) + "\n")
            else:
                aceitos += 1
                f.write(json.dumps({"indice": i, "prompt": prompt, "entrada": ex["entrada"], "saida": resp.strip()},
                                   ensure_ascii=False) + "\n")
            f.flush()
            if n % 50 == 0:
                print(f"{n}/{len(tarefas)} pedidos, {aceitos} aceitos, recusas {recusas}", flush=True)
    print(f"fim: {aceitos} aceitos, recusas {recusas}")


if __name__ == "__main__":
    main()
