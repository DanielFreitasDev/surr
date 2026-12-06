---
name: The local engine is transcribe.cpp in a separate process, with Vulkan
description: why Local mode uses transcribe.cpp 0.5.2 in a separate surr-engine, with Vulkan and auto choosing the discrete GPU.
type: project
category: decision
date: 2026-11-30
---
Local mode uses **transcribe.cpp v0.5.2** (the same one as Handy, MIT), pinned
by a submodule, inside its own process (`surr-engine`), with **Vulkan** on the
discrete GPU and CPU as a fallback and an option. `whisper.cpp` stayed as plan
B and was not needed.

**Problem/Context:** the request was to have a local model "like Handy", with
quantized Whisper Large v3 Turbo and, if it was good, Parakeet. There were three
risks: the library is pre-1.0 (the ABI changes), third-party code does not
survive `KDECompilerSettings`'s flags, and a video driver crash must not take
down the daemon that holds the shortcut and the portal session.

**Decisions and reasons:**

- *Separate process:* a driver crash kills only the child; exiting the process
  is the only guaranteed way to give the VRAM back (measured: 2361 → 1400 MiB);
  the daemon's main thread never waits for the engine. The engine dies along
  with its parent (`PR_SET_PDEATHSIG`, `engineorphan` test).
- *A separate CMake project (ExternalProject):* KDE's flags turn off exceptions
  and turn warnings into errors. transcribe.cpp still builds the header path
  with `CMAKE_SOURCE_DIR`, which only works as a top-level project; in
  `engine/CMakeLists.txt` the path is restored.
- *Vulkan, not CUDA:* there is no CUDA toolkit on the system and a desktop app
  should not depend on it. Vulkan was the fastest in both measurements (table in
  `docs/ENVIRONMENT-FINDINGS.md` §17), so `auto` = the discrete GPU with the
  most memory, never the integrated one.
- *Fallback to the CPU per transcription:* a GPU failure reprocesses only that
  audio on the CPU, and the next load tries the GPU again. Handy gives up on the
  GPU until the end of the session after a failure.

**Why it matters:** swapping the engine, the flags or the process looks like a
simplification and reopens exactly the three risks above.

**How to apply:** raising the transcribe.cpp version means changing the
submodule's commit and rerunning the parity (`tools/eval/engine_bench.py parity`
and `score`) and the latency; the ABI can change between versions.

**Evidence:** parity on the 200 fixed clips — Parakeet Ultra +0.02 point, Turbo
+0.27 point against the bench; Parakeet Ultra transcribes 10 s in 131 ms
(Vulkan) and 655 ms (CPU). `docs/ENVIRONMENT-FINDINGS.md` §17.
