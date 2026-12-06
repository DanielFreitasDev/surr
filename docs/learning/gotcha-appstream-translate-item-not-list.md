---
name: AppStream: traduza cada item da lista, não a lista
description: <ul xml:lang> é erro (description-enum-group-translated); o certo é <li xml:lang> ao lado do <li> em inglês.
type: project
category: gotcha
date: 2026-12-01
---
**Problema/Contexto:** as notas da 0.2.0 no metainfo, com uma `<ul>` em inglês
e outra `<ul xml:lang="pt_BR">`, reprovaram no `appstreamcli validate`.

**Causa:** o AppStream proíbe traduzir o grupo (`description-enum-group-translated`).

**Solução:** uma `<ul>` só, com cada `<li>` seguido do seu `<li xml:lang="pt_BR">`.
Parágrafos (`<p xml:lang>`) podem ser traduzidos inteiros.

**Evidência:** `appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml`
passou (check `metainfo-valido`, F11.4).
