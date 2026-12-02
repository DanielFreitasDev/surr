"""Baixa pacotes de uma release do llama.cpp e confere o SHA-256 que o GitHub publica."""
import hashlib, json, os, sys, urllib.request

tag, dest, names = sys.argv[1], sys.argv[2], sys.argv[3:]
req = urllib.request.Request(
    f"https://api.github.com/repos/ggml-org/llama.cpp/releases/tags/{tag}",
    headers={"Accept": "application/vnd.github+json", "User-Agent": "bench"})
assets = {a["name"]: a for a in json.load(urllib.request.urlopen(req, timeout=30))["assets"]}
for n in names:
    a = assets[n]
    path = os.path.join(dest, n)
    urllib.request.urlretrieve(a["browser_download_url"], path)
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    ok = a.get("digest") == "sha256:" + h.hexdigest()
    print(n, a["size"], "OK" if ok else f"DIFERENTE: esperado {a.get('digest')}, obtido {h.hexdigest()}", flush=True)
    if not ok:
        sys.exit(1)
