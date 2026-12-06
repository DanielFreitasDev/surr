---
name: The LLM that generates training data copies the examples in the rules
description: gemma4:12b repeated the phone number and date from the request's examples, wrote "09h15" and "17h00", a numbered list on one line and an ambiguous "X, quer dizer, Y", and never talked about punctuation without being asked; the copied value is redrawn, the time is normalized and what the label does not decide is refused.
type: project
category: gotcha
date: 2026-12-02
---
Asking an LLM for texts "in the Natural dictation format" with examples of each
rule makes the model return its own examples. In the first ~880 texts from
`generate_texts.py`, gemma4:12b used the request's phone number (11) 98765-4321
in 2.4% of them and the date 22/10/2026 in several. A model trained on that
would learn that every phone number is that one.

Other deviations measured in the same texts:

- an hour with a leading zero ("09h15"), when the prompt asks for "9h15";
- a full hour with zeros ("17h00", in ~1.5% of the texts), when rule 7 asks for
  "17h". It went unnoticed until r1 wrote "às 17h00" at the end of the long
  dictation: 66 of the training's 5,601 outputs had the wrong format;
- a numbered list on the same line ("1. x 2. y"), which the speech does not know
  how to undo (14 refusals in the generator);
- "X, quer dizer, Y" and "X, ou melhor, Y" in the clean text, which can be either
  an explanation or a self-correction. The label becomes ambiguous.

**Solution:** `speech.py` redraws every copied phone number and date before
creating the speech (`_redraw_values`), drops the zero from the hour ("09h15" →
"9h15", "17h00" → "17h") and refuses the last two cases. `generate_texts.py`
refuses the single-line list, the list without an opening sentence and values
outside the format.

**A neighboring trap, with hesitation:** the hesitation "é" inserted without
commas becomes a verb ("a parede é dele") and the label, which erases it,
teaches erasing a real verb. It only goes in between commas and never next to
another "é".

**What the generator does not write by itself is also missing:** in r1's 1,429
texts, "vírgula" appeared as a subject 14 times, "dois pontos" 8, and "ponto de
interrogação", "aspas" and "parênteses", none. The trained model put "?" at the
end of "tem ponto de interrogação demais nesse texto" (`dev-cmd-assunto`). The
phenomenon needs to be written in `generate_texts.py`'s list.

**How to apply:** after generating a batch, count the repeated values (phone
numbers, dates, names) and check each rule format against the outputs (`grep`
for `h00`, `09h`, `R$` with no space) before training. Every example given in
the request to the generator shows up in the output; either it is redrawn
afterwards, or it leaves the request.

**Evidence:** `tools/finetune/PLAN.md`, diary of 2026-12-02 09:30;
`tools/finetune/speech.py` (`_redraw_values`, the refusals at the start of
`speak()`, `_add_fillers`).
