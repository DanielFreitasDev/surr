#!/usr/bin/env python3
"""engine_bench.py — measures surr-engine against the bench in ~/desenvolvimento/testes/whisper-bench.

Three modes:

  engine_bench.py parity  --engine E --model M --accelerator gpu|cpu --tag T [--limit N]
      Transcribes the clips of the fixed list (tools/eval/fleurs200.txt), using
      the same VAD cuts the bench used, and writes
      <bench>/results/<T>/fleurs.jsonl in score.py's format.

  engine_bench.py score   --tag T --ref R [--limit N]
      WER of T and of the reference R, on the same ids of the fixed list (the
      first N). Needs jiwer: run it with the bench's python (.venv-ct2/bin/python).

  engine_bench.py latency --engine E --model M --accelerator gpu|cpu [--clip wav]
      Time of the first load and of three transcriptions of a ~10 s clip with
      the model already loaded (the median is what counts).

The engine is spoken to over the same protocol surr uses (one JSON per line), so
the measurement includes what surr actually pays.
"""
import argparse
import json
import pathlib
import statistics
import subprocess
import sys
import time

BENCH = pathlib.Path.home() / "desenvolvimento/testes/whisper-bench"
CLIP_LIST = pathlib.Path(__file__).with_name("fleurs200.txt")


class Engine:
    def __init__(self, exe, accelerator):
        self.p = subprocess.Popen([exe, "--accelerator", accelerator], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        self.n = 0

    def call(self, **req):
        self.n += 1
        req["id"] = self.n
        self.p.stdin.write(json.dumps(req, ensure_ascii=False) + "\n")
        self.p.stdin.flush()
        while True:
            line = self.p.stdout.readline()
            if not line:
                raise RuntimeError("the engine exited")
            r = json.loads(line)
            if r.get("id") == self.n:
                return r

    def close(self):
        self.p.stdin.close()
        self.p.wait(timeout=30)


def manifest():
    rows = [json.loads(x) for x in open(BENCH / "data/prepared/fleurs/manifest.jsonl", encoding="utf-8")]
    return {r["id"]: r for r in rows}


def ids(limit):
    clip_ids = [x.strip() for x in CLIP_LIST.read_text().splitlines() if x.strip()]
    return clip_ids[:limit] if limit else clip_ids


def parity(a):
    rows = manifest()
    eng = Engine(a.engine, a.accelerator)
    r = eng.call(op="load", model=a.model, accelerator=a.accelerator, threads=a.threads)
    if not r.get("ok"):
        sys.exit(f"load failed: {r}")
    print(f"loaded in {r['loadMs']} ms on backend {r['backend']} ({r.get('device')})", flush=True)
    out = BENCH / "results" / a.tag
    out.mkdir(parents=True, exist_ok=True)
    t0 = time.perf_counter()
    audio = 0.0
    with open(out / "fleurs.jsonl", "w", encoding="utf-8") as fo:
        for uid in ids(a.limit):
            row = rows[uid]
            texts = []
            for chunk in row.get("chunks", []):
                t = eng.call(op="transcribe", wav=chunk, language="pt")
                if not t.get("ok"):
                    print(f"{uid}: error {t.get('error')}", flush=True)
                    continue
                texts.append(t["text"])
            audio += sum(row.get("chunk_durs", []))
            fo.write(json.dumps({"id": uid, "subset": row.get("subset"), "ref": row["ref"],
                                 "hyp": " ".join(" ".join(texts).split()), "dur": row["dur"]},
                                ensure_ascii=False) + "\n")
    secs = time.perf_counter() - t0
    eng.close()
    print(f"{len(ids(a.limit))} clips, {audio:.0f} s of audio in {secs:.1f} s ({audio / secs:.1f}x)")


def score(a):
    sys.path.insert(0, str(BENCH / "src"))
    import score as sc  # noqa: E402  (from the bench; needs jiwer)
    target = set(ids(a.limit))

    def wer_of(tag):
        rows = [r for r in sc.load(tag, "fleurs") or [] if r["id"] in target]
        if len(rows) != len(target):
            sys.exit(f"{tag}: {len(rows)} of {len(target)} ids present")
        items = []
        for r in rows:
            s, d, i, n = sc.utt_counts(r["ref"], r["hyp"], "fleurs")
            items.append({"S": s, "D": d, "I": i, "N": n})
        return sc.wer(items), len(rows)

    w_t, n = wer_of(a.tag)
    w_r, _ = wer_of(a.ref)
    print(f"clips: {n}")
    print(f"{a.tag}: WER {w_t:.2f}%")
    print(f"{a.ref}: WER {w_r:.2f}% (reference)")
    print(f"difference: {w_t - w_r:+.2f} point(s)")


def vram_mib():
    try:
        out = subprocess.run(["nvidia-smi", "--query-gpu=memory.used", "--format=csv,noheader,nounits"],
                             capture_output=True, text=True, timeout=10).stdout
        return int(out.split()[0])
    except Exception:
        return -1


def latency(a):
    vram_before = vram_mib()
    eng = Engine(a.engine, a.accelerator)
    t = time.perf_counter()
    r = eng.call(op="load", model=a.model, accelerator=a.accelerator, threads=a.threads)
    first = (time.perf_counter() - t) * 1000
    if not r.get("ok"):
        sys.exit(f"load failed: {r}")
    times = []
    for _ in range(3):
        x = eng.call(op="transcribe", wav=a.clip, language="pt")
        if not x.get("ok"):
            sys.exit(f"transcribe failed: {x}")
        times.append(x["ms"])
        audio = x["audioMs"]
    vram_loaded = vram_mib()
    eng.close()
    time.sleep(1.5)
    vram_after = vram_mib()
    print(json.dumps({"backend": r["backend"], "device": r.get("device"), "load_ms": round(first),
                      "vram_mib": [vram_before, vram_loaded, vram_after],
                      "audio_ms": audio, "transcribe_ms": times,
                      "median_ms": statistics.median(times)}, ensure_ascii=False))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=["parity", "score", "latency"])
    ap.add_argument("--engine")
    ap.add_argument("--model")
    ap.add_argument("--accelerator", default="gpu")
    ap.add_argument("--threads", type=int, default=0)
    ap.add_argument("--tag")
    ap.add_argument("--ref")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--clip")
    a = ap.parse_args()
    {"parity": parity, "score": score, "latency": latency}[a.mode](a)


if __name__ == "__main__":
    main()
