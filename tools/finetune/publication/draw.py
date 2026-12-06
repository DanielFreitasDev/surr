"""Draws the images for the surr-ditado-e2b page on Hugging Face.

    python3 -I tools/finetune/publication/draw.py

Writes to `tools/finetune/publication/assets/`:

- `banner.svg`: the top banner, in the template of the copies
  (`tools/hf-mirror/`), with a raw utterance and the text the model really
  returned;
- `results.svg`: three panels (dictation, blind test, memory), one axis each,
  with the numbers from `tools/finetune/README.md`;
- `how-it-works.svg`: from speech to pasted text, with the same example.

The chart colors went through the validator of the visualization guide on the
banner's dark background (#141a3a): violet #9a7cff for the model and gray
#6c7299 for the context. The gray fails the chroma floor on purpose: it is the
highlight's background color, not a series.
"""
import json
import pathlib
import sys
from xml.sax.saxutils import escape

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / "tools/hf-mirror"))
import mirror  # noqa: E402  (the banner and the background are the same as the copies')

HIGHLIGHT, CONTEXT = "#9a7cff", "#6c7299"
TEXT, TEXT2, LINE = "#eceaff", "#a9a6c9", "#2c3366"

# A real case from tools/eval/dictation.json, with the answer the model gave in
# round A1 of check-ollama.sh (example.json says which). The keys of
# example.json ("caso", "cru", "limpo") are stored data and stay in Portuguese.
EXAMPLE = json.loads((HERE / "example.json").read_text(encoding="utf-8"))

# Numbers from tools/finetune/README.md (Results at a glance).
MODELS = ["surr-ditado-e2b", "gemma4:12b-it-qat", "Claude Haiku 5.5 (cloud)", "Gemma 4 E2B, untuned"]
PANELS = [
    ("Natural dictation", "correct cases, of 53", 53, [52, 52, 53, 38], "{:d}"),
    ("Blind test", "correct cases, of 50", 50, [45, 45, 46, None], "{:d}"),
    ("Video memory", "GiB, with the model loaded", 8, [1.6, 7.6, "cloud", None], "{:.1f}"),
]


def background(width, height):
    """The banner's background (gradient, grid and glows), at another size."""
    svg = (ROOT / "tools/hf-mirror/pages/badge.svg").read_text(encoding="utf-8")
    defs = svg[svg.index("<defs>"):svg.index("</defs>") + len("</defs>")]
    rectangles = "".join('<rect width="%d" height="%d" rx="24" fill="url(#%s)"/>' % (width, height, f)
                         for f in ("bg", "grid", "glowA", "glowB"))
    return defs + rectangles


def bar(x, y, length, height, color):
    """A bar with a rounded data end (4 px) and a straight base."""
    if length < 4:
        return '<rect x="%d" y="%d" width="%.1f" height="%d" fill="%s"/>' % (x, y, length, height, color)
    return ('<path d="M%d %d h%.1f a4 4 0 0 1 4 4 v%d a4 4 0 0 1 -4 4 h-%.1f z" fill="%s"/>'
            % (x, y, length - 4, height - 8, length - 4, color))


def results():
    """Three stacked panels, one axis each. Drawn for the Hub's column
    (~600 px): at a width of 880, the size-20 body text becomes ~13 px on screen."""
    width, bar_x, max_bar = 880, 330, 400
    step, thickness = 44, 22
    parts = []
    parts.append('<text x="40" y="62" class="t" font-size="30" font-weight="800" fill="%s">'
                 'gemma4:12b accuracy with a fifth of the memory</text>' % TEXT)
    parts.append('<text x="40" y="96" class="t" font-size="19" fill="%s">Measured by surr on 2026-12-02, through '
                 'the app\'s own path, with strict counting</text>' % TEXT2)
    y = 150
    for title, subtitle, maximum, values, number_format in PANELS:
        # The subtitle follows the title in the same text (tspan): no width guessing.
        parts.append('<text x="40" y="%d" class="t" font-size="24" font-weight="700" fill="%s">%s'
                     '<tspan dx="12" font-size="18" font-weight="400" fill="%s">%s</tspan></text>'
                     % (y, TEXT, escape(title), TEXT2, escape(subtitle)))
        top = y + 22
        parts.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="1"/>'
                     % (bar_x, top - 6, bar_x, top + 3 * step + thickness + 6, LINE))
        for i, v in enumerate(values):
            yi = top + i * step
            weight = "700" if i == 0 else "500"
            parts.append('<text x="40" y="%d" class="t" font-size="20" font-weight="%s" fill="%s">%s</text>'
                         % (yi + 18, weight, TEXT, escape(MODELS[i])))
            if not isinstance(v, (int, float)):
                label = "not measured" if v is None else v
                parts.append('<text x="%d" y="%d" class="t" font-size="18" font-style="italic" fill="%s">%s</text>'
                             % (bar_x + 12, yi + 17, TEXT2, label))
                continue
            length = max_bar * v / maximum
            color = HIGHLIGHT if i == 0 else CONTEXT
            text = number_format.format(v)
            parts.append('<g>%s<title>%s, %s: %s</title></g>'
                         % (bar(bar_x, yi, length, thickness, color), escape(MODELS[i]), escape(title), text))
            parts.append('<text x="%.1f" y="%d" class="t" font-size="20" font-weight="%s" fill="%s">%s</text>'
                         % (bar_x + length + 12, yi + 18, weight, TEXT, text))
        y = top + 4 * step + 50
    parts.append('<text x="40" y="%d" class="t" font-size="17" fill="%s">Strict counting: a case only counts when '
                 'the model\'s own answer passes.</text>' % (y - 14, TEXT2))
    parts.append('<text x="40" y="%d" class="t" font-size="17" fill="%s">Blind test: 50 cases nobody saw before '
                 'the final measurement, run once. RTX 3060 12 GB.</text>' % (y + 12, TEXT2))
    height = y + 44
    label = ("Results: surr-ditado-e2b gets 52 of 53 dictation cases and 45 of 50 in the blind test, like "
             "gemma4:12b, with 1.6 GiB of VRAM against 7.6.")
    return envelope(width, height, label, background(width, height) + "".join(parts))


