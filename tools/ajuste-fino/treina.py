"""Ajuste fino (LoRA) do Gemma 4 E2B para o pós-processamento do surr.

    venv/bin/python treina.py --dados dados/conjunto --saida runs/r1 \
        [--modelo hf/gemma-4-E2B-it-qat-q4_0-unquantized] [--max-len 6144] [--epocas 1] \
        [--lr 2e-4] [--rank 32] [--acum 4] [--val-cada 50]
    venv/bin/python treina.py --dados dados/conjunto --conferir   # prova o empacotamento

Como cabe numa RTX 3060 de 12 GB (medido no --conferir e no log do treino):

- A tabela de embeddings por camada (PLE, 2,35 B parâmetros, 4,7 GB em bf16)
  fica na CPU: é só consulta, e o resultado (256 números por camada e por
  token) vai para a placa. Visão e áudio ficam de fora.
- Várias falas por sequência com o prompt de sistema uma vez só (o do
  "Ditado natural" tem 2.274 tokens e dominaria o custo). Cada fala enxerga
  o prompt e a si mesma, nunca as vizinhas (máscara própria, inclusive a da
  janela deslizante de 512), e as posições dela recomeçam logo depois do
  prompt: é exatamente um pedido isolado do surr. O gradiente que passa pelo
  prompt é exato, porque o prompt é calculado uma vez e serve a todas.
- As 20 camadas finais do E2B reaproveitam K/V das anteriores
  (num_kv_shared_layers), então nelas cada posição só influencia a própria
  saída: só as posições que preveem um token da resposta passam por elas.
- Perda só na resposta (mais o <turn|> que encerra o turno), com a cabeça de
  saída em pedaços: o vocabulário tem 262.144 tokens.
"""
import argparse
import json
import math
import pathlib
import random
import sys
import time

import torch
import torch.nn.functional as F
from torch.utils.checkpoint import checkpoint

AQUI = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI))
import surr_comum as sc  # noqa: E402

MODELO_PADRAO = pathlib.Path.home() / ".local/share/surr-ajuste-fino/hf/gemma-4-E2B-it-qat-q4_0-unquantized"
FIM_DE_TURNO = "<turn|>"
ALVOS_LORA = (r".*language_model\.layers\.\d+\.(self_attn\.(q_proj|k_proj|v_proj|o_proj)|"
              r"mlp\.(gate_proj|up_proj|down_proj)|per_layer_input_gate|per_layer_projection)")


# ----------------------------------------------------------------- modelo
class PLENaCPU(torch.nn.Module):
    """Embedding por camada consultado na CPU; só o resultado vai para a placa.

    A tabela fica fora da árvore de módulos (object.__setattr__) para que um
    .to("cuda") do modelo não a leve junto.
    """

    def __init__(self, emb):
        super().__init__()
        object.__setattr__(self, "tabela", emb.to("cpu"))
        self.destino = None

    def forward(self, ids):
        with torch.no_grad():
            out = self.tabela(ids.to("cpu"))
        return out.to(self.destino or ids.device, non_blocking=True)


def _fatia_kv_compartilhado(original):
    """Aceita um tensor de índices em logits_to_keep (o original só aceita inteiro)."""

    def fatia(self, hidden_states, per_layer_inputs, position_embeddings, causal_mask_mapping, logits_to_keep,
              cache=None, **kwargs):
        if not isinstance(logits_to_keep, torch.Tensor):
            return original(self, hidden_states, per_layer_inputs, position_embeddings, causal_mask_mapping,
                            logits_to_keep, cache=cache, **kwargs)
        idx = logits_to_keep
        hidden_states = hidden_states[:, idx]
        if per_layer_inputs is not None:
            per_layer_inputs = per_layer_inputs[:, idx]
        position_embeddings = {k: (c[:, idx], s[:, idx]) for k, (c, s) in position_embeddings.items()}
        causal_mask_mapping = {k: (v[:, :, idx, :] if v is not None else None) for k, v in causal_mask_mapping.items()}
        return hidden_states, per_layer_inputs, position_embeddings, causal_mask_mapping

    return fatia


