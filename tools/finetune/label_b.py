"""B labels: gemma4:12b applies the other built-in prompts to speech.py's utterances.

    venv/bin/python label_b.py --texts dados/textos.jsonl --output dados/rotulos_b.jsonl \
        [--n 2500] [--parallel 1] [--model gemma4:12b-it-qat]

Training "Natural dictation" alone would teach the model to ignore the system
prompt; with these examples it keeps following "clean", "formal", "bullets",
"short" and "english" (surr's other built-in prompts). The label comes from an
open model (Gemma 4, Apache 2.0), never from Claude.

Each clean text becomes a new utterance (its own seed, different from the
training one), a drawn prompt and the same request that surr makes
(system_prompt + user_message), with no reasoning and at temperature 0. Only
what passes the filter stays: surr's length guard, the right language, no
Markdown (apart from the "- " of bullets), no preamble and, apart from english,
with the words of the clean text (the fraction of the clean text's content
words that are present in the answer).
It resumes where it stopped (skips the texts that are already labeled).
"""
import argparse
import concurrent.futures as cf
import json
import pathlib
import random
import re
import sys
import urllib.request

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import speech  # noqa: E402
import surr_common as sc  # noqa: E402

WEIGHTS = [(45, "clean"), (15, "english"), (15, "formal"), (10, "bullets"), (15, "short")]
THRESHOLD = {"clean": 0.8, "formal": 0.45, "bullets": 0.6, "short": 0.4}
_STOP_WORDS = set("""para pela pelo pelos pelas como mais mas que isso essa esse este esta aqui ali então
também quando onde porque sobre entre depois antes ainda muito muita muitos muitas outro outra
nosso nossa seus suas meus minhas dele dela eles elas você vocês gente está estão estou tava tá
foram será seria fazer feito pode podem preciso precisa vamos vai vou""".split())


def _content(t):
    return {w for w in re.findall(r"[a-zà-ÿ]{4,}", t.lower()) if w not in _STOP_WORDS}


def check(prompt, speech_text, clean, output):
    s = output.strip()
    if not sc.acceptable(speech_text, s):
        return "size"
    if re.search(r"\*\*|^#|```|^\s*\*", s, re.M):
        return "markdown"
    if re.match(r"(?i)(aqui está|claro|segue (o|a) texto|here is|sure)", s):
        return "preamble"
    if re.search(r"(?i)\b(hum|éé|ahn|hã|tipo assim)\b", s):
        return "hesitation"
    if prompt == "english":
        return None if not sc.looks_portuguese(s) else "language"
    if not sc.looks_portuguese(s):
        return "language"
    if prompt == "bullets" and not re.search(r"(?m)^- ", s):
        return "no bullets"
    target = _content(clean)
    if target and len(target & _content(s)) / len(target) < THRESHOLD[prompt]:
        return "words"
    return None


def ask(base, model, system, user):
    body = {"model": model, "stream": False, "think": False, "keep_alive": -1,
            "messages": [{"role": "system", "content": system}, {"role": "user", "content": user}],
            "options": {"temperature": 0, "num_predict": 2048, "num_ctx": 8192}}
    req = urllib.request.Request(base.rstrip("/") + "/api/chat", data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=600) as r:
        return sc.strip_reasoning(json.load(r)["message"]["content"])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--texts", required=True)
    ap.add_argument("--output", required=True)
    ap.add_argument("--n", type=int, default=2500)
    ap.add_argument("--parallel", type=int, default=1)
    ap.add_argument("--model", default="gemma4:12b-it-qat")
    ap.add_argument("--base", default="http://127.0.0.1:11434")
    ap.add_argument("--seed", type=int, default=99)
    a = ap.parse_args()
    table = sc.prompts()
    output = pathlib.Path(a.output)
    done = set()
    if output.exists():
        for line in open(output, encoding="utf-8"):
            done.add(json.loads(line)["indice"])
    texts = [json.loads(x) for x in open(a.texts, encoding="utf-8")]
    tasks = []
    for i, t in enumerate(texts):
        if i in done:
            continue
        rng = random.Random(a.seed * 100003 + i)
        ex = speech.speak(t["texto"], rng)
        if ex is None or not ex["entrada"].strip():
            continue
        tasks.append((i, speech.weighted_choice(rng, WEIGHTS), ex))
    missing = max(0, a.n - len(done))
    tasks = tasks[:missing]
    rejections, accepted = {}, 0

    def run(task):
        i, prompt, ex = task
        resp = ask(a.base, a.model, sc.system_prompt(table[prompt]), sc.user_message(ex["entrada"]))
        return i, prompt, ex, resp

    with open(output, "a", encoding="utf-8") as f, cf.ThreadPoolExecutor(a.parallel) as pool:
        for n, (i, prompt, ex, resp) in enumerate(pool.map(run, tasks), start=1):
            reason = check(prompt, ex["entrada"], ex["saida"], resp)
            if reason:
                rejections[f"{prompt}: {reason}"] = rejections.get(f"{prompt}: {reason}", 0) + 1
                # A rejection also counts as done, so the resume does not repeat it.
                f.write(json.dumps({"indice": i, "recusado": reason}, ensure_ascii=False) + "\n")
            else:
                accepted += 1
                f.write(json.dumps({"indice": i, "prompt": prompt, "entrada": ex["entrada"], "saida": resp.strip()},
                                   ensure_ascii=False) + "\n")
            f.flush()
            if n % 50 == 0:
                print(f"{n}/{len(tasks)} requests, {accepted} accepted, rejections {rejections}", flush=True)
    print(f"done: {accepted} accepted, rejections {rejections}")


if __name__ == "__main__":
    main()
