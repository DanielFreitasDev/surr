"""Turns a CLEAN text into the raw speech a recognizer would hand back.

The (speech, clean text) pair becomes a training example whose label is exact
by construction: the clean text is the output that the "Natural dictation"
prompt asks for. This module only undoes the writing, following the prompt's
rules in reverse:

- numbers, times, dates, money, percentages, phone numbers and versions go
  back to being spelled out, or stay as digits the way Whisper sometimes
  returns them (rules 7 and 8);
- lists become a spoken enumeration, with "primeiro, segundo..." in the
  numbered ones (rule 9);
- punctuation disappears, comes out the way a recognizer would write it (with
  mistakes), or becomes a spoken command ("vírgula", "nova linha") (rule 10);
- hesitations, stuttering and restarts come in (rule 3), along with
  self-corrections with the wrong version before the right one, of a value or
  of a whole span (rule 2), swapped homophones (rule 5), and Vocabulary or
  Replacements terms written wrong.

When the speech loses something that nobody could recover (quotes,
parentheses or exclamation marks that were not dictated, a paragraph that was
not dictated), the clean text loses it too, so the label never asks for
guessing.

No text here is written by Claude: the lists below are the vocabulary of the
prompt's own rules (correction markers, spoken commands, fillers,
homophones), names and common words; the texts come from generate_texts.py.

    venv/bin/python speech.py <texts.jsonl> [n]   # shows n examples
"""
import json
import random
import re
import sys
import unicodedata

from num2words import num2words

MONTHS = ["janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto", "setembro",
          "outubro", "novembro", "dezembro"]
WEEKDAYS = ["segunda", "terça", "quarta", "quinta", "sexta", "sábado", "domingo"]
ORDINALS = ["primeiro", "segundo", "terceiro", "quarto", "quinto", "sexto", "sétimo", "oitavo", "nono", "décimo"]
ORDINALS_F = ["a primeira", "a segunda", "a terceira", "a quarta", "a quinta", "a sexta", "a sétima", "a oitava",
              "a nona", "a décima"]
MARKERS = [(25, "não"), (20, "quer dizer"), (15, "ou melhor"), (10, "digo"), (20, "na verdade"), (10, "aliás")]
FILLERS = [(25, "é"), (15, "hum"), (10, "éé"), (8, "ahn"), (8, "hã"), (14, "tipo assim"), (12, "né"), (8, "hum, é")]
NAMES = ["Ana", "Pedro", "Paulo", "João", "Maria", "Lucas", "Mariana", "Carlos", "Fernanda", "Rafael", "Juliana",
         "Bruno", "Camila", "Diego", "Larissa", "Felipe", "Beatriz", "Gustavo", "Patrícia", "Rodrigo", "Letícia",
         "Thiago", "Aline", "Marcos", "Renata", "André", "Gabriela", "Eduardo", "Vanessa", "Ricardo", "Helena",
         "Daniel", "Sofia", "Vitor", "Carla", "Leandro", "Tatiane", "Márcio", "Bianca", "Fábio", "Priscila",
         "Lu", "Rita", "Jorge", "Sérgio", "Cláudia", "Roberto", "Simone", "Igor", "Débora", "Murilo", "Natália"]
CITIES = ["Fortaleza", "Recife", "Salvador", "Natal", "São Paulo", "Rio de Janeiro", "Belo Horizonte", "Curitiba",
          "Porto Alegre", "Brasília", "Manaus", "Belém", "Goiânia", "Florianópolis", "Vitória", "Campinas",
          "Santos", "Maceió", "João Pessoa", "Teresina", "São Luís", "Aracaju", "Londrina", "Juazeiro do Norte",
          "Sobral", "Caruaru", "Uberlândia", "Joinville", "Niterói", "Cuiabá", "Campo Grande", "Palmas"]
COMMANDS = {",": "vírgula", ".": "ponto final", "?": "ponto de interrogação", "!": "ponto de exclamação",
            ":": "dois pontos", ";": "ponto e vírgula", "...": "reticências"}
FEMININE_WORDS = {"vezes", "pessoas", "horas", "semanas", "noites", "tardes", "manhãs", "mensagens", "páginas",
                  "linhas", "telas", "tabelas", "versões", "coisas", "tarefas", "contas", "vagas", "salas", "camadas",
                  "caixas", "garrafas", "fotos", "aulas", "reuniões", "unidades", "cidades", "colunas", "filas",
                  "abas", "chamadas", "parcelas", "notas", "folhas", "peças", "pizzas", "cervejas", "dúzias",
                  "pessoa", "hora", "semana", "vez", "mensagem", "página", "linha", "tela", "tabela", "versão",
                  "coisa", "tarefa", "conta", "vaga", "sala", "caixa", "garrafa", "aula", "reunião", "unidade"}
UNITS = re.compile(r"(?i)^(quilos?|quilômetros?|metros?|centímetros?|milímetros?|litros?|mililitros?|gramas?|"
                   r"kg|km|gb|mb|tb|kb|giga|gigas|megas?|polegadas?|graus?|watts?|volts?|mbps|ms|segundos?|"
                   r"minutos?|reais|dólares?|euros?|por)$")
# Acronyms that everybody knows: the recognizer sometimes writes them in
# lowercase, and rule 4 says to put them back. An unknown acronym stays as it came.
ACRONYMS = {"CPF", "CNPJ", "PDF", "RH", "API", "SQL", "TI", "CEP", "RG", "CNH", "URL", "CSV", "HTML", "CSS", "INSS",
            "IPVA", "IPTU", "FGTS", "SUS", "ONG", "TV", "PC", "USB", "VPN", "DNS", "IP", "SSH", "HTTP", "HTTPS",
            "JSON", "XML", "AWS", "PR", "QA", "UX", "UI", "MEI", "CLT", "PJ", "ENEM", "UTI", "SMS", "PIN", "ID",
            "DETRAN", "IBGE", "STF", "OAB", "CRM", "ERP", "CEO", "CTO", "SAC", "BI", "KPI", "MVP", "RAM", "SSD",
            "GPU", "CPU", "NF", "DDD", "PIX"}
BRANDS = {"WhatsApp", "GitHub", "GitLab", "YouTube", "LinkedIn", "iPhone", "PowerPoint", "JavaScript", "TypeScript",
          "PostgreSQL", "MySQL", "ChatGPT", "OpenAI", "iFood", "PayPal", "MacBook", "iPad", "TikTok", "DevOps",
          "PlayStation", "OneDrive", "SharePoint", "FaceTime", "AirPods", "BitBucket", "WordPress", "QuickBooks"}

# Swaps for self-correction: the wrong version has to be of the same class and
# the same gender as the right one, so the article and the preposition keep
# fitting.
_VERB_PAIRS = [
    ("comprar", "vender"), ("comprar", "alugar"), ("alugar", "vender"), ("ligar", "mandar mensagem"),
    ("abrir", "fechar"), ("marcar", "cancelar"), ("marcar", "desmarcar"), ("levar", "trazer"),
    ("começar", "terminar"), ("aumentar", "diminuir"), ("adicionar", "remover"), ("criar", "apagar"),
    ("instalar", "atualizar"), ("aprovar", "recusar"), ("entrar", "sair"), ("ligar", "desligar"),
    ("subir", "descer"), ("salvar", "apagar"), ("reservar", "cancelar"),
    ("confirmar", "cancelar"), ("buscar", "levar"), ("revisar", "aprovar"), ("baixar", "subir"),
    ("copiar", "mover"), ("ler", "responder"), ("enviar", "imprimir"), ("pagar", "parcelar"),
    ("emprestar", "devolver"), ("ativar", "desativar"), ("mostrar", "esconder"), ("testar", "publicar"),
    ("compra", "vende"), ("abre", "fecha"), ("liga", "manda mensagem"), ("marca", "cancela"), ("leva", "traz"),
    ("começa", "termina"), ("aumenta", "diminui"), ("adiciona", "remove"), ("cria", "apaga"),
    ("instala", "atualiza"), ("aprova", "recusa"), ("liga", "desliga"), ("sobe", "desce"), ("salva", "apaga"),
    ("reserva", "cancela"), ("confirma", "cancela"), ("copia", "move"), ("ativa", "desativa"),
    ("mostra", "esconde"), ("envia", "imprime"), ("testa", "publica"),
    # r3: in r2, the action swaps with "quer dizer" came and went between
    # training points (dev-auto-acao); more pairs give variety to the
    # corrected action. No forms that are also a common noun ("a agenda").
    ("enviar", "agendar"), ("agendar", "adiar"), ("adiar", "antecipar"), ("aceitar", "recusar"),
    ("assinar", "revisar"), ("publicar", "arquivar"), ("arquivar", "excluir"), ("bloquear", "liberar"),
    ("avisar", "lembrar"), ("trocar", "devolver"), ("guardar", "jogar fora"), ("chamar", "avisar"),
    ("adia", "antecipa"), ("aceita", "recusa"), ("assina", "revisa"), ("publica", "arquiva"),
    ("arquiva", "exclui"), ("bloqueia", "libera"), ("avisa", "lembra"), ("chama", "avisa"),
]
_GROUPS = [
    ["manhã", "tarde", "noite"], ["hoje", "amanhã"], ["carro", "ônibus", "metrô", "táxi"], ["moto", "bicicleta"],
    ["café", "chá", "suco"], ["main", "develop", "staging"], ["produção", "homologação"],
    ["praia", "piscina", "academia", "farmácia", "padaria"], ["cinema", "teatro", "shopping"],
    ["escritório", "apartamento"], ["pizza", "lasanha", "salada"], ["semana", "quinzena"],
    ["mercado", "açougue"], ["frango", "peixe"], ["vermelho", "azul", "verde", "preto"],
    MONTHS,
]
_NUM_M = ["dois", "três", "quatro", "cinco", "seis", "sete", "oito", "nove", "dez"]
_NUM_F = ["duas", "três", "quatro", "cinco", "seis", "sete", "oito", "nove", "dez"]
ALTERNATIVES = {}
for _a, _b in _VERB_PAIRS:
    ALTERNATIVES.setdefault(_a, []).append(_b)
    ALTERNATIVES.setdefault(_b, []).append(_a)
