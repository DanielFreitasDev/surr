#!/usr/bin/env python3
"""Gera a mesa de luz do refino visual (docs/design/REQUEST.md, seção 4).

uso: python3 -I tools/design/desk.py <saida.html> <rótulo>=<pasta> [<rótulo>=<pasta> …] [--diff] [--titulo T] [--tema-padrao escuro]

Cada pasta é um retrato (tools/design/portrait.sh). A mesa junta, linha a
linha, a mesma imagem em todos os retratos (antes, depois…), e na mesma linha
o claro ao lado do escuro: o tema sai do nome ("claro"/"escuro" como palavra
do caminho) e vira coluna. Com --diff, a última coluna de cada tema mostra os
pixels que mudam entre o primeiro e o último retrato (via measure.py).

A página é estática: os caminhos são relativos à pasta do HTML, então sirva
a pasta-mãe por HTTP (o Playwright recusa file://), por exemplo
  python3 -m http.server --bind 127.0.0.1 8765 --directory build-design
e abra http://127.0.0.1:8765/mesa/.

Controles da página: filtro por texto, ampliação (1×–8×, sem interpolar),
fundo sob as imagens transparentes (xadrez, papel de parede claro, escuro,
movimentado, branco, preto) e "só o que mudou".
"""
import html
import os
import re
import subprocess
import sys

# O tema vem de três lugares, e só deles: uma pasta chamada claro/escuro (a
# cápsula do retrato), o nome do surr-snapshot (04-capsula-claro-980x700.png)
# e o sufixo -tema-claro (laboratórios). "claro" solto no nome é o fundo do
# laboratório, não o tema.
THEME = re.compile(r"(?:(?<=/)|^)(claro|escuro)(?=/)"
                   r"|(?<=-)(claro|escuro)(?=-\d+x\d+)"
                   r"|(?<=-tema-)(claro|escuro)(?![a-z])")


def collect(root):
    files = {}
    for base, _, names in os.walk(root):
        for n in names:
            if n.lower().endswith(".png"):
                full = os.path.join(base, n)
                rel = os.path.relpath(full, root)
                files[rel] = full
    return files


def key_and_theme(rel, default="—"):
    found = [m.group(m.lastindex) for m in THEME.finditer(rel)]
    theme = found[-1] if found else default
    # O sufixo -tema-x some inteiro: assim o "antes" sem tema no nome (a
    # cápsula de antes era sempre escura) cai na mesma linha do "depois".
    key = re.sub(r"-tema-(claro|escuro)(?![a-z])", "", rel)
    return THEME.sub("·", key), theme


def diff_image(a, b, out):
    os.makedirs(os.path.dirname(out), exist_ok=True)
    here = os.path.dirname(os.path.abspath(__file__))
    r = subprocess.run([sys.executable, "-I", os.path.join(here, "measure.py"), "diferenca", a, b,
                        "-o", out], capture_output=True, text=True)
    return r.stdout.strip() or r.stderr.strip()