def carrega(caminho, dispositivo, rank=None, alpha=None, adaptador=None):
    from transformers import AutoModelForImageTextToText, AutoTokenizer
    tok = AutoTokenizer.from_pretrained(caminho)
    # O áudio não aceita "sdpa"; o texto passa a usá-lo depois de carregado
    # (a atenção lê config._attn_implementation a cada chamada).
    modelo = AutoModelForImageTextToText.from_pretrained(caminho, dtype=torch.bfloat16)
    modelo.config.use_cache = False
    base = modelo.model
    base.language_model.config._attn_implementation = "sdpa"
    for nome in ("vision_tower", "audio_tower", "embed_vision", "embed_audio"):
        if getattr(base, nome, None) is not None:
            setattr(base, nome, None)
    lm = base.language_model
    tipo = type(lm)
    if not getattr(tipo, "_surr_fatia", False):
        tipo._maybe_slice_kv_shared_inputs = _fatia_kv_compartilhado(tipo._maybe_slice_kv_shared_inputs)
        tipo._surr_fatia = True
    ple = PLENaCPU(lm.embed_tokens_per_layer)
    ple.destino = torch.device(dispositivo)
    lm.embed_tokens_per_layer = ple
    lm.to(dispositivo)
    if adaptador:
        from peft import PeftModel
        modelo = PeftModel.from_pretrained(modelo, adaptador, is_trainable=False)
    elif rank:
        from peft import LoraConfig, get_peft_model
        cfg = LoraConfig(r=rank, lora_alpha=alpha or rank, lora_dropout=0.0, target_modules=ALVOS_LORA,
                         bias="none")
        modelo = get_peft_model(modelo, cfg)
    return tok, modelo, lm


# ----------------------------------------------------------------- dados
def _prefixo_txt(prompt_id, tabela):
    return "<bos><|turn>system\n" + tabela[prompt_id].strip()


def tokeniza(exemplos, tok, tabela):
    """Cada exemplo vira (prompt_id, sufixo, n_resposta): sufixo é o que vem depois do prompt de fábrica."""
    fim = tok.convert_tokens_to_ids(FIM_DE_TURNO)
    prefixos = {}
    saida, fora = [], 0
    for e in exemplos:
        pid = e["prompt"]
        if pid not in prefixos:
            prefixos[pid] = tok(_prefixo_txt(pid, tabela), add_special_tokens=False)["input_ids"]
        pref = prefixos[pid]
        sistema = sc.system_prompt(tabela[pid], e.get("termos", []), e.get("substituicoes", ""))
        txt = ("<bos><|turn>system\n" + sistema.strip() + "<turn|>\n<|turn>user\n"
               + sc.user_message(e["entrada"]).strip() + "<turn|>\n<|turn>model\n")
        ids = tok(txt, add_special_tokens=False)["input_ids"]
        if ids[:len(pref)] != pref:
            fora += 1  # a fronteira do prompt tokenizou diferente: fica de fora
            continue
        resp = tok(e["saida"], add_special_tokens=False)["input_ids"] + [fim]
        saida.append((pid, ids[len(pref):] + resp, len(resp)))
    return prefixos, saida, fora


def empacota(prefixos, itens, max_len, rng):
    """Agrupa sufixos do mesmo prompt em sequências de até max_len tokens."""
    por_prompt = {}
    for pid, suf, n in itens:
        por_prompt.setdefault(pid, []).append((suf, n))
    seqs, fora = [], 0
    for pid, lista in por_prompt.items():
        rng.shuffle(lista)
        p = len(prefixos[pid])
        atual, tam = [], p
        for suf, n in lista:
            if p + len(suf) > max_len:
                fora += 1
                continue
            if tam + len(suf) > max_len:
                seqs.append((pid, atual))
                atual, tam = [], p
            atual.append((suf, n))
            tam += len(suf)
        if atual:
            seqs.append((pid, atual))
    if fora:
        # O exemplo que não cabe com o prompt numa sequência fica de fora; o
        # aviso existe porque os ditados longos do monta.py chegam perto disso.
        print(f"{fora} exemplos maiores que --max-len ficaram de fora", flush=True)
    rng.shuffle(seqs)
    return seqs


