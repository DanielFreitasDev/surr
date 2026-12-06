#!/usr/bin/env bash
#
# red_checks.sh — proves that every new verify.sh check knows how to go red
# (plan 0.2, F11.1).
#
#   tools/plan/red_checks.sh [check...]
#
# Builds a temporary working tree at HEAD (the engine submodule comes in by
# link, read-only), compiles and installs once, and for each check:
#   1. runs the check on the real code: it must pass;
#   2. plants the defect from the "what I would have to break" column (§7 of
#      the plan);
#   3. runs the check again: it must fail;
#   4. undoes the defect (git checkout / reinstall) and confirms green again.
# The check functions are read from verify.sh itself, without a copy. Since
# the tree is HEAD, verify.sh changes must be committed to be exercised here.
#
# Nothing outside the temporary tree is touched; it is deleted at the end.

set -u -o pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
W="$(mktemp -d)"
TREE="$W/tree"
TMP="$W/tmp"
BUILD="$W/build"
PREFIX="$W/prefix"
mkdir -p "$TMP"
cleanup() {
    git -C "$ROOT" worktree remove --force "$TREE" >/dev/null 2>&1
    rm -rf "$W"
}
trap cleanup EXIT

git -C "$ROOT" worktree add --detach "$TREE" HEAD >/dev/null 2>&1 || { echo "worktree failed"; exit 2; }
rmdir "$TREE/third_party/transcribe.cpp" 2>/dev/null
ln -s "$ROOT/third_party/transcribe.cpp" "$TREE/third_party/transcribe.cpp"
cd "$TREE" || exit 2

# The c_* functions and require_build from verify.sh, without running the script.
eval "$(sed -n '/^require_build() {/,/^}/p; /^c_[a-z_0-9]*() {/,/^}/p' verify.sh)"

rebuild() {
    cmake --build "$BUILD" >"$TMP/build.log" 2>&1 || { tail -20 "$TMP/build.log"; return 1; }
    cmake --install "$BUILD" >"$TMP/install.log" 2>&1 || { tail -20 "$TMP/install.log"; return 1; }
}

echo "temporary tree: $TREE"
cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    >"$TMP/cmake.log" 2>&1 || { tail -20 "$TMP/cmake.log"; exit 2; }
rebuild || exit 2
touch "$TMP/build-ok"

RESULTS=()
# prove <check> <function> <defect description> <plant> <undo>
prove() {
    local name="$1" fn="$2" defect="$3" plant="$4" undo="$5"
    local before after back output
    "$fn" >"$TMP/$name.before" 2>&1; before=$?
    eval "$plant" >"$TMP/$name.plant" 2>&1 || { echo "plant failed: $name"; tail -5 "$TMP/$name.plant"; }
    output="$("$fn" 2>&1)"; after=$?
    eval "$undo" >"$TMP/$name.undo" 2>&1 || { echo "undo failed: $name"; tail -5 "$TMP/$name.undo"; }
    "$fn" >"$TMP/$name.back" 2>&1; back=$?
    local ok="NO"
    [ "$before" -eq 0 ] && [ "$after" -ne 0 ] && [ "$back" -eq 0 ] && ok="yes"
    RESULTS+=("| \`$name\` | $defect | $before | $after | $back | $ok |")
    printf '\n== %s: green=%s red=%s back=%s\n' "$name" "$before" "$after" "$back"
    printf '%s\n' "$output" | head -6 | sed 's/^/   │ /'
}