for _g in _GROUPS:
    for _w in _g:
        ALTERNATIVES.setdefault(_w, []).extend(x for x in _g if x != _w)

# Self-correction marks inside the text, swapped for the speech at the end
# (private-use characters: neither a word nor punctuation for any step).
_M1, _M2 = "\ue001", "\ue002"


def _strip_accents(s):
    return "".join(c for c in unicodedata.normalize("NFD", s) if unicodedata.category(c) != "Mn")


def weighted_choice(rng, pairs):
    """Picks a value from (weight, value) pairs."""
    total = sum(p for p, _ in pairs)
    x = rng.uniform(0, total)
    for p, v in pairs:
        x -= p
        if x <= 0:
            return v
    return pairs[-1][1]


def _next_is_feminine(rest):
    m = re.match(r"\s*([\wÀ-ÿ]+)", rest)
    if not m:
        return False
    w = m.group(1).lower()
    if w in ("de", "do", "da", "e", "a", "o"):
        return False
    return (w in FEMININE_WORDS or w.endswith(("ção", "ções", "são", "sões", "dade", "dades", "agem", "agens"))
            or (w.endswith(("a", "as")) and not w.endswith(("ema", "emas", "ama", "amas", "dia", "dias", "mapa",
                                                             "mapas", "eta", "etas"))))


def spelled_out(n, feminine=False):
    s = num2words(n, lang="pt_BR").replace(",", "")
    if feminine:
        s = re.sub(r"\bdois\b", "duas", s)
        s = re.sub(r"\bum\b(?!\s+(mil|milhão|milhões))", "uma", s)
        s = re.sub(r"\b(duz|trez|quatroc|quinh|seisc|setec|oitoc|novec)entos\b", r"\1entas", s)
    return s


def _digit_words(s, rng, half=True):
    names = ["zero", "um", "dois", "três", "quatro", "cinco", "seis", "sete", "oito", "nove"]
    out = []
    for c in s:
        if c.isdigit():
            out.append("meia" if (c == "6" and half and rng.random() < 0.5) else names[int(c)])
    return " ".join(out)


def _same_case(model, word):
    return word[:1].upper() + word[1:] if model[:1].isupper() else word


# ------------------------------------------------------------------ numbers
def _time_of_day(h, m, rng):
    h, m = int(h), int(m or 0)
    if not (0 <= h <= 23 and 0 <= m <= 59):
        return None
    if h == 12 and m in (0, 30) and rng.random() < 0.7:
        return "meio-dia" + (" e meia" if m == 30 else "")
    if rng.random() < 0.35:  # 24-hour clock
        base = "catorze" if h == 14 and rng.random() < 0.5 else spelled_out(h, feminine=True)
        if m == 0:
            return base + (" horas" if h != 1 else " hora")
        return base + " e " + spelled_out(m)
    h12 = h - 12 if h > 12 else h
    if h < 12:
        period = "da manhã" if h >= 5 else "da madrugada"
    elif h == 12:
        period = ""
    elif h < 18 or (h == 18 and rng.random() < 0.5):
        period = "da tarde"
    else:
        period = "da noite"
    base = spelled_out(h12, feminine=True)
    if m == 0:
        txt = base + ("" if rng.random() < 0.6 else (" hora" if h12 == 1 else " horas"))
    elif m == 30 and rng.random() < 0.6:
        txt = base + " e meia"
    else:
        txt = base + " e " + spelled_out(m)
    if 5 <= h < 12 and rng.random() < 0.2:
        period = ""  # "nove e meia" with no period, when the hour is in the morning
    return (txt + " " + period).strip()


def _date(d, m, y, rng):
    d, m = int(d), int(m)
    if not (1 <= d <= 31 and 1 <= m <= 12):
        return None
    day = "primeiro" if d == 1 and rng.random() < 0.7 else spelled_out(d)
    s = f"{day} de {MONTHS[m - 1]}"
    if y:
        s += " de " + spelled_out(int(y))
    return s


def _money(whole, cents):
    v = int(whole.replace(".", ""))
    s = (spelled_out(v) + (" real" if v == 1 else " reais")) if v else ""
    if cents and int(cents):
        c = int(cents)
        s = (s + " e " if s else "") + spelled_out(c) + (" centavo" if c == 1 else " centavos")
    return s or "zero reais"


def _decimal(txt, rng):
    if "," in txt:
        a, b = txt.split(",", 1)
        if b == "5" and rng.random() < 0.4:
            return spelled_out(int(a)) + " e meio"
        if len(b) > 2:
            return spelled_out(int(a)) + " vírgula " + " ".join(spelled_out(int(c)) for c in b)
        return spelled_out(int(a)) + " vírgula " + spelled_out(int(b))
    return spelled_out(int(txt.replace(".", "")))


# Order matters: the most specific first. Each pattern returns the spoken form,
# or the form in digits that a recognizer would return (ctx["digits"]).
_PATTERNS = []


def _pattern(rx):
    def register(f):
        _PATTERNS.append((re.compile(rx), f))
        return f
    return register


def _asr(ctx, rng):
    return rng.random() < ctx["digits"]


@_pattern(r"[\w.+-]+@[\w-]+(?:\.[\w-]+)+")
def _email(m, rng, ctx):
    local, domain = m.group(0).split("@", 1)
    local = local.replace(".", " ponto ").replace("_", " underline ").replace("-", " hífen ")
    return f"{local} arroba {domain.replace('.', ' ponto ')}"


@_pattern(r"\b(?:https?://)?(?:www\.)?[a-z0-9-]+(?:\.[a-z0-9-]+)*\.(?:com|br|org|net|io|dev|gov|edu|app)(?:\.br)?"
          r"(?:/[\w./?=&%-]*)?")
def _site(m, rng, ctx):
    t = m.group(0)
    if "/" in t.split("//", 1)[-1] or rng.random() < 0.4:
        return t  # an address with a path stays the way the recognizer wrote it
    return re.sub(r"^https?://", "", t).replace(".", " ponto ")


@_pattern(r"\b[\w-]+\.(?:json|ya?ml|xml|txt|md|py|java|js|ts|tsx|jsx|cpp|hpp|h|c|go|rs|kt|properties|sql|csv|"
          r"xlsx|xls|pdf|docx?|pptx|png|jpe?g|svg|sh|env|log|conf|ini|toml|gradle|html|css|scss|lock|zip|tar|gz|"
          r"apk|exe|qml|vue|rb|php|dart)\b")
def _file(m, rng, ctx):
    t = m.group(0)
    if rng.random() < 0.3:
        return t
    name, ext = t.rsplit(".", 1)
    return f"{name} ponto {ext}"


@_pattern(r"\((\d{2})\) ?(\d{4,5})-(\d{4})")
def _phone(m, rng, ctx):
    if _asr(ctx, rng):
        return rng.choice([f"{m.group(1)} {m.group(2)}-{m.group(3)}", f"{m.group(1)} {m.group(2)}{m.group(3)}",
                           f"{m.group(1)}{m.group(2)}{m.group(3)}", m.group(0)])
    area_code = spelled_out(int(m.group(1))) if rng.random() < 0.6 else _digit_words(m.group(1), rng)
    return f"{area_code} {_digit_words(m.group(2), rng)} {_digit_words(m.group(3), rng)}"


