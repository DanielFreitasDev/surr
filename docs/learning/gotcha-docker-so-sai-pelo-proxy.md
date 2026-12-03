---
name: Nesta máquina o contêiner Docker só chega à internet pelo proxy
description: sem saída direta, o apt do contêiner falha com "Unable to connect to archive.ubuntu.com"; o proxy escuta no 127.0.0.1 do host, então é --network host e o proxy no APT.
type: project
category: gotcha
date: 2026-12-03
---
Contêiner que baixa da internet aqui precisa do proxy da máquina, e o proxy
escuta no `127.0.0.1` do host. Rode com `--network host` e passe o proxy ao APT.

**Problema/Contexto:** em 2026-12-03, o `apt-get update` num `ubuntu:26.04`
falhou com `Unable to connect to archive.ubuntu.com:80`. Com o espelho HTTPS do
workflow, deu `Unable to connect to azure.archive.ubuntu.com:443`, com e sem
`--network host`. O DNS resolvia dentro do contêiner. O host também não sai
direto (`curl --noproxy '*'` deu 000); só pelo proxy de `https_proxy` (200), o
da ACHADOS §5. O Docker não tem proxy configurado (não há
`~/.docker/config.json`).

**Por que importa:** o erro parece do espelho do Ubuntu. A receita de
reproduzir o CI em Docker (`gotcha-teste-do-pacote-sem-tema-do-kde.md`) não
fala do proxy.

**Como aplicar:** mantenha a receita do workflow (espelho HTTPS e as raízes do
host em `/surr-apt-ca.crt`) e acrescente o proxy:

```bash
docker run --rm --init --network host -e APT_PROXY="$https_proxy" \
  -v /etc/ssl/certs/ca-certificates.crt:/surr-apt-ca.crt:ro … ubuntu:26.04 bash roteiro.sh
# no roteiro, antes do apt-get update:
printf 'Acquire::http::Proxy "%s";\nAcquire::https::Proxy "%s";\n' "$APT_PROXY" "$APT_PROXY" \
  > /etc/apt/apt.conf.d/86surr-proxy
```

Num `docker build`, o equivalente seria `--network host` com
`--build-arg https_proxy=…` (não testado).

**Evidência:** as três tentativas acima e o teste de atualização que passou com
esta receita (`gotcha-atualizar-pelo-deb.md`), em 2026-12-03.
