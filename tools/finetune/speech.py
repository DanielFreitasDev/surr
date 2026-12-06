"""Transforma um texto LIMPO na fala crua que um reconhecedor entregaria.

O par (fala, texto limpo) vira um exemplo de treino com o rótulo exato por
construção: o texto limpo é a saída que o prompt "Ditado natural" pede. Este
módulo só desfaz a escrita, seguindo as regras do prompt ao contrário:

- números, horas, datas, dinheiro, porcentagem, telefone e versões voltam a
  ser falados por extenso, ou ficam em algarismos como o Whisper às vezes
  entrega (regras 7 e 8);
- listas viram enumeração falada, com "primeiro, segundo..." nas numeradas
  (regra 9);
- a pontuação some, fica como um reconhecedor a escreveria (com erros), ou
  vira comando falado ("vírgula", "nova linha") (regra 10);
- entram hesitações, gagueira e recomeços (regra 3), autocorreções com a
  versão errada antes da certa, de um valor ou de um trecho inteiro (regra 2),
  homófonos trocados (regra 5) e termos do Vocabulário ou das Substituições
  escritos errado.

Quando a fala perde algo que ninguém recuperaria (aspas, parênteses ou ponto
de exclamação não ditados, parágrafo não ditado), o texto limpo também perde,
para o rótulo nunca pedir adivinhação.

Nenhum texto aqui é escrito pelo Claude: as listas abaixo são o vocabulário das
próprias regras do prompt (marcadores de correção, comandos falados, muletas,
homófonos), nomes e palavras comuns; os textos vêm do generate_texts.py.

    venv/bin/python speech.py <textos.jsonl> [n]   # mostra n exemplos
"""
import json
import random
import re
import sys
import unicodedata

from num2words import num2words

MESES = ["janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto", "setembro",
         "outubro", "novembro", "dezembro"]
DIAS_SEMANA = ["segunda", "terça", "quarta", "quinta", "sexta", "sábado", "domingo"]
ORDINAIS = ["primeiro", "segundo", "terceiro", "quarto", "quinto", "sexto", "sétimo", "oitavo", "nono", "décimo"]
ORDINAIS_F = ["a primeira", "a segunda", "a terceira", "a quarta", "a quinta", "a sexta", "a sétima", "a oitava",
              "a nona", "a décima"]
MARCADORES = [(25, "não"), (20, "quer dizer"), (15, "ou melhor"), (10, "digo"), (20, "na verdade"), (10, "aliás")]
MULETAS = [(25, "é"), (15, "hum"), (10, "éé"), (8, "ahn"), (8, "hã"), (14, "tipo assim"), (12, "né"), (8, "hum, é")]
NOMES = ["Ana", "Pedro", "Paulo", "João", "Maria", "Lucas", "Mariana", "Carlos", "Fernanda", "Rafael", "Juliana",
         "Bruno", "Camila", "Diego", "Larissa", "Felipe", "Beatriz", "Gustavo", "Patrícia", "Rodrigo", "Letícia",
         "Thiago", "Aline", "Marcos", "Renata", "André", "Gabriela", "Eduardo", "Vanessa", "Ricardo", "Helena",
         "Daniel", "Sofia", "Vitor", "Carla", "Leandro", "Tatiane", "Márcio", "Bianca", "Fábio", "Priscila",
         "Lu", "Rita", "Jorge", "Sérgio", "Cláudia", "Roberto", "Simone", "Igor", "Débora", "Murilo", "Natália"]
CIDADES = ["Fortaleza", "Recife", "Salvador", "Natal", "São Paulo", "Rio de Janeiro", "Belo Horizonte", "Curitiba",
           "Porto Alegre", "Brasília", "Manaus", "Belém", "Goiânia", "Florianópolis", "Vitória", "Campinas",
           "Santos", "Maceió", "João Pessoa", "Teresina", "São Luís", "Aracaju", "Londrina", "Juazeiro do Norte",
           "Sobral", "Caruaru", "Uberlândia", "Joinville", "Niterói", "Cuiabá", "Campo Grande", "Palmas"]
COMANDOS = {",": "vírgula", ".": "ponto final", "?": "ponto de interrogação", "!": "ponto de exclamação",
            ":": "dois pontos", ";": "ponto e vírgula", "...": "reticências"}
FEMININOS = {"vezes", "pessoas", "horas", "semanas", "noites", "tardes", "manhãs", "mensagens", "páginas",
             "linhas", "telas", "tabelas", "versões", "coisas", "tarefas", "contas", "vagas", "salas", "camadas",
             "caixas", "garrafas", "fotos", "aulas", "reuniões", "unidades", "cidades", "colunas", "filas",
             "abas", "chamadas", "parcelas", "notas", "folhas", "peças", "pizzas", "cervejas", "dúzias",
             "pessoa", "hora", "semana", "vez", "mensagem", "página", "linha", "tela", "tabela", "versão",
             "coisa", "tarefa", "conta", "vaga", "sala", "caixa", "garrafa", "aula", "reunião", "unidade"}
MEDIDAS = re.compile(r"(?i)^(quilos?|quilômetros?|metros?|centímetros?|milímetros?|litros?|mililitros?|gramas?|"
                     r"kg|km|gb|mb|tb|kb|giga|gigas|megas?|polegadas?|graus?|watts?|volts?|mbps|ms|segundos?|"
                     r"minutos?|reais|dólares?|euros?|por)$")
# Siglas que todo mundo conhece: o reconhecedor às vezes as escreve em
# minúsculas, e a regra 4 manda voltar. Sigla desconhecida fica como veio.
SIGLAS = {"CPF", "CNPJ", "PDF", "RH", "API", "SQL", "TI", "CEP", "RG", "CNH", "URL", "CSV", "HTML", "CSS", "INSS",
          "IPVA", "IPTU", "FGTS", "SUS", "ONG", "TV", "PC", "USB", "VPN", "DNS", "IP", "SSH", "HTTP", "HTTPS",
          "JSON", "XML", "AWS", "PR", "QA", "UX", "UI", "MEI", "CLT", "PJ", "ENEM", "UTI", "SMS", "PIN", "ID",
          "DETRAN", "IBGE", "STF", "OAB", "CRM", "ERP", "CEO", "CTO", "SAC", "BI", "KPI", "MVP", "RAM", "SSD",
          "GPU", "CPU", "NF", "DDD", "PIX"}
MARCAS = {"WhatsApp", "GitHub", "GitLab", "YouTube", "LinkedIn", "iPhone", "PowerPoint", "JavaScript", "TypeScript",
          "PostgreSQL", "MySQL", "ChatGPT", "OpenAI", "iFood", "PayPal", "MacBook", "iPad", "TikTok", "DevOps",
          "PlayStation", "OneDrive", "SharePoint", "FaceTime", "AirPods", "BitBucket", "WordPress", "QuickBooks"}

# Trocas para autocorreção: a versão errada precisa ser da mesma classe e do
# mesmo gênero que a certa, para o artigo e a preposição continuarem valendo.
_PARES_VERBO = [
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
    # r3: no r2, as trocas de ação com "quer dizer" iam e voltavam entre
    # pontos do treino (dev-auto-acao); mais pares dão variedade à ação
    # corrigida. Sem formas que também são substantivo comum ("a agenda").
    ("enviar", "agendar"), ("agendar", "adiar"), ("adiar", "antecipar"), ("aceitar", "recusar"),
    ("assinar", "revisar"), ("publicar", "arquivar"), ("arquivar", "excluir"), ("bloquear", "liberar"),
    ("avisar", "lembrar"), ("trocar", "devolver"), ("guardar", "jogar fora"), ("chamar", "avisar"),
    ("adia", "antecipa"), ("aceita", "recusa"), ("assina", "revisa"), ("publica", "arquiva"),
    ("arquiva", "exclui"), ("bloqueia", "libera"), ("avisa", "lembra"), ("chama", "avisa"),
]
_GRUPOS = [
    ["manhã", "tarde", "noite"], ["hoje", "amanhã"], ["carro", "ônibus", "metrô", "táxi"], ["moto", "bicicleta"],
    ["café", "chá", "suco"], ["main", "develop", "staging"], ["produção", "homologação"],
    ["praia", "piscina", "academia", "farmácia", "padaria"], ["cinema", "teatro", "shopping"],
    ["escritório", "apartamento"], ["pizza", "lasanha", "salada"], ["semana", "quinzena"],
    ["mercado", "açougue"], ["frango", "peixe"], ["vermelho", "azul", "verde", "preto"],
    MESES,
]
_NUM_M = ["dois", "três", "quatro", "cinco", "seis", "sete", "oito", "nove", "dez"]
_NUM_F = ["duas", "três", "quatro", "cinco", "seis", "sete", "oito", "nove", "dez"]
ALTERNATIVAS = {}
for _a, _b in _PARES_VERBO:
    ALTERNATIVAS.setdefault(_a, []).append(_b)
    ALTERNATIVAS.setdefault(_b, []).append(_a)
