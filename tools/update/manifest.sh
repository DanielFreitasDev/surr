#!/usr/bin/env bash
# Generates the update manifest (surr-atualizacao.json) of a surr .deb, on
# standard output. What reads it is src/core/ReleaseManifest.cpp: the two change
# together, and the releasemanifest test passes what this script generates
# through the reader.
#
# Usage: tools/update/manifest.sh dist/surr_0.9.0-1_amd64.deb > surr-atualizacao.json
set -euo pipefail

deb="${1:?usage: manifest.sh <surr_VERSION_ARCH.deb>}"
[[ -f "$deb" ]] || { echo "could not find $deb" >&2; exit 2; }

package=$(dpkg-deb --field "$deb" Package)
package_version=$(dpkg-deb --field "$deb" Version)
architecture=$(dpkg-deb --field "$deb" Architecture)
file=$(basename "$deb")
version=${package_version%-*}
sha256=$(sha256sum "$deb" | cut -d' ' -f1)
bytes=$(stat -c %s "$deb")

# The same rules as the reader: what comes out of here it accepts, and nothing else.
fail() { echo "manifest refused: $*" >&2; exit 1; }
[[ "$package" == surr ]] || fail "the package is $package, not surr"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+(~[0-9A-Za-z.]+)?$ ]] || fail "invalid application version: $version"
[[ "${package_version#"$version"}" =~ ^-[0-9]+$ ]] || fail "invalid package revision: $package_version"
[[ "$architecture" =~ ^[a-z0-9]+$ ]] || fail "invalid architecture: $architecture"
[[ "$file" == "surr_${package_version}_${architecture}.deb" ]] || fail "the name $file does not match version $package_version"
[[ "$sha256" =~ ^[0-9a-f]{64}$ ]] || fail "invalid SHA-256"
(( bytes > 0 && bytes <= 268435456 )) || fail "size out of range: $bytes"

printf '{\n  "format": 1,\n  "version": "%s",\n  "package": {\n    "file": "%s",\n    "version": "%s",\n    "architecture": "%s",\n    "sha256": "%s",\n    "bytes": %s\n  }\n}\n' \
    "$version" "$file" "$package_version" "$architecture" "$sha256" "$bytes"
