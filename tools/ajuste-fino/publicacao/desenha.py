"""Desenha as imagens da página do surr-ditado-e2b no Hugging Face.

    python3 -I tools/ajuste-fino/publicacao/desenha.py

Grava em `tools/ajuste-fino/publicacao/assets/`:

- `faixa.svg`: a faixa do alto, no modelo das cópias (`tools/espelho-hf/`),
  com uma fala crua e o texto que o modelo devolveu de verdade;
- `resultados.svg`: três painéis (ditado, teste cego, memória), um eixo cada,
  com os números do `tools/ajuste-fino/README.md`;
- `como-funciona.svg`: da fala ao texto colado, com o mesmo exemplo.

As cores do gráfico passaram pelo validador do guia de visualização no fundo
escuro da faixa (#141a3a): violeta #9a7cff para o modelo e cinza #6c7299 para
o contexto. O cinza falha de propósito no piso de croma: é a cor de fundo do
destaque, não uma série.
"""
import json
import pathlib
import sys
from xml.sax.saxutils import escape

AQUI = pathlib.Path(__file__).resolve().parent
RAIZ = AQUI.parents[2]
sys.path.insert(0, str(RAIZ / "tools/espelho-hf"))
import espelha  # noqa: E402  (a faixa e o fundo são os mesmos das cópias)

DESTAQUE, CONTEXTO = "#9a7cff", "#6c7299"
TEXTO, TEXTO2, LINHA = "#eceaff", "#a9a6c9", "#2c3366"

# Um caso real do tools/eval/ditado.json, com a resposta que o modelo deu na
# rodada A1 do confere-ollama.sh (exemplo.json diz qual).
EXEMPLO = json.loads((AQUI / "exemplo.json").read_text(encoding="utf-8"))

# Números do tools/ajuste-fino/README.md (Resultado em resumo).
MODELOS = ["surr-ditado-e2b", "gemma4:12b-it-qat", "Claude Haiku 5.5 (nuvem)", "Gemma 4 E2B sem ajuste"]
PAINEIS = [
    ("Ditado natural", "casos certos, de 53", 53, [52, 52, 53, 38], "{:d}"),
    ("Teste cego", "casos certos, de 50", 50, [45, 45, 46, None], "{:d}"),
    ("Memória de vídeo", "GiB, com o modelo carregado", 8, [1.6, 7.6, "nuvem", None], "{:.1f}"),
]


def fundo(largura, altura):
    """O fundo da faixa (degradê, grade e brilhos), em outro tamanho."""
    svg = (RAIZ / "tools/espelho-hf/paginas/faixa.svg").read_text(encoding="utf-8")
    defs = svg[svg.index("<defs>"):svg.index("</defs>") + len("</defs>")]
    retangulos = "".join('<rect width="%d" height="%d" rx="24" fill="url(#%s)"/>' % (largura, altura, f)
                         for f in ("bg", "grid", "glowA", "glowB"))
    return defs + retangulos


def barra(x, y, comprimento, altura, cor):
    """Barra com a ponta de dado arredondada (4 px) e a base reta."""
    if comprimento < 4:
        return '<rect x="%d" y="%d" width="%.1f" height="%d" fill="%s"/>' % (x, y, comprimento, altura, cor)
    return ('<path d="M%d %d h%.1f a4 4 0 0 1 4 4 v%d a4 4 0 0 1 -4 4 h-%.1f z" fill="%s"/>'
            % (x, y, comprimento - 4, altura - 8, comprimento - 4, cor))


def resultados():
    """Três painéis empilhados, um eixo cada. Desenhado para a coluna do Hub
    (~600 px): com 880 de largura, o corpo de 20 vira ~13 px na tela."""
    largura, x_barra, max_barra = 880, 330, 400
    passo, grossura = 44, 22
    partes = []
    partes.append('<text x="40" y="62" class="t" font-size="30" font-weight="800" fill="%s">'
                  'O acerto do gemma4:12b com um quinto da memória</text>' % TEXTO)
    partes.append('<text x="40" y="96" class="t" font-size="19" fill="%s">Medido pelo surr em 02/12/2026, pelo '
                  'caminho do app, com a contagem estrita</text>' % TEXTO2)
    y = 150
    for titulo, sub, maximo, valores, formato in PAINEIS:
        # O subtítulo segue o título no mesmo texto (tspan): sem estimar largura.
        partes.append('<text x="40" y="%d" class="t" font-size="24" font-weight="700" fill="%s">%s'
                      '<tspan dx="12" font-size="18" font-weight="400" fill="%s">%s</tspan></text>'
                      % (y, TEXTO, escape(titulo), TEXTO2, escape(sub)))
        topo = y + 22
        partes.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="1"/>'
                      % (x_barra, topo - 6, x_barra, topo + 3 * passo + grossura + 6, LINHA))
        for i, v in enumerate(valores):
            yi = topo + i * passo
            peso = "700" if i == 0 else "500"
            partes.append('<text x="40" y="%d" class="t" font-size="20" font-weight="%s" fill="%s">%s</text>'
                          % (yi + 18, peso, TEXTO, escape(MODELOS[i])))
            if not isinstance(v, (int, float)):
                rotulo = "não medido" if v is None else v
                partes.append('<text x="%d" y="%d" class="t" font-size="18" font-style="italic" fill="%s">%s</text>'
                              % (x_barra + 12, yi + 17, TEXTO2, rotulo))
                continue
            comprimento = max_barra * v / maximo
            cor = DESTAQUE if i == 0 else CONTEXTO
            texto = formato.format(v).replace(".", ",")
            partes.append('<g>%s<title>%s, %s: %s</title></g>'
                          % (barra(x_barra, yi, comprimento, grossura, cor), escape(MODELOS[i]), escape(titulo), texto))
            partes.append('<text x="%.1f" y="%d" class="t" font-size="20" font-weight="%s" fill="%s">%s</text>'
                          % (x_barra + comprimento + 12, yi + 18, peso, TEXTO, texto))
        y = topo + 4 * passo + 50
    partes.append('<text x="40" y="%d" class="t" font-size="17" fill="%s">Contagem estrita: o caso só conta quando '
                  'a resposta do próprio modelo passa.</text>' % (y - 14, TEXTO2))
    partes.append('<text x="40" y="%d" class="t" font-size="17" fill="%s">Teste cego: 50 casos que ninguém viu antes '
                  'da medição final, feita uma vez. RTX 3060 12 GB.</text>' % (y + 12, TEXTO2))
    altura = y + 44
    rotulo = ("Resultados: surr-ditado-e2b acerta 52 de 53 casos do ditado e 45 de 50 no teste cego, como o "
              "gemma4:12b, com 1,6 GiB de vídeo contra 7,6.")
    return envelope(largura, altura, rotulo, fundo(largura, altura) + "".join(partes))


