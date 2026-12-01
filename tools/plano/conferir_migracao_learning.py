#!/usr/bin/env python3
"""Confere a migração: N entradas antes, N depois, corpo preservado, links do índice OK.

Uso: git show pre-plano-0.2:LEARNING.md > antigo.md
     conferir_migracao_learning.py antigo.md <raiz do repositório>
"""
import pathlib
import re
import sys

antigo = pathlib.Path(sys.argv[1]).read_text(encoding="utf-8")
raiz = pathlib.Path(sys.argv[2])

corpo = antigo.split("\n---\n\n## Bugs e soluções", 1)[1]
blocos = [b for b in re.split(r"^(?=### \d{4}-\d{2}-\d{2} — )", corpo, flags=re.M)
          if b.startswith("### ")]
blocos = [re.split(r"\n## ", b)[0] for b in blocos]
blocos = [re.sub(r"\n---\s*$", "\n", b.rstrip() + "\n").rstrip() for b in blocos]
print("entradas antes:", len(blocos))

topicos = sorted((raiz / "docs/learning").glob("*.md"))
migrados = [t for t in topicos if "Migrado do LEARNING.md antigo" in t.read_text(encoding="utf-8")]
print("tópicos migrados depois:", len(migrados))

falhas = 0
for b in blocos:
    titulo = b.splitlines()[0]
    donos = [t.name for t in migrados if b in t.read_text(encoding="utf-8")]
    if len(donos) != 1:
        falhas += 1
        print("NÃO PRESERVADA:", titulo, donos)
print("entradas preservadas byte a byte:", len(blocos) - falhas)

indice = (raiz / "LEARNING.md").read_text(encoding="utf-8")
links = re.findall(r"\]\((docs/learning/[^)]+)\)", indice)
quebrados = [l for l in links if not (raiz / l).is_file()]
sem_link = [t.name for t in topicos if f"docs/learning/{t.name}" not in indice]
print("links no índice:", len(links), "· quebrados:", len(quebrados), "· tópicos sem link:", len(sem_link))
for q in quebrados + sem_link:
    print("  ", q)
linhas = indice.count("\n")
print("linhas do LEARNING.md:", linhas)
sys.exit(1 if falhas or quebrados or sem_link or linhas >= 200 or len(migrados) != len(blocos) else 0)
