#!/usr/bin/env bash
#
# revert.sh — puts the surr installation back to the 0.1.0 kept in the backup.
#
# Usage:
#   tools/plan/revert.sh --dry-run        shows what it would do, changes nothing
#   tools/plan/revert.sh                  reverts the binary and the installed files
#   tools/plan/revert.sh --with-surrrc    also restores the old ~/.config/surrrc
#
# The backup lives in ~/.local/share/surr-backup/0.1.0/ (created in plan 0.2,
# F0.4), with paths relative to $HOME and a SHA256SUMS. Nothing is restored if
# the sums do not match: a corrupted backup would trade one problem for another.
#
# The surrrc is left out by default: a surrrc written by 0.2 works in 0.1.0
# (it ignores unknown keys and falls back to Groq if the service is `local`),
# and restoring the old one would discard whatever the user changed since.
#
# The user's data (~/.local/share/surr: history, recordings and models) is
# never deleted by this script.

set -u -o pipefail

BACKUP="${SURR_BACKUP_DIR:-$HOME/.local/share/surr-backup/0.1.0}"
UNIT="app-br.com.cepify.Surr@autostart.service"
DRY_RUN=0
WITH_SURRRC=0

for arg in "$@"; do
    case "$arg" in
        --dry-run) DRY_RUN=1 ;;
        --with-surrrc) WITH_SURRRC=1 ;;
        -h|--help) sed -n '2,20p' "$0"; exit 0 ;;
        *) echo "unknown option: $arg" >&2; exit 2 ;;
    esac
done

run() {
    if [ "$DRY_RUN" -eq 1 ]; then
        printf '[dry run] %s\n' "$*"
    else
        printf '%s\n' "$*"
        "$@"
    fi
}

[ -d "$BACKUP" ] || { echo "backup not found: $BACKUP" >&2; exit 1; }

echo "== checking the backup in $BACKUP"
( cd "$BACKUP" && sha256sum --quiet -c SHA256SUMS ) || {
    echo "the backup sums do not match; nothing was changed" >&2
    exit 1
}
echo "   sums OK"

# Files that only exist from 0.2 on. They go away so 0.1.0 does not live next
# to an engine it does not know. The list comes from the 0.2 installation
# manifest, when there is one, plus the known paths.
NEW_FILES=(
    "$HOME/.local/bin/surr-engine"
    "$HOME/.local/libexec/surr-engine"
    "$HOME/.local/share/surr-engine"
)
for manifest in build-install/install_manifest.txt; do
    if [ -f "$manifest" ]; then
        while IFS= read -r path; do
            rel="${path#"$HOME"/}"
            [ -e "$BACKUP/$rel" ] || NEW_FILES+=("$path")
        done < "$manifest"
    fi
done

echo "== stopping the daemon ($UNIT)"
run systemctl --user stop "$UNIT"

echo "== removing what is only from 0.2"
for f in "${NEW_FILES[@]}"; do
    case "$f" in
        "$HOME"/.local/share/surr|"$HOME"/.local/share/surr/*) continue ;;  # user data
    esac
    [ -e "$f" ] && run rm -rf -- "$f"
done

echo "== restoring the 0.1.0 files"
while read -r _sum rel; do
    [ "$rel" = "SHA256SUMS" ] && continue
    if [ "$rel" = ".config/surrrc" ] && [ "$WITH_SURRRC" -eq 0 ]; then
        echo "   (surrrc kept; use --with-surrrc to restore the old one)"
        continue
    fi
    run install -D -p -m "$(stat -c %a "$BACKUP/$rel")" "$BACKUP/$rel" "$HOME/$rel"
done < "$BACKUP/SHA256SUMS"

echo "== starting the daemon"
run systemctl --user start "$UNIT"

if [ "$DRY_RUN" -eq 0 ]; then
    echo "== installed version now"
    "$HOME/.local/bin/surr" --version 2>/dev/null || true
fi
echo "done"