for _g in _GRUPOS:
    for _w in _g:
        ALTERNATIVAS.setdefault(_w, []).extend(x for x in _g if x != _w)

# Marcas da autocorreção dentro do texto, trocadas pela fala no fim (caracteres
# de uso privado: não são palavra nem pontuação para nenhuma etapa).
_M1, _M2 = "\ue001", "\ue002"


def _sem_acento(s):
    return "".join(c for c in unicodedata.normalize("NFD", s) if unicodedata.category(c) != "Mn")


def _escolhe(rng, pares):
    total = sum(p for p, _ in pares)
    x = rng.uniform(0, total)
    for p, v in pares:
        x -= p
        if x <= 0:
            return v
    return pares[-1][1]


def _feminino_proximo(resto):
    m = re.match(r"\s*([\wÀ-ÿ]+)", resto)
    if not m:
        return False
    w = m.group(1).lower()
    if w in ("de", "do", "da", "e", "a", "o"):
        return False
    return (w in FEMININOS or w.endswith(("ção", "ções", "são", "sões", "dade", "dades", "agem", "agens"))
            or (w.endswith(("a", "as")) and not w.endswith(("ema", "emas", "ama", "amas", "dia", "dias", "mapa",
                                                             "mapas", "eta", "etas"))))


def extenso(n, feminino=False):
    s = num2words(n, lang="pt_BR").replace(",", "")
    if feminino:
        s = re.sub(r"\bdois\b", "duas", s)
        s = re.sub(r"\bum\b(?!\s+(mil|milhão|milhões))", "uma", s)
        s = re.sub(r"\b(duz|trez|quatroc|quinh|seisc|setec|oitoc|novec)entos\b", r"\1entas", s)
    return s


def _digitos(s, rng, meia=True):
    nomes = ["zero", "um", "dois", "três", "quatro", "cinco", "seis", "sete", "oito", "nove"]
    out = []
    for c in s:
        if c.isdigit():
            out.append("meia" if (c == "6" and meia and rng.random() < 0.5) else nomes[int(c)])
    return " ".join(out)


def _mesma_caixa(modelo, palavra):
    return palavra[:1].upper() + palavra[1:] if modelo[:1].isupper() else palavra


# ------------------------------------------------------------------ números
def _hora(h, m, rng):
    h, m = int(h), int(m or 0)
    if not (0 <= h <= 23 and 0 <= m <= 59):
        return None
    if h == 12 and m in (0, 30) and rng.random() < 0.7:
        return "meio-dia" + (" e meia" if m == 30 else "")
    if rng.random() < 0.35:  # relógio de 24 horas
        base = "catorze" if h == 14 and rng.random() < 0.5 else extenso(h, feminino=True)
        if m == 0:
            return base + (" horas" if h != 1 else " hora")
        return base + " e " + extenso(m)
    h12 = h - 12 if h > 12 else h
    if h < 12:
        periodo = "da manhã" if h >= 5 else "da madrugada"
    elif h == 12:
        periodo = ""
    elif h < 18 or (h == 18 and rng.random() < 0.5):
        periodo = "da tarde"
    else:
        periodo = "da noite"
    base = extenso(h12, feminino=True)
    if m == 0:
        txt = base + ("" if rng.random() < 0.6 else (" hora" if h12 == 1 else " horas"))
    elif m == 30 and rng.random() < 0.6:
        txt = base + " e meia"
    else:
        txt = base + " e " + extenso(m)
    if 5 <= h < 12 and rng.random() < 0.2:
        periodo = ""  # "nove e meia" sem período, quando a hora é da manhã
    return (txt + " " + periodo).strip()


def _data(d, m, a, rng):
    d, m = int(d), int(m)
    if not (1 <= d <= 31 and 1 <= m <= 12):
        return None
    dia = "primeiro" if d == 1 and rng.random() < 0.7 else extenso(d)
    s = f"{dia} de {MESES[m - 1]}"
    if a:
        s += " de " + extenso(int(a))
    return s


def _dinheiro(inteiro, centavos):
    v = int(inteiro.replace(".", ""))
    s = (extenso(v) + (" real" if v == 1 else " reais")) if v else ""
    if centavos and int(centavos):
        c = int(centavos)
        s = (s + " e " if s else "") + extenso(c) + (" centavo" if c == 1 else " centavos")
    return s or "zero reais"


def _decimal(txt, rng):
    if "," in txt:
        a, b = txt.split(",", 1)
        if b == "5" and rng.random() < 0.4:
            return extenso(int(a)) + " e meio"
        if len(b) > 2:
            return extenso(int(a)) + " vírgula " + " ".join(extenso(int(c)) for c in b)
        return extenso(int(a)) + " vírgula " + extenso(int(b))
    return extenso(int(txt.replace(".", "")))


# Ordem importa: o mais específico primeiro. Cada padrão devolve o falado, ou
# a forma em algarismos que um reconhecedor entregaria (ctx["digitos"]).
_PADROES = []


def _padrao(rx):
    def reg(f):
        _PADROES.append((re.compile(rx), f))
        return f
    return reg


def _asr(ctx, rng):
    return rng.random() < ctx["digitos"]


@_padrao(r"[\w.+-]+@[\w-]+(?:\.[\w-]+)+")
def _email(m, rng, ctx):
    local, dom = m.group(0).split("@", 1)
    local = local.replace(".", " ponto ").replace("_", " underline ").replace("-", " hífen ")
    return f"{local} arroba {dom.replace('.', ' ponto ')}"


@_padrao(r"\b(?:https?://)?(?:www\.)?[a-z0-9-]+(?:\.[a-z0-9-]+)*\.(?:com|br|org|net|io|dev|gov|edu|app)(?:\.br)?"
         r"(?:/[\w./?=&%-]*)?")
def _site(m, rng, ctx):
    t = m.group(0)
    if "/" in t.split("//", 1)[-1] or rng.random() < 0.4:
        return t  # endereço com caminho fica como o reconhecedor escreveu
    return re.sub(r"^https?://", "", t).replace(".", " ponto ")


@_padrao(r"\b[\w-]+\.(?:json|ya?ml|xml|txt|md|py|java|js|ts|tsx|jsx|cpp|hpp|h|c|go|rs|kt|properties|sql|csv|"
         r"xlsx|xls|pdf|docx?|pptx|png|jpe?g|svg|sh|env|log|conf|ini|toml|gradle|html|css|scss|lock|zip|tar|gz|"
         r"apk|exe|qml|vue|rb|php|dart)\b")
def _arquivo(m, rng, ctx):
    t = m.group(0)
    if rng.random() < 0.3:
        return t
    nome, ext = t.rsplit(".", 1)
    return f"{nome} ponto {ext}"


@_padrao(r"\((\d{2})\) ?(\d{4,5})-(\d{4})")
def _telefone(m, rng, ctx):
    if _asr(ctx, rng):
        return rng.choice([f"{m.group(1)} {m.group(2)}-{m.group(3)}", f"{m.group(1)} {m.group(2)}{m.group(3)}",
                           f"{m.group(1)}{m.group(2)}{m.group(3)}", m.group(0)])
    ddd = extenso(int(m.group(1))) if rng.random() < 0.6 else _digitos(m.group(1), rng)
    return f"{ddd} {_digitos(m.group(2), rng)} {_digitos(m.group(3), rng)}"


@_padrao(r"R\$ (\d+(?:,\d+)?) (mil|milhão|milhões|bilhão|bilhões)\b")
def _reais_grandes(m, rng, ctx):
    num, unid = m.group(1), m.group(2)
    if _asr(ctx, rng):
        return m.group(0) if rng.random() < 0.6 else f"{num} {unid} de reais".replace("mil de reais", "mil reais")
    de = " reais" if unid == "mil" else " de reais"
    if num.endswith(",5") and rng.random() < 0.6:
        inteiro = extenso(int(num[:-2]))
        return f"{inteiro} {unid} e quinhentos reais" if unid == "mil" else f"{inteiro} {unid} e meio{de}"
    return f"{_decimal(num, rng)} {unid}{de}"


@_padrao(r"R\$ (\d{1,3}(?:\.\d{3})*|\d+)(?:,(\d{2}))?(?! ?(?:mil|milh|bilh))")
def _reais(m, rng, ctx):
    if _asr(ctx, rng):
        if rng.random() < 0.5:
            return m.group(0)
        s = m.group(1).replace(".", "") + " reais"
        return s + (f" e {m.group(2)} centavos" if m.group(2) and int(m.group(2)) else "")
    return _dinheiro(m.group(1), m.group(2))


