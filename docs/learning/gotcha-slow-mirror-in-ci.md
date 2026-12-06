---
name: O espelho do Ubuntu às vezes fica lento no CI
description: as dependências de compilação (338 MB) levaram 55 min a 101 kB/s num ensaio e 6 min no do mesmo dia; com o limite de 60 min, o job foi cancelado compilando. O job tem 120 min; ensaio cancelado assim se roda de novo.
type: project
category: gotcha
date: 2026-12-03
---
Ensaio do pacote cancelado pelo limite de tempo, ainda compilando, é sinal de
espelho lento, não de teste travado: confira o "Fetched … in …" do apt no
log antes de mexer no código.

**Problema/Contexto:** o workflow `deb-package.yml` instala as dependências
de compilação num Ubuntu 26.04 limpo pelo `azure.archive.ubuntu.com`. Em
2026-12-03, o ensaio da 0.9.0 baixou os 338 MB a 101 kB/s (55 min 49 s); o
ensaio verde do mesmo dia levou 6 min 37 s. Com o `timeout-minutes: 60`, o
job foi cancelado no passo 198 de 518 dos shaders do motor.

**Por que importa:** a release roda o mesmo workflow. Um espelho lento na
hora de publicar deixaria a versão sem pacote, como na 0.3.0.

**Como aplicar:** o job tem `timeout-minutes: 120` (o ensaio verde leva
cerca de 26 min). Se cancelar de novo, leia os marcos do log
(`gh run view <id> --log | grep -E "Fetched|dpkg-buildpackage|\[1/"`) e
rode o ensaio outra vez.

**Evidência:** execuções 47193136252 (cancelada) e 47204089541 (verde, com
120 min), em 2026-12-03.
