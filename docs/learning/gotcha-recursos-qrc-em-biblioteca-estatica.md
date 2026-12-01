---
name: Recurso .qrc numa biblioteca estática precisa de Q_INIT_RESOURCE
description: o catálogo de modelos embutido sumia no binário final até o Q_INIT_RESOURCE(catalog).
type: project
category: gotcha
date: 2026-11-30
---
**Problema/Contexto:** o catálogo de modelos (`:/surr/catalog/models.json`)
existia no build da `surr_core`, mas o binário dizia que o recurso não existia.

**Causa:** o recurso compilado numa biblioteca **estática** é um objeto que o
linker descarta se ninguém o referencia.

**Solução:** `Q_INIT_RESOURCE(catalog)` em `ModelCatalog::builtin()`.

**Como aplicar:** todo `.qrc` novo em `surr_core`, `surr_platform` ou
`surr_store` precisa do `Q_INIT_RESOURCE` em quem o usa.

**Evidência:** `surr-probe-models` listou os 6 modelos depois da linha (F4.1).
