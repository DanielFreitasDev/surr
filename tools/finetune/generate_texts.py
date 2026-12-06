"""Gera os textos LIMPOS (a saída esperada) com um modelo aberto local.

Nenhum texto do Claude entra aqui (Política de Uso da Anthropic: nada de
destilação). Quem escreve os textos é um modelo aberto pelo Ollama (por padrão
o gemma4:12b, Apache 2.0). Este programa só monta o pedido de cada lote
(categoria, tom, tamanho, fenômenos e um assunto que o próprio modelo listou
antes), confere o formato e grava o que passou.

    generate_texts.py --base http://127.0.0.1:11434 --modelo gemma4:12b-it-qat \
        --n 8000 --saida <pasta>/textos.jsonl [--paralelo 4] [--semente 1]

Cada linha do .jsonl: {"texto", "categoria", "tom", "tamanho", "fenomenos",
"assunto", "modelo"}. Retoma de onde parou se a saída já existir.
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

# Categoria: (peso, descrição para o modelo). Os pesos seguem o uso real do
# surr: o Daniel dita sobretudo pedidos para assistentes de IA.
CATEGORIAS = {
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

TONS = [(60, "informal, do jeito que se fala no Brasil (pode usar pra, tá, a gente, beleza)"),
        (25, "neutro"),
        (15, "formal")]

TAMANHOS = {
    "curto": (35, "uma frase só, de 5 a 15 palavras", 600),
    "medio": (42, "de 2 a 4 frases", 900),
    "longo": (17, "de 5 a 9 frases", 1500),
    "muito-longo": (6, "de 2 a 4 parágrafos, de 150 a 300 palavras no total", 2600),
}

FENOMENOS = [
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
    # Sem estes dois, "ponto de interrogação", "aspas" e "parênteses" como
    # assunto não apareceram em nenhum dos primeiros 1.429 textos, e o modelo
    # pôs "?" no fim de "tem ponto de interrogação demais nesse texto".
    "a expressão 'ponto de interrogação' ou 'ponto de exclamação' como assunto de uma frase afirmativa (falando da pontuação de um texto, sem usar o sinal)",
    "as palavras 'aspas' ou 'parênteses' como assunto da frase (falando de um texto, sem usar o sinal)",
    "uma frase curta em inglês no meio do português",
    "o nome de uma pessoa e o de uma empresa",
    "uma citação entre aspas",
    "um comentário entre parênteses",
    "reticências",
    "uma exclamação",
]

REGRAS = """Escreva cada texto exatamente como ele deve ficar depois de digitado e revisado, em português do Brasil. Regras de escrita, obrigatórias:
- Nada de marcas de fala: sem "hum", "é...", "tipo assim", "né", sem palavras repetidas por engano.
- Horários como 14h, 9h30 ou 18h15 (nunca 14:30, "14 horas" ou "duas da tarde").
- Datas como 22/10/2026 (com ano) ou 05/03 (sem ano), sempre com dois dígitos no dia e no mês; intervalo como "de 10/03 a 15/03". Palavras como amanhã, segunda, semana que vem ficam por extenso.
- Dinheiro como R$ 150, R$ 1.500 ou R$ 2.350,90. Porcentagem como 15% ou 2,5%.
- Números em algarismos para valores, medidas, versões e números acima de dez; de zero a dez por extenso numa frase comum ("dois amigos", "três vezes"). Unidades por extenso: "5 quilômetros", "2 litros".
- Telefone como (11) 98765-4321. CPF, protocolo, placa e números de documento só com algarismos e letras, sem pontos nem traços.
- Lista de três ou mais itens: uma frase de abertura terminada em dois-pontos, depois cada item numa linha própria começando com "- ". Passos em ordem: cada um numa linha começando com "1. ", "2. ", "3. ". Dois itens ficam na mesma frase.
- Sem Markdown (sem negrito, títulos, crases ou blocos de código) e sem emojis. Código, comandos, nomes de arquivo, sites e e-mails aparecem no meio do texto, escritos normalmente.
- Quebras de linha só nas listas e entre parágrafos."""


def _escolhe(rng, pares):
    total = sum(p for p, _ in pares)
    x = rng.uniform(0, total)
    for p, v in pares:
        x -= p
        if x <= 0:
            return v
    return pares[-1][1]


def chat(base, modelo, mensagens, esquema, temperatura, semente, num_predict, prazo=300):
    corpo = {
        "model": modelo, "messages": mensagens, "stream": False, "think": False,
        "format": esquema, "keep_alive": -1,
        "options": {"temperature": temperatura, "top_p": 0.95, "seed": semente, "num_predict": num_predict},
    }
    req = urllib.request.Request(base.rstrip("/") + "/api/chat", data=json.dumps(corpo).encode(),
                                 headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=prazo) as r:
        d = json.load(r)
    return json.loads(d["message"]["content"]), d


ESQ_LISTA = {"type": "object", "properties": {"itens": {"type": "array", "items": {"type": "string"}}},
             "required": ["itens"]}
ESQ_TEXTOS = {"type": "object", "properties": {"textos": {"type": "array", "items": {"type": "string"}}},
              "required": ["textos"]}


def _salva_lista(conteudo):
    """JSON cortado no meio (limite de tokens): aproveita as strings completas."""
    try:
        return json.loads(conteudo).get("itens", [])
    except (json.JSONDecodeError, AttributeError):
        return [m.group(1) for m in re.finditer(r'"((?:[^"\\]|\\.){3,120})"', conteudo) if m.group(1) != "itens"]


def assuntos(base, modelo, pasta, paralelo=3):
    """Pede ao próprio modelo aberto uma lista de assuntos por categoria (uma vez)."""
    arq = pasta / "assuntos.json"
    if arq.exists():
        return json.loads(arq.read_text(encoding="utf-8"))
    focos = ("do dia a dia e do trabalho", "incomuns, específicos e de áreas variadas")

    def uma(cat, desc, i, rodada):
        msgs = [{"role": "user", "content":
                 f"Liste 60 assuntos bem diferentes entre si, {focos[rodada]}, para {desc}, do jeito que uma "
                 "pessoa brasileira ditaria no computador ou no celular. Cada assunto em poucas palavras, "
                 "concreto e específico (pessoas, lugares, sistemas, situações variadas). "
                 'Responda em JSON: {"itens": [...]}'}]
        for tentativa in range(3):
            corpo = {"model": modelo, "messages": msgs, "stream": False, "think": False, "format": ESQ_LISTA,
                     "keep_alive": -1, "options": {"temperature": 1.0, "top_p": 0.95, "num_predict": 3000,
                                                    "seed": 1000 + 37 * i + rodada + 101 * tentativa}}
            req = urllib.request.Request(base.rstrip("/") + "/api/chat", data=json.dumps(corpo).encode(),
                                         headers={"Content-Type": "application/json"})
            try:
                with urllib.request.urlopen(req, timeout=600) as r:
                    itens = _salva_lista(json.load(r)["message"]["content"])
            except OSError:
                continue
            itens = {x.strip() for x in itens if isinstance(x, str) and 3 <= len(x.strip()) <= 120}
            if len(itens) >= 20:
                return cat, itens
        return cat, set()

    out = {c: set() for c in CATEGORIAS}
    with cf.ThreadPoolExecutor(paralelo) as ex:
        futs = [ex.submit(uma, cat, desc, i, r) for i, (cat, (_, desc)) in enumerate(CATEGORIAS.items())
                for r in range(2)]
        for f in cf.as_completed(futs):
            cat, itens = f.result()
            out[cat] |= itens
            print(f"assuntos {cat}: +{len(itens)}", flush=True)
    out = {c: sorted(v) for c, v in out.items()}
    arq.write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding="utf-8")
    return out


# ---------------------------------------------------------------- conferência
_FALA = re.compile(r"(?i)(?<![\wÀ-ÿ])(hum+|é{2,}|ahn|hã|tipo assim|né)(?![\wÀ-ÿ])")
_RUINS = [
    (re.compile(r"\b\d{1,2}:\d{2}\b"), "hora com dois-pontos"),
    (re.compile(r"R\$(?! \d)"), "R$ sem espaço e número"),
    (re.compile(r"\d\s*reais\b", re.I), "valor com 'reais'"),
    (re.compile(r"\d\s*por cento", re.I), "'por cento' com número"),
    (re.compile(r"\d\s+%"), "espaço antes de %"),
    (re.compile(r"\b\d{1,2}/\d{1,2}/\d{2}\b(?!\d)"), "ano com dois dígitos"),
    (re.compile(r"(?i)\b\d{1,2} de (janeiro|fevereiro|março|abril|maio|junho|julho|agosto|setembro|outubro|novembro|dezembro)\b"), "data por extenso"),
    (re.compile(r"\*\*|__|^#+ |`|```", re.M), "markdown"),
    (re.compile(r"^\s*[*•]\s", re.M), "marcador de lista que não é '- '"),
    (re.compile("[\U0001F300-\U0001FAFF☀-➿]"), "emoji"),
    (re.compile(r"\b(às|as|das|até)\s+\d{1,2}\s+horas?\b", re.I), "hora com 'horas'"),
    (re.compile(r"\b\d{1,2}h\d{1}\b"), "minuto com um dígito"),
    (re.compile(r"\[|\]|\{|\}|<|>"), "colchetes ou marcas"),
]


def _lista_sem_abertura(texto):
    linhas = texto.split("\n")
    for i, ln in enumerate(linhas):
        if re.match(r"^(- |\d+\. )", ln):
            j = i - 1
            if j >= 0 and re.match(r"^(- |\d+\. )", linhas[j]):
                continue
            if j < 0 or not linhas[j].rstrip().endswith(":"):
                return True
    return False


def _lista_curta(texto):
    blocos, atual = [], 0
    for ln in texto.split("\n") + [""]:
        if re.match(r"^(- |\d+\. )", ln):
            atual += 1
        elif atual:
            blocos.append(atual)
            atual = 0
    return any(b < 3 for b in blocos)


def _zera_data(m):
    d, mth, a = m.group(1), m.group(2), m.group(3)
    return f"{int(d):02d}/{int(mth):02d}" + (f"/{a}" if a else "")


def confere(texto):
    """Devolve (texto ajustado, motivo da recusa ou None)."""
    t = texto.strip().replace("\r", "")
    t = re.sub(r"[ \t]+\n", "\n", t)
    t = re.sub(r"\n{3,}", "\n\n", t)
    t = t.replace("“", '"').replace("”", '"').replace("‘", "'").replace("’", "'").replace("…", "...")
    # Datas com um dígito viram dois (5/3 → 05/03), o formato da regra 8.
    t = re.sub(r"\b(\d{1,2})/(\d{1,2})(?:/(\d{4}))?\b(?!/)", _zera_data, t)
    # Ninguém fala "e zero centavos": R$ 1.200,00 vira R$ 1.200.
    t = re.sub(r"(R\$ [\d.]+),00\b", r"\1", t)
    if not t or len(t) < 8:
        return None, "curto demais"
    if _FALA.search(t):
        return None, "marca de fala"
    for rx, motivo in _RUINS:
        if rx.search(t):
            return None, motivo
    if _lista_sem_abertura(t):
        return None, "lista sem frase de abertura"
    if _lista_curta(t):
        return None, "lista de menos de três itens"
    if re.search(r"(?:^|[\s:])1\. [^\n]{1,80}?[;,]\s*2\. ", t):
        return None, "lista numerada na mesma linha"
    if re.search(r"(?i)\b(aqui está|claro!|segue o texto|texto \d)\b", t):
        return None, "comentário do gerador"
    return t, None


def pedido(rng, temas):
    cat = _escolhe(rng, [(p, c) for c, (p, _) in CATEGORIAS.items()])
    desc = CATEGORIAS[cat][1]
    tom = _escolhe(rng, TONS)
    if cat == "longo":
        tam = "muito-longo"
    elif cat == "lista":
        tam = _escolhe(rng, [(40, "curto"), (60, "medio")])
    else:
        tam = _escolhe(rng, [(p, k) for k, (p, _, _) in TAMANHOS.items()])
    nfen = _escolhe(rng, [(25, 0), (40, 1), (25, 2), (10, 3)])
    if tam == "muito-longo":
        nfen += 2
    fen = rng.sample(FENOMENOS, nfen)
    k = 3 if tam in ("longo", "muito-longo") else 5
    lista = temas.get(cat) or ["livre"]
    assunto = rng.sample(lista, min(k, len(lista)))
    extra = ""
    if fen:
        extra = "\nCada texto deve conter, de forma natural: " + "; ".join(fen) + "."
    msg = (f"Escreva {k} textos diferentes entre si. Cada um é {desc}, que uma pessoa brasileira ditaria por voz. "
           "Um assunto para cada texto, nesta ordem: " + " | ".join(assunto) + ". "
           "Varie os detalhes (nomes, números, situações) de um texto para outro. "
           f"Tom: {tom}. Tamanho de cada texto: {TAMANHOS[tam][1]}.{extra}\n\n{REGRAS}\n\n"
           'Responda em JSON: {"textos": ["...", "..."]}')
    return {"categoria": cat, "tom": tom.split(",")[0], "tamanho": tam, "fenomenos": fen,
            "assunto": assunto, "k": k, "msg": msg, "num_predict": TAMANHOS[tam][2] * (k // 3 + 1)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default="http://127.0.0.1:11434")
    ap.add_argument("--modelo", default="gemma4:12b-it-qat")
    ap.add_argument("--n", type=int, default=8000)
    ap.add_argument("--saida", required=True)
    ap.add_argument("--paralelo", type=int, default=1)
    ap.add_argument("--semente", type=int, default=1)
    a = ap.parse_args()
    saida = pathlib.Path(a.saida)
    saida.parent.mkdir(parents=True, exist_ok=True)
    temas = assuntos(a.base, a.modelo, saida.parent, a.paralelo)
    feitos = 0
    vistos = set()
    if saida.exists():
        for ln in saida.read_text(encoding="utf-8").splitlines():
            vistos.add(json.loads(ln)["texto"])
        feitos = len(vistos)
    rng = random.Random(a.semente * 7919 + feitos)
    trava = threading.Lock()
    recusas = {}
    t0 = time.time()

    def um_lote(i):
        p = pedido(random.Random(rng.random()), temas)
        try:
            dados, d = chat(a.base, a.modelo, [{"role": "user", "content": p["msg"]}], ESQ_TEXTOS, 1.0,
                            a.semente * 100003 + i, p["num_predict"])
        except Exception as e:  # rede, JSON truncado: o lote se perde, o resto segue
            return p, [], {"erro": type(e).__name__}
        return p, dados.get("textos", []), d

    with open(saida, "a", encoding="utf-8") as f, cf.ThreadPoolExecutor(a.paralelo) as ex:
        i = 0
        pend = set()
        while feitos < a.n or pend:
            while feitos < a.n and len(pend) < a.paralelo * 2:
                pend.add(ex.submit(um_lote, i))
                i += 1
            pronto, pend = cf.wait(pend, return_when=cf.FIRST_COMPLETED)
            for fut in pronto:
                p, textos, d = fut.result()
                for tx in textos:
                    if not isinstance(tx, str):
                        continue
                    t, motivo = confere(tx)
                    with trava:
                        if motivo:
                            recusas[motivo] = recusas.get(motivo, 0) + 1
                            continue
                        if t in vistos or feitos >= a.n:
                            continue
                        vistos.add(t)
                        feitos += 1
                        f.write(json.dumps({"texto": t, "categoria": p["categoria"], "tom": p["tom"],
                                            "tamanho": p["tamanho"], "fenomenos": p["fenomenos"],
                                            "assunto": p["assunto"], "modelo": a.modelo},
                                           ensure_ascii=False) + "\n")
                f.flush()
            if i % 20 == 0:
                el = time.time() - t0
                print(f"{feitos}/{a.n} textos, {i} lotes, {el:.0f} s, recusas {recusas}", flush=True)
    print(f"fim: {feitos} textos; recusas {recusas}", flush=True)


if __name__ == "__main__":
    sys.exit(main())
