---
name: Distribuir o motor no Kubuntu e testar o pacote em instalação limpa
description: O motor do .deb usa a CPU genérica, o APT precisa dos módulos carregados em execução e o teste do processo órfão precisa de init no contêiner.
type: project
category: decision
date: 2026-12-01
---

O primeiro binário distribuído atende ao Kubuntu 26.04 amd64. O APT instala
as bibliotecas do próprio Plasma e o lançador com o app-id já usado pelo
portal. A revisão Debian permite atualizar o pacote na release do aplicativo.

**CPU.** No build de desenvolvimento, o cache da ggml trazia `GGML_NATIVE=ON`
e o Ninja passava `-march=native`. Num binário para download isso permitiria
instruções presentes apenas no processador de quem compilou. No build de
distribuição, o cache confirmou `GGML_NATIVE`, AVX2, AVX512 e FMA desligados
pelo modo `TRANSCRIBE_X86_CONSERVATIVE` da biblioteca. O Vulkan continua
habilitado. Os caminhos de recuo de dados apontam para a instalação.

**Teste em contêiner.** Com `sleep` como PID 1, o teste `engineorphan` falhou
depois de dois segundos. O `ps` mostrou o motor no estado `Z` com pai 1.
O motor já havia saído, mas o PID continuava visível ao `kill -0` do teste.
Com um init que recolhe os processos filhos, o mesmo teste passou em 0,42 s.
Por isso o workflow usa `docker run --init` para executar a suíte.

**APT na integração contínua.** No primeiro build do GitHub, os índices
padrão por HTTP falharam e o APT ficou sem candidato até para o compilador.
O espelho oficial `azure.archive.ubuntu.com` serviu os índices por HTTPS.
O contêiner mínimo ainda não tinha o pacote de certificados. O APT da imagem
de teste usa as raízes públicas do executor para o TLS e as chaves da imagem
Ubuntu para a assinatura do arquivo. O próprio `.deb` depende de
`ca-certificates` para os serviços de transcrição e os downloads de modelos.

**Aplicação.** Antes de publicar, instale o pacote em uma segunda imagem com
`--no-install-recommends`. O `dpkg-shlibdeps` calcula dependências ELF,
mas não enxerga os módulos que o QML importa nem o driver SQLite que o Qt
carrega na execução. [Receita e validação](../EMPACOTAMENTO.md)
