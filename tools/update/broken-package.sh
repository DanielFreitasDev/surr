#!/usr/bin/env bash
# Generates a package BROKEN on purpose for the human proof of the rollback
# (0.9): from a test .deb, with another version, and /usr/bin/surr replaced by
# a script that reports the new version (it passes the file check) but does not
# start (it fails the new daemon's proof). The supervisor must stop the new one,
# tell the helper to reinstall the previous one, give the history back and start
# the previous one.
#
# Usage: tools/update/broken-package.sh <base.deb> <new version> <output>
# E.g.:  tools/update/broken-package.sh /tmp/packages/surr_0.8.91-1_amd64.deb 0.8.92 /tmp/packages
set -euo pipefail

base="${1:?usage: broken-package.sh <base.deb> <new version> <output>}"
version="${2:?missing the new version}"
output="${3:?missing the output folder}"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "invalid version: $version" >&2; exit 2; }

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
dpkg-deb -R "$base" "$work/root"
sed -i -E "s/^Version: .*/Version: $version-1/" "$work/root/DEBIAN/control"
cat > "$work/root/usr/bin/surr" <<EOF
#!/bin/sh
# Package BROKEN on purpose (proof of the update rollback): it reports the
# version, but the daemon does not start.
if [ "\$1" = "--version" ]; then
    echo "Surr $version"
    exit 0
fi
exit 1
EOF
chmod 755 "$work/root/usr/bin/surr"
# The helper's dpkg --verify checks the files against the package's md5sums.
(cd "$work/root" && find . -path ./DEBIAN -prune -o -type f -print | sed 's|^\./||' | sort \
    | xargs -d '\n' md5sum > DEBIAN/md5sums)
mkdir -p "$output"
dpkg-deb --root-owner-group --build "$work/root" "$output/surr_${version}-1_amd64.deb" >/dev/null
echo "$output/surr_${version}-1_amd64.deb (broken on purpose)"
