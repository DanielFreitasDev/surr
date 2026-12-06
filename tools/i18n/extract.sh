#!/usr/bin/env bash
# Extracts every translatable string of the interface into po/surr.pot and
# merges it into each po/<lang>/surr.po.
#
#   tools/i18n/extract.sh           refresh the template and the catalogs
#   tools/i18n/extract.sh --check   only report; exit 1 if the template or a
#                                   catalog is out of date or incomplete
#
# Source strings are US English: i18n()/i18nc()/i18np()/i18ncp() in C++ and
# KI18n.i18n*() in QML and JS. A new or changed string must get its pt_BR and
# es translation in the same change: --check fails on any untranslated or fuzzy
# entry, and verify.sh runs it.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"

check=0
[ "${1:-}" = "--check" ] && check=1

keywords=(-ki18n:1 -ki18nc:1c,2 -ki18np:1,2 -ki18ncp:1c,2,3
          -kki18n:1 -kki18nc:1c,2 -kki18np:1,2 -kki18ncp:1c,2,3
          -kkli18n:1 -kkli18nc:1c,2 -kkli18np:1,2 -kkli18ncp:1c,2,3)
common=(--from-code=UTF-8 --no-wrap --sort-by-file --package-name=surr
        --msgid-bugs-address=https://github.com/DanielFreitasDev/surr/issues
        --add-comments=i18n: "${keywords[@]}")

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

git ls-files 'src/*.cpp' 'src/*.h' > "$tmp/cpp.list"
git ls-files 'src/*.qml' 'src/*.js' > "$tmp/qml.list"

xgettext "${common[@]}" -C --keyword= "${keywords[@]}" -f "$tmp/cpp.list" -o "$tmp/surr.pot"
xgettext "${common[@]}" -L JavaScript --keyword= "${keywords[@]}" -j -f "$tmp/qml.list" -o "$tmp/surr.pot"
# The display texts of the JSON catalogs (translated by ModelCatalog and
# TranscriptionProfile at runtime).
python3 -I tools/i18n/catalog_strings.py "$root" "$tmp/catalog.pot"
msgcat --use-first --no-wrap --sort-by-file -o "$tmp/surr.pot" "$tmp/surr.pot" "$tmp/catalog.pot"
# A fixed header date keeps the template stable between runs.
sed -i 's/^"POT-Creation-Date: .*\\n"$/"POT-Creation-Date: 2026-01-01 00:00+0000\\n"/' "$tmp/surr.pot"

declare -A plural=([pt_BR]='nplurals=2; plural=(n > 1);' [es]='nplurals=2; plural=(n != 1);')

status=0
if [ "$check" = 1 ]; then
    if ! diff -q <(grep -v '^#:' po/surr.pot) <(grep -v '^#:' "$tmp/surr.pot") >/dev/null; then
        echo "po/surr.pot is out of date: run tools/i18n/extract.sh"
        status=1
    fi
    for lang in "${!plural[@]}"; do
        po="po/$lang/surr.po"
        [ -f "$po" ] || { echo "missing $po"; status=1; continue; }
        msgmerge --quiet --no-wrap --no-fuzzy-matching -o "$tmp/$lang.po" "$po" "$tmp/surr.pot"
        stats="$(LC_ALL=C msgfmt --check --statistics -o /dev/null "$tmp/$lang.po" 2>&1)"
        if printf '%s' "$stats" | grep -Eq 'untranslated|fuzzy'; then
            echo "$po: $stats"
            status=1
        fi
        if [ "$(msgattrib --only-obsolete "$po" | grep -c '^#~ msgid')" != 0 ]; then
            echo "$po has obsolete entries: run tools/i18n/extract.sh"
            status=1
        fi
    done
    exit "$status"
fi

cp "$tmp/surr.pot" po/surr.pot
for lang in "${!plural[@]}"; do
    po="po/$lang/surr.po"
    mkdir -p "po/$lang"
    if [ ! -f "$po" ]; then
        LC_ALL=C msginit --no-translator --no-wrap --locale="$lang.UTF-8" -i po/surr.pot -o "$po"
        sed -i "s/^\"Plural-Forms: .*\\\\n\"$/\"Plural-Forms: ${plural[$lang]}\\\\n\"/" "$po"
        # msginit writes its header comment in the target language; keep ours.
        sed -i '1,/^msgid/{/^#/d}' "$po"
        sed -i "1i # surr interface translation ($lang).\\n# Distributed under the same license as surr (GPL-3.0-or-later)." "$po"
    fi
    msgmerge --quiet --update --backup=none --no-wrap --no-fuzzy-matching "$po" po/surr.pot
    msgattrib --no-obsolete --no-wrap -o "$po" "$po"
    LC_ALL=C msgfmt --check --statistics -o /dev/null "$po" 2>&1 | sed "s|^|$po: |"
done
