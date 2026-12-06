---
name: AppStream: translate each list item, not the list
description: <ul xml:lang> is an error (description-enum-group-translated); the right way is <li xml:lang> next to the English <li>.
type: project
category: gotcha
date: 2026-12-01
---
**Problem/Context:** the 0.2.0 notes in the metainfo, with one English `<ul>`
and another `<ul xml:lang="pt_BR">`, failed `appstreamcli validate`.

**Cause:** AppStream forbids translating the group
(`description-enum-group-translated`).

**Solution:** a single `<ul>`, with each `<li>` followed by its
`<li xml:lang="pt_BR">`. Paragraphs (`<p xml:lang>`) can be translated whole.

**Evidence:** `appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml`
passed (check `metainfo-valid`, F11.4).
