"""Assembles the training set from the clean texts (and the B labels, if any).

    venv/bin/python assemble.py --texts dados/textos.jsonl --output dados/conjunto \
        [--labels-b dados/rotulos_b.jsonl] [--variants 2] [--long 0] [--short 0] [--seed 1]

Each clean text becomes `--variants` different utterances through speech.py
(prompt "dictation"); the B labels bring the other built-in prompts. The output
is <output>/treino.jsonl and <output>/validacao.jsonl, one example per line:

    {"prompt": "dictation", "termos": [...], "substituicoes": "...",
     "entrada": "<raw speech>", "saida": "<clean text>", "meta": {...}}

--long N adds N long dictations (300 to 750 words of clean text), made of
several clean texts joined together: r1 only saw utterances of up to 235 words,
and a ~5 min dictation has ~820 (tools/llm-bench/long-dictation.txt).

--short N adds N short dictations: one or two sentences of a clean text,
spoken on their own. In r2, the utterance had a median of 36 words and only
5.6% of the examples had up to 12; the evaluation cases, like most real
dictations, have a median of 9.

A text that talks about punctuation ("tem ponto de exclamação demais") yields 2
utterances instead of --variants: with 4, r2 had more examples of "ponto de
exclamação" as a word (162) than as a command (73); check with balance.py.

No example that looks like an evaluation case gets in: it compares 5-character
n-grams of the speech and of the clean text with the input of each case of the
four sets in tools/eval (Jaccard >= 0.5 rejects).
"""
import argparse
import collections
import json
import pathlib
import random
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import speech  # noqa: E402
import surr_common as sc  # noqa: E402

EVAL_SETS = ("dictation.json", "post-processing.json", "dictation-dev.json", "dictation-test.json")


def _ngrams(t, n=5):
    t = re.sub(r"[^a-zà-ÿ0-9 ]", "", t.lower())
    t = re.sub(r"\s+", " ", t).strip()
    return {t[i:i + n] for i in range(max(1, len(t) - n + 1))}


