---
name: appstreamtest valida o metainfo INSTALADO, não o do repositório
description: o teste do ECM lê o install_manifest e valida a cópia instalada; sem instalar ele passa sem validar nada.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — `appstreamtest` valida o metainfo INSTALADO, não o do repositório

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** O `ctest` roda 8 testes, mas só 7 são deste projeto. O
`appstreamtest` vem de graça do `KDECMakeSettings` do ECM
(`/usr/share/ECM/kde-modules/appstreamtest.cmake`), e ele não olha para
`data/br.com.cepify.Surr.metainfo.xml`: ele lê `build/install_manifest.txt`,
filtra os caminhos terminados em `.metainfo.xml` e valida **os arquivos já
instalados** — neste ambiente, `~/.local/share/metainfo/`.

Duas consequências:

1. Num clone limpo, antes do primeiro `cmake --install`, o manifesto não
   existe: o script imprime `Not installed yet, skipping` e o teste passa sem
   validar nada.
2. Depois de instalar, editar o metainfo no repositório e rodar `ctest` valida
   a **cópia velha**. O teste passa (ou falha) pelo arquivo errado.

**Solução ou insight:** Ao mexer no metainfo, valide o fonte à mão e só confie
no `ctest` depois de reinstalar:

```bash
appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml
cmake --install build && ctest --test-dir build -R appstreamtest
```

**Por que importa:** Evita as duas leituras erradas: "o teste passou, o
metainfo está certo" (quando nada foi validado) e "quebrei o metainfo" (quando
o inválido é o instalado). Vale para qualquer teste que o ECM injeta sozinho —
conferir a origem antes de depurar um teste que você não escreveu.
