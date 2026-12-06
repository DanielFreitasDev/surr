"""Shows whether (and how) each reasoning switch turns reasoning off, straight on /v1."""
import json, sys, time, urllib.request
base = sys.argv[1]; model = sys.argv[2]
def call(extra, label):
    body = {"model": model, "messages": [
        {"role": "system", "content": "Você corrige textos ditados. Responda só com o texto corrigido."},
        {"role": "user", "content": "<transcricao>\neu tentei mais não consegui abrir o arquivo\n</transcricao>"}],
        "max_tokens": 600}
    body.update(extra)
    req = urllib.request.Request(base + "/chat/completions", data=json.dumps(body).encode(), headers={"Content-Type": "application/json", "Authorization": "Bearer x"})
    t = time.time()
    try:
        with urllib.request.urlopen(req, timeout=180) as r:
            d = json.load(r)
    except Exception as e:
        print(f"{label:28s} ERROR {e}"); return
    dt = time.time() - t
    ch = d["choices"][0]; msg = ch["message"]
    reasoning = msg.get("reasoning") or msg.get("reasoning_content") or ""
    content = msg.get("content") or ""
    u = d.get("usage", {})
    print(f"{label:28s} {dt:5.1f}s fin={ch.get('finish_reason')} reasoning={len(reasoning):5d} chars  output_tokens={u.get('completion_tokens')}  content={content[:90]!r}")
call({}, "default")
call({"reasoning_effort": "none"}, "reasoning_effort=none")
call({"think": False}, "think=false")
call({"reasoning": {"effort": "none"}}, "reasoning.effort=none")
