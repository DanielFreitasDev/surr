#!/bin/bash
# Runs INSIDE the e2e-helper.sh container, as root. Each scenario starts from
# surr 0.9.0-1 installed and checks, at the end, the version in dpkg, the file
# the package installed, the transaction journal and dpkg --audit.
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive LC_ALL=C.UTF-8

# APT through the HTTPS mirror, like in the package workflow, and through the proxy if any.
sed -i -E 's@http://(archive|security)\.ubuntu\.com/ubuntu/?@https://azure.archive.ubuntu.com/ubuntu/@g' \
    /etc/apt/sources.list.d/ubuntu.sources
printf '%s\n' 'Acquire::https::CaInfo "/surr-apt-ca.crt";' 'Acquire::Retries "3";' > /etc/apt/apt.conf.d/85surr-e2e
if [[ -n "${APT_PROXY:-}" ]]; then
    printf 'Acquire::http::Proxy "%s";\nAcquire::https::Proxy "%s";\n' "$APT_PROXY" "$APT_PROXY" \
        > /etc/apt/apt.conf.d/86surr-proxy
fi
apt-get update -qq >/dev/null
apt-get install -y -qq --no-install-recommends libqt6core6t64 gpgv gnupg >/dev/null

HELPER=/surr-bin/surr-update-helper-e2e
STATE=/var/lib/surr-e2e
LOG=/tmp/helper.log
: > "$LOG"

# A disposable key and the "installed keyring" built with it.
export GNUPGHOME=$(mktemp -d)
chmod 700 "$GNUPGHOME"
generate_key() {
    gpg --batch -q --pinentry-mode loopback --passphrase '' --quick-gen-key "$1" ed25519 sign never 2>/dev/null
    gpg --batch --with-colons --list-keys "$1" | awk -F: '/^fpr:/ {print $10; exit}'
}
FPR=$(generate_key 'surr E2E <e2e@example.invalid>')
OTHER=$(generate_key 'Other key <other@example.invalid>')
KEYRING=/root/keyring.gpg
gpg --batch --export "$FPR" > "$KEYRING"

# Fake "surr" packages: each one installs a file with its own version.
package() { # version [failing preinst|postinst]
    local v=$1 breaks=${2:-} root=/tmp/package-$1
    rm -rf "$root"
    mkdir -p "$root/DEBIAN" "$root/usr/share/surr-test"
    echo "$v" > "$root/usr/share/surr-test/version"
    (cd "$root" && md5sum usr/share/surr-test/version > DEBIAN/md5sums)
    printf 'Package: surr\nVersion: %s\nArchitecture: amd64\nMaintainer: E2E <e2e@example.invalid>\nDescription: fake package for the helper test\n' \
        "$v" > "$root/DEBIAN/control"
    if [[ -n "$breaks" ]]; then
        printf '#!/bin/sh\necho "%s failing on purpose" >&2\nexit 1\n' "$breaks" > "$root/DEBIAN/$breaks"
        chmod 755 "$root/DEBIAN/$breaks"
    fi
    dpkg-deb --root-owner-group --build "$root" "/tmp/surr_${v}_amd64.deb" >/dev/null
}
package 0.9.0-1
package 0.9.1-1
package 0.9.2-1 preinst
package 0.9.3-1 postinst
package 0.9.4-1

useradd -m -d /srv/tester tester
TESTER_UID=$(id -u tester)
SOURCE=/srv/tester/atualizacao

