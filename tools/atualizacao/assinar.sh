#!/usr/bin/env bash
# Assina o manifesto da atualização e o SHA256SUMS de uma pasta de release e
# confere as duas assinaturas como o surr confere: gpgv, o chaveiro informado e
# a impressão digital esperada. Usado pelo workflow do pacote: no ensaio, com
# uma chave descartável; na release, com a chave do environment "assinatura".
# Se a chave do segredo não for a do chaveiro do repositório, a release para
# aqui, antes de publicar qualquer arquivo.
#
# Uso: GNUPGHOME=<pasta com a chave privada> \
#        tools/atualizacao/assinar.sh <pasta da release> <chaveiro.gpg> <impressão digital>
set -euo pipefail

pasta="${1:?uso: assinar.sh <pasta> <chaveiro.gpg> <impressão digital>}"
chaveiro=$(realpath "${2:?falta o chaveiro}")
esperada="${3:?falta a impressão digital}"
[[ "$esperada" =~ ^[0-9A-F]{40}$ ]] || { echo "impressão digital inválida: $esperada" >&2; exit 2; }

for arquivo in surr-atualizacao.json SHA256SUMS; do
    alvo="$pasta/$arquivo"
    [[ -f "$alvo" ]] || { echo "falta $alvo" >&2; exit 2; }
    gpg --batch --yes --pinentry-mode loopback --passphrase '' --local-user "$esperada" \
        --output "$alvo.sig" --detach-sign "$alvo"
    status=$(gpgv --status-fd 1 --keyring "$chaveiro" "$alvo.sig" "$alvo" 2>/dev/null) \
        || { echo "o gpgv recusou a assinatura de $arquivo" >&2; exit 1; }
    # VALIDSIG <chave> <data> <instante> <validade> <versão> <reservado>
    # <algoritmo> <hash> <classe> <chave primária>
    grep -Eq "^\[GNUPG:\] VALIDSIG ([^ ]+ ){9}$esperada\$" <<<"$status" \
        || { echo "$arquivo não saiu assinado por $esperada" >&2; exit 1; }
    echo "$arquivo assinado e conferido ($esperada)"
done
