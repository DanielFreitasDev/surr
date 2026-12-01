#!/usr/bin/env python3
"""engine_bench.py — mede o surr-engine contra a bancada de ~/desenvolvimento/testes/whisper-bench.

Três modos:

  engine_bench.py parity  --engine E --model M --accelerator gpu|cpu --tag T [--limit N]
      Transcreve os clipes da lista fixa (tools/eval/fleurs200.txt), pelos
      mesmos recortes de VAD que a bancada usou, e grava
      <bancada>/results/<T>/fleurs.jsonl no formato do score.py.

  engine_bench.py score   --tag T --ref R [--limit N]
      WER do T e da referência R, nos mesmos ids da lista fixa (os N primeiros).
      Precisa do jiwer: rode com o python da bancada (.venv-ct2/bin/python).

  engine_bench.py latency --engine E --model M --accelerator gpu|cpu [--clip wav]
      Tempo do primeiro carregamento e de três transcrições de um clipe de ~10 s
      com o modelo já carregado (vale a mediana).

O motor é falado pelo mesmo protocolo que o surr usa (JSON por linha), então a
medida inclui o que o surr de fato paga.
"""
import argparse
import json
import pathlib
import statistics
import subprocess
import sys
import time

BANCADA = pathlib.Path.home() / "desenvolvimento/testes/whisper-bench"
LISTA = pathlib.Path(__file__).with_name("fleurs200.txt")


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
                raise RuntimeError("o motor terminou")
            r = json.loads(line)
            if r.get("id") == self.n:
                return r

    def close(self):
        self.p.stdin.close()
        self.p.wait(timeout=30)


def manifest():
    rows = [json.loads(x) for x in open(BANCADA / "data/prepared/fleurs/manifest.jsonl", encoding="utf-8")]
    return {r["id"]: r for r in rows}


def ids(limit):
    lista = [x.strip() for x in LISTA.read_text().splitlines() if x.strip()]
    return lista[:limit] if limit else lista


def parity(a):
    rows = manifest()
    eng = Engine(a.engine, a.accelerator)
    r = eng.call(op="load", model=a.model, accelerator=a.accelerator, threads=a.threads)
    if not r.get("ok"):
        sys.exit(f"load falhou: {r}")
    print(f"carregado em {r['loadMs']} ms no backend {r['backend']} ({r.get('device')})", flush=True)
    out = BANCADA / "results" / a.tag
    out.mkdir(parents=True, exist_ok=True)
    t0 = time.perf_counter()
    audio = 0.0
    with open(out / "fleurs.jsonl", "w", encoding="utf-8") as fo:
        for uid in ids(a.limit):
            row = rows[uid]
            textos = []
            for chunk in row.get("chunks", []):
                t = eng.call(op="transcribe", wav=chunk, language="pt")
                if not t.get("ok"):
                    print(f"{uid}: erro {t.get('error')}", flush=True)
                    continue
                textos.append(t["text"])
            audio += sum(row.get("chunk_durs", []))
            fo.write(json.dumps({"id": uid, "subset": row.get("subset"), "ref": row["ref"],
                                 "hyp": " ".join(" ".join(textos).split()), "dur": row["dur"]},
                                ensure_ascii=False) + "\n")
    secs = time.perf_counter() - t0
    eng.close()
    print(f"{len(ids(a.limit))} clipes, {audio:.0f} s de áudio em {secs:.1f} s ({audio / secs:.1f}x)")


def score(a):
    sys.path.insert(0, str(BANCADA / "src"))
    import score as sc  # noqa: E402  (da bancada; precisa do jiwer)
    alvo = set(ids(a.limit))

    def wer_de(tag):
        rows = [r for r in sc.load(tag, "fleurs") or [] if r["id"] in alvo]
        if len(rows) != len(alvo):
            sys.exit(f"{tag}: {len(rows)} de {len(alvo)} ids presentes")
        itens = []
        for r in rows:
            s, d, i, n = sc.utt_counts(r["ref"], r["hyp"], "fleurs")
            itens.append({"S": s, "D": d, "I": i, "N": n})
        return sc.wer(itens), len(rows)

    w_t, n = wer_de(a.tag)
    w_r, _ = wer_de(a.ref)
    print(f"clipes: {n}")
    print(f"{a.tag}: WER {w_t:.2f}%")
    print(f"{a.ref}: WER {w_r:.2f}% (referência)")
    print(f"diferença: {w_t - w_r:+.2f} ponto(s)")


def vram_mib():
    try:
        out = subprocess.run(["nvidia-smi", "--query-gpu=memory.used", "--format=csv,noheader,nounits"],
                             capture_output=True, text=True, timeout=10).stdout
        return int(out.split()[0])
    except Exception:
        return -1


def latency(a):
    vram_antes = vram_mib()
    eng = Engine(a.engine, a.accelerator)
    t = time.perf_counter()
    r = eng.call(op="load", model=a.model, accelerator=a.accelerator, threads=a.threads)
    primeiro = (time.perf_counter() - t) * 1000
    if not r.get("ok"):
        sys.exit(f"load falhou: {r}")
    tempos = []
    for _ in range(3):
        x = eng.call(op="transcribe", wav=a.clip, language="pt")
        if not x.get("ok"):
            sys.exit(f"transcribe falhou: {x}")
        tempos.append(x["ms"])
        audio = x["audioMs"]
    vram_carregado = vram_mib()
    eng.close()
    time.sleep(1.5)
    vram_depois = vram_mib()
    print(json.dumps({"backend": r["backend"], "device": r.get("device"), "carregar_ms": round(primeiro),
                      "vram_mib": [vram_antes, vram_carregado, vram_depois],
                      "audio_ms": audio, "transcrever_ms": tempos,
                      "mediana_ms": statistics.median(tempos)}, ensure_ascii=False))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("modo", choices=["parity", "score", "latency"])
    ap.add_argument("--engine")
    ap.add_argument("--model")
    ap.add_argument("--accelerator", default="gpu")
    ap.add_argument("--threads", type=int, default=0)
    ap.add_argument("--tag")
    ap.add_argument("--ref")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--clip")
    a = ap.parse_args()
    {"parity": parity, "score": score, "latency": latency}[a.modo](a)


if __name__ == "__main__":
    main()