@_pattern(r"R\$ (\d+(?:,\d+)?) (mil|milhão|milhões|bilhão|bilhões)\b")
def _big_reais(m, rng, ctx):
    num, unit = m.group(1), m.group(2)
    if _asr(ctx, rng):
        return m.group(0) if rng.random() < 0.6 else f"{num} {unit} de reais".replace("mil de reais", "mil reais")
    de = " reais" if unit == "mil" else " de reais"
    if num.endswith(",5") and rng.random() < 0.6:
        whole = spelled_out(int(num[:-2]))
        return f"{whole} {unit} e quinhentos reais" if unit == "mil" else f"{whole} {unit} e meio{de}"
    return f"{_decimal(num, rng)} {unit}{de}"


@_pattern(r"R\$ (\d{1,3}(?:\.\d{3})*|\d+)(?:,(\d{2}))?(?! ?(?:mil|milh|bilh))")
def _reais(m, rng, ctx):
    if _asr(ctx, rng):
        if rng.random() < 0.5:
            return m.group(0)
        s = m.group(1).replace(".", "") + " reais"
        return s + (f" e {m.group(2)} centavos" if m.group(2) and int(m.group(2)) else "")
    return _money(m.group(1), m.group(2))


@_pattern(r"(\d+(?:,\d+)?)%")
def _percent(m, rng, ctx):
    if _asr(ctx, rng):
        return m.group(0) if rng.random() < 0.7 else m.group(1) + " por cento"
    return _decimal(m.group(1), rng) + " por cento"


@_pattern(r"\bde (\d{2})/(\d{2}) a (\d{2})/(\d{2})\b")
def _date_range(m, rng, ctx):
    d1, m1, d2, m2 = m.groups()
    if not (1 <= int(m1) <= 12 and 1 <= int(m2) <= 12):
        return None
    if _asr(ctx, rng):
        if m1 == m2:
            return f"de {int(d1)} a {int(d2)} de {MONTHS[int(m1) - 1]}"
        return f"de {int(d1)} de {MONTHS[int(m1) - 1]} a {int(d2)} de {MONTHS[int(m2) - 1]}"
    if m1 == m2 and rng.random() < 0.6:
        return f"de {spelled_out(int(d1))} a {spelled_out(int(d2))} de {MONTHS[int(m1) - 1]}"
    a, b = _date(d1, m1, None, rng), _date(d2, m2, None, rng)
    return f"de {a} a {b}" if a and b else None


@_pattern(r"\b(\d{2})/(\d{2})(?:/(\d{4}))?\b")
def _date_match(m, rng, ctx):
    if _asr(ctx, rng) and 1 <= int(m.group(2)) <= 12:
        if rng.random() < 0.2:
            return m.group(0)
        s = f"{int(m.group(1))} de {MONTHS[int(m.group(2)) - 1]}"
        return s + (f" de {m.group(3)}" if m.group(3) else "")
    return _date(m.group(1), m.group(2), m.group(3), rng)


@_pattern(r"\b(\d{1,2})h(\d{2})?\b")
def _time_match(m, rng, ctx):
    if _asr(ctx, rng):
        h, mi = m.group(1), m.group(2)
        return rng.choice([m.group(0), f"{h}:{mi or '00'}", f"{h} horas" if not mi else f"{h}:{mi}"])
    return _time_of_day(m.group(1), m.group(2), rng)


@_pattern(r"(?i)\b(?<=vers[ãa]o )v?\d+(?:\.\d+)+\b|\bv\d+(?:\.\d+)+\b|\b\d+\.\d{1,2}(?:\.\d+)+\b|"
          r"(?<=[A-Za-z] )\d+\.\d{1,2}\b(?!\.\d{3})")
def _version(m, rng, ctx):
    if _asr(ctx, rng):
        return m.group(0)
    t = m.group(0).lstrip("vV")
    return " ponto ".join(spelled_out(int(p)) for p in t.split("."))


@_pattern(r"\b[A-Z]{3}\d[A-Z0-9]\d{2}\b")
def _plate(m, rng, ctx):
    t = m.group(0)
    if _asr(ctx, rng):
        return t
    return " ".join(c.lower() if c.isalpha() else _digit_words(c, rng, half=False) for c in t)


@_pattern(r"(?<![\w.,/-])\d{6,}(?![\w.,/-])")
def _document_number(m, rng, ctx):
    if _asr(ctx, rng):
        return m.group(0)
    return _digit_words(m.group(0), rng, half=False)


@_pattern(r"(?<![\w.,/$-])\d{1,3}(?:\.\d{3})+(?![\w.,/-]|,\d)|(?<![\w.,/$-])\d+(?:,\d+)?(?![\w./-]|,\d)")
def _number(m, rng, ctx):
    t = m.group(0)
    if _asr(ctx, rng):
        return t
    rest = ctx["text"][m.end():]
    if "," in t:
        return _decimal(t, rng)
    v = int(t.replace(".", ""))
    if v > 10**7:
        return _digit_words(t, rng, half=False)
    return spelled_out(v, feminine=_next_is_feminine(rest))


def verbalize(span, rng, digits=0.0):
    """Swaps the written form of numbers and addresses for the spoken one, in a span of text.

    digits: chance of each value staying in digits, as Whisper returns it.
    """
    out, i = [], 0
    ctx = {"text": span, "digits": digits}
    # Scans left to right; at each position the first pattern in the list that
    # matches there wins.
    found = []
    for order, (rx, f) in enumerate(_PATTERNS):
        for m in rx.finditer(span):
            found.append((m.start(), order, -len(m.group(0)), m, f))
    found.sort(key=lambda x: (x[0], x[1], x[2]))
    for start, _, _, m, f in found:
        if start < i:
            continue
        spoken = f(m, rng, ctx)
        if spoken is None:
            continue
        out.append(span[i:start])
        out.append(spoken)
        i = m.end()
    out.append(span[i:])
    return "".join(out)


# ------------------------------------------------------- normalized clean text
_PROTECTED = re.compile(
    r"[\w.+-]+@[\w-]+(?:\.[\w-]+)+|https?://\S+|\b[\w-]+\.[a-z]{2,5}\b|"  # e-mail, site, file
    r"\b[a-z]+[A-Z]\w*\b|\b\w+_\w+\b|(?<!\w)--?[a-z][\w-]*|"  # camelCase, snake_case, flags
    r"\b(?:git|npm|yarn|pnpm|docker|kubectl|mvn|gradle|pip|python3?|node|cargo|make|cmake|ssh|curl|sudo|"
    r"systemctl|ls|cd|cat|grep)\b(?: [\w./:=@-]+)*")


def _redraw_values(t, rng):
    """Replaces values that the generator copied from the rules' examples."""
    def phone(m):
        area_code = rng.choice(["11", "21", "31", "41", "51", "61", "71", "81", "85", "88", "91", "98", "27", "48",
                                "62"])
        return f"({area_code}) 9{rng.randint(1000, 9999)}-{rng.randint(0, 9999):04d}"
    t = re.sub(r"\(\d{2}\) ?\d{4,5}-\d{4}", phone, t)
    t = re.sub(r"\b22/10/2026\b", lambda m: f"{rng.randint(1, 28):02d}/{rng.randint(1, 12):02d}/"
               f"{rng.choice([2025, 2026, 2027])}", t)
    t = re.sub(r"\b0(\d)h", r"\1h", t)
    # Rule 7 asks for "14h", and the generator writes "17h00" in ~1.5% of the
    # texts: r1 learned it and wrote "às 17h00" in the long dictation.
    return re.sub(r"\b(\d{1,2})h00\b", r"\1h", t)


def normalize_clean(t, rng=None):
    """Adjusts the clean text to the conventions that the speech can determine."""
    if rng is not None:
        t = _redraw_values(t, rng)
    # List items: no final period and a lowercase initial (the prompt's example).
    lines = []
    for ln in t.split("\n"):
        m = re.match(r"^(- |\d+\. )(.*)$", ln)
        if m:
            item = m.group(2).rstrip(" .;")
            if item[:1].isupper() and len(item) > 1 and item[1:2].islower():
                first = item.split(" ", 1)[0]
                if not re.search(r"(?<![.:!?\n-] )\b" + re.escape(first) + r"\b", t.replace(ln, "")):
                    item = item[0].lower() + item[1:]
            ln = m.group(1) + item
        lines.append(ln.rstrip())
    t = "\n".join(lines)
    # A number from zero to ten in a plain sentence is spelled out (rule 7),
    # outside lists, measurements, versions and code.
    parts = []
    for ln in t.split("\n"):
        if re.match(r"^(- |\d+\. )", ln):
            parts.append(ln)
            continue
        protected = [(m.start(), m.end()) for m in _PROTECTED.finditer(ln)]
        new, last = [], 0
        for m in re.finditer(r"(?<![\w.,/$-])(\d|10)(?![\w.,/%-]|h\b|,\d)", ln):
            if any(x <= m.start() < y for x, y in protected):
                continue
            new.append(ln[last:m.start()])
            new.append(_zero_to_ten(ln, m))
            last = m.end()
        new.append(ln[last:])
        parts.append("".join(new))
    return "\n".join(parts)


