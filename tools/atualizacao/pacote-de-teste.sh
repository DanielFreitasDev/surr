#!/usr/bin/env bash
# Gera pacotes .deb DE TESTE da atualização (0.9), para a prova humana numa
# máquina de verdade: o mesmo fonte do HEAD e o mesmo dpkg-buildpackage do CI,
# num Ubuntu 26.04 descartável (Docker). Numa cópia do fonte, e só nela, troca:
#   - a versão (use números abaixo da próxima release, ex.: 0.8.90, 0.8.91,
#     para o pacote oficial entrar depois como atualização comum);
#   - a chave (chaveiro e impressão digital de uma chave descartável);
#   - o endereço das releases (um servidor em 127.0.0.1, ver release-de-teste.sh).
# Pacote de teste nunca vai para a release: ele confia só na chave de teste.
#
# Uso: [PARALELO=N] tools/atualizacao/pacote-de-teste.sh <saída> <chaveiro.gpg> <impressão digital> <porta> <versão>...
# PARALELO: tarefas de compilação em paralelo (padrão: metade dos núcleos, que a
# compilação inteira pesa na memória). A pasta de trabalho segue o TMPDIR:
# aponte para o disco se o /tmp for tmpfs.
# Ex.:  tools/atualizacao/pacote-de-teste.sh /tmp/pacotes /tmp/chave/chaveiro.gpg 0123…ABCD 18780 0.8.90 0.8.91
set -euo pipefail

saida="${1:?uso: pacote-de-teste.sh <saída> <chaveiro.gpg> <impressão digital> <porta> <versão>...}"
chaveiro="${2:?falta o chaveiro}"
impressao="${3:?falta a impressão digital}"
porta="${4:?falta a porta}"
shift 4
(($# > 0)) || { echo "falta ao menos uma versão" >&2; exit 2; }
[[ "$impressao" =~ ^[0-9A-F]{40}$ ]] || { echo "impressão digital inválida" >&2; exit 2; }
[[ "$porta" =~ ^[0-9]+$ ]] || { echo "porta inválida" >&2; exit 2; }
for v in "$@"; do
    [[ "$v" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "versão inválida: $v" >&2; exit 2; }
done

raiz=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$saida"
saida=$(cd "$saida" && pwd)
trabalho=$(mktemp -d)
trap 'rm -rf "$trabalho"' EXIT

# O fonte do HEAD, com o submódulo, como o "fonte" que o CI publica.
(cd "$raiz" && git ls-files -z --recurse-submodules | tar --create --null -T - -f -) | (mkdir -p "$trabalho/fonte" && tar -x -C "$trabalho/fonte")
cp "$chaveiro" "$trabalho/chaveiro.gpg"

rede=()
if [[ -n "${https_proxy:-}" ]]; then
    rede=(--network host -e "APT_PROXY=$https_proxy")
fi

docker run --rm --init "${rede[@]}" \
    -e DEBIAN_FRONTEND=noninteractive -e "IMPRESSAO=$impressao" -e "PORTA=$porta" -e "VERSOES=$*" \
    -e "PARALELO=${PARALELO:-$(( $(nproc) / 2 ))}" -e "DONO=$(id -u):$(id -g)" \
    -v /etc/ssl/certs/ca-certificates.crt:/surr-apt-ca.crt:ro \
    -v "$trabalho:/trabalho" -v "$saida:/saida" \
    ubuntu:26.04 bash -ec '
        sed -i -E "s@http://(archive|security)\.ubuntu\.com/ubuntu/?@https://azure.archive.ubuntu.com/ubuntu/@g" /etc/apt/sources.list.d/ubuntu.sources
        printf "%s\n" "Acquire::https::CaInfo \"/surr-apt-ca.crt\";" "Acquire::Retries \"3\";" > /etc/apt/apt.conf.d/85surr
        if [ -n "${APT_PROXY:-}" ]; then
            printf "Acquire::http::Proxy \"%s\";\nAcquire::https::Proxy \"%s\";\n" "$APT_PROXY" "$APT_PROXY" > /etc/apt/apt.conf.d/86surr-proxy
        fi
        apt-get update -qq >/dev/null
        apt-get install -y -qq --no-install-recommends build-essential dpkg-dev fakeroot >/dev/null
        cd /trabalho/fonte
        apt-get build-dep -y -qq --no-install-recommends ./ >/dev/null
        for v in $VERSOES; do
            echo "== surr $v (teste)"
            rm -rf /trabalho/copia && cp -a /trabalho/fonte /trabalho/copia && cd /trabalho/copia
            sed -i -E "0,/^    VERSION [0-9.]+$/s//    VERSION $v/" CMakeLists.txt
            grep -q "^    VERSION $v$" CMakeLists.txt
            sed -i "s|https://github.com/DanielFreitasDev/surr/releases|http://127.0.0.1:$PORTA/releases|" cmake/SurrUpdate.cmake
            cp /trabalho/chaveiro.gpg data/chaves/atualizacoes.gpg
            printf "%s\n" "$IMPRESSAO" > data/chaves/atualizacoes.fpr
            {
                printf "surr (%s-1) resolute; urgency=medium\n\n  * Pacote de teste da atualização (chave e endereço de teste).\n\n" "$v"
                printf " -- Teste <teste@example.invalid>  %s\n\n" "$(date -R)"
                cat debian/changelog
            } > /trabalho/changelog && mv /trabalho/changelog debian/changelog
            DEB_BUILD_OPTIONS="nocheck parallel=$PARALELO" dpkg-buildpackage -b -us -uc >/trabalho/build-$v.log 2>&1 || { tail -40 /trabalho/build-$v.log; exit 1; }
            cp ../surr_${v}-1_amd64.deb /saida/
            cd /trabalho
        done
        # Tudo de volta para quem chamou: o contêiner roda como root, e a pasta
        # de trabalho sai no fim pelo trap do lado de fora.
        chown -R "$DONO" /trabalho /saida
    '
ls -la "$saida"
