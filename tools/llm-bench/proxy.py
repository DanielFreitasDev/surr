"""Intermediário de medição entre o surr-probe-llm e um servidor local de LLM.

Repassa /v1/chat/completions e /v1/models sem mudar nada além do que
--inject manda mesclar no corpo, e grava uma linha JSON por pedido com
latência, tokens, motivo de parada e tamanho do raciocínio. Serve para
comparar modelos e parâmetros sem alterar o código do surr.

uso: python3 -I proxy.py --listen 18000 --upstream http://127.0.0.1:11434
         [--inject '{"reasoning_effort":"none"}'] --log arquivo.jsonl
"""
import argparse
import json
import threading
import time
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ap = argparse.ArgumentParser()
ap.add_argument("--listen", type=int, required=True)
ap.add_argument("--upstream", required=True)
ap.add_argument("--inject", default="{}")
ap.add_argument("--log", required=True)
args = ap.parse_args()
INJECT = json.loads(args.inject)
LOCK = threading.Lock()
NO_PROXY = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def deep_merge(dst, src):
    for k, v in src.items():
        if isinstance(v, dict) and isinstance(dst.get(k), dict):
            deep_merge(dst[k], v)
        elif v is None:
            dst.pop(k, None)  # null no --inject apaga o campo que o surr mandou
        else:
            dst[k] = v
    return dst


def log(entry):
    with LOCK, open(args.log, "a", encoding="utf-8") as f:
        f.write(json.dumps(entry, ensure_ascii=False) + "\n")


class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def _forward(self, method, body=None):
        req = urllib.request.Request(args.upstream + self.path, data=body, method=method)
        for h in ("Content-Type", "Authorization"):
            if self.headers.get(h):
                req.add_header(h, self.headers[h])
        try:
            with NO_PROXY.open(req, timeout=900) as r:
                return r.status, r.read(), r.headers.get("Content-Type", "application/json")
        except urllib.error.HTTPError as e:
            return e.code, e.read(), e.headers.get("Content-Type", "application/json")

    def _reply(self, status, data, ctype):
        try:
            self.send_response(status)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError):
            pass  # a sonda desistiu (prazo): a resposta não tem mais quem leia

    def do_GET(self):
        self._reply(*self._forward("GET"))

    def do_POST(self):
        raw = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        body = deep_merge(json.loads(raw), INJECT)
        t0 = time.time()
        status, data, ctype = self._forward("POST", json.dumps(body).encode())
        dt = time.time() - t0
        entry = {"t": round(t0, 3), "ms": round(dt * 1000), "status": status, "model": body.get("model")}
        try:
            d = json.loads(data)
            ch = d["choices"][0]
            msg = ch.get("message", {})
            u = d.get("usage", {})
            tm = d.get("timings", {})  # llama.cpp
            entry.update({
                "finish": ch.get("finish_reason"),
                "prompt_tokens": u.get("prompt_tokens"),
                "completion_tokens": u.get("completion_tokens"),
                "reasoning_chars": len(msg.get("reasoning") or msg.get("reasoning_content") or ""),
                "content": msg.get("content"),
                "cache_n": tm.get("cache_n"),
                "prompt_ms": tm.get("prompt_ms"),
                "predicted_ms": tm.get("predicted_ms"),
                "predicted_per_second": tm.get("predicted_per_second"),
            })
            user = next((m["content"] for m in body["messages"] if m["role"] == "user"), "")
            entry["input"] = user
        except Exception as e:  # noqa: BLE001 — resposta de erro: registra o começo
            entry["error"] = data[:300].decode("utf-8", "replace") + f" ({e})"
        log(entry)
        self._reply(status, data, ctype)


ThreadingHTTPServer(("127.0.0.1", args.listen), H).serve_forever()
