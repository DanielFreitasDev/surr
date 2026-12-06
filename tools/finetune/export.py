"""Exports the Gemma 4 E2B fine-tune to llama.cpp and Ollama.

    venv/bin/python export.py --adapter runs/r1/final --output gguf/r1            # lora-f16.gguf
    venv/bin/python export.py --adapter runs/r1/final --output gguf/r1 --merge    # + model-<type>.gguf
    venv/bin/python export.py --no-adapter --output gguf/base-ours                # control for the path

The separate adapter (`lora-f16.gguf`) is applied at run time on top of
Google's official Q4_0 (`--lora` in llama-server). The weights of the QAT
checkpoint already sit on the Q4_0 grid: merging the LoRA and quantizing to
Q4_0 again rounds back almost all of the difference the training taught. In
the short training of 2026-12-02, the same adapter scored 47/53 at run time
and 39/53 merged into Q4_0, the same as the model without the fine-tune
(`docs/learning/gotcha-lora-merged-into-qat-model.md`).

**For Ollama, the path is `merge_q4_0.py`**, not this program: Ollama 0.40.19
refuses `ADAPTER` in the Modelfile ("LoRA adapters are no longer supported"),
and `merge_q4_0.py` writes the adjustment into the official Q4_0 without
losing it. --merge stays for comparisons (Q4_K_M, Q6_K, Q8_0) and for the
control.

--merge loads the full model on the CPU in bf16 (with vision and audio: the
llama.cpp converter recognizes the architecture from the whole checkpoint),
merges the adapter, converts to bf16 GGUF with the convert_hf_to_gguf.py of
the same release as the binaries and quantizes with llama-quantize. Q4_0 uses
the same types as the official GGUF. --no-adapter runs the same path with the
original model: compared with the official GGUF, it measures what the
conversion alone loses. --reuse skips the conversion when model-bf16.gguf
already exists.
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import surr_common as sc  # noqa: E402

BASE = sc.FINETUNE_HOME
DEFAULT_MODEL = BASE / "hf/gemma-4-E2B-it-qat-q4_0-unquantized"
# Both embedding tables stay in Q6_K for every type, as in Google's official
# GGUF (gemma-4-E2B_q4_0-it.gguf); the chosen type applies to the layers. With
# Q4_0, the result has the same types as the official one, except the PLE
# projection (26 MiB): llama-quantize does not quantize it, so it stays in the
# conversion type (BF16), and the official one has it in F16.
EMBEDDINGS_Q6K = ["--token-embedding-type", "q6_K", "--tensor-type", "per_layer_token_embd=q6_K"]


def convert(a, output, llama, bf16):
    import torch
    from transformers import AutoModelForImageTextToText
    hf = output / "hf"
    model = AutoModelForImageTextToText.from_pretrained(a.model, dtype=torch.bfloat16)
    if a.adapter:
        from peft import PeftModel
        model = PeftModel.from_pretrained(model, a.adapter)
        model = model.merge_and_unload()
    model.save_pretrained(hf, safe_serialization=True)
    del model
    # The tokenizer, the chat template and the processor settings come from the original.
    for f in pathlib.Path(a.model).iterdir():
        if f.is_file() and not f.name.startswith("model") and f.suffix in (".json", ".jinja", ".model", ".txt") \
                and not (hf / f.name).exists():
            shutil.copy2(f, hf / f.name)
    subprocess.run([sys.executable, str(llama / "src/convert_hf_to_gguf.py"), str(hf), "--outtype", "bf16",
                    "--outfile", str(bf16)], check=True)
    shutil.rmtree(hf)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--adapter")
    ap.add_argument("--no-adapter", action="store_true")
    ap.add_argument("--merge", action="store_true", help="also merge and quantize (model-<type>.gguf)")
    ap.add_argument("--output", required=True)
    ap.add_argument("--model", default=str(DEFAULT_MODEL))
    ap.add_argument("--types", default="Q4_0,Q8_0")
    ap.add_argument("--llamacpp", default=str(BASE / "llamacpp"))
    ap.add_argument("--reuse", action="store_true")
    a = ap.parse_args()
    if not a.adapter and not a.no_adapter:
        sys.exit("give --adapter or --no-adapter")
    output = pathlib.Path(a.output)
    output.mkdir(parents=True, exist_ok=True)
    llama = pathlib.Path(a.llamacpp)
    if a.adapter:
        # Only the base model's configuration is read; its weights do not come in.
        subprocess.run([sys.executable, str(llama / "src/convert_lora_to_gguf.py"), "--base", a.model,
                        "--outtype", "f16", "--outfile", str(output / "lora-f16.gguf"), a.adapter], check=True)
    if a.no_adapter or a.merge:
        binaries = sorted(p for p in (llama / "cpu").glob("llama-b*") if p.is_dir())[-1]
        bf16 = output / "model-bf16.gguf"
        if not (a.reuse and bf16.exists()):
            convert(a, output, llama, bf16)
        env = dict(os.environ, LD_LIBRARY_PATH=str(binaries))
        for qtype in [t for t in a.types.split(",") if t]:
            subprocess.run([str(binaries / "llama-quantize"), *EMBEDDINGS_Q6K, str(bf16),
                            str(output / f"model-{qtype}.gguf"), qtype], check=True, env=env)
    print("done:", sorted(p.name for p in output.glob("*.gguf")))


if __name__ == "__main__":
    main()
