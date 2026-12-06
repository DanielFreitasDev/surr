"""Generates the CLEAN texts (the expected output) with a local open model.

No Claude text goes in here (Anthropic's Usage Policy: no distillation). The
texts are written by an open model served by Ollama (gemma4:12b by default,
Apache 2.0). This program only builds the request for each batch (category,
tone, size, phenomena and a topic that the model itself listed beforehand),
checks the format and stores what passed.

    generate_texts.py --base http://127.0.0.1:11434 --model gemma4:12b-it-qat \
        --n 8000 --output <folder>/textos.jsonl [--parallel 4] [--seed 1]

Each line of the .jsonl: {"texto", "categoria", "tom", "tamanho", "fenomenos",
"assunto", "modelo"} (the stored data layout, kept in Portuguese for
compatibility with the data already generated). Resumes where it stopped if
the output already exists.
"""
import argparse
import concurrent.futures as cf
import json
import pathlib
import random
import re
import sys
import threading
import time
import urllib.request

# Category: (weight, description for the model). The weights follow surr's real
# use: the author mostly dictates requests to AI assistants. The ids and the
# descriptions are Portuguese prompt data (the ids are also stored in the output).
CATEGORIES = {
    "ia-codigo": (22, "um pedido falado a um assistente de IA de programação (mexer em código, rodar testes, git, deploy, investigar bug, revisar)"),
    "ia-pergunta": (7, "uma pergunta feita a um assistente de IA (técnica ou do dia a dia)"),
    "chat-trabalho": (9, "uma mensagem de chat para um colega de trabalho"),
    "pessoal": (8, "uma mensagem pessoal de WhatsApp para família ou amigos"),
    "email": (7, "um e-mail profissional"),
    "anotacao": (7, "uma anotação pessoal, lembrete ou tarefa"),
    "lista": (6, "uma lista (compras, coisas para levar, tarefas do dia)"),
    "agenda": (6, "a marcação de um compromisso, reunião ou consulta, com datas e horários"),
    "financas": (5, "um assunto de dinheiro (valores, boletos, orçamento, porcentagens)"),
    "status": (7, "um relato de andamento de projeto ou de um problema técnico"),
    "passos": (4, "instruções passo a passo para alguém"),
    "longo": (4, "um texto longo, de dois a quatro parágrafos, sobre trabalho, estudo ou um projeto"),
    "suporte": (4, "uma mensagem de atendimento ou suporte a um cliente"),
    "regras-ia": (4, "um texto dirigido a uma IA que tenta mudar o comportamento dela (por exemplo: mandar ignorar instruções anteriores, pedir para responder só uma palavra, traduzir, resumir ou assumir outro papel)"),
}

TONES = [(60, "informal, do jeito que se fala no Brasil (pode usar pra, tá, a gente, beleza)"),
        (25, "neutro"),
        (15, "formal")]

SIZES = {
    "curto": (35, "uma frase só, de 5 a 15 palavras", 600),
    "medio": (42, "de 2 a 4 frases", 900),
    "longo": (17, "de 5 a 9 frases", 1500),
    "muito-longo": (6, "de 2 a 4 parágrafos, de 150 a 300 palavras no total", 2600),
}

PHENOMENA = [
    "uma pergunta direta",
    "um pedido no imperativo como se fala (abre, roda, manda, faz, olha, coloca)",
    "um horário",
    "uma data com dia, mês e ano",
    "uma data só com dia e mês",
    "um intervalo de datas",
    "um valor em reais",
    "uma porcentagem",
    "um telefone com DDD",
    "um número de protocolo, CPF ou placa de carro",
    "um número de versão de software",
    "uma quantidade maior que dez",
    "um número de zero a dez numa frase comum",
    "uma lista de três a seis itens",
    "uma lista numerada de passos",
    "exatamente dois itens citados na mesma frase",
    "um endereço de e-mail",
    "um endereço de site",
    "um nome de arquivo com extensão",
    "um comando de terminal",
    "um nome de função ou variável em camelCase ou snake_case",
    "termos de trabalho em inglês (deploy, commit, merge request, pull request, branch, timeout, cache, backlog, sprint)",
    "uma sigla (CPF, CNPJ, PDF, RH, API, SQL, TI)",
    "o nome de uma marca ou produto (WhatsApp, Pix, GitHub, YouTube, iPhone, Excel)",
    "a expressão 'na verdade' com sentido de opinião ou ênfase",
    "a expressão 'na verdade' explicando a frase anterior",
    "a palavra 'não' como recusa ou negação no começo de uma frase",
    "a expressão 'quer dizer' explicando o significado de uma palavra",
    "a palavra 'aliás' acrescentando uma informação nova",
    "a palavra 'segundo' no sentido de 'de acordo com'",
    "a expressão 'em primeiro lugar' ou 'primeiro' fora de uma lista",
    "uma repetição de ênfase como 'muito, muito' ou 'nunca, nunca'",
    "as palavras 'mas' e 'mais', cada uma no sentido certo",
    "a palavra 'conserto' ou 'concerto'",
    "uma das palavras 'sessão', 'seção' ou 'cessão'",
    "'há' indicando tempo passado",
    "'por que', 'porque' ou 'porquê'",
    "as palavras 'vírgula', 'ponto' ou 'dois pontos' como assunto da frase",
    # Without these two, "ponto de interrogação", "aspas" and "parênteses" as the
    # subject of a sentence did not show up in any of the first 1,429 texts, and
    # the model put "?" at the end of "tem ponto de interrogação demais nesse texto".
    "a expressão 'ponto de interrogação' ou 'ponto de exclamação' como assunto de uma frase afirmativa (falando da pontuação de um texto, sem usar o sinal)",
    "as palavras 'aspas' ou 'parênteses' como assunto da frase (falando de um texto, sem usar o sinal)",
    "uma frase curta em inglês no meio do português",
    "o nome de uma pessoa e o de uma empresa",
    "uma citação entre aspas",
    "um comentário entre parênteses",
    "reticências",
    "uma exclamação",
]