prepare() { # from to [fingerprint of the signer]
    local from=$1 to=$2 signer=${3:-$FPR}
    rm -rf "$SOURCE"
    mkdir -p "$SOURCE"
    for pair in "novo:$to" "anterior:$from"; do
        local name=${pair%%:*} version=${pair#*:}
        bash /scripts/manifest.sh "/tmp/surr_${version}_amd64.deb" > "$SOURCE/$name.json"
        gpg --batch -q --yes --pinentry-mode loopback --passphrase '' --local-user "$signer" \
            --output "$SOURCE/$name.json.sig" --detach-sign "$SOURCE/$name.json"
        cp "/tmp/surr_${version}_amd64.deb" "$SOURCE/$name.deb"
    done
    chown -R tester: "$SOURCE"
}

base() { # surr 0.9.0-1 installed and no transaction
    rm -rf "$STATE"
    dpkg --purge surr >/dev/null 2>&1 || true
    dpkg -i /tmp/surr_0.9.0-1_amd64.deb >/dev/null
}

# Talks to the helper through the protocol. $1 answers "ready", $2 answers
# "installed": "EOF" closes stdin, "KILL" kills the helper with SIGKILL there.
# CRASH_AT simulates death right after that step is written to the journal.
converse() {
    local on_ready=$1 on_installed=$2 from=$3 to=$4
    local extra=()
    [[ -n "${CRASH_AT:-}" ]] && extra=(--crash-at "$CRASH_AT")
    coproc HELPER_PROC { PKEXEC_UID=$TESTER_UID exec "$HELPER" apply --state "$STATE" --keyring "$KEYRING" \
        --fingerprint "$FPR" --source "$SOURCE" --from "$from" --to "$to" "${extra[@]}" 2>>"$LOG"; }
    local pid=$HELPER_PROC_PID input output
    # Copies of the descriptors: bash closes the coproc's when it ends.
    exec {output}<&"${HELPER_PROC[0]}" {input}>&"${HELPER_PROC[1]}"
    answer() {
        case $1 in
            EOF) exec {input}>&- ;;
            KILL) kill -9 "$pid" ;;
            *) echo "$1" >&"$input" ;;
        esac
    }
    while IFS= read -r line <&"$output"; do
        echo "    < $line"
        case $line in
            ready) answer "$on_ready" ;;
            "installed "*) answer "$on_installed" ;;
        esac
    done
    wait "$pid" && RC=0 || RC=$?
    exec {output}<&- 2>/dev/null || true
    exec {input}>&- 2>/dev/null || true
}

recover() {
    "$HELPER" recover --state "$STATE" --keyring "$KEYRING" --fingerprint "$FPR" 2>>"$LOG" && RC=0 || RC=$?
    echo "    < (recover exited with $RC)"
}

FAILURES=0
SCENARIOS=0
scenario() {
    SCENARIOS=$((SCENARIOS + 1))
    echo
    echo "## $*"
}
verify() { # expected exit code, expected version, journal (yes|no)
    local expected_rc=$1 version=$2 journal=$3 ok=1
    local dpkg_says file audit
    dpkg_says=$(dpkg-query -W -f='${db:Status-Abbrev}|${Version}' surr 2>/dev/null || true)
    file=$(cat /usr/share/surr-test/version 2>/dev/null || true)
    audit=$(dpkg --audit 2>&1 || true)
    [[ "$RC" == "$expected_rc" ]] || { echo "    ✗ exit $RC, expected $expected_rc"; ok=0; }
    [[ "$dpkg_says" == "ii |$version" ]] || { echo "    ✗ dpkg says '$dpkg_says', expected 'ii |$version'"; ok=0; }
    [[ "$file" == "$version" ]] || { echo "    ✗ the installed file is '$file', expected '$version'"; ok=0; }
    if [[ "$journal" == yes ]]; then
        [[ -f "$STATE/transacao.json" ]] || { echo "    ✗ expected the pending journal"; ok=0; }
    else
        [[ ! -e "$STATE/transacao.json" ]] || { echo "    ✗ the journal was left behind: $(cat "$STATE/transacao.json")"; ok=0; }
        local folders
        folders=$(find "$STATE" -mindepth 1 -maxdepth 1 -type d 2>/dev/null | wc -l)
        [[ "$folders" == 0 ]] || { echo "    ✗ $folders transaction folders were left behind"; ok=0; }
    fi
    [[ -z "$audit" ]] || { echo "    ✗ dpkg --audit: $audit"; ok=0; }
    if ((ok)); then
        echo "    ✓ exit $RC, dpkg at $version, right file, journal: $journal, dpkg --audit clean"
    else
        FAILURES=$((FAILURES + 1))
    fi
}

