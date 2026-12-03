#!/usr/bin/env bash
# Monta, numa pasta, as releases de TESTE da atualização no mesmo desenho de
# endereços do GitHub, para um servidor local servir aos pacotes de teste
# (pacote-de-teste.sh):
#   releases/download/v<versão>/{surr_<versão>-1_amd64.deb, surr-atualizacao.json(.sig), SHA256SUMS(.sig)}
#   releases/latest/download/surr-atualizacao.json   (o manifesto de <a mais nova>)
#
# Uso: GNUPGHOME=<pasta com a chave de teste> \
#        tools/atualizacao/release-de-teste.sh <pasta> <chaveiro.gpg> <impressão digital> <a mais nova> <pacote.deb>...
# Servir: python3 -m http.server <porta> --bind 127.0.0.1 --directory <pasta>
set -euo pipefail

pasta="${1:?uso: release-de-teste.sh <pasta> <chaveiro.gpg> <impressão digital> <a mais nova> <pacote.deb>...}"
chaveiro="${2:?falta o chaveiro}"
impressao="${3:?falta a impressão digital}"
mais_nova="${4:?falta a versão mais nova}"
shift 4
aqui=$(cd "$(dirname "$0")" && pwd)

for deb in "$@"; do
    versao_pacote=$(dpkg-deb --field "$deb" Version)
    versao=${versao_pacote%-*}
    destino="$pasta/releases/download/v$versao"
    mkdir -p "$destino"
    cp "$deb" "$destino/"
    bash "$aqui/manifesto.sh" "$destino/$(basename "$deb")" > "$destino/surr-atualizacao.json"
    (cd "$destino" && sha256sum "$(basename "$deb")" surr-atualizacao.json > SHA256SUMS)
    bash "$aqui/assinar.sh" "$destino" "$chaveiro" "$impressao"
done

[[ -f "$pasta/releases/download/v$mais_nova/surr-atualizacao.json" ]] || { echo "a $mais_nova não foi publicada aqui" >&2; exit 1; }
mkdir -p "$pasta/releases/latest/download"
cp "$pasta/releases/download/v$mais_nova/surr-atualizacao.json" "$pasta/releases/latest/download/"
echo "releases de teste em $pasta; a mais nova é a $mais_nova"
