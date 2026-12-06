---
name: The models come from copies on the project's Hugging Face account
description: since 0.6 the catalog points to copies (same file, same SHA-256) on the project's account, with the origin in `origin`; the surr model lives there and is installed in Ollama by a button.
type: project
category: decision
date: 2026-12-02
updated: 2026-12-06
---
Since 0.6, the catalog's six voice models come from copies on the project's
Hugging Face account (`Daniel178452/<origin name>`), with the same file and the
same SHA-256 as the origin (`handy-computer`). surr's post-processing model
(`Daniel178452/surr-ditado-e2b`) lives on the same account, and a button on the
Post-processing page installs it in Ollama.

**Problem/Context:** a request from Daniel on 2026-12-02, by voice: "a
repository of mine, a download link for each one, being mine, instead of
depending on third parties". If the origin disappears, whoever installs surr
cannot download any model. Asked, he chose Hugging Face on his account (not
Cloudflare's R2) and the button in surr plus the README.

**Why this way:**

- **Same file, same sum.** The catalog only swaps `repository` and `revision`;
  no download code changes, and the `catalog` check still holds. The origin
  stays in `origin` (repository and pinned revision), for attribution and for
  redoing the copy (`tools/hf-mirror/mirror.py`).
- **Hugging Face, not GitHub Releases.** GitHub limits each release file to
  2 GiB: Qwen3-ASR is 2.19 GB and the E2B, 3.35 GB. Hugging Face was already the
  catalog's host. The downloads redirect to `*.hf.co` (`us.aws.cdn.hf.co` on
  2026-12-02), which the `hf.co` in the default hosts covers.
- **Only what surr downloads.** The origin's other quantizations add up to
  32.9 GB with no use; the copy takes 6.84 GB of voice models, plus the E2B's
  3.35 GB.
- **Licenses.** Apache 2.0 (Whisper, Qwen3-ASR, Gemma 4) and CC-BY 4.0
  (Parakeet) allow redistribution with attribution. Each copy carries the
  origin's page, at the copied revision, with a copy notice at the top. In the
  review, Parakeet Ultra's credit was corrected: the tuning is Moondream's
  (`moondream/parakeet-ultra`); `handy-computer` only quantized it.
- **The button installs through Ollama's API**, not through
  `ollama pull hf.co/…`: it downloads through `ModelDownloader` (SHA-256,
  resume, progress) and creates with `RENDERER gemma4`, the one from the
  measurement. `pull` also works as long as the repository carries `template`,
  `params` and `system`: without them, the Hub delivered Gemma 4 without the
  measured recipe
  ([gotcha](gotcha-ollama-in-postprocessing.md), item 9;
  [architecture](../ARCHITECTURE.md)).
- **Each repository has the full page** (Daniel's request,
  "everything we are entitled to"): banner, spec sheet, measured performance,
  license, `NOTICE`, `SHA256SUMS`, the origin's page kept (`ORIGIN.md`) and the
  collection that gathers the six. Since 2026-12-06 the page is in English
  (`README.md`), with a Brazilian Portuguese version (`README.pt-BR.md`) linked
  from a language switcher at the top of both (Daniel: "English by default,
  with a link to the Portuguese version"). The copies' pages come from
  `tools/hf-mirror/pages/`; the surr model's, from
  `tools/finetune/publication/` ([what the Hub does with them](gotcha-hugging-face-pages.md)).

**Discarded alternatives:** Cloudflare's R2, which is the company's
infrastructure; copying the origin's entire repository; and
`ollama pull hf.co/…` in the button.

**How to apply:** a new model in the catalog enters through the tool
([`tools/hf-mirror/`](../../tools/hf-mirror/README.md)). To change account, run
the tool with the new account and `--write`. The origin never leaves the
catalog nor `docs/THIRD-PARTY.md`.

**Evidence:** on 2026-12-02, `tools/hf-mirror/mirror.py` created the five
copies (`Daniel178452/whisper-large-v3-turbo-gguf`, `parakeet-ultra-gguf`,
`parakeet-tdt-0.6b-v3-gguf`, `Qwen3-ASR-1.7B-gguf`, `whisper-large-v3-gguf`)
and checked, through the Hub's API, the size and SHA-256 of each of the six
files. `--write` pinned the revisions in the catalog, with the origin in
`origin`, and each copy got the `surr-0.6.0` tag at that revision.
`surr-probe-models download`, with the new catalog, downloaded the six into a
temporary folder and checked the SHA-256 (886 MB in 23 s); the downloads
redirect to `us.aws.cdn.hf.co`. `Daniel178452/surr-ditado-e2b` has its GGUF
checked by the Hub (`134fe565…`), and `tools/e2e/post-model.sh` installed the
model from there into an isolated Ollama through the button (D-Bus).