def passo_do_fluxo(y, numero, titulo, linhas, destaque=False):
    cor, op, borda, borda_op = (("#1fd1c1", "0.10", "#3fd8c8", "0.45") if destaque
                                else ("#ffffff", "0.05", "#ffffff", "0.12"))
    s = ['<g transform="translate(40 %d)">' % y,
         '<rect width="800" height="118" rx="18" fill="%s" fill-opacity="%s" stroke="%s" stroke-opacity="%s"/>'
         % (cor, op, borda, borda_op),
         '<circle cx="50" cy="59" r="24" fill="url(#mic)"/>',
         '<text x="50" y="67" class="t" font-size="22" font-weight="800" text-anchor="middle" fill="#ffffff">%s</text>'
         % numero,
         '<text x="98" y="46" class="t" font-size="24" font-weight="700" fill="%s">%s</text>' % (TEXTO, escape(titulo))]
    for i, (texto, tom) in enumerate(linhas):
        s.append('<text x="98" y="%d" class="t" font-size="19" fill="%s"%s>%s</text>'
                 % (78 + 25 * i, {"forte": TEXTO, "fraco": TEXTO2, "cru": "#c9c6e3"}[tom],
                    ' font-style="italic"' if tom == "cru" else "", escape(texto)))
    s.append("</g>")
    return "".join(s)


def como_funciona():
    """Quatro passos empilhados, para a coluna estreita da página do Hub."""
    largura = 880
    partes = ['<text x="40" y="62" class="t" font-size="30" font-weight="800" fill="%s">Da fala ao texto pronto, '
              'sem sair do computador</text>' % TEXTO,
              '<text x="40" y="96" class="t" font-size="19" fill="%s">O surr transcreve, o surr-ditado-e2b limpa, e o '
              'texto é colado onde estava o cursor.</text>' % TEXTO2]
    passos = [
        ("1", "Você fala", [("Segure Pause e fale. O surr grava só enquanto a tecla", "fraco"),
                            ("está apertada.", "fraco")], False),
        ("2", "O surr transcreve, no seu computador", [("Whisper ou Parakeet devolvem a fala crua:", "fraco"),
                                                       ("“%s”" % EXEMPLO["cru"], "cru")], False),
        ("3", "O surr-ditado-e2b limpa", [("Pontuação, maiúsculas, números, autocorreção, listas e", "fraco"),
                                          ("comandos falados. No Ollama, na placa de vídeo ou só no processador.", "fraco")],
         True),
        ("4", "O texto pronto é colado no cursor", [("“%s”" % EXEMPLO["limpo"], "forte")], False),
    ]
    y = 124
    for numero, titulo, linhas, destaque in passos:
        partes.append(passo_do_fluxo(y, numero, titulo, linhas, destaque))
        y += 118
        if numero != "4":
            partes.append('<path d="M440 %d v16 m-8 -8 8 8 8 -8" fill="none" stroke="#b9b2ff" stroke-width="2.5" '
                          'stroke-linecap="round" stroke-linejoin="round"/>' % (y + 6))
            y += 30
    altura = y + 36
    rotulo = "Como funciona: a fala vira transcrição crua, o surr-ditado-e2b limpa e o texto pronto é colado."
    return envelope(largura, altura, rotulo, fundo(largura, altura) + "".join(partes))


def envelope(largura, altura, rotulo, miolo):
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d" role="img" '
            'aria-label="%s">\n%s\n</svg>\n' % (largura, altura, largura, altura, escape(rotulo), miolo))


def main():
    destino = AQUI / "assets"
    destino.mkdir(exist_ok=True)
    (destino / "faixa.svg").write_text(espelha.faixa("surr-ditado-e2b"), encoding="utf-8")
    (destino / "resultados.svg").write_text(resultados(), encoding="utf-8")
    (destino / "como-funciona.svg").write_text(como_funciona(), encoding="utf-8")
    print("gravado em", destino.relative_to(RAIZ))


if __name__ == "__main__":
    main()
