#!/usr/bin/env python3
"""Builds the light table for the visual refinement (docs/design/REQUEST.md, section 4).

usage: python3 -I tools/design/desk.py <out.html> <label>=<folder> [<label>=<folder> …] [--diff] [--title T] [--default-theme dark]

Each folder is a portrait (tools/design/portrait.sh). The table puts, row by
row, the same image from every portrait (before, after…), and on the same row
the light next to the dark: the theme comes from the name ("light"/"dark" as a
word of the path) and becomes a column. With --diff, the last column of each
theme shows the pixels that change between the first and the last portrait
(through measure.py).

The page is static: the paths are relative to the HTML's folder, so serve the
parent folder over HTTP (Playwright refuses file://), for example
  python3 -m http.server --bind 127.0.0.1 8765 --directory build-design
and open http://127.0.0.1:8765/desk/.

Page controls: text filter, zoom (1×–8×, not interpolated), background
under the transparent images (checkerboard, light wallpaper, dark, busy,
white, black) and "only what changed".
"""
import html
import os
import re
import subprocess
import sys

# The theme comes from three places, and only from them: a folder named
# light/dark (the portrait's capsule), the surr-snapshot name
# (04-capsule-light-980x700.png) and the -theme-light suffix (labs). A bare
# "light" in the name is the lab's backdrop, not the theme.
THEME = re.compile(r"(?:(?<=/)|^)(light|dark)(?=/)"
                   r"|(?<=-)(light|dark)(?=-\d+x\d+)"
                   r"|(?<=-theme-)(light|dark)(?![a-z])")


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
    # The -theme-x suffix vanishes entirely: so the "before" without a theme in
    # the name (the old capsule was always dark) lands on the same row as the
    # "after".
    key = re.sub(r"-theme-(light|dark)(?![a-z])", "", rel)
    return THEME.sub("·", key), theme


def diff_image(a, b, out):
    os.makedirs(os.path.dirname(out), exist_ok=True)
    here = os.path.dirname(os.path.abspath(__file__))
    r = subprocess.run([sys.executable, "-I", os.path.join(here, "measure.py"), "difference", a, b,
                        "-o", out], capture_output=True, text=True)
    return r.stdout.strip() or r.stderr.strip()