def monta_sequencia(prefixos, pid, sufixos, janela, dispositivo):
    pref = prefixos[pid]
    ids, pos, seg = list(pref), list(range(len(pref))), [0] * len(pref)
    pred, alvo, dono = [], [], []
    for k, (suf, n) in enumerate(sufixos, start=1):
        ini = len(ids)
        ids += suf
        pos += range(len(pref), len(pref) + len(suf))
        seg += [k] * len(suf)
        for t in range(ini + len(suf) - n, ini + len(suf)):
            pred.append(t - 1)
            alvo.append(ids[t])
            dono.append(k)
    d = dispositivo
    ids_t = torch.tensor(ids, device=d)
    pos_t = torch.tensor(pos, device=d)
    seg_t = torch.tensor(seg, device=d)
    i = torch.arange(len(ids), device=d)
    causal = i[None, :] <= i[:, None]
    visivel = (seg_t[None, :] == seg_t[:, None]) | (seg_t[None, :] == 0)
    cheia = causal & visivel
    deslizante = cheia & ((pos_t[:, None] - pos_t[None, :]) < janela)
    return {
        "ids": ids_t[None], "pos": pos_t[None],
        "mascaras": {"full_attention": cheia[None, None], "sliding_attention": deslizante[None, None]},
        "pred": torch.tensor(pred, device=d), "alvo": torch.tensor(alvo, device=d),
        "dono": torch.tensor(dono, device=d), "n_tokens": len(ids),
    }


# ----------------------------------------------------------------- perda
def _ce_pedaco(h, w, alvos, cap):
    logits = (h @ w.T).float()
    logits = torch.tanh(logits / cap) * cap
    return F.cross_entropy(logits, alvos, reduction="none")


def perdas(lm, seq, cap, pedaco=512):
    out = lm(input_ids=seq["ids"], position_ids=seq["pos"], attention_mask=seq["mascaras"], use_cache=False,
             logits_to_keep=seq["pred"])
    h = out.last_hidden_state[0]
    if h.shape[0] != seq["pred"].shape[0]:
        h = h[seq["pred"]]
    w = lm.embed_tokens.weight
    partes = []
    for i in range(0, h.shape[0], pedaco):
        if torch.is_grad_enabled():
            partes.append(checkpoint(_ce_pedaco, h[i:i + pedaco], w, seq["alvo"][i:i + pedaco], cap,
                                     use_reentrant=False))
        else:
            partes.append(_ce_pedaco(h[i:i + pedaco], w, seq["alvo"][i:i + pedaco], cap))
    return torch.cat(partes)


