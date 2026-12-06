---
name: i18n no QML da janela exige o KLocalizedContext
description: os componentes do Kirigami Addons chamam i18ndc; sem KLocalizedContext no motor QML vira ReferenceError.
type: project
category: gotcha
date: 2026-11-30
---
**Problema/Contexto:** ao trocar a janela para Kirigami + FormCard, a página
carregava com `ReferenceError: i18ndc is not defined`.

**Causa:** os componentes do Kirigami Addons usam `i18ndc()` internamente. Essas
funções só existem no motor QML depois de
`engine->rootContext()->setContextObject(new KLocalizedContext(engine))`.

**Solução:** `SettingsWindow` instala o `KLocalizedContext` antes de carregar o
`Settings.qml`.

**Como aplicar:** qualquer `QQuickView`/`QQmlEngine` novo que use componente do
KDE precisa do mesmo; o check `qml` (instantâneos sem aviso) pega a falta.

**Evidência:** `surr-snapshot` falhava com o aviso; passou depois da linha
(`1886673`).