@_padrao(r"(\d+(?:,\d+)?)%")
def _porcento(m, rng, ctx):
    if _asr(ctx, rng):
        return m.group(0) if rng.random() < 0.7 else m.group(1) + " por cento"
    return _decimal(m.group(1), rng) + " por cento"


@_padrao(r"\bde (\d{2})/(\d{2}) a (\d{2})/(\d{2})\b")
def _intervalo(m, rng, ctx):
    d1, m1, d2, m2 = m.groups()
    if not (1 <= int(m1) <= 12 and 1 <= int(m2) <= 12):
        return None
    if _asr(ctx, rng):
        if m1 == m2:
            return f"de {int(d1)} a {int(d2)} de {MESES[int(m1) - 1]}"
        return f"de {int(d1)} de {MESES[int(m1) - 1]} a {int(d2)} de {MESES[int(m2) - 1]}"
    if m1 == m2 and rng.random() < 0.6:
        return f"de {extenso(int(d1))} a {extenso(int(d2))} de {MESES[int(m1) - 1]}"
    a, b = _data(d1, m1, None, rng), _data(d2, m2, None, rng)
    return f"de {a} a {b}" if a and b else None


@_padrao(r"\b(\d{2})/(\d{2})(?:/(\d{4}))?\b")
def _datam(m, rng, ctx):
    if _asr(ctx, rng) and 1 <= int(m.group(2)) <= 12:
        if rng.random() < 0.2:
            return m.group(0)
        s = f"{int(m.group(1))} de {MESES[int(m.group(2)) - 1]}"
        return s + (f" de {m.group(3)}" if m.group(3) else "")
    return _data(m.group(1), m.group(2), m.group(3), rng)


@_padrao(r"\b(\d{1,2})h(\d{2})?\b")
def _horam(m, rng, ctx):
    if _asr(ctx, rng):
        h, mi = m.group(1), m.group(2)
        return rng.choice([m.group(0), f"{h}:{mi or '00'}", f"{h} horas" if not mi else f"{h}:{mi}"])
    return _hora(m.group(1), m.group(2), rng)


@_padrao(r"(?i)\b(?<=vers[ãa]o )v?\d+(?:\.\d+)+\b|\bv\d+(?:\.\d+)+\b|\b\d+\.\d{1,2}(?:\.\d+)+\b|"
         r"(?<=[A-Za-z] )\d+\.\d{1,2}\b(?!\.\d{3})")
def _versao(m, rng, ctx):
    if _asr(ctx, rng):
        return m.group(0)
    t = m.group(0).lstrip("vV")
    return " ponto ".join(extenso(int(p)) for p in t.split("."))


@_padrao(r"\b[A-Z]{3}\d[A-Z0-9]\d{2}\b")
def _placa(m, rng, ctx):
    t = m.group(0)
    if _asr(ctx, rng):
        return t
    return " ".join(c.lower() if c.isalpha() else _digitos(c, rng, meia=False) for c in t)


@_padrao(r"(?<![\w.,/-])\d{6,}(?![\w.,/-])")
def _documento(m, rng, ctx):
    if _asr(ctx, rng):
        return m.group(0)
    return _digitos(m.group(0), rng, meia=False)


@_padrao(r"(?<![\w.,/$-])\d{1,3}(?:\.\d{3})+(?![\w.,/-]|,\d)|(?<![\w.,/$-])\d+(?:,\d+)?(?![\w./-]|,\d)")
def _numero(m, rng, ctx):
    t = m.group(0)
    if _asr(ctx, rng):
        return t
    resto = ctx["texto"][m.end():]
    if "," in t:
        return _decimal(t, rng)
    v = int(t.replace(".", ""))
    if v > 10**7:
        return _digitos(t, rng, meia=False)
    return extenso(v, feminino=_feminino_proximo(resto))


def verbaliza(trecho, rng, digitos=0.0):
    """Troca a escrita dos números e endereços pela fala, num trecho de texto.

    digitos: chance de cada valor ficar em algarismos, como o Whisper entrega.
    """
    out, i = [], 0
    ctx = {"texto": trecho, "digitos": digitos}
    # Varre da esquerda para a direita; em cada posição vale o primeiro padrão
    # da lista que casar ali.
    achados = []
    for ordem, (rx, f) in enumerate(_PADROES):
        for m in rx.finditer(trecho):
            achados.append((m.start(), ordem, -len(m.group(0)), m, f))
    achados.sort(key=lambda x: (x[0], x[1], x[2]))
    for ini, _, _, m, f in achados:
        if ini < i:
            continue
        falado = f(m, rng, ctx)
        if falado is None:
            continue
        out.append(trecho[i:ini])
        out.append(falado)
        i = m.end()
    out.append(trecho[i:])
    return "".join(out)


# ------------------------------------------------------- texto limpo normalizado
_PROTEGIDOS = re.compile(
    r"[\w.+-]+@[\w-]+(?:\.[\w-]+)+|https?://\S+|\b[\w-]+\.[a-z]{2,5}\b|"  # e-mail, site, arquivo
    r"\b[a-z]+[A-Z]\w*\b|\b\w+_\w+\b|(?<!\w)--?[a-z][\w-]*|"  # camelCase, snake_case, flags
    r"\b(?:git|npm|yarn|pnpm|docker|kubectl|mvn|gradle|pip|python3?|node|cargo|make|cmake|ssh|curl|sudo|"
    r"systemctl|ls|cd|cat|grep)\b(?: [\w./:=@-]+)*")


def _sorteia_valores(t, rng):
    """Troca valores que o gerador copiou dos exemplos das regras."""
    def tel(m):
        ddd = rng.choice(["11", "21", "31", "41", "51", "61", "71", "81", "85", "88", "91", "98", "27", "48", "62"])
        return f"({ddd}) 9{rng.randint(1000, 9999)}-{rng.randint(0, 9999):04d}"
    t = re.sub(r"\(\d{2}\) ?\d{4,5}-\d{4}", tel, t)
    t = re.sub(r"\b22/10/2026\b", lambda m: f"{rng.randint(1, 28):02d}/{rng.randint(1, 12):02d}/"
               f"{rng.choice([2025, 2026, 2027])}", t)
    t = re.sub(r"\b0(\d)h", r"\1h", t)
    # A regra 7 pede "14h", e o gerador escreve "17h00" em ~1,5% dos textos: o
    # r1 aprendeu e escreveu "às 17h00" no ditado longo.
    return re.sub(r"\b(\d{1,2})h00\b", r"\1h", t)


def normaliza_limpo(t, rng=None):
    """Ajusta o texto limpo às convenções que a fala consegue determinar."""
    if rng is not None:
        t = _sorteia_valores(t, rng)
    # Itens de lista: sem ponto final e com inicial minúscula (exemplo do prompt).
    linhas = []
    for ln in t.split("\n"):
        m = re.match(r"^(- |\d+\. )(.*)$", ln)
        if m:
            item = m.group(2).rstrip(" .;")
            if item[:1].isupper() and len(item) > 1 and item[1:2].islower():
                primeira = item.split(" ", 1)[0]
                if not re.search(r"(?<![.:!?\n-] )\b" + re.escape(primeira) + r"\b", t.replace(ln, "")):
                    item = item[0].lower() + item[1:]
            ln = m.group(1) + item
        linhas.append(ln.rstrip())
    t = "\n".join(linhas)
    # Número de zero a dez em frase comum fica por extenso (regra 7), fora de
    # lista, de medida, de versão e de código.
    partes = []
    for ln in t.split("\n"):
        if re.match(r"^(- |\d+\. )", ln):
            partes.append(ln)
            continue
        protegido = [(m.start(), m.end()) for m in _PROTEGIDOS.finditer(ln)]
        novo, last = [], 0
        for m in re.finditer(r"(?<![\w.,/$-])(\d|10)(?![\w.,/%-]|h\b|,\d)", ln):
            if any(x <= m.start() < y for x, y in protegido):
                continue
            novo.append(ln[last:m.start()])
            novo.append(_zero_a_dez(ln, m))
            last = m.end()
        novo.append(ln[last:])
        partes.append("".join(novo))
    return "\n".join(partes)


