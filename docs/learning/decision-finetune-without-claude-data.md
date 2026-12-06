---
name: Fine-tuning the post-processing LLM uses no text from Claude
description: Anthropic's Usage Policy forbids training a model on Claude's output; the data comes from gemma4:12b (Apache 2.0) and from a program that turns the clean text into speech, and Claude only writes code and measures.
type: project
category: decision
date: 2026-12-02
---
The training of the small post-processing model (`tools/finetune/`) contains no
text written by Claude, neither from Haiku through the API nor from the Claude
Code that drives the work. The clean texts come from `gemma4:12b-it-qat` in
Ollama (Apache 2.0, allows training another model) and the raw speech comes out
of them through rules written in code (`speech.py`). The Anthropic key that
Daniel provided served only to measure Haiku 5.5 as a reference on the
evaluation sets.

**Why:** Anthropic's Usage Policy, checked on the page on 2026-12-02, forbids
"use outputs to train an AI model (e.g. model distillation) without prior
authorization". Distilling Haiku would be the shortest path to "as good as
Haiku", and that is exactly what is prohibited. The same rule holds for the text
Claude Code writes in the conversation: it can write the generator, never the
examples.

**How it works without distilling:** the label is exact by construction.
gemma4:12b writes the text already in the output format of "Natural dictation"
(numbers as digits, lists, punctuation), and `speech.py` undoes it: numbers
spelled out, punctuation spoken or lost, hesitations, stuttering, an inserted
self-correction ("at nine, I mean, at ten"), homophones and Vocabulary terms
spelled wrong. Only the other factory prompts (clean, formal, bullets, short,
english) depend on gemma4:12b's label, with an automatic filter
(`label_b.py`).

**How to apply:** new training data only comes from a model whose license
allows training and from a program transformation. An example written by hand
by Claude, even "just to complete a category", does not go in. The four
evaluation sets also never go in (`assemble.py` refuses whatever resembles any
case, by character n-grams).

**Evidence:** `tools/finetune/PLAN.md` (constraints and diary);
`tools/finetune/README.md`.
