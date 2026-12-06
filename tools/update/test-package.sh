#!/usr/bin/env bash
# Generates TEST .deb packages of the update (0.9), for the human proof on a
# real machine: the same HEAD source and the same dpkg-buildpackage as CI, on a
# disposable Ubuntu 26.04 (Docker). On a copy of the source, and only there, it
# swaps:
#   - the version (use numbers below the next release, e.g. 0.8.90, 0.8.91,
#     so the official package enters later as an ordinary update);
#   - the key (keyring and fingerprint of a disposable key);
#   - the releases' address (a server on 127.0.0.1, see test-release.sh).
# A test package never goes to the release: it trusts only the test key.
#
# Usage: [PARALLEL=N] tools/update/test-package.sh <output> <keyring.gpg> <fingerprint> <port> <version>...
# PARALLEL: build tasks in parallel (default: half the cores, since the whole
# build weighs on memory). The work folder follows TMPDIR: point it at the disk
# if /tmp is tmpfs.
# E.g.:  tools/update/test-package.sh /tmp/packages /tmp/key/keyring.gpg 0123…ABCD 18780 0.8.90 0.8.91
set -euo pipefail

output="${1:?usage: test-package.sh <output> <keyring.gpg> <fingerprint> <port> <version>...}"
keyring="${2:?missing the keyring}"
fingerprint="${3:?missing the fingerprint}"
port="${4:?missing the port}"
shift 4
(($# > 0)) || { echo "missing at least one version" >&2; exit 2; }
[[ "$fingerprint" =~ ^[0-9A-F]{40}$ ]] || { echo "invalid fingerprint" >&2; exit 2; }
[[ "$port" =~ ^[0-9]+$ ]] || { echo "invalid port" >&2; exit 2; }
for v in "$@"; do
    [[ "$v" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "invalid version: $v" >&2; exit 2; }
done

root=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$output"
output=$(cd "$output" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# The HEAD source, with the submodule, like the "source" that CI publishes.
(cd "$root" && git ls-files -z --recurse-submodules | tar --create --null -T - -f -) | (mkdir -p "$work/source" && tar -x -C "$work/source")
cp "$keyring" "$work/keyring.gpg"

network=()
if [[ -n "${https_proxy:-}" ]]; then
    network=(--network host -e "APT_PROXY=$https_proxy")
fi

docker run --rm --init "${network[@]}" \
    -e DEBIAN_FRONTEND=noninteractive -e "FINGERPRINT=$fingerprint" -e "PORT=$port" -e "VERSIONS=$*" \
    -e "PARALLEL=${PARALLEL:-$(( $(nproc) / 2 ))}" -e "OWNER=$(id -u):$(id -g)" \
    -v /etc/ssl/certs/ca-certificates.crt:/surr-apt-ca.crt:ro \
    -v "$work:/work" -v "$output:/output" \
    ubuntu:26.04 bash -ec '
        sed -i -E "s@http://(archive|security)\.ubuntu\.com/ubuntu/?@https://azure.archive.ubuntu.com/ubuntu/@g" /etc/apt/sources.list.d/ubuntu.sources
        printf "%s\n" "Acquire::https::CaInfo \"/surr-apt-ca.crt\";" "Acquire::Retries \"3\";" > /etc/apt/apt.conf.d/85surr
        if [ -n "${APT_PROXY:-}" ]; then
            printf "Acquire::http::Proxy \"%s\";\nAcquire::https::Proxy \"%s\";\n" "$APT_PROXY" "$APT_PROXY" > /etc/apt/apt.conf.d/86surr-proxy
        fi
        apt-get update -qq >/dev/null
        apt-get install -y -qq --no-install-recommends build-essential dpkg-dev fakeroot >/dev/null
        cd /work/source
        apt-get build-dep -y -qq --no-install-recommends ./ >/dev/null
        for v in $VERSIONS; do
            echo "== surr $v (test)"
            rm -rf /work/copy && cp -a /work/source /work/copy && cd /work/copy
            sed -i -E "0,/^    VERSION [0-9.]+$/s//    VERSION $v/" CMakeLists.txt
            grep -q "^    VERSION $v$" CMakeLists.txt
            sed -i "s|https://github.com/DanielFreitasDev/surr/releases|http://127.0.0.1:$PORT/releases|" cmake/SurrUpdate.cmake
            cp /work/keyring.gpg data/keys/updates.gpg
            printf "%s\n" "$FINGERPRINT" > data/keys/updates.fpr
            {
                printf "surr (%s-1) resolute; urgency=medium\n\n  * Update test package (test key and address).\n\n" "$v"
                printf " -- Test <test@example.invalid>  %s\n\n" "$(date -R)"
                cat debian/changelog
            } > /work/changelog && mv /work/changelog debian/changelog
            DEB_BUILD_OPTIONS="nocheck parallel=$PARALLEL" dpkg-buildpackage -b -us -uc >/work/build-$v.log 2>&1 || { tail -40 /work/build-$v.log; exit 1; }
            cp ../surr_${v}-1_amd64.deb /output/
            cd /work
        done
        # Everything back to whoever called: the container runs as root, and the
        # work folder is removed at the end by the trap outside.
        chown -R "$OWNER" /work /output
    '
ls -la "$output"
