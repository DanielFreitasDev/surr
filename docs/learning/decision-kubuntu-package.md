---
name: Distributing the engine on Kubuntu and testing the package on a clean install
description: The .deb's engine uses the generic CPU, APT needs the modules loaded at runtime and the orphan process test needs an init in the container.
type: project
category: decision
date: 2026-12-01
---

The first distributed binary targets Kubuntu 26.04 amd64. APT installs
Plasma's own libraries and the launcher with the app-id already used by the
portal. The Debian revision allows updating the package on the application's
release.

**CPU.** In the development build, ggml's cache had `GGML_NATIVE=ON` and Ninja
passed `-march=native`. In a binary for download, that would allow instructions
present only on the processor of whoever compiled it. In the distribution
build, the cache confirmed `GGML_NATIVE`, AVX2, AVX512 and FMA turned off by the
library's `TRANSCRIBE_X86_CONSERVATIVE` mode. Vulkan stays enabled. The data
fallback paths point to the installation.

**Container test.** With `sleep` as PID 1, the `engineorphan` test failed after
two seconds. `ps` showed the engine in state `Z` with parent 1. The engine had
already exited, but the PID was still visible to the test's `kill -0`. With an
init that reaps child processes, the same test passed in 0.42 s. That is why
the workflow uses `docker run --init` to run the suite.

**APT in continuous integration.** On the first GitHub build, the default
indexes over HTTP failed and APT was left with no candidate even for the
compiler. The official mirror `azure.archive.ubuntu.com` served the indexes
over HTTPS. The minimal container did not yet have the certificates package.
The test image's APT uses the runner's public roots for TLS and the Ubuntu
image's keys for the archive signature. The `.deb` itself depends on
`ca-certificates` for the transcription services and the model downloads.

**Application.** Before publishing, install the package in a second image with
`--no-install-recommends`. `dpkg-shlibdeps` computes ELF dependencies, but does
not see the modules that the QML imports nor the SQLite driver that Qt loads at
runtime. [Recipe and validation](../PACKAGING.md)