want() { [ $# -eq 0 ] && return 0; local c; for c in "${TARGETS[@]}"; do [ "$c" = "$1" ] && return 0; done; return 1; }
TARGETS=("$@")
selected() { [ ${#TARGETS[@]} -eq 0 ] || want "$1"; }

selected engine && prove engine c_engine "VAD model missing from the installation" \
    'rm "$PREFIX/share/surr/models/silero-vad-v6.2-F32.gguf"' \
    'cmake --install "$BUILD"'
selected engine && prove engine-threshold c_engine "VAD threshold inverted (0.30 → 1.01: nothing is speech)" \
    'sed -i "s/toDouble(0.30)/toDouble(1.01)/" engine/Engine.cpp && rebuild' \
    'git checkout -- engine/Engine.cpp && rebuild'
selected engine-isolated && prove engine-isolated c_engine_isolated "Qt6::Gui linked and used in surr-engine" \
    'sed -i "s/^\(target_link_libraries(surr-engine[^)]*\))/\1 Qt6::Gui)/; s/COMPONENTS Core)/COMPONENTS Core Gui)/" engine/CMakeLists.txt \
     && sed -i "0,/^int main/s//#include <QGuiApplication>\nstatic const QString kPlanted = QGuiApplication::platformName();\nint main/" engine/main.cpp && rebuild' \
    'git checkout -- engine/CMakeLists.txt engine/main.cpp && rebuild'
selected catalog && prove catalog c_catalog "SHA-256 with 63 characters" \
    'python3 -c "import json;p=\"src/core/catalog/models.json\";d=json.load(open(p));d[\"models\"][0][\"sha256\"]=d[\"models\"][0][\"sha256\"][:63];json.dump(d,open(p,\"w\"),indent=4)"' \
    'git checkout -- src/core/catalog/models.json'
selected catalog && prove catalog-post c_catalog "post-processing model with revision \"main\"" \
    'python3 -c "import json;p=\"src/core/catalog/models.json\";d=json.load(open(p));d[\"postProcessModels\"][0][\"revision\"]=\"main\";json.dump(d,open(p,\"w\"),indent=4)"' \
    'git checkout -- src/core/catalog/models.json'
selected catalog && prove catalog-origin c_catalog "copy whose origin is at revision \"main\"" \
    'python3 -c "import json;p=\"src/core/catalog/models.json\";d=json.load(open(p));d[\"models\"][0][\"origin\"]={\"repository\":\"handy-computer/x\",\"revision\":\"main\"};json.dump(d,open(p,\"w\"),indent=4)"' \
    'git checkout -- src/core/catalog/models.json'
selected contract-preserved && prove contract-preserved c_contract_preserved "minimumHoldMs key renamed" \
    'sed -i "s/\"minimumHoldMs\"/\"minHoldMs\"/g" src/platform/Settings.cpp' \
    'git checkout -- src/platform/Settings.cpp'
selected contract-preserved && prove contract-preserved-preview c_contract_preserved "--preview option removed" \
    'sed -i "s/QStringLiteral(\"preview\")/QStringLiteral(\"preview-x\")/" src/main.cpp && rebuild' \
    'git checkout -- src/main.cpp && rebuild'
selected default-shortcuts && prove default-shortcuts c_default_shortcuts "cancel shortcut on by default" \
    'sed -i "s/SURR_GET(\"Shortcut\", \"cancelShortcutEnabled\", false)/SURR_GET(\"Shortcut\", \"cancelShortcutEnabled\", true)/" src/platform/Settings.cpp && rebuild' \
    'git checkout -- src/platform/Settings.cpp && rebuild'
selected no-secrets && prove no-secrets c_no_secrets "sample key pasted into a test" \
    'printf "// example\nconst char *k = \"gsk_%s\";\n" "$(head -c 64 /dev/urandom | base64 | tr -dc A-Za-z0-9 | head -c 52)" > tests/SampleKey.cpp' \
    'rm -f tests/SampleKey.cpp'
selected qml && prove qml c_qml "nonexistent import in a page" \
    'sed -i "1i import Does.Not.Exist" src/qml/pages/PageApp.qml' \
    'git checkout -- src/qml/pages/PageApp.qml'
selected history && prove history c_history "database created with the default permission" \
    'sed -i "s/kFile0600)/QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther)/g" src/store/HistoryStore.cpp && rebuild' \
    'git checkout -- src/store/HistoryStore.cpp && rebuild'
selected layers && prove layers-store c_layers "surr_store using QGuiApplication" \
    'sed -i "s/target_link_libraries(surr_store PUBLIC Qt6::Core Qt6::Sql)/target_link_libraries(surr_store PUBLIC Qt6::Core Qt6::Sql Qt6::Gui)/" src/CMakeLists.txt \
     && sed -i "0,/^namespace surr {/s//#include <QGuiApplication>\nnamespace surr {\nQString planted() { return QGuiApplication::platformName(); }/" src/store/HistoryStore.cpp && rebuild' \
    'git checkout -- src/CMakeLists.txt src/store/HistoryStore.cpp && rebuild'
selected clean-log && prove clean-log c_clean_log "history final text in a log" \
    'printf "\nvoid planted(const surr::HistoryEntry &e) { qCInfo(SURR_STORE) << e.finalText; }\n" >> src/store/HistoryStore.cpp' \
    'git checkout -- src/store/HistoryStore.cpp'
selected colors && prove colors c_colors "loose hex color in a component" \
    'sed -i "0,/^    id: card$/s//    id: card\n    property color planted: \"#123456\"/" src/qml/components/Card.qml' \
    'git checkout -- src/qml/components/Card.qml'
selected colors && prove colors-rgba c_colors "loose Qt.rgba in a page" \
    'sed -i "0,/^    id: page$/s//    id: page\n    property color planted: Qt.rgba(1, 0, 0, 1)/" src/qml/pages/PageApp.qml' \
    'git checkout -- src/qml/pages/PageApp.qml'

selected app-name && prove app-name c_app_name "name and domain set only after the QApplication" \
    'awk "/^    QApplication app\\(argc, argv\\);/{vista=1} !(!vista && /^    QCoreApplication::set(ApplicationName|OrganizationDomain)\\(/)" src/main.cpp > "$TMP/main.cpp" && cp "$TMP/main.cpp" src/main.cpp' \
    'git checkout -- src/main.cpp'
selected icon && prove icon c_icon "22 px icon SVG edited by hand, off the grid" \
    'sed -i "s/<rect x=\"9\" y=\"5\" width=\"4\"/<rect x=\"8.5\" y=\"5\" width=\"4\"/" data/icons/22x22/br.com.cepify.Surr.svg' \
    'git checkout -- data/icons'
selected install && prove install-icons c_install "per-size icons missing from the installation" \
    'sed -i "/^foreach(_surr_icon_size/,/^endforeach()/d" data/CMakeLists.txt && rm -f "$PREFIX"/share/icons/hicolor/*x*/apps/br.com.cepify.Surr.svg && rebuild' \
    'git checkout -- data/CMakeLists.txt && rebuild'
selected helper-isolated && prove helper-isolated c_helper_isolated "Qt6::Network linked and used in the root helper" \
    'sed -i "s/target_link_libraries(surr_update_helper_core PUBLIC Qt6::Core)/target_link_libraries(surr_update_helper_core PUBLIC Qt6::Core Qt6::Network)/" helper/CMakeLists.txt \
     && sed -i "0,/^int main/s//#include <QNetworkAccessManager>\nstatic QNetworkAccessManager *kPlanted = nullptr;\nstatic auto kUsed = [] { return QNetworkAccessManager().supportedSchemes(); }();\nint main/" helper/main.cpp && rebuild' \
    'git checkout -- helper/CMakeLists.txt helper/main.cpp && rebuild'
selected helper-isolated && prove helper-isolated-src c_helper_isolated "daemon code compiled into the root helper" \
    'sed -i "s|    \${CMAKE_SOURCE_DIR}/src/core/ReleaseManifest.cpp|    \${CMAKE_SOURCE_DIR}/src/core/ReleaseManifest.cpp\n    \${CMAKE_SOURCE_DIR}/src/core/TextReplacer.cpp|" helper/CMakeLists.txt' \
    'git checkout -- helper/CMakeLists.txt'
selected update && prove update-key c_update "list fingerprint different from the keyring's" \
    'sed -i "s/^5/6/" data/keys/updates.fpr' \
    'git checkout -- data/keys/updates.fpr'
selected update && prove update-address c_update "releases address of a test package" \
    'sed -i "s|https://github.com/DanielFreitasDev/surr/releases|http://127.0.0.1:8000/releases|" cmake/SurrUpdate.cmake' \
    'git checkout -- cmake/SurrUpdate.cmake'
selected update && prove update-polkit c_update "polkit letting the helper run without a password" \
    'sed -i "s|<allow_active>auth_admin_keep</allow_active>|<allow_active>yes</allow_active>|" data/br.com.cepify.surr.atualizar.policy.in && rebuild' \
    'git checkout -- data/br.com.cepify.surr.atualizar.policy.in && rebuild'
selected update && prove update-postinst c_update "postinst without the daemon-reload" \
    'sed -i "/systemctl --system daemon-reload/d" debian/surr.postinst' \
    'git checkout -- debian/surr.postinst'
selected update && prove update-promotion c_update "workflow that does not promote the release" \
    'sed -i "/gh release edit \"\$RELEASE_TAG\"/d" .github/workflows/deb-package.yml' \
    'git checkout -- .github/workflows/deb-package.yml'
selected update && prove update-order c_update "release promoted before attaching the files" \
    'sed -i "s|gh release upload \"\$RELEASE_TAG\"|gh release edit \"\$RELEASE_TAG\" --prerelease=false --latest\n          &|" .github/workflows/deb-package.yml' \
    'git checkout -- .github/workflows/deb-package.yml'

selected i18n && prove i18n-qml c_i18n "hard-coded accented text in a QML page" \
    'sed -i "0,/^    id: page$/s//    id: page\n    text: \"Configuração\"/" src/qml/pages/PageApp.qml' \
    'git checkout -- src/qml/pages/PageApp.qml'
selected i18n && prove i18n-catalog c_i18n "new i18n() string with no catalog entry" \
    'printf "\nvoid planted() { i18n(\"Planted string with no translation\"); }\n" >> src/store/HistoryStore.cpp' \
    'git checkout -- src/store/HistoryStore.cpp'

echo
echo "| Check | Planted defect | rc on the real code | rc with the defect | rc undone | knows how to go red |"
echo "|---|---|---|---|---|---|"
printf '%s\n' "${RESULTS[@]}"
for r in "${RESULTS[@]}"; do
    case "$r" in *"| NO |") exit 1 ;; esac
done
exit 0