def main():
    args = sys.argv[1:]
    title = "Mesa de luz — surr"
    want_diff = False
    if "--titulo" in args:
        i = args.index("--titulo")
        title = args[i + 1]
        del args[i:i + 2]
    if "--diff" in args:
        args.remove("--diff")
        want_diff = True
    # Tema de quem não diz o tema no nome (o laboratório da cápsula de antes
    # da 0.7, quando ela era sempre escura): --tema-padrao escuro.
    default_theme = "—"
    if "--tema-padrao" in args:
        i = args.index("--tema-padrao")
        default_theme = args[i + 1]
        del args[i:i + 2]
    if len(args) < 2:
        print(__doc__)
        sys.exit(2)
    out = os.path.abspath(args[0])
    outdir = os.path.dirname(out)
    roots = []
    for spec in args[1:]:
        label, _, path = spec.partition("=")
        roots.append((label, os.path.abspath(path)))

    # chave → tema → rótulo → caminho
    table = {}
    for label, path in roots:
        for rel, full in collect(path).items():
            key, theme = key_and_theme(rel, default_theme)
            table.setdefault(key, {}).setdefault(theme, {})[label] = full

    themes = ["claro", "escuro", "—"]
    labels = [l for l, _ in roots]
    rows = []
    for key in sorted(table):
        cells = []
        changed = False
        for theme in themes:
            if theme not in table[key]:
                continue
            per = table[key][theme]
            for label in labels:
                if label in per:
                    src = os.path.relpath(per[label], outdir)
                    cells.append(f'<figure><figcaption>{html.escape(label)} · {theme}</figcaption>'
                                 f'<img loading="lazy" src="{html.escape(src)}"></figure>')
                else:
                    cells.append(f'<figure class="falta"><figcaption>{html.escape(label)} · {theme}'
                                 f'</figcaption><div>sem imagem</div></figure>')
            if want_diff and len(labels) > 1 and labels[0] in per and labels[-1] in per:
                dpath = os.path.join(outdir, "diff", theme, key.replace("/", "__"))
                note = diff_image(per[labels[0]], per[labels[-1]], dpath)
                if not note.startswith("0 pixels"):
                    changed = True
                img = (f'<img loading="lazy" src="{html.escape(os.path.relpath(dpath, outdir))}">'
                       if os.path.exists(dpath) else "")
                cells.append(f'<figure class="diff"><figcaption>diferença · {theme}</figcaption>'
                             f'{img}<p>{html.escape(note)}</p></figure>')
        cls = "linha mudou" if changed else "linha"
        rows.append(f'<section class="{cls}" data-chave="{html.escape(key.lower())}">'
                    f'<h2>{html.escape(key)}</h2><div class="celulas">{"".join(cells)}</div></section>')

    page = TEMPLATE.replace("{{TITULO}}", html.escape(title)) \
                   .replace("{{ROTULOS}}", html.escape(" · ".join(labels))) \
                   .replace("{{N}}", str(len(rows))) \
                   .replace("{{LINHAS}}", "\n".join(rows))
    os.makedirs(outdir, exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        f.write(page)
    print(f"{out}: {len(rows)} linhas, retratos: {', '.join(labels)}")


TEMPLATE = """<!DOCTYPE html>
<html lang="pt-BR"><head><meta charset="utf-8"><title>{{TITULO}}</title>
<style>
:root { --z: 1; --fundo: repeating-conic-gradient(#c8c8cc 0 25%, #f0f0f2 0 50%) 0 0 / 16px 16px; }
body { margin: 0; font: 14px/1.4 "Noto Sans", sans-serif; background: #202024; color: #e8e8ec; }
header { position: sticky; top: 0; z-index: 2; display: flex; gap: 16px; align-items: center;
         flex-wrap: wrap; padding: 10px 16px; background: #141418; border-bottom: 1px solid #333; }
header h1 { font-size: 16px; margin: 0 12px 0 0; }
header label { display: flex; gap: 6px; align-items: center; }
input[type=search] { width: 280px; }
section.linha { padding: 12px 16px; border-bottom: 1px solid #2c2c32; }
section.linha h2 { font: 600 13px/1.3 monospace; margin: 0 0 8px; color: #b9b9c4; }
.celulas { display: flex; flex-wrap: wrap; gap: 12px; align-items: flex-start; }
figure { margin: 0; }
figcaption { font-size: 12px; color: #9a9aa6; margin-bottom: 4px; }
figure img { display: block; background: var(--fundo); zoom: var(--z);
             image-rendering: pixelated; outline: 1px dashed #444; }
figure.falta div { width: 160px; height: 60px; display: grid; place-items: center;
                   color: #777; border: 1px dashed #444; }
figure.diff img { background: #000; }
figure.diff p { margin: 4px 0 0; font-size: 12px; color: #f0a35e; max-width: 360px; }
body.so-mudou section.linha:not(.mudou) { display: none; }
</style></head>
<body>
<header>
  <h1>{{TITULO}}</h1><span>{{ROTULOS}} · {{N}} linhas</span>
  <label>filtro <input type="search" id="filtro" placeholder="ex.: capsula-classica, escuro, 760x520"></label>
  <label>ampliação <select id="zoom"><option>1</option><option>2</option><option>3</option>
    <option>4</option><option>8</option></select>×</label>
  <label>fundo <select id="fundo">
    <option value="repeating-conic-gradient(#c8c8cc 0 25%, #f0f0f2 0 50%) 0 0 / 16px 16px">xadrez</option>
    <option value="linear-gradient(160deg, #eef1f7, #d9dfeb 55%, #f6f2ea)">papel de parede claro</option>
    <option value="linear-gradient(160deg, #1d2233, #10131c 55%, #241b33)">papel de parede escuro</option>
    <option value="radial-gradient(circle at 20% 30%, #ffcf6b 0 12%, transparent 13%), radial-gradient(circle at 70% 60%, #3fb6ff 0 18%, transparent 19%), linear-gradient(120deg, #f7f7f7 0 30%, #232831 30% 55%, #9bd18b 55%)">movimentado</option>
    <option value="#ffffff">branco</option><option value="#000000">preto</option>
  </select></label>
  <label><input type="checkbox" id="mudou"> só o que mudou</label>
</header>
<main>
{{LINHAS}}
</main>
<script>
const filtro = document.getElementById('filtro');
filtro.addEventListener('input', () => {
  const termos = filtro.value.toLowerCase().split(/\\s+/).filter(Boolean);
  document.querySelectorAll('section.linha').forEach(s => {
    const k = s.dataset.chave;
    s.style.display = termos.every(t => k.includes(t)) ? '' : 'none';
  });
});
document.getElementById('zoom').addEventListener('change', e =>
  document.documentElement.style.setProperty('--z', e.target.value));
document.getElementById('fundo').addEventListener('change', e =>
  document.documentElement.style.setProperty('--fundo', e.target.value));
document.getElementById('mudou').addEventListener('change', e =>
  document.body.classList.toggle('so-mudou', e.target.checked));
</script>
</body></html>
"""

if __name__ == "__main__":
    main()
