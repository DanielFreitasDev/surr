"""LoRA fine-tuning of Gemma 4 E2B for surr's post-processing.

    venv/bin/python train.py --data dados/conjunto --output runs/r1 \
        [--model hf/gemma-4-E2B-it-qat-q4_0-unquantized] [--max-len 6144] [--epochs 1] \
        [--lr 2e-4] [--rank 32] [--accum 4] [--val-every 50]
    venv/bin/python train.py --data dados/conjunto --check   # proves the packing

How it fits on a 12 GB RTX 3060 (measured by --check and in the training log):

- The per-layer embedding table (PLE, 2.35 B parameters, 4.7 GB in bf16) stays
  on the CPU: it is only a lookup, and the result (256 numbers per layer and per
  token) goes to the card. Vision and audio are left out.
- Several utterances per sequence with the system prompt only once (the one of
  "Natural dictation" has 2,274 tokens and would dominate the cost). Each
  utterance sees the prompt and itself, never its neighbors (own mask,
  including the 512 sliding window), and its positions restart right after the
  prompt: it is exactly one isolated surr request. The gradient that flows
  through the prompt is exact, because the prompt is computed once and serves
  all of them.
- The final 20 layers of the E2B reuse K/V from the earlier ones
  (num_kv_shared_layers), so in them each position only influences its own
  output: only the positions that predict an answer token go through them.
- Loss only on the answer (plus the <turn|> that ends the turn), with the
  output head in chunks: the vocabulary has 262,144 tokens.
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

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import surr_common as sc  # noqa: E402

DEFAULT_MODEL = sc.FINETUNE_HOME / "hf/gemma-4-E2B-it-qat-q4_0-unquantized"
END_OF_TURN = "<turn|>"
LORA_TARGETS = (r".*language_model\.layers\.\d+\.(self_attn\.(q_proj|k_proj|v_proj|o_proj)|"
                r"mlp\.(gate_proj|up_proj|down_proj)|per_layer_input_gate|per_layer_projection)")


# ----------------------------------------------------------------- model
class PLEOnCPU(torch.nn.Module):
    """Per-layer embedding looked up on the CPU; only the result goes to the card.

    The table stays out of the module tree (object.__setattr__) so that a
    .to("cuda") of the model does not take it along.
    """

    def __init__(self, emb):
        super().__init__()
        object.__setattr__(self, "table", emb.to("cpu"))
        self.target = None

    def forward(self, ids):
        with torch.no_grad():
            out = self.table(ids.to("cpu"))
        return out.to(self.target or ids.device, non_blocking=True)


def _slice_kv_shared(original):
    """Accepts a tensor of indices in logits_to_keep (the original only accepts an integer)."""

    def slice_inputs(self, hidden_states, per_layer_inputs, position_embeddings, causal_mask_mapping,
                     logits_to_keep, cache=None, **kwargs):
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

    return slice_inputs


def load_model(path, device, rank=None, alpha=None, adapter=None):
    from transformers import AutoModelForImageTextToText, AutoTokenizer
    tok = AutoTokenizer.from_pretrained(path)
    # Audio does not accept "sdpa"; the text side switches to it after loading
    # (attention reads config._attn_implementation on every call).
    model = AutoModelForImageTextToText.from_pretrained(path, dtype=torch.bfloat16)
    model.config.use_cache = False
    base = model.model
    base.language_model.config._attn_implementation = "sdpa"
    for name in ("vision_tower", "audio_tower", "embed_vision", "embed_audio"):
        if getattr(base, name, None) is not None:
            setattr(base, name, None)
    lm = base.language_model
    lm_type = type(lm)
    if not getattr(lm_type, "_surr_sliced", False):
        lm_type._maybe_slice_kv_shared_inputs = _slice_kv_shared(lm_type._maybe_slice_kv_shared_inputs)
        lm_type._surr_sliced = True
    ple = PLEOnCPU(lm.embed_tokens_per_layer)
    ple.target = torch.device(device)
    lm.embed_tokens_per_layer = ple
    lm.to(device)
    if adapter:
        from peft import PeftModel
        model = PeftModel.from_pretrained(model, adapter, is_trainable=False)
    elif rank:
        from peft import LoraConfig, get_peft_model
        cfg = LoraConfig(r=rank, lora_alpha=alpha or rank, lora_dropout=0.0, target_modules=LORA_TARGETS,
                         bias="none")
        model = get_peft_model(model, cfg)
    return tok, model, lm


# ----------------------------------------------------------------- data
def _prefix_text(prompt_id, table):
    return "<bos><|turn>system\n" + table[prompt_id].strip()


def tokenize_examples(examples, tok, table):
    """Each example becomes (prompt_id, suffix, n_response): the suffix is what comes after the stock prompt."""
    end = tok.convert_tokens_to_ids(END_OF_TURN)
    prefixes = {}
    out, skipped = [], 0
    for e in examples:
        pid = sc.canonical_prompt_id(e["prompt"])
        if pid not in prefixes:
            prefixes[pid] = tok(_prefix_text(pid, table), add_special_tokens=False)["input_ids"]
        prefix = prefixes[pid]
        system = sc.system_prompt(table[pid], e.get("termos", []), e.get("substituicoes", ""))
        text = ("<bos><|turn>system\n" + system.strip() + "<turn|>\n<|turn>user\n"
                + sc.user_message(e["entrada"]).strip() + "<turn|>\n<|turn>model\n")
        ids = tok(text, add_special_tokens=False)["input_ids"]
        if ids[:len(prefix)] != prefix:
            skipped += 1  # the prompt boundary tokenized differently: left out
            continue
        response = tok(e["saida"], add_special_tokens=False)["input_ids"] + [end]
        out.append((pid, ids[len(prefix):] + response, len(response)))
    return prefixes, out, skipped


def pack(prefixes, items, max_len, rng):
    """Groups suffixes of the same prompt into sequences of up to max_len tokens."""
    by_prompt = {}
    for pid, suffix, n in items:
        by_prompt.setdefault(pid, []).append((suffix, n))
    seqs, skipped = [], 0
    for pid, examples in by_prompt.items():
        rng.shuffle(examples)
        p = len(prefixes[pid])
        current, length = [], p
        for suffix, n in examples:
            if p + len(suffix) > max_len:
                skipped += 1
                continue
            if length + len(suffix) > max_len:
                seqs.append((pid, current))
                current, length = [], p
            current.append((suffix, n))
            length += len(suffix)
        if current:
            seqs.append((pid, current))
    if skipped:
        # An example that does not fit with the prompt in one sequence is left
        # out; the warning exists because assemble.py's long dictations come
        # close to this.
        print(f"{skipped} examples longer than --max-len were left out", flush=True)
    rng.shuffle(seqs)
    return seqs


def build_sequence(prefixes, pid, suffixes, window, device):
    prefix = prefixes[pid]
    ids, pos, seg = list(prefix), list(range(len(prefix))), [0] * len(prefix)
    pred, targets, owners = [], [], []
    for k, (suffix, n) in enumerate(suffixes, start=1):
        start = len(ids)
        ids += suffix
        pos += range(len(prefix), len(prefix) + len(suffix))
        seg += [k] * len(suffix)
        for t in range(start + len(suffix) - n, start + len(suffix)):
            pred.append(t - 1)
            targets.append(ids[t])
            owners.append(k)
    d = device
    ids_t = torch.tensor(ids, device=d)
    pos_t = torch.tensor(pos, device=d)
    seg_t = torch.tensor(seg, device=d)
    i = torch.arange(len(ids), device=d)
    causal = i[None, :] <= i[:, None]
    visible = (seg_t[None, :] == seg_t[:, None]) | (seg_t[None, :] == 0)
    full = causal & visible
    sliding = full & ((pos_t[:, None] - pos_t[None, :]) < window)
    return {
        "ids": ids_t[None], "pos": pos_t[None],
        "masks": {"full_attention": full[None, None], "sliding_attention": sliding[None, None]},
        "pred": torch.tensor(pred, device=d), "target": torch.tensor(targets, device=d),
        "owner": torch.tensor(owners, device=d), "n_tokens": len(ids),
    }


# ----------------------------------------------------------------- loss
def _ce_chunk(h, w, targets, cap):
    logits = (h @ w.T).float()
    logits = torch.tanh(logits / cap) * cap
    return F.cross_entropy(logits, targets, reduction="none")


def losses(lm, seq, cap, chunk=512):
    out = lm(input_ids=seq["ids"], position_ids=seq["pos"], attention_mask=seq["masks"], use_cache=False,
             logits_to_keep=seq["pred"])
    h = out.last_hidden_state[0]
    if h.shape[0] != seq["pred"].shape[0]:
        h = h[seq["pred"]]
    w = lm.embed_tokens.weight
    parts = []
    for i in range(0, h.shape[0], chunk):
        if torch.is_grad_enabled():
            parts.append(checkpoint(_ce_chunk, h[i:i + chunk], w, seq["target"][i:i + chunk], cap,
                                    use_reentrant=False))
        else:
            parts.append(_ce_chunk(h[i:i + chunk], w, seq["target"][i:i + chunk], cap))
    return torch.cat(parts)


# ----------------------------------------------------------------- check
def check_packing(a):
    """Proves that the packed sequence gives the same loss as each isolated request."""
    device = "cuda" if torch.cuda.is_available() else "cpu"
    table = sc.prompts()
    tok, model, lm = load_model(a.model, device)
    cap = lm.config.final_logit_softcapping
    window = lm.config.sliding_window
    exs = [json.loads(x) for x in open(pathlib.Path(a.data) / "validacao.jsonl", encoding="utf-8")][:a.n_check]
    prefixes, items, skipped = tokenize_examples(exs, tok, table)
    print(f"{len(items)} examples, {skipped} left out; prefix {len(prefixes['dictation'])} tokens")
    seq = build_sequence(prefixes, "dictation", [(s, n) for _, s, n in items], window, device)
    torch.cuda.reset_peak_memory_stats() if device == "cuda" else None
    with torch.no_grad():
        packed = losses(lm, seq, cap)
        print(f"packed: {seq['n_tokens']} tokens, mean loss {packed.mean().item():.4f}")
        largest = 0.0
        for k, (_, suffix, n) in enumerate(items, start=1):
            ids = torch.tensor(prefixes["dictation"] + suffix, device=device)[None]
            # Isolated request the usual way: transformers' own masks.
            o = lm(input_ids=ids, use_cache=False)
            hh = o.last_hidden_state[0, -n - 1:-1]
            target = ids[0, -n:]
            iso = _ce_chunk(hh, lm.embed_tokens.weight, target, cap)
            mine = packed[seq["owner"] == k]
            diff = (iso - mine).abs().max().item()
            largest = max(largest, diff)
            print(f"  example {k}: isolated {iso.mean().item():.4f} packed {mine.mean().item():.4f} "
                  f"max per-token diff {diff:.4f}")
        # Is the output head here the same as the full model's (softcap included)?
        ids = torch.tensor(prefixes["dictation"] + items[0][1], device=device)[None]
        logits_hf = model(input_ids=ids, use_cache=False).logits[0, -3].float()
        h = lm(input_ids=ids, use_cache=False).last_hidden_state[0, -3]
        logits_mine = torch.tanh((h @ lm.embed_tokens.weight.T).float() / cap) * cap
        print(f"output head: max diff {(logits_hf - logits_mine).abs().max().item():.4f}")
    if device == "cuda":
        print(f"peak memory (no gradient): {torch.cuda.max_memory_allocated() / 2**30:.2f} GiB")
    print(f"largest per-token difference between isolated and packed: {largest:.4f}")


# ----------------------------------------------------------------- training
def train(a):
    torch.manual_seed(a.seed)
    rng = random.Random(a.seed)
    device = "cuda"
    table = sc.prompts()
    tok, model, lm = load_model(a.model, device, rank=a.rank, alpha=a.alpha)
    cap = lm.config.final_logit_softcapping
    window = lm.config.sliding_window
    lm.gradient_checkpointing_enable(gradient_checkpointing_kwargs={"use_reentrant": False})
    lm.train()
    trainable = [p for p in model.parameters() if p.requires_grad]
    for p in trainable:
        p.data = p.data.float()
    n_trainable = sum(p.numel() for p in trainable)
    data_dir = pathlib.Path(a.data)
    exs = [json.loads(x) for x in open(data_dir / "treino.jsonl", encoding="utf-8")]
    val = [json.loads(x) for x in open(data_dir / "validacao.jsonl", encoding="utf-8")]
    prefixes, items, skipped = tokenize_examples(exs, tok, table)
    prefixes_val, items_val, _ = tokenize_examples(val, tok, table)
    seqs_val = pack(prefixes_val, items_val, a.max_len, random.Random(0))
    n_targets = sum(n for _, _, n in items)
    steps_per_epoch = math.ceil(len(pack(prefixes, items, a.max_len, random.Random(0))) / a.accum)
    total = steps_per_epoch * a.epochs
    optimizer = torch.optim.AdamW(trainable, lr=a.lr, betas=(0.9, 0.99), weight_decay=0.0)

    def lr_factor(step):
        if step < a.warmup:
            return (step + 1) / a.warmup
        prog = (step - a.warmup) / max(1, total - a.warmup)
        return 0.1 + 0.9 * 0.5 * (1 + math.cos(math.pi * min(1.0, prog)))

    sched = torch.optim.lr_scheduler.LambdaLR(optimizer, lr_factor)
    out_dir = pathlib.Path(a.output)
    out_dir.mkdir(parents=True, exist_ok=True)
    log = open(out_dir / "treino.log", "a", encoding="utf-8")

    def write_log(msg):
        print(msg, flush=True)
        log.write(msg + "\n")
        log.flush()

    write_log(f"{time.strftime('%F %T')} examples {len(items)} ({skipped} left out), response tokens {n_targets}, "
              f"LoRA r={a.rank} alpha={a.alpha or a.rank} ({n_trainable / 1e6:.1f} M parameters), "
              f"max_len {a.max_len}, accum {a.accum}, lr {a.lr}, steps {total}")
    json.dump(vars(a), open(out_dir / "args.json", "w"), indent=1)

    def evaluate():
        lm.eval()
        loss_sum = count = 0
        with torch.no_grad():
            for pid, sufs in seqs_val:
                seq = build_sequence(prefixes_val, pid, sufs, window, device)
                pr = losses(lm, seq, cap)
                loss_sum += pr.sum().item()
                count += pr.numel()
        lm.train()
        return loss_sum / max(1, count)

    write_log(f"initial validation: {evaluate():.4f}")
    step, t0, tokens, run_loss, run_count = 0, time.time(), 0, 0.0, 0
    for ep in range(a.epochs):
        seqs = pack(prefixes, items, a.max_len, random.Random(a.seed + ep))
        for i in range(0, len(seqs), a.accum):
            group = seqs[i:i + a.accum]
            group_targets = sum(sum(n for _, n in sufs) for _, sufs in group)
            for pid, sufs in group:
                seq = build_sequence(prefixes, pid, sufs, window, device)
                pr = losses(lm, seq, cap)
                (pr.sum() / group_targets).backward()
                run_loss += pr.sum().item()
                run_count += pr.numel()
                tokens += seq["n_tokens"]
                del seq, pr
            grad_norm = torch.nn.utils.clip_grad_norm_(trainable, 1.0).item()
            optimizer.step()
            sched.step()
            optimizer.zero_grad(set_to_none=True)
            step += 1
            if step % a.log_every == 0 or step == 1:
                dt = time.time() - t0
                write_log(f"step {step}/{total} ep {ep} loss {run_loss / max(1, run_count):.4f} norm {grad_norm:.2f} "
                          f"lr {sched.get_last_lr()[0]:.2e} {tokens / dt:.0f} tok/s "
                          f"peak {torch.cuda.max_memory_allocated() / 2**30:.1f} GiB "
                          f"{dt / 60:.1f} min")
                run_loss, run_count = 0.0, 0
            if step % a.val_every == 0:
                write_log(f"step {step} validation {evaluate():.4f}")
            if a.save_every and step % a.save_every == 0:
                # "passo-N" is the stored checkpoint folder name (kept for compatibility).
                model.save_pretrained(out_dir / f"passo-{step}")
    write_log(f"final validation: {evaluate():.4f}")
    model.save_pretrained(out_dir / "final")
    write_log(f"{time.strftime('%F %T')} finished in {(time.time() - t0) / 60:.1f} min")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", required=True)
    ap.add_argument("--output")
    ap.add_argument("--model", default=str(DEFAULT_MODEL))
    ap.add_argument("--max-len", type=int, default=6144)
    ap.add_argument("--epochs", type=int, default=1)
    ap.add_argument("--lr", type=float, default=2e-4)
    ap.add_argument("--rank", type=int, default=32)
    ap.add_argument("--alpha", type=int, default=64)
    ap.add_argument("--accum", type=int, default=4)
    ap.add_argument("--warmup", type=int, default=15)
    ap.add_argument("--val-every", type=int, default=50)
    ap.add_argument("--log-every", type=int, default=5)
    ap.add_argument("--save-every", type=int, default=0)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--n-check", type=int, default=4)
    a = ap.parse_args()
    if a.check:
        check_packing(a)
    else:
        train(a)


if __name__ == "__main__":
    main()