# ----------------------------------------------------------------- conferência
def conferir(a):
    """Prova que a sequência empacotada dá a mesma perda que cada pedido isolado."""
    dispositivo = "cuda" if torch.cuda.is_available() else "cpu"
    tabela = sc.prompts()
    tok, modelo, lm = carrega(a.modelo, dispositivo)
    cap = lm.config.final_logit_softcapping
    janela = lm.config.sliding_window
    exs = [json.loads(x) for x in open(pathlib.Path(a.dados) / "validacao.jsonl", encoding="utf-8")][:a.n_conferir]
    prefixos, itens, fora = tokeniza(exs, tok, tabela)
    print(f"{len(itens)} exemplos, {fora} fora; prefixo {len(prefixos['ditado'])} tokens")
    seq = monta_sequencia(prefixos, "ditado", [(s, n) for _, s, n in itens], janela, dispositivo)
    torch.cuda.reset_peak_memory_stats() if dispositivo == "cuda" else None
    with torch.no_grad():
        emp = perdas(lm, seq, cap)
        print(f"empacotado: {seq['n_tokens']} tokens, perda média {emp.mean().item():.4f}")
        maior = 0.0
        for k, (_, suf, n) in enumerate(itens, start=1):
            ids = torch.tensor(prefixos["ditado"] + suf, device=dispositivo)[None]
            # Pedido isolado do jeito comum: máscaras do próprio transformers.
            o = lm(input_ids=ids, use_cache=False)
            hh = o.last_hidden_state[0, -n - 1:-1]
            alvo = ids[0, -n:]
            iso = _ce_pedaco(hh, lm.embed_tokens.weight, alvo, cap)
            mine = emp[seq["dono"] == k]
            dif = (iso - mine).abs().max().item()
            maior = max(maior, dif)
            print(f"  exemplo {k}: isolado {iso.mean().item():.4f} empacotado {mine.mean().item():.4f} "
                  f"dif máx por token {dif:.4f}")
        # A cabeça de saída daqui é a mesma do modelo completo (softcap incluído)?
        ids = torch.tensor(prefixos["ditado"] + itens[0][1], device=dispositivo)[None]
        logits_hf = modelo(input_ids=ids, use_cache=False).logits[0, -3].float()
        h = lm(input_ids=ids, use_cache=False).last_hidden_state[0, -3]
        logits_meu = torch.tanh((h @ lm.embed_tokens.weight.T).float() / cap) * cap
        print(f"cabeça de saída: dif máx {(logits_hf - logits_meu).abs().max().item():.4f}")
    if dispositivo == "cuda":
        print(f"memória de pico (sem gradiente): {torch.cuda.max_memory_allocated() / 2**30:.2f} GiB")
    print(f"maior diferença por token entre isolado e empacotado: {maior:.4f}")