def _zero_to_ten(ln, m):
    before = ln[max(0, m.start() - 12):m.start()]
    after = ln[m.end():m.end() + 14]
    next_word = re.match(r"\s*([\wÀ-ÿ%]+)", after)
    if re.search(r"(?i)(vers[ãa]o|\bv|java|python|node|windows|iphone|ios|android|php|\.net|top|nível|fase|sprint|"
                 r"item|passo|capítulo|artigo|página|seção|sala|andar|turma|ano|lote|tela|etapa|parte|nota|número|"
                 r"nº|dia|n\.)\s*$", before):
        return m.group(0)
    if next_word and UNITS.match(next_word.group(1)):
        return m.group(0)
    if re.match(r"[.,:/h%-]\d|h\b|%", after) or re.search(r"[\d.,/$-]$", before):
        return m.group(0)
    return spelled_out(int(m.group(1)), feminine=_next_is_feminine(after))


def _join_paragraphs(t):
    lines = t.split("\n")
    out = []
    for ln in lines:
        if not ln.strip():
            continue
        if re.match(r"^(- |\d+\. )", ln) or (out and re.match(r"^(- |\d+\. )", out[-1])):
            out.append(ln)
        elif out and not out[-1].endswith(":"):
            end = "" if re.search(r"[.?!]$", out[-1].rstrip()) else "."
            out[-1] = out[-1].rstrip() + end + " " + ln.strip()
        else:
            out.append(ln)
    return "\n".join(out)


# ---------------------------------------------------------------- punctuation
def _strip_hard_marks(t):
    """With no spoken command, quotes and parentheses cannot come back: they go from both sides."""
    # Parentheses with words become commas; a phone number's area code stays.
    t = re.sub(r'\s*\(([^()\n]*[A-Za-zÀ-ÿ][^()\n]{0,119})\)', r', \1,', t)
    t = t.replace('"', "")
    t = re.sub(r"(?<![A-Za-zÀ-ÿ])'|'(?![A-Za-zÀ-ÿ])", "", t)
    t = re.sub(r",\s*([.?!;:])", r"\1", t)
    t = re.sub(r",\s*,", ",", t)
    t = re.sub(r",(?=[^\s\d])", ", ", t)  # never between digits (R$ 1.250,90)
    t = re.sub(r"\s+,", ",", t)
    t = re.sub(r"^,\s*|(?<=\n),\s*", "", t)
    return t


def _speak_punctuation(t, mode, rng, command_prob):
    """Applies the punctuation mode to the text that is already verbalized."""
    toks = re.findall(r"\.\.\.|[,.?!:;\"()]|\n\n|\n|[^\s,.?!:;\"()]+(?:[.:][^\s,.?!:;\"()]+)*|\s+", t)
    out = []
    quotes_open = False
    for tok in toks:
        if tok.isspace() and "\n" not in tok:
            out.append(" ")
            continue
        if tok in ("\n", "\n\n"):
            if mode == "commands":
                out.append(" nova linha " if tok == "\n" else " novo parágrafo ")
            else:
                out.append(" ")
            continue
        if tok in COMMANDS or tok in ('"', "(", ")"):
            hard = tok in ('"', "(", ")", "!", "...", ";")
            say = mode == "commands" and (hard or rng.random() < command_prob)
            if mode == "mixed" and tok in (",", ".", "?") and rng.random() < command_prob:
                say = True
            if say:
                if tok == '"':
                    out.append(" fecha aspas " if quotes_open else " abre aspas ")
                    quotes_open = not quotes_open
                elif tok == "(":
                    out.append(" abre parênteses ")
                elif tok == ")":
                    out.append(" fecha parênteses ")
                else:
                    out.append(" " + COMMANDS[tok] + " ")
            elif mode in ("asr", "mixed") and tok in (".", "?", ",", "!", ":", "..."):
                keep = {".": 0.85, "?": 0.75, "!": 0.5, ",": 0.6, ":": 0.4, "...": 0.3}[tok]
                out.append(tok if rng.random() < keep else " ")
            else:
                out.append(" ")
            continue
        out.append(tok)
    s = "".join(out)
    s = re.sub(r"[ \t]+", " ", s)
    s = re.sub(r" ([,.?!:])", r"\1", s)
    return s.strip()


def _wrong_punctuation(s, rng):
    """Whisper sometimes puts a period or comma at a pause in the middle of the sentence."""
    words = s.split(" ")
    if len(words) < 6:
        return s
    i = rng.randrange(2, len(words) - 2)
    w = words[i]
    if not re.fullmatch(r"[a-zà-ÿ]+", w) or not re.fullmatch(r"[a-zà-ÿ]+", words[i + 1]):
        return s
    if rng.random() < 0.5:
        words[i] = w + "."
        words[i + 1] = words[i + 1][:1].upper() + words[i + 1][1:]
    else:
        words[i] = w + ","
    return " ".join(words)


def _lowercase(s, rng, keep_names):
    def f(m):
        w = m.group(0)
        if w in BRANDS:
            return w if rng.random() < 0.6 else w.lower()
        if re.search(r"[a-z][A-Z]|_|\d", w):  # code, camelCase, version
            return w
        if w.isupper() and len(w) > 1:
            return w.lower() if w in ACRONYMS and rng.random() < 0.5 else w
        before = s[:m.start()].rstrip(" " + _M1 + _M2)
        if keep_names and w[:1].isupper() and before and not before.endswith((".", "?", "!", ":", "\n")):
            return w
        return w.lower()
    return re.sub(r"[\wÀ-ÿ]+", f, s)


# -------------------------------------------------------------- speech noise
def _add_fillers(s, rng, n):
    words = s.split(" ")
    for _ in range(n):
        if len(words) < 3:
            break
        filler = weighted_choice(rng, FILLERS)
        free = [i for i in range(len(words))
                if (i == 0 or _free(words[i - 1])) and _free(words[i])
                and not (filler.endswith("é") and "é" in (words[i - 1].lower().strip(",.?") if i else "",
                                                          words[i].lower().strip(",.?")))]
        if not free:
            break
        pos = rng.choice(free)
        if filler == "né" and rng.random() < 0.6:
            # "né" usually closes a sentence
            ends = [i for i, w in enumerate(words) if re.fullmatch(r"[a-zà-ÿA-ZÀ-Ý]+[.?,]", w)]
            if ends:
                i = rng.choice(ends)
                w = words[i]
                words[i] = w[:-1] + ", né" + w[-1]
                continue
        if filler == "é":
            if pos > 0 and not words[pos - 1].endswith((",", ".", "?")):
                words[pos - 1] += ","
            words.insert(pos, "é,")
        elif rng.random() < 0.5 and pos > 0:
            words.insert(pos, filler + ",")
        else:
            words.insert(pos, filler)
    return " ".join(words)


_SHORT_WORDS = {"o", "a", "os", "as", "de", "do", "da", "eu", "que", "no", "na", "pra", "se", "em", "com", "isso",
                "ele", "ela"}
_SPOKEN_NUMBERS = {"um", "uma", "dois", "duas", "três", "quatro", "cinco", "seis", "sete", "oito", "nove", "dez",
                   "vinte", "trinta", "quarenta", "cinquenta", "cem", "cento", "mil", "e", "meia", "meio"}
# Spoken-command words and spelled-out code: repeating one of them or putting a
# hesitation in the middle would leave the label ambiguous ("ponto properties
# ponto properties", "vinte é por cento").
_UNTOUCHABLE = _SPOKEN_NUMBERS | {
    "vírgula", "ponto", "final", "pontos", "nova", "linha", "novo", "parágrafo", "interrogação", "exclamação",
    "abre", "fecha", "aspas", "parênteses", "reticências", "arroba", "underline", "hífen", "barra", "por",
    "cento", "reais", "real", "centavos", "horas", "hora", "onze", "doze", "treze", "catorze", "quatorze",
    "quinze", "dezesseis", "dezessete", "dezoito", "dezenove", "sessenta", "setenta", "oitenta", "noventa",
    "duzentos", "trezentos", "quatrocentos", "quinhentos", "seiscentos", "setecentos", "oitocentos",
    "novecentos", "milhão", "milhões", "primeiro", "segundo", "terceiro", "quarto", "quinto", "primeira",
    "segunda", "terceira"}


