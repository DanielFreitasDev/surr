---
name: Link to a heading with an emoji on GitHub
description: an emoji with a variation selector (⚙️, 🎛️) leaves an invisible U+FE0F in the id GitHub generates for the heading; the README link #-how-it-works had no target. Check the links in the HTML that gh api returns.
type: project
category: gotcha
date: 2026-12-01
---
On GitHub, the id of a heading that starts with a variation-selector emoji
starts with that selector, which is invisible. A link written in the pattern of
the other headings (`#-how-it-works`) leads nowhere; the right one is
`#%EF%B8%8F-how-it-works`.

**Problem/Context:** the "How it works" link in the README's table of contents
pointed to `#-como-funciona` (the README was in Portuguese then), an id the
rendered README does not have. The
other table-of-contents links led to the right heading. Found on 2026-12-01,
while checking the rendered README of 0.5.0; the link was already like that on
`main`.

**Cause:** some emojis are two characters: the symbol and the variation selector
U+FE0F, invisible, which asks for the colored drawing. In the README, they are
⚙️ (U+2699 U+FE0F) and 🎛️ (U+1F39B U+FE0F). When generating the id, GitHub
discards the symbol but keeps U+FE0F: `## ⚙️ Como funciona` (today
`## ⚙️ How it works`) becomes `%EF%B8%8F-como-funciona` (today
`%EF%B8%8F-how-it-works`). A single-character emoji (📦, 🚀, 🏆) leaves
nothing, and the id starts with `-` (`#-instalação`).

**How to apply:** for a link to a heading with an emoji, copy the id from the
rendered HTML; for ⚙️ and 🎛️, write `#%EF%B8%8F-…`. To check all the internal
links at once, ask GitHub for the README of a branch already pushed and compare
the `href="#…"` with the `id="user-content-…"`:

```bash
gh api -H "Accept: application/vnd.github.html+json" \
  "repos/DanielFreitasDev/surr/readme?ref=<branch>" > readme.html
python3 -I - readme.html <<'EOF'
import re, sys, urllib.parse
h = open(sys.argv[1], encoding="utf-8").read()
ids = set(re.findall(r'id="user-content-([^"]+)"', h))
links = {urllib.parse.unquote(l) for l in re.findall(r'href="#([^"]+)"', h)}
print(sorted(l for l in links if l not in ids) or "every link has a target")
EOF
```

Decode the `href` before comparing: accents arrive as `%C3%A7`, and without
`unquote` every link with an accent looks broken. `verify.sh` does not do this
check, because it depends on the network and on GitHub.

**Evidence:** the HTML GitHub returned for the README of the
`feat/pos-modelo-local` branch has the ids `️-como-funciona` and
`️-mais-controles`, with U+FE0F in front (`%EF%B8%8F` encoded). Before the fix,
only `#-como-funciona` had no target; after f43452e
(`docs(readme): conserta o link do sumário para Como funciona`), none of the 32
internal targets was left without a heading.