def main():
    args = sys.argv[1:]
    title = "Light table — surr"
    want_diff = False
    if "--title" in args:
        i = args.index("--title")
        title = args[i + 1]
        del args[i:i + 2]
    if "--diff" in args:
        args.remove("--diff")
        want_diff = True
    # Theme for whatever does not say it in the name (the capsule lab from
    # before 0.7, when it was always dark): --default-theme dark.
    default_theme = "—"
    if "--default-theme" in args:
        i = args.index("--default-theme")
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

    # key → theme → label → path
    table = {}
    for label, path in roots:
        for rel, full in collect(path).items():
            key, theme = key_and_theme(rel, default_theme)
            table.setdefault(key, {}).setdefault(theme, {})[label] = full

    themes = ["light", "dark", "—"]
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
                    cells.append(f'<figure class="missing"><figcaption>{html.escape(label)} · {theme}'
                                 f'</figcaption><div>no image</div></figure>')
            if want_diff and len(labels) > 1 and labels[0] in per and labels[-1] in per:
                dpath = os.path.join(outdir, "diff", theme, key.replace("/", "__"))
                note = diff_image(per[labels[0]], per[labels[-1]], dpath)
                if not note.startswith("0 pixels"):
                    changed = True
                img = (f'<img loading="lazy" src="{html.escape(os.path.relpath(dpath, outdir))}">'
                       if os.path.exists(dpath) else "")
                cells.append(f'<figure class="diff"><figcaption>difference · {theme}</figcaption>'
                             f'{img}<p>{html.escape(note)}</p></figure>')
        cls = "row changed" if changed else "row"
        rows.append(f'<section class="{cls}" data-key="{html.escape(key.lower())}">'
                    f'<h2>{html.escape(key)}</h2><div class="cells">{"".join(cells)}</div></section>')

    page = TEMPLATE.replace("{{TITLE}}", html.escape(title)) \
                   .replace("{{LABELS}}", html.escape(" · ".join(labels))) \
                   .replace("{{N}}", str(len(rows))) \
                   .replace("{{ROWS}}", "\n".join(rows))
    os.makedirs(outdir, exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        f.write(page)
    print(f"{out}: {len(rows)} rows, portraits: {', '.join(labels)}")


TEMPLATE = """<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>{{TITLE}}</title>
<style>
:root { --z: 1; --backdrop: repeating-conic-gradient(#c8c8cc 0 25%, #f0f0f2 0 50%) 0 0 / 16px 16px; }
body { margin: 0; font: 14px/1.4 "Noto Sans", sans-serif; background: #202024; color: #e8e8ec; }
header { position: sticky; top: 0; z-index: 2; display: flex; gap: 16px; align-items: center;
         flex-wrap: wrap; padding: 10px 16px; background: #141418; border-bottom: 1px solid #333; }
header h1 { font-size: 16px; margin: 0 12px 0 0; }
header label { display: flex; gap: 6px; align-items: center; }
input[type=search] { width: 280px; }
section.row { padding: 12px 16px; border-bottom: 1px solid #2c2c32; }
section.row h2 { font: 600 13px/1.3 monospace; margin: 0 0 8px; color: #b9b9c4; }
.cells { display: flex; flex-wrap: wrap; gap: 12px; align-items: flex-start; }
figure { margin: 0; }
figcaption { font-size: 12px; color: #9a9aa6; margin-bottom: 4px; }
figure img { display: block; background: var(--backdrop); zoom: var(--z);
             image-rendering: pixelated; outline: 1px dashed #444; }
figure.missing div { width: 160px; height: 60px; display: grid; place-items: center;
                   color: #777; border: 1px dashed #444; }
figure.diff img { background: #000; }
figure.diff p { margin: 4px 0 0; font-size: 12px; color: #f0a35e; max-width: 360px; }
body.only-changed section.row:not(.changed) { display: none; }
</style></head>
<body>
<header>
  <h1>{{TITLE}}</h1><span>{{LABELS}} · {{N}} rows</span>
  <label>filter <input type="search" id="filter" placeholder="e.g. capsule-classic, dark, 760x520"></label>
  <label>zoom <select id="zoom"><option>1</option><option>2</option><option>3</option>
    <option>4</option><option>8</option></select>×</label>
  <label>backdrop <select id="backdrop">
    <option value="repeating-conic-gradient(#c8c8cc 0 25%, #f0f0f2 0 50%) 0 0 / 16px 16px">checkerboard</option>
    <option value="linear-gradient(160deg, #eef1f7, #d9dfeb 55%, #f6f2ea)">light wallpaper</option>
    <option value="linear-gradient(160deg, #1d2233, #10131c 55%, #241b33)">dark wallpaper</option>
    <option value="radial-gradient(circle at 20% 30%, #ffcf6b 0 12%, transparent 13%), radial-gradient(circle at 70% 60%, #3fb6ff 0 18%, transparent 19%), linear-gradient(120deg, #f7f7f7 0 30%, #232831 30% 55%, #9bd18b 55%)">busy</option>
    <option value="#ffffff">white</option><option value="#000000">black</option>
  </select></label>
  <label><input type="checkbox" id="changed"> only what changed</label>
</header>
<main>
{{ROWS}}
</main>
<script>
const filter = document.getElementById('filter');
filter.addEventListener('input', () => {
  const terms = filter.value.toLowerCase().split(/\\s+/).filter(Boolean);
  document.querySelectorAll('section.row').forEach(s => {
    const k = s.dataset.key;
    s.style.display = terms.every(t => k.includes(t)) ? '' : 'none';
  });
});
document.getElementById('zoom').addEventListener('change', e =>
  document.documentElement.style.setProperty('--z', e.target.value));
document.getElementById('backdrop').addEventListener('change', e =>
  document.documentElement.style.setProperty('--backdrop', e.target.value));
document.getElementById('changed').addEventListener('change', e =>
  document.body.classList.toggle('only-changed', e.target.checked));
</script>
</body></html>
"""

if __name__ == "__main__":
    main()