def _free(w):
    return bool(re.fullmatch(r"[a-zà-ÿA-ZÀ-Ý]+[,.?]?", w)) and w.lower().strip(",.?") not in _UNTOUCHABLE


_EMPHASIS = {"muito", "muita", "nunca", "sempre", "bem", "super", "demais", "mesmo", "sim", "não", "nada", "tudo",
             "jamais", "bastante", "tão", "logo", "já", "agora", "rápido", "devagar", "obrigado", "obrigada"}


def _stutter(s, rng):
    words = s.split(" ")
    if rng.random() < 0.5 and len(words) > 4:
        i = rng.randrange(0, len(words) - 2)
        pair = words[i:i + 2]
        # An emphasis word that is repeated stays in the text ("muito, muito
        # obrigado"): the stutter must not teach the model to delete it.
        if all(re.fullmatch(r"[a-zà-ÿA-ZÀ-Ý]+", w) and w.lower() not in _UNTOUCHABLE and w.lower() not in _EMPHASIS
               for w in pair):
            sep = ", " if rng.random() < 0.3 else " "
            return " ".join(words[:i]) + (" " if i else "") + " ".join(pair) + sep + " ".join(words[i:])
    idx = [i for i, w in enumerate(words) if w.lower() in _SHORT_WORDS]
    if idx:
        i = rng.choice(idx)
        words.insert(i, words[i] + ("," if rng.random() < 0.3 else ""))
    return " ".join(words)


# ----------------------------------------------------------- self-corrections
def _other_value(tok, rest, rng):
    """A wrong version of the same kind and gender as tok, or None."""
    m = re.fullmatch(r"(\d{1,2})h(\d{2})?", tok)
    if m:
        h = (int(m.group(1)) + rng.choice([-2, -1, 1, 2, 3])) % 24
        return f"{h or 12}h" + (m.group(2) or "")
    m = re.fullmatch(r"(\d{2})/(\d{2})(/\d{4})?", tok)
    if m:
        d = min(28, max(1, int(m.group(1)) + rng.choice([-3, -2, -1, 1, 2, 5])))
        return f"{d:02d}/{m.group(2)}" + (m.group(3) or "")
    m = re.fullmatch(r"R\$ ([\d.]+)(,\d{2})?", tok)
    if m:
        v = int(m.group(1).replace(".", ""))
        w = max(1, int(v * rng.choice([0.5, 0.8, 1.2, 1.5, 2])))
        return "R$ " + f"{w:,}".replace(",", ".")
    m = re.fullmatch(r"(\d+)%", tok)
    if m:
        return f"{max(1, int(m.group(1)) + rng.choice([-5, -2, 2, 5, 10]))}%"
    if re.fullmatch(r"\d{1,4}", tok):
        v = int(tok)
        return str(max(0, v + rng.choice([-2, -1, 1, 2, 10])) if v > 2 else v + rng.choice([1, 2, 3]))
    low = tok.lower()
    if low in _NUM_M or low in _NUM_F:
        table = _NUM_F if (low in _NUM_F and low not in _NUM_M) or _next_is_feminine(rest) else _NUM_M
        return _same_case(tok, rng.choice([x for x in table if x != low]))
    for d in WEEKDAYS:
        if low.startswith(d):
            return _same_case(tok, rng.choice([x for x in WEEKDAYS[:5] if x != d]) + tok[len(d):]) \
                if tok[len(d):] else _same_case(tok, rng.choice([x for x in WEEKDAYS if x != d]))
    if tok in NAMES:
        return rng.choice([n for n in NAMES if n != tok])
    if tok in CITIES:
        return rng.choice([c for c in CITIES if c != tok])
    if low in ALTERNATIVES:
        return _same_case(tok, rng.choice(ALTERNATIVES[low]))
    return None


def _alternatives_rx():
    keys = sorted(ALTERNATIVES, key=len, reverse=True)
    return "|".join(re.escape(k) for k in keys)


_SLOT = re.compile(
    r"R\$ \d{1,3}(?:\.\d{3})*(?:,\d{2})?(?! ?(?:mil|milh|bilh))|\b\d{1,2}h(?:\d{2})?\b|\b\d{2}/\d{2}(?:/\d{4})?\b|\b\d+%|"
    r"\b(?:segunda|terça|quarta|quinta|sexta)(?:-feira)?\b|\bsábado\b|\bdomingo\b|"
    r"\b(?:" + "|".join(sorted((re.escape(n) for n in NAMES + CITIES), key=len, reverse=True)) + r")\b|"
    r"(?i:\b(?:" + _alternatives_rx() + r"|" + "|".join(_NUM_M + _NUM_F[:1]) + r")\b)|"
    r"(?<![\w.,/$-])\d{1,4}(?![\w.,/%-]|h\b)")
_PREP = re.compile(r"(?i)\b(pra|para|pro|na|no|em|às|as|os|de|da|do|dia|até|com|o|a|à|ao|por|pela|pelo|um|uma)\s+$")
_FUNCTION_WORDS = {"se", "que", "e", "o", "a", "os", "as", "um", "uma", "de", "do", "da", "em", "no", "na", "pra",
                   "para", "por", "com", "pro", "ao", "à", "mas", "ou", "quando", "como"}
_SUBJECT = re.compile(r"(?i)^(eu|a gente|ele|ela|nós|você|vocês|eles|elas)\s+")


def insert_correction(clean, rng):
    """Makes the person say a wrong version before the right one (rule 2 in reverse).

    The swap is of a value, a day, a name, a place, an action or a word of the
    same class; the restart goes from the word itself (with its preposition)
    or from the start of the clause ("quero comprar uma casa, na verdade,
    quero alugar uma casa na praia"). Returns (text with the correction mark,
    info) or (None, None).
    """
    lines = clean.split("\n")
    cand = []
    for li, ln in enumerate(lines):
        if re.match(r"^(- |\d+\. )", ln) or ln.rstrip().endswith(":"):
            continue
        protected = [(m.start(), m.end()) for m in _PROTECTED.finditer(ln)]
        for m in _SLOT.finditer(ln):
            if any(a <= m.start() < b for a, b in protected):
                continue
            cand.append((li, m))
    rng.shuffle(cand)
    if rng.random() < 0.4:
        # Numbers dominate the texts: in r1, 52% of the self-corrections were
        # of a number and only 34 of 5,601 swapped an action with "quer dizer"
        # ("cancela o pedido, quer dizer, pausa o pedido"). Here the action or
        # word of the same class comes first.
        cand.sort(key=lambda c: c[1].group(0).lower() not in ALTERNATIVES)
    for li, m in cand:
        ln = lines[li]
        wrong = _other_value(m.group(0), ln[m.end():], rng)
        if not wrong or wrong.lower() == m.group(0).lower():
            continue
        start = max([0] + [x.end() for x in re.finditer(r"[.?!:;,]\s+", ln[:m.start()])])
        kind = "value"
        r = m.start()
        prep = _PREP.search(ln[start:m.start()])
        if prep:
            r = start + prep.start()
        span = ln[start:m.start()]
        if rng.random() < 0.45 and 1 <= len(span.split()) <= 8 and not re.search(r"\d", span):
            kind = "span"
            r = start
            subject = _SUBJECT.match(span)
            if subject and rng.random() < 0.6:
                r = start + subject.end()
        k = rng.choice([0, 0, 0, 1, 2] if kind == "value" else [0, 1, 2, 3, 12])
        tail = re.match(r"(?:\s+[\wÀ-ÿ$%/-]+){0," + str(k) + "}", ln[m.end():]).group(0)
        extra = None
        if kind == "span" and tail and rng.random() < 0.6:
            # The whole repeated sentence may swap more than one value ("oito
            # gigas e dois núcleos, quer dizer, dezesseis gigas e quatro núcleos").
            for m2 in _SLOT.finditer(tail):
                other = _other_value(m2.group(0), tail[m2.end():], rng)
                if other and other.lower() != m2.group(0).lower():
                    tail = tail[:m2.start()] + other + tail[m2.end():]
                    extra = (m2.group(0), other)
                    break
        wrong_span = ln[r:m.start()] + wrong + tail
        right = ln[r:]
        marker = weighted_choice(rng, MARKERS)
        elliptical = False
        words = ln[r:m.start()].split()
        if kind == "span" and marker in ("na verdade", "quer dizer", "ou melhor") and len(words) >= 4 \
                and rng.random() < 0.35:
            # Elliptical restart: the person repeats only the beginning and the
            # preposition ("vou abrir o chamado pra infra. Na verdade, vou abrir
            # pra segurança"), and the clean text joins the two parts.
            keep_words = words[:rng.choice([1, 2])]
            if keep_words[0].lower() in _FUNCTION_WORDS:
                keep_words = words[:2]
            trailing_prep = [words[-1]] if _PREP.search(words[-1] + " ") else []
            if len(keep_words) + len(trailing_prep) < len(words) and keep_words[-1].lower() not in _FUNCTION_WORDS:
                right = " ".join(keep_words + trailing_prep) + " " + ln[m.start():]
                elliptical = True
        if r == 0 or ln[:r].rstrip().endswith((".", "?", "!")):
            # The restart is not a sentence start: it loses the capital letter, except a name.
            first = right.split(" ", 1)[0]
            if first not in NAMES and first not in CITIES and not first.isupper():
                right = right[:1].lower() + right[1:]
        lines[li] = ln[:r] + wrong_span + f" {_M1}{marker}{_M2} " + right
        return "\n".join(lines), {"type": kind + (" elliptical" if elliptical else "") + (" double" if extra else ""),
                                  "right": m.group(0), "wrong": wrong, "marker": marker}
    return None, None


