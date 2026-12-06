"""Mostra onde o raciocínio vai parar (campo à parte ou dentro do texto) em cada variante."""
import json, sys, time, urllib.request
base, model = sys.argv[1], sys.argv[2]
def call(extra, label):
    body = {"model": model, "messages": [
        {"role": "system", "content": "Você corrige textos ditados. Responda só com o texto corrigido."},
        {"role": "user", "content": "<transcricao>\neu tentei mais não consegui abrir o arquivo\n</transcricao>"}],
        "max_tokens": 1500}
    body.update(extra)
    req = urllib.request.Request(base + "/chat/completions", data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json", "Authorization": "Bearer x"})
    t = time.time()
    try:
        with urllib.request.urlopen(req, timeout=300) as r:
            d = json.load(r)
    except Exception as e:
        print(f"{label:24s} ERRO {e}"); return
    ch = d["choices"][0]; msg = ch["message"]
    reasoning = msg.get("reasoning") or msg.get("reasoning_content") or ""
    c = msg.get("content") or ""
    tags = [t for t in ("<think>", "</think>") if t in c]
    print(f"{label:24s} {time.time()-t:5.1f}s fim={ch.get('finish_reason')} raciocinio_a_parte={len(reasoning)} "
          f"content={len(c)} marcas={tags or 'nenhuma'}\n{'':24s} começo={c[:70]!r}\n{'':24s} fim={c[-70:]!r}")
call({}, "padrão")
call({"reasoning_effort": "none"}, "reasoning_effort=none")