class EvalGuard:
    """Rejects whatever looks like an evaluation case (inverted index of n-grams)."""

    def __init__(self):
        self.cases = []
        self.index = collections.defaultdict(set)
        for name in EVAL_SETS:
            for case in sc.load_cases(sc.ROOT / "tools/eval" / name):
                g = _ngrams(case["input"])
                if len(g) < 4:
                    continue
                k = len(self.cases)
                self.cases.append((name, case["id"], g))
                for x in g:
                    self.index[x].add(k)

    def similar(self, *texts, limit=0.5):
        for t in texts:
            g = _ngrams(t)
            counts = collections.Counter()
            for x in g:
                for k in self.index.get(x, ()):
                    counts[k] += 1
            for k, common in counts.items():
                other = self.cases[k][2]
                if common / (len(g) + len(other) - common) >= limit:
                    return self.cases[k][:2]
        return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--texts", required=True)
    ap.add_argument("--output", required=True)
    ap.add_argument("--labels-b")
    ap.add_argument("--variants", type=int, default=2)
    ap.add_argument("--long", type=int, default=0)
    ap.add_argument("--short", type=int, default=0)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--validation", type=int, default=300)
    a = ap.parse_args()
    rng = random.Random(a.seed)
    texts = [json.loads(x) for x in open(a.texts, encoding="utf-8")]
    seen, unique = set(), []
    for t in texts:
        key = re.sub(r"\W+", " ", t["texto"].lower()).strip()
        if key not in seen:
            seen.add(key)
            unique.append(t)
    # Terms to distract: acronyms and names that appear in the texts themselves.
    pool = collections.Counter()
    for t in unique:
        for term in speech.terms_from_text(t["texto"]):
            pool[term] += 1
    pool = [t for t, _ in pool.most_common(3000)]
    guard = EvalGuard()
    examples, rejections = [], collections.Counter()
    for t in unique:
        talks_about_punctuation = re.search(r"(?i)\b(ponto de (exclamação|interrogação)|aspas|parênteses)\b",
                                            t["texto"])
        for _ in range(min(2, a.variants) if talks_about_punctuation else a.variants):
            ex = speech.speak(t["texto"], rng, pool)
            if ex is None:
                rejections["speech.speak rejected the text"] += 1
                continue
            if not sc.acceptable(ex["entrada"], ex["saida"]):
                rejections["outside the length guard"] += 1
                continue
            found = guard.similar(ex["entrada"], ex["saida"])
            if found:
                rejections["similar to " + found[0]] += 1
                continue
            ex["prompt"] = "dictation"
            ex["meta"]["category"] = t.get("categoria")
            examples.append(ex)
    # Long dictations: several clean texts become one, and the speech comes out of the whole of it.
    done = attempts = 0
    while done < a.long and attempts < a.long * 5:
        attempts += 1
        target_words, parts, n = rng.randint(300, 750), [], 0
        while n < target_words:
            text = rng.choice(unique)["texto"]
            parts.append(text)
            n += len(text.split())
        ex = speech.speak("\n\n".join(parts), rng, pool)
        if ex is None or not sc.acceptable(ex["entrada"], ex["saida"]) or guard.similar(ex["entrada"], ex["saida"]):
            rejections["long rejected"] += 1
            continue
        ex["prompt"] = "dictation"
        ex["meta"]["long"] = True
        examples.append(ex)
        done += 1
    # Short dictations: one or two sentences of a text, outside the lists.
    done = attempts = 0
    while done < a.short and attempts < a.short * 5:
        attempts += 1
        lines = [ln.strip() for ln in rng.choice(unique)["texto"].split("\n")
                 if ln.strip() and not re.match(r"^(- |\d+\. )", ln) and not ln.rstrip().endswith(":")]
        if not lines:
            continue
        # Of the sentences drawn, the shortest: a standalone sentence of
        # generated text has a median of 13 words, and real short dictations,
        # fewer.
        sentences = re.split(r"(?<=[.?!])\s+", rng.choice(lines))
        i = min(rng.sample(range(len(sentences)), min(3, len(sentences))), key=lambda j: len(sentences[j].split()))
        short = " ".join(sentences[i:i + (2 if rng.random() < 0.1 else 1)]).strip()
        if len(short.split()) < 3 or not re.search(r"[.?!]$", short):
            rejections["short rejected"] += 1
            continue
        ex = speech.speak(short, rng, pool)
        if ex is None or not sc.acceptable(ex["entrada"], ex["saida"]) or guard.similar(ex["entrada"], ex["saida"]):
            rejections["short rejected"] += 1
            continue
        ex["prompt"] = "dictation"
        ex["meta"]["short"] = True
        examples.append(ex)
        done += 1
    # Empty transcription: returns empty (surr falls back to the original).
    for empty in ("", " ", "   "):
        for _ in range(max(1, len(examples) // 900)):
            examples.append({"prompt": "dictation", "termos": [], "substituicoes": "", "entrada": empty, "saida": "",
                             "meta": {"empty": True}})
    n_b = 0
    if a.labels_b:
        for line in open(a.labels_b, encoding="utf-8"):
            b = json.loads(line)
            if b.get("recusado"):
                continue
            found = guard.similar(b["entrada"], b["saida"])
            if found:
                rejections["B similar to " + found[0]] += 1
                continue
            examples.append({"prompt": sc.canonical_prompt_id(b["prompt"]), "termos": [], "substituicoes": "",
                             "entrada": b["entrada"], "saida": b["saida"], "meta": {"source": "B"}})
            n_b += 1
    rng.shuffle(examples)
    val = [e for e in examples if e["prompt"] == "dictation" and not e["meta"].get("empty")][:a.validation]
    val_ids = {id(e) for e in val}
    train = [e for e in examples if id(e) not in val_ids]
    folder = pathlib.Path(a.output)
    folder.mkdir(parents=True, exist_ok=True)
    for name, items in (("treino", train), ("validacao", val)):
        with open(folder / f"{name}.jsonl", "w", encoding="utf-8") as f:
            for e in items:
                f.write(json.dumps(e, ensure_ascii=False) + "\n")
    # Summary of what went in, to check the mix.
    summary = collections.Counter()
    for e in train:
        m = e["meta"]
        summary["prompt " + e["prompt"]] += 1
        for k in ("correction", "homophones", "vocab", "replacement", "terms_absent", "near_term", "fillers",
                  "stutter", "empty", "wrong_punctuation", "long", "lookalike_brand", "break_inserted",
                  "list_without_intro", "short", "exclamation"):
            if m.get(k):
                summary[k] += 1
        if m.get("mode"):
            summary["mode " + m["mode"]] += 1
        if m.get("correction"):
            summary["correction " + m["correction"]["type"]] += 1
        if "\n- " in e["saida"] or e["saida"].startswith("- "):
            summary["list with -"] += 1
        if re.search(r"(^|\n)1\. ", e["saida"]):
            summary["numbered list"] += 1
    print(f"texts: {len(texts)} ({len(unique)} unique); examples: {len(train)} train, {len(val)} validation; "
          f"B: {n_b}")
    print("rejections:", dict(rejections))
    for k, v in sorted(summary.items()):
        print(f"  {k}: {v} ({100 * v / max(1, len(train)):.1f}%)")


if __name__ == "__main__":
    main()
