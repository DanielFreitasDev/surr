"""Compares surr-probe-llm outputs case by case.

    python3 -I compare.py out/base-e2b-qat-cpu-dictation-dev.txt out/r1-q4-cpu-dictation-dev.txt [...]

One line per case with a check/cross for each file, the hits of each file, the
median latency (without the first request, which processes the whole prompt)
and the cases that changed result between the first and the last file.

The pass rule is the bench's (tools/llm-bench/analyze.py): the model's own text
passed. When the model fails and surr delivers the original ("[failed: ...]",
or "[falhou: ...]" in outputs saved before the probe's output was translated),
the probe marks a check if the original passes, but that only counts as a hit
in the empty case, where returning nothing is the right answer. These
fallbacks show up as "↩".
"""
import json
import pathlib
import re
import statistics
import sys

# "<case> ✔|✘ <n> ms ...": the line format printed by surr-probe-llm --show.
_LINE = re.compile(r"^(\S+)\s+([✔✘])\s+(\d+) ms(.*)$")
_EVAL = pathlib.Path(__file__).resolve().parent.parent / "eval"


def _kinds():
    kinds = {}
    for path in _EVAL.glob("*.json"):
        data = json.loads(path.read_text(encoding="utf-8"))
        for c in data.get("cases", []) if isinstance(data, dict) else []:
            kinds[c["id"]] = c.get("kind")
    return kinds


_KINDS = _kinds()


def read(path):
    """{case: (hit, ms, fell_back_to_original)} by the bench's rule."""
    cases = {}
    for line in pathlib.Path(path).read_text(encoding="utf-8").splitlines():
        m = _LINE.match(line)
        if m:
            # "[failed:" is the marker the probe prints when it delivers the original;
            # "[falhou:" is the same marker in the outputs saved in Portuguese.
            fell_back = "[failed:" in m.group(4) or "[falhou:" in m.group(4)
            ok = m.group(2) == "✔" and (not fell_back or _KINDS.get(m.group(1)) == "empty")
            cases[m.group(1)] = (ok, int(m.group(3)), fell_back)
    return cases


def main():
    files = sys.argv[1:]
    if not files:
        sys.exit(__doc__)
    tables = [read(f) for f in files]
    names = list(dict.fromkeys(c for t in tables for c in t))
    width = max(len(n) for n in names)
    for i, f in enumerate(files):
        print(f"[{i}] {pathlib.Path(f).name}")
    for n in names:
        marks = " ".join(("✔" if t[n][0] else ("↩" if t[n][2] else "✘")) if n in t else "·" for t in tables)
        print(f"{n:<{width}}  {marks}")
    print()
    for i, t in enumerate(tables):
        times = [ms for _, ms, _ in list(t.values())[1:]]
        median = statistics.median(times) if times else 0
        fallbacks = sum(fell for _, _, fell in t.values())
        print(f"[{i}] {sum(ok for ok, _, _ in t.values())}/{len(t)} hits, median {median:.0f} ms, "
              f"{fallbacks} fallbacks to the original")
    if len(tables) > 1:
        a, b = tables[0], tables[-1]
        gained = [n for n in names if n in a and n in b and not a[n][0] and b[n][0]]
        lost = [n for n in names if n in a and n in b and a[n][0] and not b[n][0]]
        print(f"now pass ({len(gained)}): {' '.join(gained)}")
        print(f"now fail ({len(lost)}): {' '.join(lost)}")


if __name__ == "__main__":
    main()
