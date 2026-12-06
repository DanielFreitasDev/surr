"""Path of the GGUF (and of the projector, if any) and the parameters of an Ollama model."""
import json, sys
R = "/usr/share/ollama/.ollama/models"
name = sys.argv[1]
repo, tag = (name.split(":") + ["latest"])[:2]
man = json.load(open(f"{R}/manifests/registry.ollama.ai/library/{repo}/{tag}"))
out = {}
for l in man["layers"]:
    p = f"{R}/blobs/" + l["digest"].replace(":", "-")
    kind = l["mediaType"].split(".")[-1]
    if kind in ("model", "projector"):
        out[kind] = p
    elif kind == "params":
        out["params"] = json.load(open(p))
print(json.dumps(out) if len(sys.argv) < 3 else out.get(sys.argv[2], ""))