def _zero_a_dez(ln, m):
    antes = ln[max(0, m.start() - 12):m.start()]
    depois = ln[m.end():m.end() + 14]
    prox = re.match(r"\s*([\wÀ-ÿ%]+)", depois)
    if re.search(r"(?i)(vers[ãa]o|\bv|java|python|node|windows|iphone|ios|android|php|\.net|top|nível|fase|sprint|"
                 r"item|passo|capítulo|artigo|página|seção|sala|andar|turma|ano|lote|tela|etapa|parte|nota|número|"
                 r"nº|dia|n\.)\s*$", antes):
        return m.group(0)
    if prox and MEDIDAS.match(prox.group(1)):
        return m.group(0)
    if re.match(r"[.,:/h%-]\d|h\b|%", depois) or re.search(r"[\d.,/$-]$", antes):
        return m.group(0)
    return extenso(int(m.group(1)), feminino=_feminino_proximo(depois))


def _junta_paragrafos(t):
    linhas = t.split("\n")
    out = []
    for ln in linhas:
        if not ln.strip():
            continue
        if re.match(r"^(- |\d+\. )", ln) or (out and re.match(r"^(- |\d+\. )", out[-1])):
            out.append(ln)
        elif out and not out[-1].endswith(":"):
            fim = "" if re.search(r"[.?!]$", out[-1].rstrip()) else "."
            out[-1] = out[-1].rstrip() + fim + " " + ln.strip()
        else:
            out.append(ln)
    return "\n".join(out)


# ---------------------------------------------------------------- pontuação
def _tira_marcas_dificeis(t):
    """Sem comando falado, aspas e parênteses não têm como voltar: saem dos dois lados."""
    # Parênteses com palavras viram vírgulas; o DDD de um telefone fica.
    t = re.sub(r'\s*\(([^()\n]*[A-Za-zÀ-ÿ][^()\n]{0,119})\)', r', \1,', t)
    t = t.replace('"', "")
    t = re.sub(r"(?<![A-Za-zÀ-ÿ])'|'(?![A-Za-zÀ-ÿ])", "", t)
    t = re.sub(r",\s*([.?!;:])", r"\1", t)
    t = re.sub(r",\s*,", ",", t)
    t = re.sub(r",(?=[^\s\d])", ", ", t)  # nunca entre algarismos (R$ 1.250,90)
    t = re.sub(r"\s+,", ",", t)
    t = re.sub(r"^,\s*|(?<=\n),\s*", "", t)
    return t


def _fala_pontuacao(t, modo, rng, prob_cmd):
    """Aplica o modo de pontuação ao texto já verbalizado."""
    toks = re.findall(r"\.\.\.|[,.?!:;\"()]|\n\n|\n|[^\s,.?!:;\"()]+(?:[.:][^\s,.?!:;\"()]+)*|\s+", t)
    out = []
    aspas_abertas = False
    for tok in toks:
        if tok.isspace() and "\n" not in tok:
            out.append(" ")
            continue
        if tok in ("\n", "\n\n"):
            if modo == "comandos":
                out.append(" nova linha " if tok == "\n" else " novo parágrafo ")
            else:
                out.append(" ")
            continue
        if tok in COMANDOS or tok in ('"', "(", ")"):
            dificil = tok in ('"', "(", ")", "!", "...", ";")
            falar = modo == "comandos" and (dificil or rng.random() < prob_cmd)
            if modo == "misto" and tok in (",", ".", "?") and rng.random() < prob_cmd:
                falar = True
            if falar:
                if tok == '"':
                    out.append(" fecha aspas " if aspas_abertas else " abre aspas ")
                    aspas_abertas = not aspas_abertas
                elif tok == "(":
                    out.append(" abre parênteses ")
                elif tok == ")":
                    out.append(" fecha parênteses ")
                else:
                    out.append(" " + COMANDOS[tok] + " ")
            elif modo in ("asr", "misto") and tok in (".", "?", ",", "!", ":", "..."):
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


def _pontuacao_errada(s, rng):
    """O Whisper às vezes põe ponto ou vírgula numa pausa no meio da frase."""
    palavras = s.split(" ")
    if len(palavras) < 6:
        return s
    i = rng.randrange(2, len(palavras) - 2)
    w = palavras[i]
    if not re.fullmatch(r"[a-zà-ÿ]+", w) or not re.fullmatch(r"[a-zà-ÿ]+", palavras[i + 1]):
        return s
    if rng.random() < 0.5:
        palavras[i] = w + "."
        palavras[i + 1] = palavras[i + 1][:1].upper() + palavras[i + 1][1:]
    else:
        palavras[i] = w + ","
    return " ".join(palavras)


def _minusculas(s, rng, manter_nomes):
    def f(m):
        w = m.group(0)
        if w in MARCAS:
            return w if rng.random() < 0.6 else w.lower()
        if re.search(r"[a-z][A-Z]|_|\d", w):  # código, camelCase, versão
            return w
        if w.isupper() and len(w) > 1:
            return w.lower() if w in SIGLAS and rng.random() < 0.5 else w
        antes = s[:m.start()].rstrip(" " + _M1 + _M2)
        if manter_nomes and w[:1].isupper() and antes and not antes.endswith((".", "?", "!", ":", "\n")):
            return w
        return w.lower()
    return re.sub(r"[\wÀ-ÿ]+", f, s)


# -------------------------------------------------------------- ruído de fala
def _muletas(s, rng, n):
    palavras = s.split(" ")
    for _ in range(n):
        if len(palavras) < 3:
            break
        mul = _escolhe(rng, MULETAS)
        livres = [i for i in range(len(palavras))
                  if (i == 0 or _livre(palavras[i - 1])) and _livre(palavras[i])
                  and not (mul.endswith("é") and "é" in (palavras[i - 1].lower().strip(",.?") if i else "",
                                                          palavras[i].lower().strip(",.?")))]
        if not livres:
            break
        pos = rng.choice(livres)
        if mul == "né" and rng.random() < 0.6:
            # "né" costuma fechar uma frase
            fins = [i for i, w in enumerate(palavras) if re.fullmatch(r"[a-zà-ÿA-ZÀ-Ý]+[.?,]", w)]
            if fins:
                i = rng.choice(fins)
                w = palavras[i]
                palavras[i] = w[:-1] + ", né" + w[-1]
                continue
        if mul == "é":
            if pos > 0 and not palavras[pos - 1].endswith((",", ".", "?")):
                palavras[pos - 1] += ","
            palavras.insert(pos, "é,")
        elif rng.random() < 0.5 and pos > 0:
            palavras.insert(pos, mul + ",")
        else:
            palavras.insert(pos, mul)
    return " ".join(palavras)


_CURTAS = {"o", "a", "os", "as", "de", "do", "da", "eu", "que", "no", "na", "pra", "se", "em", "com", "isso",
           "ele", "ela"}
_NUMEROS_FALADOS = {"um", "uma", "dois", "duas", "três", "quatro", "cinco", "seis", "sete", "oito", "nove", "dez",
                    "vinte", "trinta", "quarenta", "cinquenta", "cem", "cento", "mil", "e", "meia", "meio"}
# Palavras de comando falado e de código soletrado: repetir uma delas ou pôr
# hesitação no meio deixaria o rótulo ambíguo ("ponto properties ponto
# properties", "vinte é por cento").
_INTOCAVEIS = _NUMEROS_FALADOS | {
    "vírgula", "ponto", "final", "pontos", "nova", "linha", "novo", "parágrafo", "interrogação", "exclamação",
    "abre", "fecha", "aspas", "parênteses", "reticências", "arroba", "underline", "hífen", "barra", "por",
    "cento", "reais", "real", "centavos", "horas", "hora", "onze", "doze", "treze", "catorze", "quatorze",
    "quinze", "dezesseis", "dezessete", "dezoito", "dezenove", "sessenta", "setenta", "oitenta", "noventa",
    "duzentos", "trezentos", "quatrocentos", "quinhentos", "seiscentos", "setecentos", "oitocentos",
    "novecentos", "milhão", "milhões", "primeiro", "segundo", "terceiro", "quarto", "quinto", "primeira",
    "segunda", "terceira"}


def _livre(w):
    return bool(re.fullmatch(r"[a-zà-ÿA-ZÀ-Ý]+[,.?]?", w)) and w.lower().strip(",.?") not in _INTOCAVEIS


_ENFASE = {"muito", "muita", "nunca", "sempre", "bem", "super", "demais", "mesmo", "sim", "não", "nada", "tudo",
           "jamais", "bastante", "tão", "logo", "já", "agora", "rápido", "devagar", "obrigado", "obrigada"}