def flow_step(y, number, title, lines, highlight=False):
    color, opacity, border, border_opacity = (("#1fd1c1", "0.10", "#3fd8c8", "0.45") if highlight
                                              else ("#ffffff", "0.05", "#ffffff", "0.12"))
    s = ['<g transform="translate(40 %d)">' % y,
         '<rect width="800" height="118" rx="18" fill="%s" fill-opacity="%s" stroke="%s" stroke-opacity="%s"/>'
         % (color, opacity, border, border_opacity),
         '<circle cx="50" cy="59" r="24" fill="url(#mic)"/>',
         '<text x="50" y="67" class="t" font-size="22" font-weight="800" text-anchor="middle" fill="#ffffff">%s</text>'
         % number,
         '<text x="98" y="46" class="t" font-size="24" font-weight="700" fill="%s">%s</text>' % (TEXT, escape(title))]
    for i, (text, tone) in enumerate(lines):
        s.append('<text x="98" y="%d" class="t" font-size="19" fill="%s"%s>%s</text>'
                 % (78 + 25 * i, {"strong": TEXT, "weak": TEXT2, "raw": "#c9c6e3"}[tone],
                    ' font-style="italic"' if tone == "raw" else "", escape(text)))
    s.append("</g>")
    return "".join(s)


def how_it_works():
    """Four stacked steps, for the narrow column of the Hub page."""
    width = 880
    parts = ['<text x="40" y="62" class="t" font-size="30" font-weight="800" fill="%s">From speech to clean text, '
             'all on your computer</text>' % TEXT,
             '<text x="40" y="96" class="t" font-size="19" fill="%s">surr transcribes, surr-ditado-e2b cleans it up, '
             'and the text is pasted at the cursor.</text>' % TEXT2]
    steps = [
        ("1", "You speak", [("Hold Pause and speak. surr records only while the key", "weak"),
                            ("is held down.", "weak")], False),
        ("2", "surr transcribes, on your computer", [("Whisper or Parakeet return the raw speech:", "weak"),
                                                     ("“%s”" % EXAMPLE["cru"], "raw")], False),
        ("3", "surr-ditado-e2b cleans it up", [("Punctuation, capitalization, numbers, self-correction, lists and", "weak"),
                                               ("spoken commands. On Ollama, on the GPU or on the CPU alone.", "weak")],
         True),
        ("4", "The clean text is pasted at the cursor", [("“%s”" % EXAMPLE["limpo"], "strong")], False),
    ]
    y = 124
    for number, title, lines, highlight in steps:
        parts.append(flow_step(y, number, title, lines, highlight))
        y += 118
        if number != "4":
            parts.append('<path d="M440 %d v16 m-8 -8 8 8 8 -8" fill="none" stroke="#b9b2ff" stroke-width="2.5" '
                         'stroke-linecap="round" stroke-linejoin="round"/>' % (y + 6))
            y += 30
    height = y + 36
    label = "How it works: speech becomes a raw transcript, surr-ditado-e2b cleans it up and the clean text is pasted."
    return envelope(width, height, label, background(width, height) + "".join(parts))


def envelope(width, height, label, body):
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d" role="img" '
            'aria-label="%s">\n%s\n</svg>\n' % (width, height, width, height, escape(label), body))


def main():
    target = HERE / "assets"
    target.mkdir(exist_ok=True)
    (target / "banner.svg").write_text(mirror.banner("surr-ditado-e2b"), encoding="utf-8")
    (target / "results.svg").write_text(results(), encoding="utf-8")
    (target / "how-it-works.svg").write_text(how_it_works(), encoding="utf-8")
    print("written to", target.relative_to(ROOT))


if __name__ == "__main__":
    main()