def _expand_corrections(s, rng, mode):
    def f(m):
        marker = m.group(1)
        if mode in ("none", "commands"):
            return " " + marker + " "
        x = rng.random()
        if x < 0.5:
            return ", " + marker + ", "
        if x < 0.7:
            return " " + marker + ", "
        if x < 0.85 and marker in ("na verdade", "aliás", "quer dizer", "ou melhor"):
            return ". " + marker[:1].upper() + marker[1:] + ", "
        return ", " + marker + " "
    s = re.sub(r"[\s,]*" + _M1 + r"([^" + _M2 + r"]*)" + _M2 + r"[\s,]*", f, s)
    return s


# --------------------------------------------------------------- homophones
def homophones(clean, rng):
    """Mistakes the recognizer makes and the context gives away (rule 5).

    Each swap only happens where the clean text has the right word in a context
    that gives it away; the high chance makes up for how rare these words are.
    """
    swaps = []
    spoken = clean

    def one(rx, new, name, chance=0.7, flags=0):
        nonlocal spoken
        m = re.search(rx, spoken, flags)
        if m and rng.random() < chance:
            text = m.expand(new) if "\\" in new else new
            spoken = spoken[:m.start()] + text + spoken[m.end():]
            swaps.append(name)

    # "mas" and "mais" sound the same in a good part of Brazil.
    one(r"(?<=, )mas\b|(?<=\. )Mas\b", "mais", "mas→mais", 0.85)
    one(r"\bmais (?=tarde|cedo|rápido|devagar|barato|caro|um|uma|perto|longe|tempo|vezes)", "mas ", "mais→mas", 0.5)
    one(r"\bconserto\b", "concerto", "conserto→concerto", 0.8)
    one(r"\bconsertar\b", "concertar", "consertar→concertar", 0.8)
    one(r"\bconcerto (?=d[aoe] |no |na |sinfônico|de música)", "conserto ", "concerto→conserto", 0.8)
    one(r"\bhá (?=(\w+ )?(dias?|anos?|meses|mês|semanas?|horas?|minutos?|tempos?|muito tempo|pouco)\b)", "a ",
        "há→a")
    one(r"\bdaqui a (?=\w)", "daqui há ", "a→há")
    one(r"(?:^|(?<=[.!?] ))Por que\b(?=[^?\n]*\?)", "Porque", "por que→porque", 0.6)
    one(r"(?<=[a-zà-ÿ] )porque (?=[a-zà-ÿ])", "por que ", "porque→por que", 0.4)
    one(r"\bsessão (?=de (cinema|terapia|fotos|treino|massagem|fisioterapia)|do (filme|cinema)|da (tarde|noite))",
        "seção ", "sessão→seção", 0.8)
    one(r"\bseção (?=d[eoa] |de esportes|do jornal|do site|do documento|do manual)", "sessão ", "seção→sessão", 0.8)
    one(r"\btraz (?=o |a |os |as |um |uma )", "trás ", "traz→trás", 0.4)
    return spoken, swaps


# ----------------------------------------------------- vocabulary and rules
def misspell(term, rng):
    """A plausible wrong spelling for a term (the way a recognizer would get it wrong)."""
    t = term
    if t.isupper() and len(t) >= 3 and rng.random() < 0.5:
        cut = rng.randint(1, min(2, len(t) - 2))
        head, tail = t[:cut], t[cut:]
        if rng.random() < 0.4 and len(tail) > 2 and tail[0] in "AEIOU":
            tail = tail[1:]
        elif rng.random() < 0.3 and len(head) > 1 and head[-1] in "AEIOU":
            head = head[:-1]
        return (head + rng.choice([" ", " ", ""]) + tail).lower()
    s = _strip_accents(t).lower() if rng.random() < 0.6 else t.lower()
    swaps = [("ss", "ç"), ("ç", "ss"), ("s", "z"), ("z", "s"), ("ch", "x"), ("x", "ch"), ("qu", "k"),
             ("w", "u"), ("y", "i"), ("ph", "f"), ("th", "t"), ("e", "i"), ("o", "u"), ("ge", "gi"),
             ("k", "c"), ("l", "u"), ("ll", "l"), ("tt", "t"), ("h", ""), (" ", "")]
    rng.shuffle(swaps)
    done = 0
    for a, b in swaps:
        if a in s and done < 2:
            i = s.find(a) if rng.random() < 0.5 else s.rfind(a)
            if (a, b) == ("l", "u") and i + 1 < len(s) and s[i + 1] in "aeiouáéíóúâêôãõy":
                continue
            s = s[:i] + b + s[i + len(a):]
            done += 1
    if s.replace(" ", "") == t.lower().replace(" ", "") or not s.strip():
        s = s + ("i" if not s.endswith("i") else "e")
    return s


_TERM = re.compile(r"\b(?:[A-Z]{3,}\d*|[A-Z][a-zà-ÿ]+(?:[A-Z][a-zà-ÿ]+)+|[A-Z][a-zà-ÿ]{3,}(?: [A-Z][a-zà-ÿ]{3,})?)\b")
_COMMON_TERMS = {"Oi", "Olá", "Bom", "Boa", "Obrigado", "Obrigada", "Preciso", "Pode", "Vou", "Quero", "Tudo",
                 "Hoje", "Amanhã", "Também", "Então", "Para", "Pra", "Depois", "Assim", "Quando", "Como", "Qual",
                 "Isso", "Essa", "Esse", "Este", "Esta", "Ainda", "Agora", "Sobre", "Sempre", "Nunca", "Muito",
                 "Vamos", "Faz", "Abre", "Roda", "Manda", "Coloca", "Olha", "Segue", "Gostaria", "Atenciosamente",
                 "Prezado", "Prezada", "Caro", "Cara", "Lembrete", "Tarefas", "Lista", "Passos", "Itens"}


_TECHNICAL = ["merge request", "pull request", "deploy", "health check", "endpoint", "rollback", "feature flag",
              "dashboard", "branch", "commit", "rebase", "pipeline", "timeout", "backlog", "sprint", "hotfix",
              "staging", "cache", "token", "webhook", "backup", "release", "checkout", "frontend", "backend",
              "kubernetes", "docker", "nginx", "postgres", "grafana", "jira", "slack", "figma", "notion"]
_NEAR_COMMON = {"quando", "porque", "depois", "sempre", "ainda", "também", "agora", "muito", "outra", "outro",
                "nossa", "nosso", "minha", "nesse", "nessa", "desse", "dessa", "aquele", "aquela", "estou",
                "estava", "tinha", "fazer", "pode", "preciso", "queria"}


