---
name: How long Local mode takes, by model and accelerator
description: measured times for a 10 s clip and a 5 min file, GPU (RTX 3060, Vulkan) and CPU (Ryzen 5 4600G).
type: project
category: performance
date: 2026-12-01
---
| Model | Accelerator | Load | 10 s clip | 5 min file |
|---|---|---|---|---|
| Whisper Turbo Q8_0 | Vulkan | 0.7–1.2 s | 341 ms | 6.9 s |
| Parakeet Ultra Q8_0 | Vulkan | 0.5–0.6 s | 131 ms | 5.2 s |
| Parakeet Ultra Q8_0 | CPU | 0.35 s | 655 ms | 27.7 s |
| Whisper Turbo Q8_0 | CPU | 0.06 s (mmap) | 10,318 ms | — |

**How to apply:** without a dedicated GPU, recommend Parakeet Ultra (the catalog
marks it `recommendedCpu`). Loading runs while the key is held down (preload), so
it rarely adds to the dictation.

**Evidence:** `docs/ENVIRONMENT-FINDINGS.md` §17 and §18; F3.6 and F9.7.
