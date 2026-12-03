---
name: Nenhuma notificação do surr aparecia, da 0.1 à 0.8
description: o KNotification procura knotifications6/<componente>.notifyrc e, sem componente, usa o nome do app ("Surr", o do D-Bus); o arquivo é o surr.notifyrc e o Linux diferencia maiúsculas. Sem evento achado, o KDE descarta a notificação sem aviso. Achado na prova humana da atualização.
type: project
category: bug
date: 2026-12-03
---
Toda notificação do surr nasce no `newNotification()` de
`src/ui/Notifications.h`, que põe o componente `surr` e um evento do enum
`NotificationEvent`. Nunca crie um `KNotification` à mão.

**Problema/Contexto:** na prova humana da 0.9 (2026-12-03), o daemon achou a
versão nova às 15:39:58 e o aviso não apareceu. No mesmo segundo, o log dizia
`kf.notifications: No event config could be found for event id "update" under
notifyrc file for app "Surr"`. O KNotification procura o evento em
`knotifications6/<componente>.notifyrc`; sem componente, usa
`QCoreApplication::applicationName()`, que é "Surr" desde o primeiro commit,
porque monta o nome do D-Bus (`br.com.cepify.Surr`). O arquivo instalado é o
`surr.notifyrc`. Sem o evento, o `Action` sai vazio e o KNotification se
fecha sem mandar nada ao Plasma, nem aviso na tela.

**Por que importa:** nenhum aviso do surr jamais apareceu: atalho
indisponível, colagem automática que caiu, download de modelo que falhou. E,
na 0.9, nem o aviso de versão nova nem o resultado da atualização, que o
pedido exige. O log da unidade só mostra o aviso quando uma notificação é
pedida, e todas são raras: em 30 dias de log, nenhuma linha antes desta.

**Como aplicar:**

- Evento novo: seção `[Event/<id>]` no `data/surr.notifyrc`, valor no
  `NotificationEvent` e linha no `NotificationsTest`. O teste confere cada
  evento pelo `KNotifyConfig` (API pública, só lê o arquivo, sem D-Bus) e
  reprova `new KNotification`, `KNotification::event` ou um `KNotification`
  declarado fora do `Notifications.h`.
- Experimento de notificação fora dos testes: num barramento isolado e **sem
  ativação**. O `dbus-run-session` comum ativa o
  `org.kde.plasma.Notifications.service` (`plasma_waitforname`), que herda o
  pipe da saída e trava o `$(...)` por minutos. Uma configuração própria sem
  `<servicedir>` faz o pedido falhar na hora, e nada aparece na tela.

**Evidência:** programa mínimo contra o KNotifications 6.24, no barramento
isolado (2026-12-03). Com o app "Surr" sem componente, os eventos
`notification`, `error` e `update` não são achados. Com o componente `surr`,
ou com o app "surr", os três são achados. O `NotificationsTest` foi provado
vermelho sem o componente, com uma notificação feita à mão e com um evento
que falta no `notifyrc`.
