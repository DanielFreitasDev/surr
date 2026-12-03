#!/usr/bin/env bash
# Prova o ajudante root da atualização de ponta a ponta, como root, com o apt
# e o dpkg de verdade, num Ubuntu 26.04 descartável (Docker). Nada toca no
# sistema desta máquina. Pacotes "surr" falsos (0.9.0 a 0.9.3, dois deles
# quebrados de propósito), assinados por uma chave descartável.
#
# Uso: tools/atualizacao/e2e-ajudante.sh [pasta-do-build]   (padrão: build-dev)
#
# Precisa do alvo surr-update-helper-e2e compilado (vem com os testes). Numa
# rede que só sai por proxy, passe o proxy no https_proxy: o contêiner usa a
# rede do host e o APT recebe o mesmo proxy
# (docs/learning/gotcha-docker-so-sai-pelo-proxy.md).
set -euo pipefail

raiz=$(cd "$(dirname "$0")/../.." && pwd)
build=$(cd "${1:-$raiz/build-dev}" && pwd)
[[ -x "$build/bin/surr-update-helper-e2e" ]] || {
    echo "compile antes: cmake --build $build --target surr-update-helper-e2e" >&2
    exit 2
}

rede=()
if [[ -n "${https_proxy:-}" ]]; then
    rede=(--network host -e "APT_PROXY=$https_proxy")
fi

exec docker run --rm --init "${rede[@]}" \
    -v /etc/ssl/certs/ca-certificates.crt:/surr-apt-ca.crt:ro \
    -v "$build/bin:/surr-bin:ro" \
    -v "$raiz/tools/atualizacao:/roteiro:ro" \
    ubuntu:26.04 bash /roteiro/e2e-ajudante-dentro.sh
