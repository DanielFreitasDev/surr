#!/usr/bin/env bash
# Signs the update manifest and the SHA256SUMS of a release folder and checks
# both signatures the way surr checks them: gpgv, the given keyring and the
# expected fingerprint. Used by the package workflow: in the rehearsal, with a
# disposable key; in the release, with the key of the "assinatura" environment.
# If the secret's key is not the one in the repository's keyring, the release
# stops here, before publishing any file.
#
# Usage: GNUPGHOME=<folder with the private key> \
#        tools/update/sign.sh <release folder> <keyring.gpg> <fingerprint>
set -euo pipefail

folder="${1:?usage: sign.sh <folder> <keyring.gpg> <fingerprint>}"
keyring=$(realpath "${2:?missing the keyring}")
expected="${3:?missing the fingerprint}"
[[ "$expected" =~ ^[0-9A-F]{40}$ ]] || { echo "invalid fingerprint: $expected" >&2; exit 2; }

for file in surr-atualizacao.json SHA256SUMS; do
    target="$folder/$file"
    [[ -f "$target" ]] || { echo "missing $target" >&2; exit 2; }
    gpg --batch --yes --pinentry-mode loopback --passphrase '' --local-user "$expected" \
        --output "$target.sig" --detach-sign "$target"
    status=$(gpgv --status-fd 1 --keyring "$keyring" "$target.sig" "$target" 2>/dev/null) \
        || { echo "gpgv refused the signature of $file" >&2; exit 1; }
    # VALIDSIG <key> <date> <instant> <expiry> <version> <reserved>
    # <algorithm> <hash> <class> <primary key>
    grep -Eq "^\[GNUPG:\] VALIDSIG ([^ ]+ ){9}$expected\$" <<<"$status" \
        || { echo "$file was not signed by $expected" >&2; exit 1; }
    echo "$file signed and verified ($expected)"
done