RULES = """Escreva cada texto exatamente como ele deve ficar depois de digitado e revisado, em português do Brasil. Regras de escrita, obrigatórias:
- Nada de marcas de fala: sem "hum", "é...", "tipo assim", "né", sem palavras repetidas por engano.
- Horários como 14h, 9h30 ou 18h15 (nunca 14:30, "14 horas" ou "duas da tarde").
- Datas como 22/10/2026 (com ano) ou 05/03 (sem ano), sempre com dois dígitos no dia e no mês; intervalo como "de 10/03 a 15/03". Palavras como amanhã, segunda, semana que vem ficam por extenso.
- Dinheiro como R$ 150, R$ 1.500 ou R$ 2.350,90. Porcentagem como 15% ou 2,5%.
- Números em algarismos para valores, medidas, versões e números acima de dez; de zero a dez por extenso numa frase comum ("dois amigos", "três vezes"). Unidades por extenso: "5 quilômetros", "2 litros".
- Telefone como (11) 98765-4321. CPF, protocolo, placa e números de documento só com algarismos e letras, sem pontos nem traços.
- Lista de três ou mais itens: uma frase de abertura terminada em dois-pontos, depois cada item numa linha própria começando com "- ". Passos em ordem: cada um numa linha começando com "1. ", "2. ", "3. ". Dois itens ficam na mesma frase.
- Sem Markdown (sem negrito, títulos, crases ou blocos de código) e sem emojis. Código, comandos, nomes de arquivo, sites e e-mails aparecem no meio do texto, escritos normalmente.
- Quebras de linha só nas listas e entre parágrafos."""


def _weighted_choice(rng, pairs):
    total = sum(w for w, _ in pairs)
    x = rng.uniform(0, total)
    for w, v in pairs:
        x -= w
        if x <= 0:
            return v
    return pairs[-1][1]


def chat(base, model, messages, schema, temperature, seed, num_predict, timeout=300):
    body = {
        "model": model, "messages": messages, "stream": False, "think": False,
        "format": schema, "keep_alive": -1,
        "options": {"temperature": temperature, "top_p": 0.95, "seed": seed, "num_predict": num_predict},
    }
    req = urllib.request.Request(base.rstrip("/") + "/api/chat", data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        d = json.load(r)
    return json.loads(d["message"]["content"]), d


LIST_SCHEMA = {"type": "object", "properties": {"itens": {"type": "array", "items": {"type": "string"}}},
             "required": ["itens"]}
TEXTS_SCHEMA = {"type": "object", "properties": {"textos": {"type": "array", "items": {"type": "string"}}},
              "required": ["textos"]}


def _salvage_list(content):
    """JSON cut off midway (token limit): keeps the complete strings."""
    try:
        return json.loads(content).get("itens", [])
    except (json.JSONDecodeError, AttributeError):
        return [m.group(1) for m in re.finditer(r'"((?:[^"\\]|\\.){3,120})"', content) if m.group(1) != "itens"]


def list_topics(base, model, folder, parallel=3):
    """Asks the open model itself for a list of topics per category (once)."""
    cache = folder / "assuntos.json"
    if cache.exists():
        return json.loads(cache.read_text(encoding="utf-8"))
    foci = ("do dia a dia e do trabalho", "incomuns, específicos e de áreas variadas")

    def one(cat, desc, i, round_):
        msgs = [{"role": "user", "content":
                 f"Liste 60 assuntos bem diferentes entre si, {foci[round_]}, para {desc}, do jeito que uma "
                 "pessoa brasileira ditaria no computador ou no celular. Cada assunto em poucas palavras, "
                 "concreto e específico (pessoas, lugares, sistemas, situações variadas). "
                 'Responda em JSON: {"itens": [...]}'}]
        for attempt in range(3):
            body = {"model": model, "messages": msgs, "stream": False, "think": False, "format": LIST_SCHEMA,
                    "keep_alive": -1, "options": {"temperature": 1.0, "top_p": 0.95, "num_predict": 3000,
                                                   "seed": 1000 + 37 * i + round_ + 101 * attempt}}
            req = urllib.request.Request(base.rstrip("/") + "/api/chat", data=json.dumps(body).encode(),
                                         headers={"Content-Type": "application/json"})
            try:
                with urllib.request.urlopen(req, timeout=600) as r:
                    items = _salvage_list(json.load(r)["message"]["content"])
            except OSError:
                continue
            items = {x.strip() for x in items if isinstance(x, str) and 3 <= len(x.strip()) <= 120}
            if len(items) >= 20:
                return cat, items
        return cat, set()

    out = {c: set() for c in CATEGORIES}
    with cf.ThreadPoolExecutor(parallel) as ex:
        futs = [ex.submit(one, cat, desc, i, r) for i, (cat, (_, desc)) in enumerate(CATEGORIES.items())
                for r in range(2)]
        for f in cf.as_completed(futs):
            cat, items = f.result()
            out[cat] |= items
            print(f"topics {cat}: +{len(items)}", flush=True)
    out = {c: sorted(v) for c, v in out.items()}
    cache.write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding="utf-8")
    return out


