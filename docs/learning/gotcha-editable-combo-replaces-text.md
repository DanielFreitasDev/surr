---
name: Qt's editable combo replaces the text with the list item
description: an editable ComboBox rewrites editText with the current item when it finishes loading and on every model change; the value set in onCompleted vanishes, and an onEditTextChanged that saves stores the wrong item.
type: project
category: gotcha
date: 2026-12-03
updated: 2026-12-03
---
In Qt Quick's editable `ComboBox` (and in `Select`, which inherits from it),
`editText` is rewritten with the current item's text whenever the list changes
and right after loading. What you set in `Component.onCompleted` does not stay:
with a list, it becomes the first item; with an empty list, it becomes "".

**Problem/Context:** on the Transcription page in 0.8, the Model field (an
editable combo with the catalog's suggestions) opened with `gpt-transcribe` for
someone with `whisper-1` stored, and empty on Custom. A minimal test with
`qmltestrunner`, outside the project, showed the same: `editText = "whisper-1"`
in `onCompleted` → `gpt-transcribe`, index 0; empty list → ""; swapping the list
→ the new one's first item; setting `currentIndex` to the right item → the right
text.

**Why it matters:** with an `onEditTextChanged` that writes to the draft, the
swapped value goes to the `surrrc` without the person touching anything, and
Apply lights up by itself.

**How to apply:** a text field (`Field`) for the value and a separate list that
only fills the field, as Transcription does since 0.8.0 and Post-processing
since 0.8.1; or keep `currentIndex` on the item equal to the value, with the
value inside the list. In Post-processing, the defect was real: "Fetch the model
list" swapped the chosen model for the first one in the list and wrote it to the
draft. On opening, the page worked, because the C++ list starts empty; with a
JavaScript list, even opening erased the model.

**Evidence:** `tst_combo.qml` in the scratchpad of the 2026-12-03 session
(`list: gpt-transcribe index: 0`, `empty:  index: -1`, `after swapping the
list: other`, `with the right index: whisper-1`); snapshots of the page with
`--surrrc` before and after the switch to `Field`; `tests/qml/tst_postprocess.qml`,
red on the 0.8.0 page (the model became `gemma4:12b-it-qat`, the first in the
list) and green on 0.8.1.