def _gagueira(s, rng):
    palavras = s.split(" ")
    if rng.random() < 0.5 and len(palavras) > 4:
        i = rng.randrange(0, len(palavras) - 2)
        par = palavras[i:i + 2]
        # Palavra de ênfase repetida fica no texto ("muito, muito obrigado"):
        # a gagueira não pode ensinar a apagá-la.
        if all(re.fullmatch(r"[a-zà-ÿA-ZÀ-Ý]+", w) and w.lower() not in _INTOCAVEIS and w.lower() not in _ENFASE
               for w in par):
            sep = ", " if rng.random() < 0.3 else " "
            return " ".join(palavras[:i]) + (" " if i else "") + " ".join(par) + sep + " ".join(palavras[i:])
    idx = [i for i, w in enumerate(palavras) if w.lower() in _CURTAS]
    if idx:
        i = rng.choice(idx)
        palavras.insert(i, palavras[i] + ("," if rng.random() < 0.3 else ""))
    return " ".join(palavras)


# ------------------------------------------------------------- autocorreções
def _outro_valor(tok, resto, rng):
    """Uma versão errada do mesmo tipo e gênero que tok, ou None."""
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
        tabela = _NUM_F if (low in _NUM_F and low not in _NUM_M) or _feminino_proximo(resto) else _NUM_M
        return _mesma_caixa(tok, rng.choice([x for x in tabela if x != low]))
    for d in DIAS_SEMANA:
        if low.startswith(d):
            return _mesma_caixa(tok, rng.choice([x for x in DIAS_SEMANA[:5] if x != d]) + tok[len(d):]) \
                if tok[len(d):] else _mesma_caixa(tok, rng.choice([x for x in DIAS_SEMANA if x != d]))
    if tok in NOMES:
        return rng.choice([n for n in NOMES if n != tok])
    if tok in CIDADES:
        return rng.choice([c for c in CIDADES if c != tok])
    if low in ALTERNATIVAS:
        return _mesma_caixa(tok, rng.choice(ALTERNATIVAS[low]))
    return None


def _alternativas_rx():
    chaves = sorted(ALTERNATIVAS, key=len, reverse=True)
    return "|".join(re.escape(k) for k in chaves)


_SLOT = re.compile(
    r"R\$ \d{1,3}(?:\.\d{3})*(?:,\d{2})?(?! ?(?:mil|milh|bilh))|\b\d{1,2}h(?:\d{2})?\b|\b\d{2}/\d{2}(?:/\d{4})?\b|\b\d+%|"
    r"\b(?:segunda|terça|quarta|quinta|sexta)(?:-feira)?\b|\bsábado\b|\bdomingo\b|"
    r"\b(?:" + "|".join(sorted((re.escape(n) for n in NOMES + CIDADES), key=len, reverse=True)) + r")\b|"
    r"(?i:\b(?:" + _alternativas_rx() + r"|" + "|".join(_NUM_M + _NUM_F[:1]) + r")\b)|"
    r"(?<![\w.,/$-])\d{1,4}(?![\w.,/%-]|h\b)")
_PREP = re.compile(r"(?i)\b(pra|para|pro|na|no|em|às|as|os|de|da|do|dia|até|com|o|a|à|ao|por|pela|pelo|um|uma)\s+$")
_FUNCIONAIS = {"se", "que", "e", "o", "a", "os", "as", "um", "uma", "de", "do", "da", "em", "no", "na", "pra",
               "para", "por", "com", "pro", "ao", "à", "mas", "ou", "quando", "como"}
_SUJEITO = re.compile(r"(?i)^(eu|a gente|ele|ela|nós|você|vocês|eles|elas)\s+")


def insere_correcao(limpo, rng):
    """Faz a pessoa dizer uma versão errada antes da certa (regra 2 ao contrário).

    A troca é de um valor, um dia, um nome, um lugar, uma ação ou uma palavra
    da mesma classe; o recomeço vai da própria palavra (com a preposição) ou
    do começo da oração ("quero comprar uma casa, na verdade, quero alugar uma
    casa na praia"). Devolve (texto com a marca da correção, info) ou (None, None).
    """
    linhas = limpo.split("\n")
    cand = []
    for li, ln in enumerate(linhas):
        if re.match(r"^(- |\d+\. )", ln) or ln.rstrip().endswith(":"):
            continue
        protegido = [(m.start(), m.end()) for m in _PROTEGIDOS.finditer(ln)]
        for m in _SLOT.finditer(ln):
            if any(a <= m.start() < b for a, b in protegido):
                continue
            cand.append((li, m))
    rng.shuffle(cand)
    if rng.random() < 0.4:
        # Números dominam os textos: no r1, 52% das autocorreções eram de
        # número e só 34 de 5.601 trocavam uma ação com "quer dizer" ("cancela
        # o pedido, quer dizer, pausa o pedido"). Aqui a ação ou palavra da
        # mesma classe vem primeiro.
        cand.sort(key=lambda c: c[1].group(0).lower() not in ALTERNATIVAS)
    for li, m in cand:
        ln = linhas[li]
        errado = _outro_valor(m.group(0), ln[m.end():], rng)
        if not errado or errado.lower() == m.group(0).lower():
            continue
        inicio = max([0] + [x.end() for x in re.finditer(r"[.?!:;,]\s+", ln[:m.start()])])
        tipo = "valor"
        r = m.start()
        prep = _PREP.search(ln[inicio:m.start()])
        if prep:
            r = inicio + prep.start()
        trecho = ln[inicio:m.start()]
        if rng.random() < 0.45 and 1 <= len(trecho.split()) <= 8 and not re.search(r"\d", trecho):
            tipo = "trecho"
            r = inicio
            suj = _SUJEITO.match(trecho)
            if suj and rng.random() < 0.6:
                r = inicio + suj.end()
        k = rng.choice([0, 0, 0, 1, 2] if tipo == "valor" else [0, 1, 2, 3, 12])
        cont = re.match(r"(?:\s+[\wÀ-ÿ$%/-]+){0," + str(k) + "}", ln[m.end():]).group(0)
        extra = None
        if tipo == "trecho" and cont and rng.random() < 0.6:
            # A frase repetida inteira pode trocar mais de um valor ("oito gigas
            # e dois núcleos, quer dizer, dezesseis gigas e quatro núcleos").
            for m2 in _SLOT.finditer(cont):
                outro = _outro_valor(m2.group(0), cont[m2.end():], rng)
                if outro and outro.lower() != m2.group(0).lower():
                    cont = cont[:m2.start()] + outro + cont[m2.end():]
                    extra = (m2.group(0), outro)
                    break
        errado_span = ln[r:m.start()] + errado + cont
        certo = ln[r:]
        marcador = _escolhe(rng, MARCADORES)
        eliptico = False
        palavras = ln[r:m.start()].split()
        if tipo == "trecho" and marcador in ("na verdade", "quer dizer", "ou melhor") and len(palavras) >= 4 \
                and rng.random() < 0.35:
            # Recomeço elíptico: a pessoa repete só o começo e a preposição
            # ("vou abrir o chamado pra infra. Na verdade, vou abrir pra
            # segurança"), e o texto limpo junta as duas partes.
            manter = palavras[:rng.choice([1, 2])]
            if manter[0].lower() in _FUNCIONAIS:
                manter = palavras[:2]
            fim = [palavras[-1]] if _PREP.search(palavras[-1] + " ") else []
            if len(manter) + len(fim) < len(palavras) and manter[-1].lower() not in _FUNCIONAIS:
                certo = " ".join(manter + fim) + " " + ln[m.start():]
                eliptico = True
        if r == 0 or ln[:r].rstrip().endswith((".", "?", "!")):
            # O recomeço não é começo de frase: perde a maiúscula, exceto nome.
            primeira = certo.split(" ", 1)[0]
            if primeira not in NOMES and primeira not in CIDADES and not primeira.isupper():
                certo = certo[:1].lower() + certo[1:]
        linhas[li] = ln[:r] + errado_span + f" {_M1}{marcador}{_M2} " + certo
        return "\n".join(linhas), {"tipo": tipo + (" elíptico" if eliptico else "") + (" dupla" if extra else ""),
                                   "certo": m.group(0), "errado": errado, "marcador": marcador}
    return None, None


def _expande_correcoes(s, rng, modo):
    def f(m):
        marcador = m.group(1)
        if modo in ("nenhuma", "comandos"):
            return " " + marcador + " "
        x = rng.random()
        if x < 0.5:
            return ", " + marcador + ", "
        if x < 0.7:
            return " " + marcador + ", "
        if x < 0.85 and marcador in ("na verdade", "aliás", "quer dizer", "ou melhor"):
            return ". " + marcador[:1].upper() + marcador[1:] + ", "
        return ", " + marcador + " "
    s = re.sub(r"[\s,]*" + _M1 + r"([^" + _M2 + r"]*)" + _M2 + r"[\s,]*", f, s)
    return s


