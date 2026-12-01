# Diário da execução do plano 0.2

Releia isto (com a §3 do plano e a fase em andamento) depois de qualquer resumo
de contexto.

## Estado

- Fase atual: F0
- Próximo passo: F0.8 (commit do plano)
- Reinícios do daemon real: **1 de 4** (F0.5, 2026-11-30 22:58, saudável em 2 s)

## Alterações vivas na máquina

| Desde | O quê | Como desfazer |
|---|---|---|
| 2026-11-30 22:57 | `systemd-inhibit --what=sleep` por 12 h (who=surr-plano) | expira sozinho; ou matar o PID do `systemd-inhibit` |

## Fatos medidos que divergem do plano ou o completam

- O binário instalado em `~/.local/bin/surr` (0.1.0, de 18/10) é **anterior** ao
  HEAD `4541d56`: não tem o `TextReplacer` (zero ocorrências de `replacements`
  no binário). O backup guarda exatamente o que estava instalado.
- O serviço em uso pelo Daniel é o **Whisper próprio** (`provider=cepify`), com
  `terminalPaste=true` e um microfone USB escolhido. A F12.4 (iii) usa esse
  serviço.
- Linha de base do `verificar.sh` no `main` intocado: 12/12, `rc=0`.

## Decisões

## Pendências
