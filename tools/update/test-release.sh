#!/usr/bin/env bash
# Builds, in a folder, the update's TEST releases in the same address layout as
# GitHub, for a local server to serve to the test packages (test-package.sh):
#   releases/download/v<version>/{surr_<version>-1_amd64.deb, surr-atualizacao.json(.sig), SHA256SUMS(.sig)}
#   releases/latest/download/surr-atualizacao.json   (the manifest of <the newest>)
#
# Usage: GNUPGHOME=<folder with the test key> \
#        tools/update/test-release.sh <folder> <keyring.gpg> <fingerprint> <the newest> <package.deb>...
# Serve: python3 -m http.server <port> --bind 127.0.0.1 --directory <folder>
set -euo pipefail

folder="${1:?usage: test-release.sh <folder> <keyring.gpg> <fingerprint> <the newest> <package.deb>...}"
keyring="${2:?missing the keyring}"
fingerprint="${3:?missing the fingerprint}"
newest="${4:?missing the newest version}"
shift 4
here=$(cd "$(dirname "$0")" && pwd)

for deb in "$@"; do
    package_version=$(dpkg-deb --field "$deb" Version)
    version=${package_version%-*}
    destination="$folder/releases/download/v$version"
    mkdir -p "$destination"
    cp "$deb" "$destination/"
    bash "$here/manifest.sh" "$destination/$(basename "$deb")" > "$destination/surr-atualizacao.json"
    (cd "$destination" && sha256sum "$(basename "$deb")" surr-atualizacao.json > SHA256SUMS)
    bash "$here/sign.sh" "$destination" "$keyring" "$fingerprint"
done

[[ -f "$folder/releases/download/v$newest/surr-atualizacao.json" ]] || { echo "$newest was not published here" >&2; exit 1; }
mkdir -p "$folder/releases/latest/download"
cp "$folder/releases/download/v$newest/surr-atualizacao.json" "$folder/releases/latest/download/"
echo "test releases in $folder; the newest is $newest"
