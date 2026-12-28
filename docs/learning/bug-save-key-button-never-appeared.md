---
name: The "Save key" button never appeared in Post-processing
description: the row of buttons was visible only if one of its buttons was; in QML a child of a hidden item always reads visible = false, so the row never came back.
type: project
category: bug
date: 2026-12-28
---
Never bind a container's `visible` to the `visible` of its own children. Bind it
to the condition that shows them.

**Problem/Context:** on the installed 0.10.0, with the Anthropic key removed,
pasting a new one showed no "Save key" button. Nothing reached KWallet, and
"Test" answered HTTP 401, which looked like a refused key.

**Cause:** the row had `visible: saveKey.visible || removeKey.visible`. Reading
`visible` in QML returns the effective visibility, which includes the parents.
With the row hidden, both buttons read false whatever their own binding says,
so the row waits for the buttons and the buttons for the row. Replacing a saved
key failed too: "Remove key" hides first, and takes the row with it.

**Solution:** the row depends on the field's text and on `post.hasKey()`.

**How to apply:** a 401 from Anthropic also comes from an empty key ("x-api-key
header is required"): check that the key is in KWallet before blaming it. To
look at the wallet, `kwallet-query -l` lists the names; `kwallet-query -w` on an
entry that does not exist exits 0 and writes nothing (seen on 2026-12-28), so
check afterwards.

**Evidence:** `test_keyCanBeSaved` in `tests/qml/tst_postprocess.qml` (ctest
`qmlcomponents`): the three cases fail without the fix and pass with it.
