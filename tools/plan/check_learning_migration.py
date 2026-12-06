#!/usr/bin/env python3
"""Checks the migration: N entries before, N after, body preserved, index links OK.

Usage: git show pre-plano-0.2:LEARNING.md > old.md
       check_learning_migration.py old.md <repository root>

The old LEARNING.md is historical data in Portuguese: its section heading, its
"### <date> — " entry headings and the migration marker that the topics carry
are matched as they were written then (the marker is also accepted in its
English form, from the 2026-12-06 translation of the notes). The entry bodies
can only be compared byte for byte while the topics still hold the original
text.
"""
import pathlib
import re
import sys

old = pathlib.Path(sys.argv[1]).read_text(encoding="utf-8")
root = pathlib.Path(sys.argv[2])

MARKER = re.compile(r"Migrado do LEARNING\.md antigo|Migrated from the old LEARNING\.md")

body = old.split("\n---\n\n## Bugs e soluções", 1)[1]
blocks = [b for b in re.split(r"^(?=### \d{4}-\d{2}-\d{2} — )", body, flags=re.M)
          if b.startswith("### ")]
blocks = [re.split(r"\n## ", b)[0] for b in blocks]
blocks = [re.sub(r"\n---\s*$", "\n", b.rstrip() + "\n").rstrip() for b in blocks]
print("entries before:", len(blocks))

topics = sorted((root / "docs/learning").glob("*.md"))
migrated = [t for t in topics if MARKER.search(t.read_text(encoding="utf-8"))]
print("migrated topics after:", len(migrated))

failures = 0
for b in blocks:
    title = b.splitlines()[0]
    owners = [t.name for t in migrated if b in t.read_text(encoding="utf-8")]
    if len(owners) != 1:
        failures += 1
        print("NOT PRESERVED:", title, owners)
print("entries preserved byte for byte:", len(blocks) - failures)

index = (root / "LEARNING.md").read_text(encoding="utf-8")
links = re.findall(r"\]\((docs/learning/[^)]+)\)", index)
broken = [l for l in links if not (root / l).is_file()]
unlinked = [t.name for t in topics if f"docs/learning/{t.name}" not in index]
print("links in the index:", len(links), "· broken:", len(broken), "· topics without a link:", len(unlinked))
for q in broken + unlinked:
    print("  ", q)
lines = index.count("\n")
print("lines in LEARNING.md:", lines)
sys.exit(1 if failures or broken or unlinked or lines >= 200 or len(migrated) != len(blocks) else 0)
