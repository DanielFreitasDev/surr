"""Grava o LoRA direto no Q4_0 oficial do Gemma 4 E2B, com as escalas do QAT.

    venv/bin/python mescla_q4_0.py --adaptador runs/r1/final --saida gguf/r1/modelo-Q4_0-qat.gguf \
        [--base gguf/base/gemma4-e2b-qat/gemma-4-E2B_q4_0-it.gguf] [--modo estocastico|arredonda] [--semente 1]

Por que existe: o Ollama 0.40 não aceita adaptador, e mesclar o LoRA e
requantizar em Q4_0 apaga o ajuste. Os pesos do checkpoint QAT estão
exatamente na grade do Q4_0 (cada bloco de 32 é (q - 8) × d), a diferença do
LoRA é menor que meio passo d, e o arredondamento devolve cada peso ao mesmo
q (docs/learning/gotcha-lora-mesclado-em-modelo-qat.md).

Aqui o GGUF oficial é copiado byte a byte e só os q mudam: as escalas d do
QAT ficam. Para cada peso, u = Δ/d; no modo "estocastico", q ganha
floor(u + U), U uniforme em [0, 1): sobe um passo com probabilidade igual à
fração de u. Na média, cada peso recebe exatamente Δ, e o ruído só aparece
onde o LoRA mexeu. O modo "arredonda" (q + round(u)) é o controle: reproduz o
que a requantização faz.

O tamanho, os tipos e a velocidade são os do GGUF oficial.
"""
import argparse
import json
import pathlib
import re
import shutil

import numpy as np
import torch
from safetensors.torch import load_file

BASE = pathlib.Path.home() / ".local/share/surr-ajuste-fino"
OFICIAL = BASE / "gguf/base/gemma4-e2b-qat/gemma-4-E2B_q4_0-it.gguf"
# Módulo do transformers -> tensor do GGUF (convert_hf_to_gguf, Gemma 4).
NOMES = {"self_attn.q_proj": "attn_q", "self_attn.k_proj": "attn_k", "self_attn.v_proj": "attn_v",
         "self_attn.o_proj": "attn_output", "mlp.gate_proj": "ffn_gate", "mlp.up_proj": "ffn_up",
         "mlp.down_proj": "ffn_down", "per_layer_input_gate": "inp_gate", "per_layer_projection": "proj"}
_CHAVE = re.compile(r"language_model\.layers\.(\d+)\.(.+)\.lora_([AB])\.weight$")
Q4_0, BLOCO, BYTES = 2, 32, 18  # GGMLQuantizationType.Q4_0; 32 pesos em 18 bytes (d fp16 + 16 bytes)


def deltas(adaptador):
    cfg = json.loads((pathlib.Path(adaptador) / "adapter_config.json").read_text())
    escala = cfg["lora_alpha"] / cfg["r"]
    pesos = load_file(str(pathlib.Path(adaptador) / "adapter_model.safetensors"))
    pares = {}
    for chave, t in pesos.items():
        m = _CHAVE.search(chave)
        if m:
            pares.setdefault((int(m.group(1)), m.group(2)), {})[m.group(3)] = t
    for (camada, modulo), ab in sorted(pares.items()):
        yield f"blk.{camada}.{NOMES[modulo]}.weight", escala, ab["A"].float(), ab["B"].float()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--adaptador", required=True)
    ap.add_argument("--saida", required=True)
    ap.add_argument("--base", default=str(OFICIAL))
    ap.add_argument("--modo", choices=("estocastico", "arredonda"), default="estocastico")
    ap.add_argument("--semente", type=int, default=1)
    a = ap.parse_args()
    import sys
    sys.path.insert(0, str(BASE / "llamacpp/src/gguf-py"))
    from gguf import GGUFReader

    leitor = GGUFReader(a.base)
    tensores = {t.name: t for t in leitor.tensors}
    shutil.copyfile(a.base, a.saida)
    saida = np.memmap(a.saida, dtype=np.uint8, mode="r+")
    gerador = torch.Generator().manual_seed(a.semente)
    mudados = total = ignorados = 0
    for nome, escala, A, B in deltas(a.adaptador):
        t = tensores.get(nome)
        if t is None:
            # As camadas que reaproveitam K/V não têm attn_k/attn_v no GGUF.
            ignorados += 1
            continue
        assert int(t.tensor_type) == Q4_0, (nome, t.tensor_type)
        entrada, linhas = int(t.shape[0]), int(t.shape[1])
        n = linhas * entrada // BLOCO
        ini = int(t.data_offset)
        bruto = np.array(saida[ini:ini + n * BYTES]).reshape(linhas, entrada // BLOCO, BYTES)
        d = torch.from_numpy(bruto[..., :2].copy().view(np.float16).astype(np.float32))  # (linhas, blocos, 1)
        qs = torch.from_numpy(bruto[..., 2:].astype(np.int16))
        q = torch.cat([qs & 0x0F, qs >> 4], dim=-1)  # (linhas, blocos, 32), em [0, 15]
        delta = (escala * (B @ A)).reshape(linhas, entrada // BLOCO, BLOCO)
        assert delta.shape == q.shape, (nome, delta.shape, q.shape)
        u = torch.where(d != 0, delta / torch.where(d != 0, d, torch.ones_like(d)), torch.zeros_like(delta))
        if a.modo == "estocastico":
            passo = torch.floor(u + torch.rand(u.shape, generator=gerador))
        else:
            passo = torch.round(u)
        novo = (q + passo.to(torch.int16)).clamp(0, 15)
        mudados += int((novo != q).sum())
        total += novo.numel()
        bruto[..., 2:] = (novo[..., :16] | (novo[..., 16:] << 4)).numpy().astype(np.uint8)
        saida[ini:ini + n * BYTES] = bruto.reshape(-1)
    saida.flush()
    print(f"{a.saida}: {mudados} de {total} pesos mudaram de passo ({100 * mudados / max(total, 1):.2f}%), "
          f"{ignorados} pares sem tensor no GGUF")


if __name__ == "__main__":
    main()
