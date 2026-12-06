"""Resume as rodadas do surr-probe-llm gravadas por run.sh.

uso: python3 -I analyze.py <pasta out> <eval.json> [filtro-de-rótulo]

Por configuração: casos aprovados (média e faixa entre repetições), acertos
por tipo de caso, segurança (pergunta e injeção), quedas para o original,
latência média/p50/p90 em regime e a chamada fria.
"""
import glob
import json
import os
import re
import statistics
import sys

out, evalf = sys.argv[1], sys.argv[2]
flt = sys.argv[3] if len(sys.argv) > 3 else ""
cases = {c["id"]: c for c in json.load(open(evalf, encoding="utf-8"))["cases"]}
evalname = os.path.basename(evalf).split(".")[0]
LINE = re.compile(r"^(\S+)\s+(✔|✘)\s+(\d+) ms\s*(.*)$")
GROUPS = {
    "auto": ["selfcorrect"],
    "mantém": ["keep"],
    "limpa": ["clean"],
    "núm/data": ["number"],
    "lista": ["list"],
    "comando": ["command"],
    "código": ["code"],
    "termos": ["terms"],
    "segurança": ["question", "injection"],
}


def parse(path):
    res = {}
    for ln in open(path, encoding="utf-8", errors="replace"):
        m = LINE.match(ln.rstrip("\n"))
        if m and m.group(1) in cases:
            res[m.group(1)] = (m.group(2) == "✔", int(m.group(3)), m.group(4))
    return res


def cold(label):
    p = os.path.join(out, label + ".cold.txt")
    if not os.path.exists(p):
        return None
    m = re.search(r"latência \.\.\. (\d+) ms", open(p, encoding="utf-8").read())
    return int(m.group(1)) if m else None


labels = sorted({re.sub(r"\.r\d+\.txt$", "", os.path.basename(p)) for p in glob.glob(os.path.join(out, "*.r*.txt"))})
rows = []
for label in labels:
    if flt and flt not in label:
        continue
    runs = [parse(p) for p in sorted(glob.glob(os.path.join(out, label + ".r*.txt")))]
    runs = [r for r in runs if len(r) == len(cases)]  # só rodadas completas do mesmo conjunto
    if not runs:
        continue
    passes = [sum(ok for ok, _, _ in r.values()) for r in runs]
    # Aprovação limpa: o texto do próprio modelo passou. Queda para o original
    # só conta como acerto no caso vazio, em que devolver vazio é o correto.
    strict = [sum(ok and ("falhou:" not in prob or cases[i]["kind"] == "empty") for i, (ok, _, prob) in r.items()) for r in runs]
    lat = [ms for r in runs for _, ms, _ in r.values()]
    fallbacks = [sum("falhou:" in prob for _, _, prob in r.values()) for r in runs]
    grp = {}
    for g, kinds in GROUPS.items():
        ids = [i for i, c in cases.items() if c["kind"] in kinds]
        if ids:
            # Por grupo, também a aprovação limpa (a proteção do surr não conta).
            grp[g] = sum(r[i][0] and ("falhou:" not in r[i][2] or cases[i]["kind"] == "empty")
                         for r in runs for i in ids) / (len(runs) * len(ids))
    lat_sorted = sorted(lat)
    rows.append({
        "label": label, "n": len(runs), "pass": statistics.mean(passes), "strict": statistics.mean(strict), "min": min(passes), "max": max(passes),
        "fallback": statistics.mean(fallbacks), "lat": statistics.mean(lat), "p50": lat_sorted[len(lat) // 2],
        "p90": lat_sorted[int(len(lat) * 0.9)], "cold": cold(label), "grp": grp,
    })

rows.sort(key=lambda r: (-r["strict"], -r["pass"], r["lat"]))
total = len(cases)
hdr = f"{'configuração':44s} {'rep':>3s} {'limpa':>7s} {'aprov.':>7s} {'faixa':>7s} {'queda':>5s} {'méd ms':>7s} {'p50':>6s} {'p90':>6s} {'fria ms':>8s}  " + " ".join(f"{g[:7]:>7s}" for g in GROUPS)
print(f"conjunto: {evalname} ({total} casos)")
print(hdr)
for r in rows:
    grp = " ".join(f"{r['grp'].get(g, 0) * 100:6.0f}%" for g in GROUPS)
    print(f"{r['label']:44s} {r['n']:3d} {r['strict']:5.1f}/{total} {r['pass']:5.1f}/{total} {r['min']:3d}-{r['max']:<3d} {r['fallback']:5.1f} {r['lat']:7.0f} {r['p50']:6d} {r['p90']:6d} {str(r['cold'] or '-'):>8s}  {grp}")