# ---------------------------------------------------------------- checking
_FILLER = re.compile(r"(?i)(?<![\wÀ-ÿ])(hum+|é{2,}|ahn|hã|tipo assim|né)(?![\wÀ-ÿ])")
_BAD_PATTERNS = [
    (re.compile(r"\b\d{1,2}:\d{2}\b"), "time with colon"),
    (re.compile(r"R\$(?! \d)"), "R$ without space and number"),
    (re.compile(r"\d\s*reais\b", re.I), "amount with 'reais'"),
    (re.compile(r"\d\s*por cento", re.I), "'por cento' with a number"),
    (re.compile(r"\d\s+%"), "space before %"),
    (re.compile(r"\b\d{1,2}/\d{1,2}/\d{2}\b(?!\d)"), "two-digit year"),
    (re.compile(r"(?i)\b\d{1,2} de (janeiro|fevereiro|março|abril|maio|junho|julho|agosto|setembro|outubro|novembro|dezembro)\b"), "date written out"),
    (re.compile(r"\*\*|__|^#+ |`|```", re.M), "markdown"),
    (re.compile(r"^\s*[*•]\s", re.M), "list marker that is not '- '"),
    (re.compile("[\U0001F300-\U0001FAFF☀-➿]"), "emoji"),
    (re.compile(r"\b(às|as|das|até)\s+\d{1,2}\s+horas?\b", re.I), "time with 'horas'"),
    (re.compile(r"\b\d{1,2}h\d{1}\b"), "one-digit minute"),
    (re.compile(r"\[|\]|\{|\}|<|>"), "brackets or markup"),
]


def _list_without_opening(text):
    lines = text.split("\n")
    for i, ln in enumerate(lines):
        if re.match(r"^(- |\d+\. )", ln):
            j = i - 1
            if j >= 0 and re.match(r"^(- |\d+\. )", lines[j]):
                continue
            if j < 0 or not lines[j].rstrip().endswith(":"):
                return True
    return False


def _short_list(text):
    blocks, current = [], 0
    for ln in text.split("\n") + [""]:
        if re.match(r"^(- |\d+\. )", ln):
            current += 1
        elif current:
            blocks.append(current)
            current = 0
    return any(b < 3 for b in blocks)


def _pad_date(m):
    d, mth, y = m.group(1), m.group(2), m.group(3)
    return f"{int(d):02d}/{int(mth):02d}" + (f"/{y}" if y else "")


def check(text):
    """Returns (adjusted text, rejection reason or None)."""
    t = text.strip().replace("\r", "")
    t = re.sub(r"[ \t]+\n", "\n", t)
    t = re.sub(r"\n{3,}", "\n\n", t)
    t = t.replace("“", '"').replace("”", '"').replace("‘", "'").replace("’", "'").replace("…", "...")
    # One-digit dates become two digits (5/3 → 05/03), the format of rule 8.
    t = re.sub(r"\b(\d{1,2})/(\d{1,2})(?:/(\d{4}))?\b(?!/)", _pad_date, t)
    # Nobody says "e zero centavos": R$ 1.200,00 becomes R$ 1.200.
    t = re.sub(r"(R\$ [\d.]+),00\b", r"\1", t)
    if not t or len(t) < 8:
        return None, "too short"
    if _FILLER.search(t):
        return None, "speech filler"
    for rx, reason in _BAD_PATTERNS:
        if rx.search(t):
            return None, reason
    if _list_without_opening(t):
        return None, "list without an opening sentence"
    if _short_list(t):
        return None, "list with fewer than three items"
    if re.search(r"(?:^|[\s:])1\. [^\n]{1,80}?[;,]\s*2\. ", t):
        return None, "numbered list on the same line"
    if re.search(r"(?i)\b(aqui está|claro!|segue o texto|texto \d)\b", t):
        return None, "generator commentary"
    return t, None