scenario "1. success: 0.9.0 → 0.9.1, confirmed"
base; prepare 0.9.0-1 0.9.1-1
converse install commit 0.9.0-1 0.9.1-1
verify 0 0.9.1-1 no

scenario "2. the supervisor orders a rollback after installing"
base; prepare 0.9.0-1 0.9.1-1
converse install rollback 0.9.0-1 0.9.1-1
verify 4 0.9.0-1 no

scenario "3. the supervisor vanishes after installing (end of stdin)"
base; prepare 0.9.0-1 0.9.1-1
converse install EOF 0.9.0-1 0.9.1-1
verify 4 0.9.0-1 no

scenario "4. cancelled before installing (end of stdin at ready)"
base; prepare 0.9.0-1 0.9.1-1
converse EOF commit 0.9.0-1 0.9.1-1
verify 3 0.9.0-1 no

scenario "5. the new version's preinst fails"
base; prepare 0.9.0-1 0.9.2-1
converse install commit 0.9.0-1 0.9.2-1
verify 4 0.9.0-1 no

scenario "6. the new version's postinst fails (dpkg is left half done)"
base; prepare 0.9.0-1 0.9.3-1
converse install commit 0.9.0-1 0.9.3-1
verify 4 0.9.0-1 no

scenario "7. the helper dies (SIGKILL) with the new version installed; the boot's recover undoes it"
base; prepare 0.9.0-1 0.9.1-1
converse install KILL 0.9.0-1 0.9.1-1
verify 137 0.9.1-1 yes
recover
verify 0 0.9.0-1 no

for step in preparing prepared installing installed committed; do
    expected=0.9.0-1
    [[ $step == committed ]] && expected=0.9.1-1
    scenario "8. simulated death right after writing \"$step\"; recover leaves $expected"
    base; prepare 0.9.0-1 0.9.1-1
    CRASH_AT=$step converse install commit 0.9.0-1 0.9.1-1
    recover
    verify 0 "$expected" no
done

scenario "9. manifest signed by a key that is not in the keyring"
base; prepare 0.9.0-1 0.9.1-1 "$OTHER"
converse install commit 0.9.0-1 0.9.1-1
verify 2 0.9.0-1 no

scenario "10. package swapped after being signed"
base; prepare 0.9.0-1 0.9.1-1
cp /tmp/surr_0.9.2-1_amd64.deb "$SOURCE/novo.deb"
chown tester: "$SOURCE/novo.deb"
converse install commit 0.9.0-1 0.9.1-1
verify 2 0.9.0-1 no

scenario "11. after a crash, the person installed another version by hand: recover does not undo their choice"
base; prepare 0.9.0-1 0.9.1-1
CRASH_AT=installed converse install commit 0.9.0-1 0.9.1-1
dpkg -i /tmp/surr_0.9.4-1_amd64.deb >/dev/null
recover
verify 0 0.9.4-1 no

scenario "12. the new version replaced the keyring: the rollback checks the previous .deb by the journal's checksum"
base; prepare 0.9.0-1 0.9.1-1
CRASH_AT=installed converse install commit 0.9.0-1 0.9.1-1
cp "$KEYRING" /root/keyring.saved
echo "the new version's keyring, without the old key" > "$KEYRING"
recover
verify 0 0.9.0-1 no
cp /root/keyring.saved "$KEYRING"

echo
echo "== $((SCENARIOS - FAILURES)) of $SCENARIOS scenarios right"
if ((FAILURES)); then
    echo "== helper log:"
    tail -60 "$LOG"
fi
exit "$FAILURES"
