"""Writes the LoRA straight into Gemma 4 E2B's official Q4_0, with the QAT scales.

    venv/bin/python merge_q4_0.py --adapter runs/r1/final --output gguf/r1/model-Q4_0-qat.gguf \
        [--base gguf/base/gemma4-e2b-qat/gemma-4-E2B_q4_0-it.gguf] [--mode stochastic|round] [--seed 1]

Why it exists: Ollama 0.40 does not accept an adapter, and merging the LoRA
and requantizing to Q4_0 erases the adjustment. The weights of the QAT
checkpoint sit exactly on the Q4_0 grid (each block of 32 is (q - 8) × d), the
LoRA's difference is smaller than half a step d, and rounding returns every
weight to the same q (docs/learning/gotcha-lora-merged-into-qat-model.md).

Here the official GGUF is copied byte by byte and only the q values change:
the QAT scales d stay. For each weight, u = Δ/d; in "stochastic" mode, q gets
floor(u + U), U uniform in [0, 1): it goes up one step with probability equal
to the fraction of u. On average, each weight receives exactly Δ, and the
noise only shows up where the LoRA touched. The "round" mode (q + round(u)) is
the control: it reproduces what requantization does.

The size, the types and the speed are those of the official GGUF.
"""
import argparse
import json
import pathlib
import re
import shutil
import sys

import numpy as np
import torch
from safetensors.torch import load_file

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import surr_common as sc  # noqa: E402

BASE = sc.FINETUNE_HOME
OFFICIAL = BASE / "gguf/base/gemma4-e2b-qat/gemma-4-E2B_q4_0-it.gguf"
# transformers module -> GGUF tensor (convert_hf_to_gguf, Gemma 4).
NAMES = {"self_attn.q_proj": "attn_q", "self_attn.k_proj": "attn_k", "self_attn.v_proj": "attn_v",
         "self_attn.o_proj": "attn_output", "mlp.gate_proj": "ffn_gate", "mlp.up_proj": "ffn_up",
         "mlp.down_proj": "ffn_down", "per_layer_input_gate": "inp_gate", "per_layer_projection": "proj"}
_KEY = re.compile(r"language_model\.layers\.(\d+)\.(.+)\.lora_([AB])\.weight$")
Q4_0, BLOCK, BYTES = 2, 32, 18  # GGMLQuantizationType.Q4_0; 32 weights in 18 bytes (fp16 d + 16 bytes)


def deltas(adapter):
    cfg = json.loads((pathlib.Path(adapter) / "adapter_config.json").read_text())
    scale = cfg["lora_alpha"] / cfg["r"]
    weights = load_file(str(pathlib.Path(adapter) / "adapter_model.safetensors"))
    pairs = {}
    for key, t in weights.items():
        m = _KEY.search(key)
        if m:
            pairs.setdefault((int(m.group(1)), m.group(2)), {})[m.group(3)] = t
    for (layer, module), ab in sorted(pairs.items()):
        yield f"blk.{layer}.{NAMES[module]}.weight", scale, ab["A"].float(), ab["B"].float()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--adapter", required=True)
    ap.add_argument("--output", required=True)
    ap.add_argument("--base", default=str(OFFICIAL))
    ap.add_argument("--mode", choices=("stochastic", "round"), default="stochastic")
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    sys.path.insert(0, str(BASE / "llamacpp/src/gguf-py"))
    from gguf import GGUFReader

    reader = GGUFReader(a.base)
    tensors = {t.name: t for t in reader.tensors}
    shutil.copyfile(a.base, a.output)
    out = np.memmap(a.output, dtype=np.uint8, mode="r+")
    generator = torch.Generator().manual_seed(a.seed)
    changed = total = ignored = 0
    for name, scale, A, B in deltas(a.adapter):
        t = tensors.get(name)
        if t is None:
            # The layers that reuse K/V have no attn_k/attn_v in the GGUF.
            ignored += 1
            continue
        assert int(t.tensor_type) == Q4_0, (name, t.tensor_type)
        n_in, rows = int(t.shape[0]), int(t.shape[1])
        n = rows * n_in // BLOCK
        start = int(t.data_offset)
        raw = np.array(out[start:start + n * BYTES]).reshape(rows, n_in // BLOCK, BYTES)
        d = torch.from_numpy(raw[..., :2].copy().view(np.float16).astype(np.float32))  # (rows, blocks, 1)
        qs = torch.from_numpy(raw[..., 2:].astype(np.int16))
        q = torch.cat([qs & 0x0F, qs >> 4], dim=-1)  # (rows, blocks, 32), in [0, 15]
        delta = (scale * (B @ A)).reshape(rows, n_in // BLOCK, BLOCK)
        assert delta.shape == q.shape, (name, delta.shape, q.shape)
        u = torch.where(d != 0, delta / torch.where(d != 0, d, torch.ones_like(d)), torch.zeros_like(delta))
        if a.mode == "stochastic":
            step = torch.floor(u + torch.rand(u.shape, generator=generator))
        else:
            step = torch.round(u)
        new = (q + step.to(torch.int16)).clamp(0, 15)
        changed += int((new != q).sum())
        total += new.numel()
        raw[..., 2:] = (new[..., :16] | (new[..., 16:] << 4)).numpy().astype(np.uint8)
        out[start:start + n * BYTES] = raw.reshape(-1)
    out.flush()
    print(f"{a.output}: {changed} of {total} weights changed step ({100 * changed / max(total, 1):.2f}%), "
          f"{ignored} pairs without a tensor in the GGUF")


if __name__ == "__main__":
    main()
