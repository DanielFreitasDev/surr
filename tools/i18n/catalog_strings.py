#!/usr/bin/env python3
"""Writes the display texts of the embedded JSON catalogs as a gettext template.

The catalogs (src/core/catalog/*.json) hold English display texts that the C++
side translates when it hands them to the interface (ModelCatalog's and
TranscriptionProfile's display*() accessors call i18n() on them). xgettext
cannot see those strings, so tools/i18n/extract.sh merges this template into
po/surr.pot.

    catalog_strings.py <repository root> <output .pot>
"""
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2])

# Fields shown in the window. Provider names are brands (Groq, OpenAI…) except
# the two that describe a kind of server, so only those two are translated.
TRANSLATED_PROVIDER_NAMES = {"cepify", "custom"}
entries = {}  # msgid -> set of references


def add(text, ref):
    if isinstance(text, str) and text.strip():
        entries.setdefault(text, set()).add(ref)


models_path = "src/core/catalog/models.json"
models = json.loads((root / models_path).read_text(encoding="utf-8"))
add(models.get("benchNote"), models_path)
for key in ("models", "postProcessModels"):
    for m in models.get(key, []):
        for field in ("name", "description", "attribution"):
            add(m.get(field), models_path)

stt_path = "src/core/catalog/transcription.json"
stt = json.loads((root / stt_path).read_text(encoding="utf-8"))
for p in stt.get("providers", []):
    if p.get("id") in TRANSLATED_PROVIDER_NAMES:
        add(p.get("name"), stt_path)
    for field in ("description", "privacy", "vocabularyNote"):
        add(p.get(field), stt_path)
    for m in p.get("models", []):
        add(m.get("note"), stt_path)


def quote(s):
    s = s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\t", "\\t")
    return '"' + s + '"'


lines = ['msgid ""', 'msgstr ""', '"Content-Type: text/plain; charset=UTF-8\\n"', ""]
for msgid in sorted(entries):
    lines.append("#: " + " ".join(sorted(entries[msgid])))
    lines.append("msgid " + quote(msgid))
    lines.append('msgstr ""')
    lines.append("")
out.write_text("\n".join(lines), encoding="utf-8")