# --------------------------------------------------------------- homófonos
def homofonos(limpo, rng):
    """Erros que o reconhecedor comete e o contexto denuncia (regra 5).

    Cada troca só acontece onde o texto limpo tem a palavra certa num contexto
    que a denuncia; a chance alta compensa a raridade dessas palavras.
    """
    trocas = []
    falado = limpo

    def uma(rx, novo, nome, chance=0.7, flags=0):
        nonlocal falado
        m = re.search(rx, falado, flags)
        if m and rng.random() < chance:
            texto = m.expand(novo) if "\\" in novo else novo
            falado = falado[:m.start()] + texto + falado[m.end():]
            trocas.append(nome)

    # "mas" e "mais" soam iguais em boa parte do Brasil.
    uma(r"(?<=, )mas\b|(?<=\. )Mas\b", "mais", "mas→mais", 0.85)
    uma(r"\bmais (?=tarde|cedo|rápido|devagar|barato|caro|um|uma|perto|longe|tempo|vezes)", "mas ", "mais→mas", 0.5)
    uma(r"\bconserto\b", "concerto", "conserto→concerto", 0.8)
    uma(r"\bconsertar\b", "concertar", "consertar→concertar", 0.8)
    uma(r"\bconcerto (?=d[aoe] |no |na |sinfônico|de música)", "conserto ", "concerto→conserto", 0.8)
    uma(r"\bhá (?=(\w+ )?(dias?|anos?|meses|mês|semanas?|horas?|minutos?|tempos?|muito tempo|pouco)\b)", "a ",
        "há→a")
    uma(r"\bdaqui a (?=\w)", "daqui há ", "a→há")
    uma(r"(?:^|(?<=[.!?] ))Por que\b(?=[^?\n]*\?)", "Porque", "por que→porque", 0.6)
    uma(r"(?<=[a-zà-ÿ] )porque (?=[a-zà-ÿ])", "por que ", "porque→por que", 0.4)
    uma(r"\bsessão (?=de (cinema|terapia|fotos|treino|massagem|fisioterapia)|do (filme|cinema)|da (tarde|noite))",
        "seção ", "sessão→seção", 0.8)
    uma(r"\bseção (?=d[eoa] |de esportes|do jornal|do site|do documento|do manual)", "sessão ", "seção→sessão", 0.8)
    uma(r"\btraz (?=o |a |os |as |um |uma )", "trás ", "traz→trás", 0.4)
    return falado, trocas


# ----------------------------------------------------- vocabulário e regras
def erra_grafia(termo, rng):
    """Uma grafia errada plausível para um termo (como um reconhecedor erraria)."""
    t = termo
    if t.isupper() and len(t) >= 3 and rng.random() < 0.5:
        corte = rng.randint(1, min(2, len(t) - 2))
        cabeca, cauda = t[:corte], t[corte:]
        if rng.random() < 0.4 and len(cauda) > 2 and cauda[0] in "AEIOU":
            cauda = cauda[1:]
        elif rng.random() < 0.3 and len(cabeca) > 1 and cabeca[-1] in "AEIOU":
            cabeca = cabeca[:-1]
        return (cabeca + rng.choice([" ", " ", ""]) + cauda).lower()
    s = _sem_acento(t).lower() if rng.random() < 0.6 else t.lower()
    trocas = [("ss", "ç"), ("ç", "ss"), ("s", "z"), ("z", "s"), ("ch", "x"), ("x", "ch"), ("qu", "k"),
              ("w", "u"), ("y", "i"), ("ph", "f"), ("th", "t"), ("e", "i"), ("o", "u"), ("ge", "gi"),
              ("k", "c"), ("l", "u"), ("ll", "l"), ("tt", "t"), ("h", ""), (" ", "")]
    rng.shuffle(trocas)
    feitas = 0
    for a, b in trocas:
        if a in s and feitas < 2:
            i = s.find(a) if rng.random() < 0.5 else s.rfind(a)
            if (a, b) == ("l", "u") and i + 1 < len(s) and s[i + 1] in "aeiouáéíóúâêôãõy":
                continue
            s = s[:i] + b + s[i + len(a):]
            feitas += 1
    if s.replace(" ", "") == t.lower().replace(" ", "") or not s.strip():
        s = s + ("i" if not s.endswith("i") else "e")
    return s


_TERMO = re.compile(r"\b(?:[A-Z]{3,}\d*|[A-Z][a-zà-ÿ]+(?:[A-Z][a-zà-ÿ]+)+|[A-Z][a-zà-ÿ]{3,}(?: [A-Z][a-zà-ÿ]{3,})?)\b")
_TERMOS_COMUNS = {"Oi", "Olá", "Bom", "Boa", "Obrigado", "Obrigada", "Preciso", "Pode", "Vou", "Quero", "Tudo",
                  "Hoje", "Amanhã", "Também", "Então", "Para", "Pra", "Depois", "Assim", "Quando", "Como", "Qual",
                  "Isso", "Essa", "Esse", "Este", "Esta", "Ainda", "Agora", "Sobre", "Sempre", "Nunca", "Muito",
                  "Vamos", "Faz", "Abre", "Roda", "Manda", "Coloca", "Olha", "Segue", "Gostaria", "Atenciosamente",
                  "Prezado", "Prezada", "Caro", "Cara", "Lembrete", "Tarefas", "Lista", "Passos", "Itens"}


_TECNICOS = ["merge request", "pull request", "deploy", "health check", "endpoint", "rollback", "feature flag",
             "dashboard", "branch", "commit", "rebase", "pipeline", "timeout", "backlog", "sprint", "hotfix",
             "staging", "cache", "token", "webhook", "backup", "release", "checkout", "frontend", "backend",
             "kubernetes", "docker", "nginx", "postgres", "grafana", "jira", "slack", "figma", "notion"]
_COMUNS_QUASE = {"quando", "porque", "depois", "sempre", "ainda", "também", "agora", "muito", "outra", "outro",
                 "nossa", "nosso", "minha", "nesse", "nessa", "desse", "dessa", "aquele", "aquela", "estou",
                 "estava", "tinha", "fazer", "pode", "preciso", "queria"}


