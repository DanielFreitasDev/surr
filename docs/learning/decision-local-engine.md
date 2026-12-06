---
name: Motor local é a transcribe.cpp em processo separado, com Vulkan
description: por que o modo Local usa a transcribe.cpp 0.5.2 num surr-engine à parte, com Vulkan e auto escolhendo a GPU dedicada.
type: project
category: decision
date: 2026-11-30
---
O modo Local usa a **transcribe.cpp v0.5.2** (a mesma do Handy, MIT), presa por
submódulo, dentro de um processo próprio (`surr-engine`), com **Vulkan** na GPU
dedicada e CPU como recuo e opção. A `whisper.cpp` ficou de plano B e não foi
precisa.

**Problema/Contexto:** o pedido era ter modelo local "igual ao Handy", com o
Whisper Large v3 Turbo quantizado e, se fosse bom, o Parakeet. Havia três
riscos: a biblioteca é anterior à 1.0 (a ABI muda), o código de terceiros não
aguenta as flags do `KDECompilerSettings`, e um crash do driver de vídeo não
pode derrubar o daemon que segura o atalho e a sessão do portal.

**Decisões e porquês:**

- *Processo separado:* um crash do driver mata só o filho; sair do processo é o
  único jeito garantido de devolver a VRAM (medido: 2361 → 1400 MiB); a thread
  principal do daemon nunca espera o motor. O motor morre junto com o pai
  (`PR_SET_PDEATHSIG`, teste `engineorphan`).
- *Projeto CMake à parte (ExternalProject):* as flags do KDE desligam exceções e
  transformam aviso em erro. A transcribe.cpp ainda monta o caminho dos
  cabeçalhos com `CMAKE_SOURCE_DIR`, que só funciona como projeto de topo; no
  `engine/CMakeLists.txt` o caminho é reposto.
- *Vulkan, não CUDA:* não há toolkit CUDA no sistema e um app de desktop não deve
  depender dele. O Vulkan foi o mais rápido nas duas medições (tabela em
  `docs/ENVIRONMENT-FINDINGS.md` §17), então `auto` = GPU dedicada de maior
  memória, nunca a integrada.
- *Recuo para a CPU por transcrição:* falha na GPU reprocessa só aquele áudio
  na CPU, e o próximo carregamento tenta a GPU de novo. O Handy desiste da GPU
  até o fim da sessão depois de uma falha.

**Por que importa:** trocar de motor, de flags ou de processo parece
simplificação e reabre exatamente os três riscos acima.

**Como aplicar:** subir a versão da transcribe.cpp é trocar o commit do
submódulo e rodar de novo a paridade (`tools/eval/engine_bench.py parity` e
`score`) e a latência; a ABI pode mudar entre versões.

**Evidência:** paridade nos 200 clipes fixos — Parakeet Ultra +0,02 ponto,
Turbo +0,27 ponto contra a bancada; Parakeet Ultra transcreve 10 s em 131 ms
(Vulkan) e 655 ms (CPU). `docs/ENVIRONMENT-FINDINGS.md` §17.
