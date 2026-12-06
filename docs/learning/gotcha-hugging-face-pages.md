---
name: Model pages on Hugging Face — what the Hub does with Markdown and YAML
description: a badge without a link stacks (the image becomes a block); a SHA-256 inside a table overflows the column; `> [!NOTE]` becomes a blue callout; an SVG through resolve shows up as an image; `no` (Norwegian) becomes `false` in PyYAML and the validator refuses it; Ollama reads `template`, `params` and `system` from the repository; a second page (`README.pt-BR.md`) renders at `blob/main/…` in a wider column.
type: project
category: gotcha
date: 2026-12-02
updated: 2026-12-06
---
The Hub draws Markdown and reads YAML in its own way: a page that comes out right
on GitHub may come out crooked or be refused. Validate on the Hub before
publishing and capture the published page afterwards.

**Problem/Context:** the pages of the copies and of surr-ditado-e2b, on
2026-12-02, checked on a headless Chrome capture
(`google-chrome --headless=new --window-size=1400,5200 --screenshot`), not only
in the Markdown. What showed up:

1. **A loose image is a block.** Badges (`<img src="https://img.shields.io/…">`)
   side by side inside `<p align="center">` come out one under the other; the
   ones inside `<a>` stay on the same line. NVIDIA's page works around it with a
   `<style>img{display:inline}</style>`; here, every badge has a link.
2. **The text column is narrow** (~600 px in a 1400 window). A SHA-256 (64
   characters) in a table pushes the other columns and breaks the file name into
   four lines. The sum goes in a code block below the table, and a long command
   breaks with `\`.
3. **`> [!NOTE]` works:** it becomes a blue callout, without the "Note" title.
4. **An SVG through `resolve` shows up as an image**, even animated: the CDN
   answers `image/svg+xml` (the Hub's 307 says `text/plain`, but the browser
   follows the redirect). The banner at the top is an SVG in the repository
   itself.
5. **The YAML at the top goes through a validator** (`ModelCard(text).validate()`,
   the same one as `git push`). Reading the origin's page with `yaml.safe_load`
   (YAML 1.1), the Norwegian code `no` became `false` and the Hub refused:
   `"language.29" with value "false" is not valid`. The tool reads with
   `BaseLoader` (everything text) and writes each language in quotes.
6. **The Hub assembles the sidebar by itself** from the metadata and the files:
   GGUF (parameters, architecture, each quantization with its size), the model
   tree (`base_model` and `base_model_relation`), collections and the paper
   cited by an arXiv link in the text.
7. **The "Use this model → Ollama" button** uses the repository's `template` (Go,
   not Jinja), `params` (JSON) and `system` files, when they exist; without
   them, a generic mold. There is no way to request Ollama's `RENDERER` through
   it ([Ollama gotcha](gotcha-ollama-in-postprocessing.md), item 9).

8. **A second language is a second Markdown file.** The Hub shows only
   `README.md` as the model card; `README.pt-BR.md` opens at
   `https://huggingface.co/<repo>/blob/main/README.pt-BR.md`, rendered like the
   card (HTML, centered badges, tables, `> [!NOTE]`), with no YAML needed, but
   in the file viewer, whose column is ~860 px instead of ~600. A chart drawn
   880 wide at `width="100%"` comes out with huge lettering there; the
   Portuguese page of surr-ditado-e2b uses `width="640"` for the content images
   and keeps the banner at 100%. Relative links (`LICENSE`, `#results`) still
   work. Checked in the captures of 2026-12-06.

**Why it matters:** none of these defects gives an error on upload, except the
YAML one; the page just comes out ugly, or the sidebar disappears. And Daniel
asked, for all the models: "Beautiful, state of the art, really beautiful,
modern".

**How to apply:** before publishing, validate on the Hub; afterwards, capture the
published page and look at it. A new copy page follows the template in
`tools/hf-mirror/pages/`; a content image (chart, diagram) is drawn for the
narrow column, ~880 wide and with lettering of 20 or more.

**Evidence:** captures of 2026-12-02 of the `Daniel178452/whisper-large-v3-turbo-gguf`
page before and after the adjustments; the validator message above; Hub
documentation (`hub-docs/docs/hub/ollama.md` and `model-cards.md`, read on GitHub
on 2026-12-02).
