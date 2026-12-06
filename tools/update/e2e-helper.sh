#!/usr/bin/env bash
# Proves the update's root helper end to end, as root, with the real apt and
# dpkg, on a disposable Ubuntu 26.04 (Docker). Nothing touches this machine's
# system. Fake "surr" packages (0.9.0 to 0.9.3, two of them broken on purpose),
# signed by a disposable key.
#
# Usage: tools/update/e2e-helper.sh [build-folder]   (default: build-dev)
#
# Needs the surr-update-helper-e2e target built (it comes with the tests). On a
# network that only gets out through a proxy, pass the proxy in https_proxy: the
# container uses the host's network and APT gets the same proxy
# (docs/learning/gotcha-docker-only-reaches-internet-via-proxy.md).
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
build=$(cd "${1:-$root/build-dev}" && pwd)
[[ -x "$build/bin/surr-update-helper-e2e" ]] || {
    echo "build first: cmake --build $build --target surr-update-helper-e2e" >&2
    exit 2
}

network=()
if [[ -n "${https_proxy:-}" ]]; then
    network=(--network host -e "APT_PROXY=$https_proxy")
fi

exec docker run --rm --init "${network[@]}" \
    -v /etc/ssl/certs/ca-certificates.crt:/surr-apt-ca.crt:ro \
    -v "$build/bin:/surr-bin:ro" \
    -v "$root/tools/update:/scripts:ro" \
    ubuntu:26.04 bash /scripts/e2e-helper-inside.sh
