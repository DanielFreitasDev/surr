---
name: Quanto o modo Local leva, por modelo e acelerador
description: tempos medidos de clipe de 10 s e arquivo de 5 min, GPU (RTX 3060, Vulkan) e CPU (Ryzen 5 4600G).
type: project
category: performance
date: 2026-12-01
---
| Modelo | Acelerador | Carregar | Clipe de 10 s | Arquivo de 5 min |
|---|---|---|---|---|
| Whisper Turbo Q8_0 | Vulkan | 0,7–1,2 s | 341 ms | 6,9 s |
| Parakeet Ultra Q8_0 | Vulkan | 0,5–0,6 s | 131 ms | 5,2 s |
| Parakeet Ultra Q8_0 | CPU | 0,35 s | 655 ms | 27,7 s |
| Whisper Turbo Q8_0 | CPU | 0,06 s (mmap) | 10 318 ms | — |

**Como aplicar:** sem GPU dedicada, recomende o Parakeet Ultra (o catálogo o
marca `recommendedCpu`). O carregamento corre enquanto a tecla está apertada
(pré-carga), então raramente soma no ditado.

**Evidência:** `docs/ENVIRONMENT-FINDINGS.md` §17 e §18; F3.6 e F9.7.
