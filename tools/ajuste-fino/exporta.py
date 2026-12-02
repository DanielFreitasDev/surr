"""Exporta o ajuste fino do Gemma 4 E2B para o llama.cpp e o Ollama.

    venv/bin/python exporta.py --adaptador runs/r1/final --saida gguf/r1            # lora-f16.gguf
    venv/bin/python exporta.py --adaptador runs/r1/final --saida gguf/r1 --mesclar  # + modelo-<tipo>.gguf
    venv/bin/python exporta.py --sem-adaptador --saida gguf/base-nosso              # controle do caminho

O adaptador separado (`lora-f16.gguf`) se aplica em tempo de execução sobre
o Q4_0 oficial do Google (`--lora` no llama-server). Os pesos do checkpoint
QAT já estão na grade do Q4_0: mesclar o LoRA e quantizar de novo em Q4_0
arredonda de volta quase toda a diferença que o treino ensinou. No treino
curto de 2026-12-02, o mesmo adaptador deu 47/53 em tempo de execução e
39/53 mesclado em Q4_0, igual ao modelo sem ajuste
(`docs/learning/gotcha-lora-mesclado-em-modelo-qat.md`).

**Para o Ollama, o caminho é o `mescla_q4_0.py`**, não este programa: o
Ollama 0.40.19 recusa `ADAPTER` no Modelfile ("LoRA adapters are no longer
supported"), e o `mescla_q4_0.py` grava o ajuste no Q4_0 oficial sem perdê-lo.
O --mesclar fica para comparar (Q4_K_M, Q6_K, Q8_0) e para o controle.

--mesclar carrega o modelo completo na CPU em bf16 (com visão e áudio: o
conversor do llama.cpp reconhece a arquitetura pelo checkpoint inteiro),
mescla o adaptador, converte para GGUF bf16 com o convert_hf_to_gguf.py da
mesma release dos binários e quantiza com o llama-quantize. O Q4_0 usa os
mesmos tipos do GGUF oficial. O --sem-adaptador faz o mesmo caminho com o
modelo original: comparado com o GGUF oficial, mede o que a conversão
sozinha perde. --reusar pula a conversão quando o modelo-bf16.gguf já existe.
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys

BASE = pathlib.Path.home() / ".local/share/surr-ajuste-fino"
MODELO_PADRAO = BASE / "hf/gemma-4-E2B-it-qat-q4_0-unquantized"
# As duas tabelas de embedding ficam em Q6_K em todo tipo, como no GGUF
# oficial do Google (gemma-4-E2B_q4_0-it.gguf); o tipo escolhido vale para as
# camadas. Com Q4_0, o resultado tem os mesmos tipos do oficial, exceto a
# projeção do PLE (26 MiB): o llama-quantize não a quantiza, então ela fica no
# tipo da conversão (BF16), e o oficial a tem em F16.
EMBEDDINGS_Q6K = ["--token-embedding-type", "q6_K", "--tensor-type", "per_layer_token_embd=q6_K"]


def converte(a, saida, llama, bf16):
    import torch
    from transformers import AutoModelForImageTextToText
    hf = saida / "hf"
    modelo = AutoModelForImageTextToText.from_pretrained(a.modelo, dtype=torch.bfloat16)
    if a.adaptador:
        from peft import PeftModel
        modelo = PeftModel.from_pretrained(modelo, a.adaptador)
        modelo = modelo.merge_and_unload()
    modelo.save_pretrained(hf, safe_serialization=True)
    del modelo
    # Tokenizador, modelo de chat e configurações do processador vêm do original.
    for f in pathlib.Path(a.modelo).iterdir():
        if f.is_file() and not f.name.startswith("model") and f.suffix in (".json", ".jinja", ".model", ".txt") \
                and not (hf / f.name).exists():
            shutil.copy2(f, hf / f.name)
    subprocess.run([sys.executable, str(llama / "src/convert_hf_to_gguf.py"), str(hf), "--outtype", "bf16",
                    "--outfile", str(bf16)], check=True)
    shutil.rmtree(hf)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--adaptador")
    ap.add_argument("--sem-adaptador", action="store_true")
    ap.add_argument("--mesclar", action="store_true", help="também mescla e quantiza (modelo-<tipo>.gguf)")
    ap.add_argument("--saida", required=True)
    ap.add_argument("--modelo", default=str(MODELO_PADRAO))
    ap.add_argument("--tipos", default="Q4_0,Q8_0")
    ap.add_argument("--llamacpp", default=str(BASE / "llamacpp"))
    ap.add_argument("--reusar", action="store_true")
    a = ap.parse_args()
    if not a.adaptador and not a.sem_adaptador:
        sys.exit("informe --adaptador ou --sem-adaptador")
    saida = pathlib.Path(a.saida)
    saida.mkdir(parents=True, exist_ok=True)
    llama = pathlib.Path(a.llamacpp)
    if a.adaptador:
        # Só a configuração do modelo base é lida; os pesos dele não entram.
        subprocess.run([sys.executable, str(llama / "src/convert_lora_to_gguf.py"), "--base", a.modelo,
                        "--outtype", "f16", "--outfile", str(saida / "lora-f16.gguf"), a.adaptador], check=True)
    if a.sem_adaptador or a.mesclar:
        binarios = sorted(p for p in (llama / "cpu").glob("llama-b*") if p.is_dir())[-1]
        bf16 = saida / "modelo-bf16.gguf"
        if not (a.reusar and bf16.exists()):
            converte(a, saida, llama, bf16)
        env = dict(os.environ, LD_LIBRARY_PATH=str(binarios))
        for tipo in [t for t in a.tipos.split(",") if t]:
            subprocess.run([str(binarios / "llama-quantize"), *EMBEDDINGS_Q6K, str(bf16),
                            str(saida / f"modelo-{tipo}.gguf"), tipo], check=True, env=env)
    print("pronto:", sorted(p.name for p in saida.glob("*.gguf")))


if __name__ == "__main__":
    main()