def quase_termo(limpo, rng):
    """Um termo inventado que lembra uma palavra comum do texto, sem ser ela.

    Ensina a regra "sem forçar": "renda" não vira "Renave", "órbita" não vira
    "Orbitta" (dictation.json e dictation-dev.json).
    """
    palavras = [w for w in re.findall(r"\b[a-zà-ÿ]{5,}\b", limpo) if w not in _COMUNS_QUASE]
    if not palavras:
        return None
    w = rng.choice(palavras)
    base = _sem_acento(w).capitalize()
    jeito = rng.randrange(4)
    if jeito == 0:
        t = base[:-1] + rng.choice([c for c in "eiaox" if c != base[-1]])
    elif jeito == 1:
        t = base + rng.choice(["e", "x", "tt", "ah", "on"])
    elif jeito == 2:
        t = re.sub(r"([bcdfgklmnprstv])(?=[aeiou])", r"\1\1", base, count=1)
    else:
        t = base[:len(base) // 2 + 1] + rng.choice(["ve", "nex", "tix", "lar", "via"])
    if t.lower() == w.lower() or _sem_acento(t.lower()) == _sem_acento(w.lower()):
        return None
    return t


_PALAVRAS_MARCA = ["órbita", "renda", "ponte", "trilha", "aurora", "vértice", "lume", "safra", "farol", "âncora",
                   "bússola", "colmeia", "semente", "raiz", "horizonte", "cristal", "prisma", "vetor", "nuvem", "rota",
                   "fluxo", "nexo", "praça", "onda", "pulso", "trama", "brisa", "chave", "torre", "estrela", "jardim",
                   "caravela", "cometa", "mosaico", "oásis", "pilar", "planeta", "relâmpago", "sinal", "tecla"]
_CONTEXTO_MARCA = re.compile(r"\b(da|na|pela|pra|para a|com a|empresa|cliente|sistema|plataforma|app|aplicativo|"
                             r"projeto|produto|time|equipe|loja|banco|parceira|fornecedora|ferramenta) "
                             r"([A-ZÀ-Ý][a-zà-ÿ]+)\b(?! [A-ZÀ-Ý])")
_TITULOS = {"Dona", "Seu", "Senhor", "Senhora", "Doutor", "Doutora", "Professor", "Professora", "Tia", "Tio"}


# Coisas que costumam ser "de uma empresa" ("o contrato da Orbitta"): o
# terceiro lugar onde a marca entra quando o texto não cita empresa nem pessoa.
_COISA_DE_EMPRESA = re.compile(
    r"\b((?i:o) (?:contrato|pedido|orçamento|projeto|sistema|suporte|time|app|site|contato|relatório)|"
    r"(?i:a) (?:proposta|reunião|fatura|entrega|equipe|conta|parceria|apresentação|demo|nota fiscal))"
    r"\b(?! d[aoe]s? | com | [A-ZÀ-Ý])")


def marca_parecida(alvo, rng):
    """Troca um nome do texto por uma marca que soa como palavra comum.

    Devolve (alvo com a marca, fala com a palavra comum, marca) ou None. É o
    caso dev-termos-vocabulario ("o Quintiliano da orbita" com "Orbitta" no
    Vocabulário): o reconhecedor escreve a palavra comum, e o contexto de nome
    ("da", "empresa", "cliente") pede a marca. O quase_termo ensina o oposto.
    """
    cands = [m for m in _CONTEXTO_MARCA.finditer(alvo) if m.group(2) not in NOMES and m.group(2) not in CIDADES
             and m.group(2) not in _TERMOS_COMUNS and m.group(2) not in _TITULOS]
    nomes = [m for m in re.finditer(r"\b([A-ZÀ-Ý][a-zà-ÿ]+)\b(?! [A-ZÀ-Ý])", alvo) if m.group(1) in NOMES]
    coisas = list(_COISA_DE_EMPRESA.finditer(alvo))
    if not cands and not nomes and not coisas:
        return None
    w = rng.choice(_PALAVRAS_MARCA)
    base = _sem_acento(w).capitalize()
    jeito = rng.randrange(3)
    marca = base
    if jeito == 0:
        # Consoante dobrada entre vogais, como em Orbitta.
        marca = re.sub(r"(?<=[aeiou])([bcdfgklmnprstv])(?=[aeiou])", r"\1\1", base, count=1)
    elif jeito == 1:
        marca = base.replace("c", "k", 1) if "c" in base else base.replace("i", "y", 1)
    if marca == base:
        marca = base + rng.choice(["e", "x", "ah", "on", "y"])
    if marca.lower() == _sem_acento(w).lower():
        return None
    falada = w if rng.random() < 0.5 else _sem_acento(w)
    falada = falada.capitalize() if rng.random() < 0.3 else falada
    jeitos = [j for j, lista in (("empresa", cands), ("pessoa", nomes), ("coisa", coisas)) if lista]
    jeito = rng.choice(jeitos)
    if jeito == "empresa":
        m = rng.choice(cands)
        return alvo[:m.start(2)] + marca + alvo[m.end(2):], alvo[:m.start(2)] + falada + alvo[m.end(2):], marca
    if jeito == "pessoa":
        # Sem nome de empresa no texto: a pessoa citada ganha a empresa ("a
        # Carol da Orbitta"), como no caso do dev.
        m = rng.choice(nomes)
        prep = rng.choice([" da ", " da ", " lá da ", " do time da "])
    else:
        m = rng.choice(coisas)
        prep = rng.choice([" da ", " da ", " com a "])
    return (alvo[:m.end(1)] + prep + marca + alvo[m.end(1):], alvo[:m.end(1)] + prep + falada + alvo[m.end(1):],
            marca)


def termos_do_texto(limpo):
    vistos = [t for t in _TECNICOS if re.search(r"\b" + re.escape(t) + r"\b", limpo)]
    for m in _TERMO.finditer(limpo):
        w = m.group(0)
        if w.split(" ")[0] in _TERMOS_COMUNS or w.lower() in MESES or w.lower() in DIAS_SEMANA:
            continue
        inicio_frase = m.start() == 0 or limpo[max(0, m.start() - 2):m.start()] in (". ", "? ", "! ", ":\n") \
            or limpo[max(0, m.start() - 1):m.start()] == "\n"
        if inicio_frase and not (w.isupper() or re.search(r"[a-z][A-Z]", w)):
            continue
        if w not in vistos:
            vistos.append(w)
    return vistos


# ---------------------------------------------------------------- listas
def _fala_listas(t, rng, modo):
    """Transforma blocos de lista em enumeração falada (regra 9 ao contrário)."""
    linhas = t.split("\n")
    out, i = [], 0
    while i < len(linhas):
        ln = linhas[i]
        if re.match(r"^(- |\d+\. )", ln):
            bloco = []
            while i < len(linhas) and re.match(r"^(- |\d+\. )", linhas[i]):
                bloco.append(linhas[i])
                i += 1
            numerada = bloco[0][0].isdigit()
            itens = [re.sub(r"^(- |\d+\. )", "", b) for b in bloco]
            if numerada:
                ordinais = ORDINAIS_F if rng.random() < 0.2 else ORDINAIS
                partes = []
                for k, it in enumerate(itens):
                    ordn = ordinais[k] if k < len(ordinais) else extenso(k + 1)
                    sep = ", " if modo in ("asr", "misto") and rng.random() < 0.5 else " "
                    partes.append(ordn + sep + it)
                falado = " ".join(partes) if modo == "nenhuma" else ". ".join(partes) + "."
            else:
                if modo in ("asr", "misto"):
                    falado = ", ".join(itens[:-1]) + " e " + itens[-1] + "."
                elif rng.random() < 0.5:
                    falado = " ".join(itens[:-1]) + " e " + itens[-1]
                else:
                    falado = " ".join(itens)
            if out and out[-1].endswith(":"):
                cab = out.pop()
                cab = cab[:-1] if rng.random() < 0.85 or modo != "comandos" else cab
                falado = cab + " " + falado
            if i < len(linhas) and linhas[i].strip() and not re.match(r"^(- |\d+\. )", linhas[i]):
                # O que vem depois da lista: a linha nova é implícita (regra 9).
                falado = falado.rstrip() + " " + linhas[i].strip()
                i += 1
            out.append(falado)
            continue
        out.append(ln)
        i += 1
    return "\n".join(out)


def _palavras_em_algarismos(s):
    """O Whisper escreve "3 pessoas"; a regra 7 manda voltar para "três pessoas"."""
    mapa = {w: str(i + 2) for i, w in enumerate(_NUM_M)} | {"duas": "2"}
    return re.sub(r"\b(" + "|".join(mapa) + r")\b(?= [a-zà-ÿ]{3,})",
                  lambda m: mapa[m.group(1)], s)


# ---------------------------------------------------------------- montagem
def fala(limpo, rng, pool_termos=(), forcar=None):
    """Um exemplo: devolve dict(entrada, saida, termos, substituicoes, meta) ou None."""
    forcar = forcar or {}
    if re.search(r"\b0h|\[\[|[\ue000-\uf8ff]", limpo):
        return None
    if re.search(r"(?<!\n)\b1\. \S.{3,}?\b2\. ", limpo) or re.search(r"(?i), (quer dizer|ou melhor|digo),", limpo):
        return None
    meta = {}
    alvo = normaliza_limpo(limpo, rng)
    # Fecha a última frase com ponto (o gerador às vezes esquece em anotações).
    ultima = alvo.rstrip().split("\n")[-1]
    if ultima and not re.match(r"^(- |\d+\. )", ultima) and not re.search(r"[.?!:]$", ultima):
        alvo = alvo.rstrip() + "."
    # Lista sem frase de abertura (regra 9 vale "mesmo sem anúncio"): o
    # gerador sempre a escreve; em parte dos exemplos ela some dos dois lados.
    if rng.random() < 0.3:
        sem = re.sub(r"(?m)^[^\n]*:\n(?=(- |\d+\. ))", "", alvo, count=1)
        if sem != alvo and sem.strip():
            alvo = sem
            meta["lista_sem_abertura"] = True
    # Modo de pontuação da fala. Texto com parágrafos vai mais ao modo
    # comandos: no r1, "nova linha" apareceu em 1 de 5.601 exemplos e
    # "novo parágrafo" em 55, e o cmd-linha do dictation.json falhou.
    tem_paragrafo = bool(re.search(r"\n(?!(- |\d+\. ))", alvo))
    modo = forcar.get("modo") or _escolhe(rng, [(40, "nenhuma"), (30, "asr"), (22, "comandos"), (8, "misto")]
                                          if tem_paragrafo else
                                          [(45, "nenhuma"), (35, "asr"), (12, "comandos"), (8, "misto")])
    meta["modo"] = modo
    if modo == "comandos" and "!" not in alvo and rng.random() < 0.6:
        # Ponto de exclamação ditado vira "!". No r2, "ponto de exclamação"
        # ficou como palavra (assunto da frase) em 160 exemplos e virou "!" em
        # só 73, e o modelo trocou o comando por ponto final (dev-longo, passo
        # 40). Uma frase curta do texto ganha "!" e a pessoa dita o sinal.
        curtas = [m for m in re.finditer(r"(?:^|(?<=[.?!] )|(?<=\n))([A-ZÀ-Ý][^.?!:\n]{1,60})\.(?= |\n|$)", alvo)
                  if len(m.group(1).split()) <= 12 and not re.match(r"(- |\d+\. )", m.group(1))]
        if curtas:
            m = rng.choice(curtas)
            alvo = alvo[:m.end(1)] + "!" + alvo[m.end(1) + 1:]
            meta["exclamacao"] = True
    if modo == "comandos" and tem_paragrafo:
        # O gerador separa parágrafos com linha em branco; quem dita também
        # diz "nova linha". Metade das quebras vira linha simples.
        alvo = re.sub(r"\n\n(?!(- |\d+\. ))", lambda m: "\n" if rng.random() < 0.5 else "\n\n", alvo)
    if modo == "comandos" and rng.random() < 0.35:
        # Quebra ditada no meio de um parágrafo ("oi equipe nova linha segue o
        # relatório"): entre duas frases, fora das listas.
        fronteiras = [m for m in re.finditer(r"(?<=[.?!,]) (?=[A-ZÀ-Ý])", alvo)
                      if not re.match(r"(- |\d+\. )", alvo[alvo.rfind("\n", 0, m.start()) + 1:])]
        if fronteiras:
            m = rng.choice(fronteiras[:3] if rng.random() < 0.6 else fronteiras)
            antes = alvo[:m.start()]
            if antes.endswith(","):
                antes = antes[:-1]
            alvo = antes + ("\n" if rng.random() < 0.7 else "\n\n") + alvo[m.end():]
            meta["quebra_inserida"] = True
    if modo != "comandos":
        # Quebra que ninguém ditou não volta: o alvo vira um parágrafo só,
        # exceto em volta das listas. Sem comando falado, nada indica aspas,
        # parênteses, exclamação, reticências ou ponto e vírgula.
        alvo = _junta_paragrafos(alvo)
        alvo = _tira_marcas_dificeis(alvo)
        alvo = alvo.replace("...", ".").replace("!", ".").replace(";", ",")
        alvo = re.sub(r"\.(\s*\.)+", ".", alvo)
    # Termos do Vocabulário e Substituições (antes de falar, porque mexem nos dois lados).
    termos, subst = [], ""
    base_fala = alvo
    presentes = termos_do_texto(alvo)
    r = rng.random()

    def distratores(n):
        return [x for x in rng.sample(list(pool_termos), min(len(pool_termos), n)) if x not in alvo]

    # Mistura medida no r1: com 21% de listas sem termo na fala contra 11% com
    # termo a corrigir, o modelo deixou "da orbita" sem virar "Orbitta". Agora
    # ~13% corrigem (vocab, subst, marca) e ~14% têm lista sem termo na fala.
    if forcar.get("vocab") or (presentes and r < 0.17):
        escolhidos = rng.sample(presentes, min(len(presentes), rng.choice([1, 1, 2])))
        for t in escolhidos:
            # Cada ocorrência sai de um jeito, como o reconhecedor faz ("getran
            # 21 e o g tran 160"); às vezes uma delas sai certa.
            base_fala = re.sub(r"\b" + re.escape(t) + r"\b",
                               lambda m: m.group(0) if rng.random() < 0.15 else erra_grafia(t, rng), base_fala)
        termos = escolhidos + distratores(rng.randint(0, 6))
        if rng.random() < 0.3:
            quase = quase_termo(alvo, rng)
            if quase:
                termos.append(quase)
        rng.shuffle(termos)
        meta["vocab"] = escolhidos
    elif forcar.get("subst") or (presentes and r < 0.26):
        t = rng.choice(presentes)
        variantes = sorted({erra_grafia(t, rng) for _ in range(rng.randint(1, 3))})
        usada = rng.choice(variantes)
        usada = usada.title() if rng.random() < 0.3 else usada
        base_fala = re.sub(r"\b" + re.escape(t) + r"\b", usada, base_fala, count=1)
        regras = [", ".join(variantes) + " = " + t]
        for x in distratores(rng.randint(0, 3)):
            if x != t:
                regras.append(erra_grafia(x, rng) + " = " + x)
        rng.shuffle(regras)
        subst = "\n".join(regras)
        meta["subst"] = t
    elif (forcar.get("marca") or r < 0.36) and (par := marca_parecida(alvo, rng)):
        alvo, base_fala, marca = par
        termos = [marca] + distratores(rng.randint(0, 4))
        rng.shuffle(termos)
        meta["marca_parecida"] = marca
    elif rng.random() < 0.18:
        # Vocabulário ou Substituições sem nenhum termo na fala, às vezes com
        # um termo que lembra uma palavra do texto: nada pode mudar.
        quase = quase_termo(alvo, rng) if rng.random() < 0.5 else None
        if rng.random() < 0.7:
            termos = distratores(rng.randint(0 if quase else 1, 5)) + ([quase] if quase else [])
            rng.shuffle(termos)
        else:
            alvos = distratores(rng.randint(0 if quase else 1, 3)) + ([quase] if quase else [])
            subst = "\n".join(erra_grafia(x, rng) + " = " + x for x in alvos)
        if termos or subst:
            meta["termos_ausentes"] = True
            if quase:
                meta["quase_termo"] = quase
    # Homófonos.
    if forcar.get("homofono") or rng.random() < 0.6:
        base_fala, trocas = homofonos(base_fala, rng)
        if trocas:
            meta["homofonos"] = trocas
    # Autocorreção.
    if forcar.get("correcao") or rng.random() < 0.3:
        marcado, info = insere_correcao(base_fala, rng)
        if marcado:
            base_fala = marcado
            meta["correcao"] = info
    # Listas faladas.
    base_fala = _fala_listas(base_fala, rng, modo)
    # Números e endereços: por extenso, ou em algarismos como o Whisper entrega.
    digitos = rng.choice([0.0, 0.3, 0.7]) if modo in ("asr", "misto") else 0.0
    if digitos:
        base_fala = _palavras_em_algarismos(base_fala)
    meta["digitos"] = digitos
    falado = verbaliza(base_fala, rng, digitos)
    # Maiúsculas (antes de tirar a pontuação, para saber o que é começo de
    # frase e o que é nome) e pontuação.
    if modo in ("nenhuma", "comandos"):
        falado = _minusculas(falado, rng, manter_nomes=rng.random() < 0.5)
    prob_cmd = rng.uniform(0.6, 1.0)
    falado = _fala_pontuacao(falado, modo, rng, prob_cmd)
    if modo not in ("nenhuma", "comandos"):
        if rng.random() < 0.3:
            falado = falado[:1].lower() + falado[1:]
        if rng.random() < 0.15:
            falado = _pontuacao_errada(falado, rng)
            meta["pontuacao_errada"] = True
    # Muletas e gagueira.
    if rng.random() < 0.55:
        falado = _muletas(falado, rng, rng.choice([1, 1, 2, 2, 3, 4]))
        meta["muletas"] = True
    if rng.random() < 0.3:
        falado = _gagueira(falado, rng)
        meta["gagueira"] = True
    falado = _expande_correcoes(falado, rng, modo)
    falado = re.sub(r"\b([Àà])s (meio-dia)", lambda m: ("A" if m.group(1) == "À" else "a") + "o " + m.group(2), falado)
    falado = re.sub(r"\b([Àà])s (meia-noite)", r"\1 \2", falado)
    falado = re.sub(r"\s+", " ", falado).strip()
    falado = re.sub(r"\s+([,.?!])", r"\1", falado)
    falado = re.sub(r",\s*,", ",", falado)
    falado = re.sub(r"^[,.\s]+", "", falado)
    if re.search(r"\[\[|[\ue000-\uf8ff]", falado) or not falado:
        return None
    return {"entrada": falado, "saida": alvo.strip(), "termos": termos, "substituicoes": subst, "meta": meta}


def _demo(caminho, n):
    textos = [json.loads(x) for x in open(caminho, encoding="utf-8")]
    pool = ["GETRAN", "Renave", "Kubernetes", "PostgreSQL", "Brisamar", "SNA", "Teodósio"]
    rng = random.Random(7)
    for t in rng.sample(textos, min(n, len(textos))):
        ex = fala(t["texto"], rng, pool)
        if not ex:
            continue
        print(json.dumps(ex["meta"], ensure_ascii=False), ex["termos"] or "", repr(ex["substituicoes"]) if
              ex["substituicoes"] else "")
        print("  FALA:", ex["entrada"])
        print("  ALVO:", ex["saida"].replace("\n", " ⏎ "))


if __name__ == "__main__":
    _demo(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 10)