def near_term(clean, rng):
    """An invented term that resembles a common word of the text without being it.

    Teaches the "do not force" rule: "renda" does not become "Renave",
    "órbita" does not become "Orbitta" (dictation.json and dictation-dev.json).
    """
    words = [w for w in re.findall(r"\b[a-zà-ÿ]{5,}\b", clean) if w not in _NEAR_COMMON]
    if not words:
        return None
    w = rng.choice(words)
    base = _strip_accents(w).capitalize()
    way = rng.randrange(4)
    if way == 0:
        t = base[:-1] + rng.choice([c for c in "eiaox" if c != base[-1]])
    elif way == 1:
        t = base + rng.choice(["e", "x", "tt", "ah", "on"])
    elif way == 2:
        t = re.sub(r"([bcdfgklmnprstv])(?=[aeiou])", r"\1\1", base, count=1)
    else:
        t = base[:len(base) // 2 + 1] + rng.choice(["ve", "nex", "tix", "lar", "via"])
    if t.lower() == w.lower() or _strip_accents(t.lower()) == _strip_accents(w.lower()):
        return None
    return t


_BRAND_WORDS = ["órbita", "renda", "ponte", "trilha", "aurora", "vértice", "lume", "safra", "farol", "âncora",
                "bússola", "colmeia", "semente", "raiz", "horizonte", "cristal", "prisma", "vetor", "nuvem", "rota",
                "fluxo", "nexo", "praça", "onda", "pulso", "trama", "brisa", "chave", "torre", "estrela", "jardim",
                "caravela", "cometa", "mosaico", "oásis", "pilar", "planeta", "relâmpago", "sinal", "tecla"]
_BRAND_CONTEXT = re.compile(r"\b(da|na|pela|pra|para a|com a|empresa|cliente|sistema|plataforma|app|aplicativo|"
                            r"projeto|produto|time|equipe|loja|banco|parceira|fornecedora|ferramenta) "
                            r"([A-ZÀ-Ý][a-zà-ÿ]+)\b(?! [A-ZÀ-Ý])")
_TITLES = {"Dona", "Seu", "Senhor", "Senhora", "Doutor", "Doutora", "Professor", "Professora", "Tia", "Tio"}


# Things that are usually "of a company" ("o contrato da Orbitta"): the third
# place where the brand goes in when the text mentions neither a company nor a person.
_COMPANY_THING = re.compile(
    r"\b((?i:o) (?:contrato|pedido|orçamento|projeto|sistema|suporte|time|app|site|contato|relatório)|"
    r"(?i:a) (?:proposta|reunião|fatura|entrega|equipe|conta|parceria|apresentação|demo|nota fiscal))"
    r"\b(?! d[aoe]s? | com | [A-ZÀ-Ý])")


def lookalike_brand(target, rng):
    """Replaces a name in the text with a brand that sounds like a common word.

    Returns (target with the brand, speech with the common word, brand) or
    None. It is the dev-termos-vocabulario case ("o Quintiliano da orbita"
    with "Orbitta" in the Vocabulary): the recognizer writes the common word,
    and the name context ("da", "empresa", "cliente") asks for the brand.
    near_term teaches the opposite.
    """
    cands = [m for m in _BRAND_CONTEXT.finditer(target) if m.group(2) not in NAMES and m.group(2) not in CITIES
             and m.group(2) not in _COMMON_TERMS and m.group(2) not in _TITLES]
    names = [m for m in re.finditer(r"\b([A-ZÀ-Ý][a-zà-ÿ]+)\b(?! [A-ZÀ-Ý])", target) if m.group(1) in NAMES]
    things = list(_COMPANY_THING.finditer(target))
    if not cands and not names and not things:
        return None
    w = rng.choice(_BRAND_WORDS)
    base = _strip_accents(w).capitalize()
    way = rng.randrange(3)
    brand = base
    if way == 0:
        # Doubled consonant between vowels, as in Orbitta.
        brand = re.sub(r"(?<=[aeiou])([bcdfgklmnprstv])(?=[aeiou])", r"\1\1", base, count=1)
    elif way == 1:
        brand = base.replace("c", "k", 1) if "c" in base else base.replace("i", "y", 1)
    if brand == base:
        brand = base + rng.choice(["e", "x", "ah", "on", "y"])
    if brand.lower() == _strip_accents(w).lower():
        return None
    spoken_word = w if rng.random() < 0.5 else _strip_accents(w)
    spoken_word = spoken_word.capitalize() if rng.random() < 0.3 else spoken_word
    ways = [j for j, items in (("company", cands), ("person", names), ("thing", things)) if items]
    way = rng.choice(ways)
    if way == "company":
        m = rng.choice(cands)
        return (target[:m.start(2)] + brand + target[m.end(2):], target[:m.start(2)] + spoken_word + target[m.end(2):],
                brand)
    if way == "person":
        # No company name in the text: the person mentioned gets the company
        # ("a Carol da Orbitta"), as in the dev case.
        m = rng.choice(names)
        prep = rng.choice([" da ", " da ", " lá da ", " do time da "])
    else:
        m = rng.choice(things)
        prep = rng.choice([" da ", " da ", " com a "])
    return (target[:m.end(1)] + prep + brand + target[m.end(1):],
            target[:m.end(1)] + prep + spoken_word + target[m.end(1):], brand)


def terms_from_text(clean):
    seen = [t for t in _TECHNICAL if re.search(r"\b" + re.escape(t) + r"\b", clean)]
    for m in _TERM.finditer(clean):
        w = m.group(0)
        if w.split(" ")[0] in _COMMON_TERMS or w.lower() in MONTHS or w.lower() in WEEKDAYS:
            continue
        sentence_start = m.start() == 0 or clean[max(0, m.start() - 2):m.start()] in (". ", "? ", "! ", ":\n") \
            or clean[max(0, m.start() - 1):m.start()] == "\n"
        if sentence_start and not (w.isupper() or re.search(r"[a-z][A-Z]", w)):
            continue
        if w not in seen:
            seen.append(w)
    return seen


# ---------------------------------------------------------------- lists
def _speak_lists(t, rng, mode):
    """Turns list blocks into a spoken enumeration (rule 9 in reverse)."""
    lines = t.split("\n")
    out, i = [], 0
    while i < len(lines):
        ln = lines[i]
        if re.match(r"^(- |\d+\. )", ln):
            block = []
            while i < len(lines) and re.match(r"^(- |\d+\. )", lines[i]):
                block.append(lines[i])
                i += 1
            numbered = block[0][0].isdigit()
            items = [re.sub(r"^(- |\d+\. )", "", b) for b in block]
            if numbered:
                ordinals = ORDINALS_F if rng.random() < 0.2 else ORDINALS
                parts = []
                for k, it in enumerate(items):
                    ordinal = ordinals[k] if k < len(ordinals) else spelled_out(k + 1)
                    sep = ", " if mode in ("asr", "mixed") and rng.random() < 0.5 else " "
                    parts.append(ordinal + sep + it)
                spoken = " ".join(parts) if mode == "none" else ". ".join(parts) + "."
            else:
                if mode in ("asr", "mixed"):
                    spoken = ", ".join(items[:-1]) + " e " + items[-1] + "."
                elif rng.random() < 0.5:
                    spoken = " ".join(items[:-1]) + " e " + items[-1]
                else:
                    spoken = " ".join(items)
            if out and out[-1].endswith(":"):
                header = out.pop()
                header = header[:-1] if rng.random() < 0.85 or mode != "commands" else header
                spoken = header + " " + spoken
            if i < len(lines) and lines[i].strip() and not re.match(r"^(- |\d+\. )", lines[i]):
                # What comes after the list: the new line is implicit (rule 9).
                spoken = spoken.rstrip() + " " + lines[i].strip()
                i += 1
            out.append(spoken)
            continue
        out.append(ln)
        i += 1
    return "\n".join(out)


def _words_to_digits(s):
    """Whisper writes "3 pessoas"; rule 7 says to go back to "três pessoas"."""
    mapping = {w: str(i + 2) for i, w in enumerate(_NUM_M)} | {"duas": "2"}
    return re.sub(r"\b(" + "|".join(mapping) + r")\b(?= [a-zà-ÿ]{3,})",
                  lambda m: mapping[m.group(1)], s)


# ---------------------------------------------------------------- assembly
def speak(clean, rng, term_pool=(), force=None):
    """One example: returns dict(entrada, saida, termos, substituicoes, meta) or None."""
    force = force or {}
    if re.search(r"\b0h|\[\[|[\ue000-\uf8ff]", clean):
        return None
    if re.search(r"(?<!\n)\b1\. \S.{3,}?\b2\. ", clean) or re.search(r"(?i), (quer dizer|ou melhor|digo),", clean):
        return None
    meta = {}
    target = normalize_clean(clean, rng)
    # Closes the last sentence with a period (the generator sometimes forgets in notes).
    last = target.rstrip().split("\n")[-1]
    if last and not re.match(r"^(- |\d+\. )", last) and not re.search(r"[.?!:]$", last):
        target = target.rstrip() + "."
    # List without an opening sentence (rule 9 holds "even without an
    # announcement"): the generator always writes it; in part of the examples
    # it disappears from both sides.
    if rng.random() < 0.3:
        without = re.sub(r"(?m)^[^\n]*:\n(?=(- |\d+\. ))", "", target, count=1)
        if without != target and without.strip():
            target = without
            meta["list_without_intro"] = True
    # Punctuation mode of the speech. Text with paragraphs goes more to the
    # commands mode: in r1, "nova linha" appeared in 1 of 5,601 examples and
    # "novo parágrafo" in 55, and dictation.json's cmd-linha failed.
    has_paragraph = bool(re.search(r"\n(?!(- |\d+\. ))", target))
    mode = force.get("mode") or weighted_choice(rng, [(40, "none"), (30, "asr"), (22, "commands"), (8, "mixed")]
                                                if has_paragraph else
                                                [(45, "none"), (35, "asr"), (12, "commands"), (8, "mixed")])
    meta["mode"] = mode
    if mode == "commands" and "!" not in target and rng.random() < 0.6:
        # A dictated exclamation mark becomes "!". In r2, "ponto de exclamação"
        # stayed as a word (the subject of the sentence) in 160 examples and
        # became "!" in only 73, and the model swapped the command for a final
        # period (dev-longo, step 40). A short sentence of the text gets "!"
        # and the person dictates the sign.
        short = [m for m in re.finditer(r"(?:^|(?<=[.?!] )|(?<=\n))([A-ZÀ-Ý][^.?!:\n]{1,60})\.(?= |\n|$)", target)
                 if len(m.group(1).split()) <= 12 and not re.match(r"(- |\d+\. )", m.group(1))]
        if short:
            m = rng.choice(short)
            target = target[:m.end(1)] + "!" + target[m.end(1) + 1:]
            meta["exclamation"] = True
    if mode == "commands" and has_paragraph:
        # The generator separates paragraphs with a blank line; whoever dictates
        # also says "nova linha". Half of the breaks become a single line.
        target = re.sub(r"\n\n(?!(- |\d+\. ))", lambda m: "\n" if rng.random() < 0.5 else "\n\n", target)
    if mode == "commands" and rng.random() < 0.35:
        # A break dictated in the middle of a paragraph ("oi equipe nova linha
        # segue o relatório"): between two sentences, outside lists.
        borders = [m for m in re.finditer(r"(?<=[.?!,]) (?=[A-ZÀ-Ý])", target)
                   if not re.match(r"(- |\d+\. )", target[target.rfind("\n", 0, m.start()) + 1:])]
        if borders:
            m = rng.choice(borders[:3] if rng.random() < 0.6 else borders)
            before = target[:m.start()]
            if before.endswith(","):
                before = before[:-1]
            target = before + ("\n" if rng.random() < 0.7 else "\n\n") + target[m.end():]
            meta["break_inserted"] = True
    if mode != "commands":
        # A break that nobody dictated does not come back: the target becomes a
        # single paragraph, except around lists. With no spoken command, nothing
        # indicates quotes, parentheses, exclamation marks, ellipses or semicolons.
        target = _join_paragraphs(target)
        target = _strip_hard_marks(target)
        target = target.replace("...", ".").replace("!", ".").replace(";", ",")
        target = re.sub(r"\.(\s*\.)+", ".", target)
    # Vocabulary terms and Replacements (before speaking, because they touch both sides).
    terms, replacements = [], ""
    spoken_base = target
    present = terms_from_text(target)
    r = rng.random()

    def distractors(n):
        return [x for x in rng.sample(list(term_pool), min(len(term_pool), n)) if x not in target]

    # Mix measured in r1: with 21% of lists with no term in the speech against
    # 11% with a term to correct, the model left "da orbita" without turning
    # it into "Orbitta". Now ~13% correct (vocab, replacement, brand) and ~14%
    # have a list with no term in the speech.
    if force.get("vocab") or (present and r < 0.17):
        chosen = rng.sample(present, min(len(present), rng.choice([1, 1, 2])))
        for t in chosen:
            # Each occurrence comes out a different way, as the recognizer does
            # ("getran 21 e o g tran 160"); sometimes one of them comes out right.
            spoken_base = re.sub(r"\b" + re.escape(t) + r"\b",
                                 lambda m: m.group(0) if rng.random() < 0.15 else misspell(t, rng), spoken_base)
        terms = chosen + distractors(rng.randint(0, 6))
        if rng.random() < 0.3:
            near = near_term(target, rng)
            if near:
                terms.append(near)
        rng.shuffle(terms)
        meta["vocab"] = chosen
    elif force.get("replacement") or (present and r < 0.26):
        t = rng.choice(present)
        variants = sorted({misspell(t, rng) for _ in range(rng.randint(1, 3))})
        used = rng.choice(variants)
        used = used.title() if rng.random() < 0.3 else used
        spoken_base = re.sub(r"\b" + re.escape(t) + r"\b", used, spoken_base, count=1)
        rules = [", ".join(variants) + " = " + t]
        for x in distractors(rng.randint(0, 3)):
            if x != t:
                rules.append(misspell(x, rng) + " = " + x)
        rng.shuffle(rules)
        replacements = "\n".join(rules)
        meta["replacement"] = t
    elif (force.get("brand") or r < 0.36) and (pair := lookalike_brand(target, rng)):
        target, spoken_base, brand = pair
        terms = [brand] + distractors(rng.randint(0, 4))
        rng.shuffle(terms)
        meta["lookalike_brand"] = brand
    elif rng.random() < 0.18:
        # Vocabulary or Replacements with no term in the speech, sometimes with
        # a term that resembles a word of the text: nothing may change.
        near = near_term(target, rng) if rng.random() < 0.5 else None
        if rng.random() < 0.7:
            terms = distractors(rng.randint(0 if near else 1, 5)) + ([near] if near else [])
            rng.shuffle(terms)
        else:
            targets = distractors(rng.randint(0 if near else 1, 3)) + ([near] if near else [])
            replacements = "\n".join(misspell(x, rng) + " = " + x for x in targets)
        if terms or replacements:
            meta["terms_absent"] = True
            if near:
                meta["near_term"] = near
    # Homophones.
    if force.get("homophone") or rng.random() < 0.6:
        spoken_base, swaps = homophones(spoken_base, rng)
        if swaps:
            meta["homophones"] = swaps
    # Self-correction.
    if force.get("correction") or rng.random() < 0.3:
        marked, info = insert_correction(spoken_base, rng)
        if marked:
            spoken_base = marked
            meta["correction"] = info
    # Spoken lists.
    spoken_base = _speak_lists(spoken_base, rng, mode)
    # Numbers and addresses: spelled out, or in digits as Whisper returns them.
    digits = rng.choice([0.0, 0.3, 0.7]) if mode in ("asr", "mixed") else 0.0
    if digits:
        spoken_base = _words_to_digits(spoken_base)
    meta["digits"] = digits
    spoken = verbalize(spoken_base, rng, digits)
    # Capital letters (before removing the punctuation, to know what is a
    # sentence start and what is a name) and punctuation.
    if mode in ("none", "commands"):
        spoken = _lowercase(spoken, rng, keep_names=rng.random() < 0.5)
    command_prob = rng.uniform(0.6, 1.0)
    spoken = _speak_punctuation(spoken, mode, rng, command_prob)
    if mode not in ("none", "commands"):
        if rng.random() < 0.3:
            spoken = spoken[:1].lower() + spoken[1:]
        if rng.random() < 0.15:
            spoken = _wrong_punctuation(spoken, rng)
            meta["wrong_punctuation"] = True
    # Fillers and stuttering.
    if rng.random() < 0.55:
        spoken = _add_fillers(spoken, rng, rng.choice([1, 1, 2, 2, 3, 4]))
        meta["fillers"] = True
    if rng.random() < 0.3:
        spoken = _stutter(spoken, rng)
        meta["stutter"] = True
    spoken = _expand_corrections(spoken, rng, mode)
    spoken = re.sub(r"\b([Àà])s (meio-dia)", lambda m: ("A" if m.group(1) == "À" else "a") + "o " + m.group(2), spoken)
    spoken = re.sub(r"\b([Àà])s (meia-noite)", r"\1 \2", spoken)
    spoken = re.sub(r"\s+", " ", spoken).strip()
    spoken = re.sub(r"\s+([,.?!])", r"\1", spoken)
    spoken = re.sub(r",\s*,", ",", spoken)
    spoken = re.sub(r"^[,.\s]+", "", spoken)
    if re.search(r"\[\[|[\ue000-\uf8ff]", spoken) or not spoken:
        return None
    return {"entrada": spoken, "saida": target.strip(), "termos": terms, "substituicoes": replacements, "meta": meta}


def _demo(path, n):
    texts = [json.loads(x) for x in open(path, encoding="utf-8")]
    pool = ["GETRAN", "Renave", "Kubernetes", "PostgreSQL", "Brisamar", "SNA", "Teodósio"]
    rng = random.Random(7)
    for t in rng.sample(texts, min(n, len(texts))):
        ex = speak(t["texto"], rng, pool)
        if not ex:
            continue
        print(json.dumps(ex["meta"], ensure_ascii=False), ex["termos"] or "", repr(ex["substituicoes"]) if
              ex["substituicoes"] else "")
        print("  SPEECH:", ex["entrada"])
        print("  TARGET:", ex["saida"].replace("\n", " ⏎ "))


if __name__ == "__main__":
    _demo(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 10)
