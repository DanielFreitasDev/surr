# Model copies on Hugging Face

The speech models in the catalog (`src/core/catalog/models.json`) come from
third-party repositories (`handy-computer` on Hugging Face). Since 0.6, surr
downloads them from copies on the project's account, with the same files and the
same SHA-256. Daniel's request: if the origin goes offline, whoever installs surr
can still download the models. And each copy has a complete model card, with a
banner, technical sheet, measured performance, license and citation
([plan](../../docs/plan/0.6-DOWNLOADS.md),
[decision](../../docs/learning/decision-model-copies-on-hugging-face.md)).

The post-processing model (`surr-ditado-e2b`) is not a copy: it belongs to the
project itself, and its publication is described in
[`tools/finetune/`](../finetune/README.md#8-publishing-on-hugging-face).

## How to run

It needs `huggingface_hub` 2.x and a login with write permission. The
fine-tuning environment already has both:

```sh
~/.local/share/surr-finetune/venv/bin/hf auth login     # a Write token, once
P=~/.local/share/surr-finetune/venv/bin/python
C=$(mktemp -d)                                             # empty folder for the downloads
$P -I tools/hf-mirror/mirror.py --account <account> --cache "$C" --check-only   # no login: only checks
$P -I tools/hf-mirror/mirror.py --account <account> --cache "$C" --write
```

For each origin repository, the tool:

1. uses the file the copy already has, when the Hub reports the catalog's size
   and SHA-256; otherwise, the local copy (surr's models folder) or the
   download from the origin, at the pinned revision, verified;
2. creates `<account>/<origin name>`, public, and uploads in one commit the
   files, the `SHA256SUMS`, the origin's page unchanged (`ORIGIN.md`) and the
   origin's `LICENSE` and `NOTICE` (from the newest revision: the pinned one did
   not have them yet);
3. in a second commit, the model card (`pages/<name>.md`) and the banner
   (`assets/badge.svg`, drawn from `pages/badge.svg` with the data
   from `pages/badges.json`);
4. checks the size and SHA-256 of each file through Hugging Face itself;
5. with `--write`, replaces the catalog's `repository` and `revision` with those
   of the verified copy and keeps the origin in the `origin` field.

Nothing is deleted. Running again only uploads what changed: the Hub discards an
identical file and does not create an empty commit. `--files-only` stops after
step 2.

## The pages

Each page in `pages/` is the full text, written by hand from the original page
(OpenAI's, NVIDIA's, Moondream's or Qwen's) and from surr's measurements. The
data that must be exact comes in through the `{{…}}` fields, filled in by the
tool: `{{files}}` (table and SHA-256), `{{copy_notice}}`, `{{in_surr}}`,
`{{download}}`, `{{languages}}` (from the origin's page), `{{origin_revision}}`,
`{{collection}}` and others. A field without a value stops the tool.

Before publishing, generate and validate on the Hub itself (the validator rejects,
for example, a language code that does not exist):

```python
from huggingface_hub import ModelCard
ModelCard(text).validate()
```

What was learned by looking at the published pages is in
[`docs/learning/gotcha-hugging-face-pages.md`](../../docs/learning/gotcha-hugging-face-pages.md):
a loose badge stacks, a SHA-256 inside the table overflows the column, `no`
(Norwegian) becomes `false` in YAML, and `> [!NOTE]` becomes a callout.

The collection that gathers surr's models on the account
([`COLLECTION`](mirror.py)) was created through the API, with a note per model.

## After running

- `./verify.sh` (the `catalog` check verifies revision, checksum and origin).
- Download a model through surr, or through the `ModelDownloader`, in a
  temporary `XDG_DATA_HOME`, to prove the new address.
- The download links in the README and in `docs/THIRD-PARTY.md` point to
  `<account>/<name>`.

## A new model in the catalog

Add the entry with the origin's `repository` and `revision`, write the page in
`pages/<name>.md` and the banner data in `pages/badges.json`, run the tool with
`--write` and check the diff: the entry now points at the copy, with the origin in
`origin`. The licenses must allow redistribution (Apache 2.0, MIT, CC-BY 4.0
with attribution): check on the **original model's** page, not only on that of
whoever converted it
([gotcha](../../docs/learning/gotcha-check-license-on-original-model.md)).