# ----------------------------------------------------------------- treino
def treina(a):
    torch.manual_seed(a.semente)
    rng = random.Random(a.semente)
    dispositivo = "cuda"
    tabela = sc.prompts()
    tok, modelo, lm = carrega(a.modelo, dispositivo, rank=a.rank, alpha=a.alpha)
    cap = lm.config.final_logit_softcapping
    janela = lm.config.sliding_window
    lm.gradient_checkpointing_enable(gradient_checkpointing_kwargs={"use_reentrant": False})
    lm.train()
    treinaveis = [p for p in modelo.parameters() if p.requires_grad]
    for p in treinaveis:
        p.data = p.data.float()
    n_treino = sum(p.numel() for p in treinaveis)
    pasta = pathlib.Path(a.dados)
    exs = [json.loads(x) for x in open(pasta / "treino.jsonl", encoding="utf-8")]
    val = [json.loads(x) for x in open(pasta / "validacao.jsonl", encoding="utf-8")]
    prefixos, itens, fora = tokeniza(exs, tok, tabela)
    pref_v, itens_v, _ = tokeniza(val, tok, tabela)
    seqs_v = empacota(pref_v, itens_v, a.max_len, random.Random(0))
    n_alvos = sum(n for _, _, n in itens)
    passos_por_epoca = math.ceil(len(empacota(prefixos, itens, a.max_len, random.Random(0))) / a.acum)
    total = passos_por_epoca * a.epocas
    otim = torch.optim.AdamW(treinaveis, lr=a.lr, betas=(0.9, 0.99), weight_decay=0.0)

    def taxa(passo):
        if passo < a.aquecimento:
            return (passo + 1) / a.aquecimento
        prog = (passo - a.aquecimento) / max(1, total - a.aquecimento)
        return 0.1 + 0.9 * 0.5 * (1 + math.cos(math.pi * min(1.0, prog)))

    sched = torch.optim.lr_scheduler.LambdaLR(otim, taxa)
    saida = pathlib.Path(a.saida)
    saida.mkdir(parents=True, exist_ok=True)
    log = open(saida / "treino.log", "a", encoding="utf-8")

    def escreve(msg):
        print(msg, flush=True)
        log.write(msg + "\n")
        log.flush()

    escreve(f"{time.strftime('%F %T')} exemplos {len(itens)} ({fora} fora), tokens de resposta {n_alvos}, "
            f"LoRA r={a.rank} alpha={a.alpha or a.rank} ({n_treino / 1e6:.1f} M parâmetros), "
            f"max_len {a.max_len}, acum {a.acum}, lr {a.lr}, passos {total}")
    json.dump(vars(a), open(saida / "args.json", "w"), indent=1)

    def avalia():
        lm.eval()
        soma = cont = 0
        with torch.no_grad():
            for pid, sufs in seqs_v:
                seq = monta_sequencia(pref_v, pid, sufs, janela, dispositivo)
                pr = perdas(lm, seq, cap)
                soma += pr.sum().item()
                cont += pr.numel()
        lm.train()
        return soma / max(1, cont)

    escreve(f"validação inicial: {avalia():.4f}")
    passo, t0, toks, soma_l, cont_l = 0, time.time(), 0, 0.0, 0
    for ep in range(a.epocas):
        seqs = empacota(prefixos, itens, a.max_len, random.Random(a.semente + ep))
        for i in range(0, len(seqs), a.acum):
            grupo = seqs[i:i + a.acum]
            n_grupo = sum(sum(n for _, n in sufs) for _, sufs in grupo)
            for pid, sufs in grupo:
                seq = monta_sequencia(prefixos, pid, sufs, janela, dispositivo)
                pr = perdas(lm, seq, cap)
                (pr.sum() / n_grupo).backward()
                soma_l += pr.sum().item()
                cont_l += pr.numel()
                toks += seq["n_tokens"]
                del seq, pr
            norma = torch.nn.utils.clip_grad_norm_(treinaveis, 1.0).item()
            otim.step()
            sched.step()
            otim.zero_grad(set_to_none=True)
            passo += 1
            if passo % a.log_cada == 0 or passo == 1:
                dt = time.time() - t0
                escreve(f"passo {passo}/{total} ép {ep} perda {soma_l / max(1, cont_l):.4f} norma {norma:.2f} "
                        f"lr {sched.get_last_lr()[0]:.2e} {toks / dt:.0f} tok/s "
                        f"pico {torch.cuda.max_memory_allocated() / 2**30:.1f} GiB "
                        f"{dt / 60:.1f} min")
                soma_l, cont_l = 0.0, 0
            if passo % a.val_cada == 0:
                escreve(f"passo {passo} validação {avalia():.4f}")
            if a.salvar_cada and passo % a.salvar_cada == 0:
                modelo.save_pretrained(saida / f"passo-{passo}")
    escreve(f"validação final: {avalia():.4f}")
    modelo.save_pretrained(saida / "final")
    escreve(f"{time.strftime('%F %T')} fim em {(time.time() - t0) / 60:.1f} min")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dados", required=True)
    ap.add_argument("--saida")
    ap.add_argument("--modelo", default=str(MODELO_PADRAO))
    ap.add_argument("--max-len", type=int, default=6144)
    ap.add_argument("--epocas", type=int, default=1)
    ap.add_argument("--lr", type=float, default=2e-4)
    ap.add_argument("--rank", type=int, default=32)
    ap.add_argument("--alpha", type=int, default=64)
    ap.add_argument("--acum", type=int, default=4)
    ap.add_argument("--aquecimento", type=int, default=15)
    ap.add_argument("--val-cada", type=int, default=50)
    ap.add_argument("--log-cada", type=int, default=5)
    ap.add_argument("--salvar-cada", type=int, default=0)
    ap.add_argument("--semente", type=int, default=1)
    ap.add_argument("--conferir", action="store_true")
    ap.add_argument("--n-conferir", type=int, default=4)
    a = ap.parse_args()
    if a.conferir:
        conferir(a)
    else:
        treina(a)


if __name__ == "__main__":
    main()