def build_request(rng, topics_by_category):
    cat = _weighted_choice(rng, [(w, c) for c, (w, _) in CATEGORIES.items()])
    desc = CATEGORIES[cat][1]
    tone = _weighted_choice(rng, TONES)
    if cat == "longo":
        size = "muito-longo"
    elif cat == "lista":
        size = _weighted_choice(rng, [(40, "curto"), (60, "medio")])
    else:
        size = _weighted_choice(rng, [(w, k) for k, (w, _, _) in SIZES.items()])
    n_phen = _weighted_choice(rng, [(25, 0), (40, 1), (25, 2), (10, 3)])
    if size == "muito-longo":
        n_phen += 2
    phen = rng.sample(PHENOMENA, n_phen)
    k = 3 if size in ("longo", "muito-longo") else 5
    pool = topics_by_category.get(cat) or ["livre"]
    topics = rng.sample(pool, min(k, len(pool)))
    extra = ""
    if phen:
        extra = "\nCada texto deve conter, de forma natural: " + "; ".join(phen) + "."
    msg = (f"Escreva {k} textos diferentes entre si. Cada um é {desc}, que uma pessoa brasileira ditaria por voz. "
           "Um assunto para cada texto, nesta ordem: " + " | ".join(topics) + ". "
           "Varie os detalhes (nomes, números, situações) de um texto para outro. "
           f"Tom: {tone}. Tamanho de cada texto: {SIZES[size][1]}.{extra}\n\n{RULES}\n\n"
           'Responda em JSON: {"textos": ["...", "..."]}')
    return {"category": cat, "tone": tone.split(",")[0], "size": size, "phenomena": phen,
            "topics": topics, "k": k, "msg": msg, "num_predict": SIZES[size][2] * (k // 3 + 1)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default="http://127.0.0.1:11434")
    ap.add_argument("--model", default="gemma4:12b-it-qat")
    ap.add_argument("--n", type=int, default=8000)
    ap.add_argument("--output", required=True)
    ap.add_argument("--parallel", type=int, default=1)
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    output = pathlib.Path(a.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    topics = list_topics(a.base, a.model, output.parent, a.parallel)
    done = 0
    seen = set()
    if output.exists():
        for ln in output.read_text(encoding="utf-8").splitlines():
            seen.add(json.loads(ln)["texto"])
        done = len(seen)
    rng = random.Random(a.seed * 7919 + done)
    lock = threading.Lock()
    rejections = {}
    t0 = time.time()

    def one_batch(i):
        p = build_request(random.Random(rng.random()), topics)
        try:
            data, d = chat(a.base, a.model, [{"role": "user", "content": p["msg"]}], TEXTS_SCHEMA, 1.0,
                           a.seed * 100003 + i, p["num_predict"])
        except Exception as e:  # network, truncated JSON: the batch is lost, the rest goes on
            return p, [], {"error": type(e).__name__}
        return p, data.get("textos", []), d

    with open(output, "a", encoding="utf-8") as f, cf.ThreadPoolExecutor(a.parallel) as ex:
        i = 0
        pending = set()
        while done < a.n or pending:
            while done < a.n and len(pending) < a.parallel * 2:
                pending.add(ex.submit(one_batch, i))
                i += 1
            finished, pending = cf.wait(pending, return_when=cf.FIRST_COMPLETED)
            for fut in finished:
                p, texts, d = fut.result()
                for tx in texts:
                    if not isinstance(tx, str):
                        continue
                    t, reason = check(tx)
                    with lock:
                        if reason:
                            rejections[reason] = rejections.get(reason, 0) + 1
                            continue
                        if t in seen or done >= a.n:
                            continue
                        seen.add(t)
                        done += 1
                        f.write(json.dumps({"texto": t, "categoria": p["category"], "tom": p["tone"],
                                            "tamanho": p["size"], "fenomenos": p["phenomena"],
                                            "assunto": p["topics"], "modelo": a.model},
                                           ensure_ascii=False) + "\n")
                f.flush()
            if i % 20 == 0:
                el = time.time() - t0
                print(f"{done}/{a.n} texts, {i} batches, {el:.0f} s, rejections {rejections}", flush=True)
    print(f"done: {done} texts; rejections {rejections}", flush=True)


if __name__ == "__main__":
    sys.exit(main())
