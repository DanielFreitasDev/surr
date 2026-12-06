#!/usr/bin/env bash
#
# verify.sh — decides on its own whether surr meets the ACCEPTANCE.md contract.
#
# Exits 0 only if ALL checks pass. A red check does not abort the others: the
# output always shows the whole list.
#
# The 26 checks, in order: build, install, tests, layers, no-x11, no-blocking,
# clean-log, qml-enum, desktop-exec, desktop-valid, metainfo-valid,
# binary-starts, catalog, engine, engine-isolated, contract-preserved,
# default-shortcuts, no-secrets, qml, history, colors, app-name, icon,
# helper-isolated, update, i18n.
#
# It does not change the project, the installation in ~/.local or
# ~/.config/surrrc. The build and the test installation happen in a temporary
# directory that is deleted at the end.
#
# It does not use the network: no API key is read, no call is made. That is
# deliberate — see "Accepted limitations" in ACCEPTANCE.md.

set -u -o pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT" || exit 2

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

BUILD="$TMP/build"
PREFIX="$TMP/prefix"

TOTAL=0
PASSED=0
FAILED_LIST=()

# ---------------------------------------------------------------------------
# Engine: each check is a function that exits 0 (green) or != 0 (red).
# The function's output is only printed when it fails — green stays quiet.
# ---------------------------------------------------------------------------
check() {
    local name="$1" description="$2" fn="$3"
    TOTAL=$((TOTAL + 1))
    local output rc
    output="$("$fn" 2>&1)"
    rc=$?
    if [ "$rc" -eq 0 ]; then
        PASSED=$((PASSED + 1))
        printf '  \033[32m✔\033[0m %-18s %s\n' "$name" "$description"
    else
        FAILED_LIST+=("$name")
        printf '  \033[31m✘\033[0m %-18s %s\n' "$name" "$description"
        printf '%s\n' "$output" | sed 's/^/        │ /'
    fi
}

# Checks that depend on build artifacts turn red, they are not skipped.
#
# The marker is a file, not a variable: check() runs each function inside
# $(...), that is, in a subshell — a variable set in there would not come back.
require_build() {
    if [ ! -f "$TMP/build-ok" ]; then
        echo "depends on the 'build' check, which failed"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 1. build — compiles from scratch, in Release, with Ninja.
# ---------------------------------------------------------------------------
c_build() {
    cmake -S "$ROOT" -B "$BUILD" -G Ninja \
          -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX="$PREFIX" >"$TMP/cmake.log" 2>&1 || {
        tail -30 "$TMP/cmake.log"; return 1; }
    cmake --build "$BUILD" >"$TMP/build.log" 2>&1 || {
        tail -40 "$TMP/build.log"; return 1; }
    touch "$TMP/build-ok"
}

# ---------------------------------------------------------------------------
# 2. install — the install produces the artifacts the portal and Plasma need
#    to find. Without the installed .desktop, Registry.Register fails and the
#    paste permission ends up under the wrong app-id.
# ---------------------------------------------------------------------------
c_install() {
    require_build || return 1
    cmake --install "$BUILD" >"$TMP/install.log" 2>&1 || {
        tail -20 "$TMP/install.log"; return 1; }
    local missing=()
    local expected=(
        "$PREFIX/bin/surr"
        "$PREFIX/share/applications/br.com.cepify.Surr.desktop"
        "$PREFIX/share/metainfo/br.com.cepify.Surr.metainfo.xml"
        "$PREFIX/share/icons/hicolor/scalable/apps/br.com.cepify.Surr.svg"
        "$PREFIX/share/icons/hicolor/16x16/apps/br.com.cepify.Surr.svg"
        "$PREFIX/share/icons/hicolor/22x22/apps/br.com.cepify.Surr.svg"
        "$PREFIX/share/icons/hicolor/24x24/apps/br.com.cepify.Surr.svg"
        "$PREFIX/share/icons/hicolor/32x32/apps/br.com.cepify.Surr.svg"
        "$PREFIX/share/knotifications6/surr.notifyrc"
    )
    local f
    for f in "${expected[@]}"; do
        [ -e "$f" ] || missing+=("${f#"$PREFIX"/}")
    done
    if [ ${#missing[@]} -gt 0 ]; then
        printf 'not installed: %s\n' "${missing[@]}"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 3. tests — the whole ctest suite.
#
#    offscreen because the `settings` test links surr_platform, which pulls in
#    Qt6::Gui: without a QPA plugin it aborts before the first case.
#    It runs AFTER the install on purpose: only then does ECM's `appstreamtest`
#    find install_manifest.txt and really validate, instead of printing
#    "Not installed yet, skipping" and passing without looking at anything.
# ---------------------------------------------------------------------------
c_tests() {
    require_build || return 1
    QT_QPA_PLATFORM=offscreen ctest --test-dir "$BUILD" --output-on-failure \
        >"$TMP/ctest.log" 2>&1 || { tail -40 "$TMP/ctest.log"; return 1; }
    grep -q "100% tests passed" "$TMP/ctest.log" || {
        tail -20 "$TMP/ctest.log"; return 1; }
}

# ---------------------------------------------------------------------------
# 4. layers — surr_core must not drag in DBus, GUI, Quick, Multimedia,
#    KConfig or KWallet. This boundary is what keeps the suite running
#    without a graphical session; it is checked on the undefined symbols of
#    the .a, not in CMakeLists, because what counts is what the linker will
#    demand.
# ---------------------------------------------------------------------------
c_layers() {
    require_build || return 1
    local lib="$BUILD/lib/libsurr_core.a"
    [ -f "$lib" ] || { echo "$lib not found"; return 1; }
    local dirt
    dirt="$(nm --undefined-only -C "$lib" 2>/dev/null \
        | grep -oE '\b(QDBus|QGuiApplication|QQuick|QQml|QAudio|QMediaDevices|KConfig|KWallet|LayerShell)[A-Za-z]*' \
        | sort -u)"
    if [ -n "$dirt" ]; then
        echo "surr_core depends on forbidden symbols:"
        printf '%s\n' "$dirt"
        return 1
    fi
    # Since 0.2: surr_store (the history) also talks only to Core and Sql. That
    # is what lets the database test run without a session and lets any surr
    # process open the history.
    local store="$BUILD/lib/libsurr_store.a"
    [ -f "$store" ] || { echo "$store not found"; return 1; }
    dirt="$(nm --undefined-only -C "$store" 2>/dev/null \
        | grep -oE '\b(QDBus|QGuiApplication|QQuick|QQml|QAudio|QMediaDevices|QNetwork|KConfig|KWallet|LayerShell)[A-Za-z]*' \
        | sort -u)"
    if [ -n "$dirt" ]; then
        echo "surr_store depends on forbidden symbols:"
        printf '%s\n' "$dirt"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 5. no-x11 — X11 tooling fails SILENTLY on Plasma 6's Wayland. No error, no
#    exception: the paste just does not happen. It is the trap that motivated
#    the whole project, and the one a future session is most likely to
#    reintroduce "to fix the paste".
# ---------------------------------------------------------------------------
c_no_x11() {
    local found
    found="$(grep -rniE 'xdotool|XTestFake|/dev/uinput|ydotool' src/ tools/ || true)"
    if [ -n "$found" ]; then
        echo "X11 tooling reintroduced:"
        printf '%s\n' "$found"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 6. no-blocking — a nested event loop on the main thread reorders the
#    portal's Activated/Deactivated signals, which breaks push-to-talk.
#    The single deliberate exception: main.cpp's Registry.Register, which has
#    to finish before any other conversation with the portal.
# ---------------------------------------------------------------------------
c_no_blocking() {
    local errors=""
    local loops
    loops="$(grep -rnE 'QEventLoop|waitForFinished' src/ || true)"
    [ -n "$loops" ] && errors+="nested event loop / blocking wait:"$'\n'"$loops"$'\n'

    local blocks
    blocks="$(grep -rn 'QDBus::Block' src/ || true)"
    local n
    n="$(printf '%s' "$blocks" | grep -c . )"
    if [ "$n" -ne 1 ] || ! printf '%s' "$blocks" | grep -q '^src/main\.cpp:'; then
        errors+="expected exactly 1 blocking D-Bus call, in src/main.cpp; found $n:"$'\n'"$blocks"$'\n'
    fi

    if [ -n "$errors" ]; then
        printf '%s' "$errors"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 7. clean-log — no qCDebug/qCInfo/qCWarning/qCCritical may carry the value
#    of a key, of a restore token or of the dictated text. Size, duration and
#    code are still allowed.
# ---------------------------------------------------------------------------
c_clean_log() {
    command -v python3 >/dev/null || { echo "python3 not found"; return 1; }
    python3 - src <<'PYEOF'
import pathlib, re, sys

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "src")

FORBIDDEN = re.compile(
    r"\b(apikey|api_key|restoretoken|restore_token|token|secret|password"
    r"|text|plaintext|transcript\w*|samples|pcm|payload"
    # Since 0.2: prompt, LLM response and history text.
    r"|prompt\w*|rawtext|finaltext|content|completion|reasoning|entry|entries)\b", re.I)

# .size()/.length()/... reveal a count, not content: strip them first.
ACCESSOR_OK = re.compile(
    r"[A-Za-z_][\w.>\-]*\.(size|length|count|isEmpty|duration|elapsed)\s*\(\s*\)")


def strip_literals_and_comments(txt):
    out, i, n = [], 0, len(txt)
    while i < n:
        c = txt[i]
        if c == '"':
            i += 1
            while i < n and txt[i] != '"':
                i += 2 if txt[i] == '\\' else 1
            i += 1
            out.append('""')
        elif c == "'" and not (i and (txt[i - 1].isalnum() or txt[i - 1] == "_")):
            # 90'000 is a C++ digit separator, not a character literal.
            i += 1
            while i < n and txt[i] != "'":
                i += 2 if txt[i] == '\\' else 1
            i += 1
            out.append("''")
        elif txt.startswith("//", i):
            j = txt.find("\n", i)
            i = n if j < 0 else j
        elif txt.startswith("/*", i):
            j = txt.find("*/", i + 2)
            i = n if j < 0 else j + 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


failures = []
for path in sorted(list(ROOT.rglob("*.cpp")) + list(ROOT.rglob("*.h"))):
    clean = strip_literals_and_comments(
        path.read_text(encoding="utf-8", errors="replace"))
    for m in re.finditer(r"\bqC(?:Debug|Info|Warning|Critical)\s*\(", clean):
        # skip the category argument: qCDebug(SURR_AUDIO) is not a leak.
        i, depth = m.end(), 1
        while i < len(clean) and depth:
            depth += (clean[i] == "(") - (clean[i] == ")")
            i += 1
        end = clean.find(";", i)
        body = ACCESSOR_OK.sub(" ", clean[i:end if end > 0 else len(clean)])
        for hit in FORBIDDEN.findall(body):
            line = clean.count("\n", 0, m.start()) + 1
            failures.append("%s:%d: log carries '%s'" % (path, line, hit))

for f in failures:
    print(f)
sys.exit(1 if failures else 0)
PYEOF
}

# ---------------------------------------------------------------------------
# 8. qml-enum — the project's only boundary without a compiler safety net.
#    The state crosses as a raw integer; reordering the enum raises no error,
#    the capsule just starts showing the wrong state. Since 0.4 the integer
#    becomes a phase in a single place (capsules/CapsuleView.qml), and the
#    styles only read the phase: a style that compares the raw integer fails.
# ---------------------------------------------------------------------------
c_qml_enum() {
    command -v python3 >/dev/null || { echo "python3 not found"; return 1; }
    python3 - . <<'PYEOF'
import pathlib, re, sys

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
h = (root / "src/ui/OverlayController.h").read_text(encoding="utf-8")
q = (root / "src/qml/capsules/CapsuleView.qml").read_text(encoding="utf-8")

m = re.search(r"enum\s+class\s+State\s*\{([^}]*)\}", h)
if not m:
    print("could not find 'enum class State' in src/ui/OverlayController.h")
    sys.exit(1)
cpp = [v.split("=")[0].strip() for v in m.group(1).split(",") if v.strip()]

line = re.search(r"//\s*((?:\d+\s+\w+\s*(?:·|\|)?\s*)+)", q)
if not line:
    print("could not find the mapping table (// 0 Hidden · 1 …) in CapsuleView.qml")
    sys.exit(1)
qml = re.findall(r"(\d+)\s+(\w+)", line.group(1))

errors = []
if [n for _, n in qml] != cpp:
    errors.append("order differs:\n  C++ = %s\n  QML = %s"
                  % (cpp, [n for _, n in qml]))
if [int(i) for i, _ in qml] != list(range(len(cpp))):
    errors.append("QML indices are not 0..%d: %s"
                  % (len(cpp) - 1, [i for i, _ in qml]))
used = {int(x) for x in re.findall(r"state\s*===\s*(\d+)", q)}
missing = sorted(set(range(len(cpp))) - used)
if missing:
    errors.append("CapsuleView.qml does not handle states %s (%s)"
                  % (missing, [cpp[i] for i in missing]))

# The styles only read the phase: the integer lives in CapsuleView.
for style in sorted((root / "src/qml/capsules").glob("Capsule*.qml")):
    if style.name == "CapsuleView.qml":
        continue
    if re.search(r"\bstate\s*[!=]==?\s*\d", style.read_text(encoding="utf-8")):
        errors.append("%s compares the raw state; read phase (CapsuleStyle.qml)" % style.name)

for e in errors:
    print(e)
sys.exit(1 if errors else 0)
PYEOF
}

# ---------------------------------------------------------------------------
# 9. desktop-exec — the installed .desktop's Exec must be the absolute path of
#    a binary that exists. The portal's PATH (a systemd user service) does not
#    include ~/.local/bin; with a relative Exec, g_desktop_app_info_new()
#    returns NULL and the paste permission is stored under the wrong app-id.
# ---------------------------------------------------------------------------
c_desktop_exec() {
    local dsk="$PREFIX/share/applications/br.com.cepify.Surr.desktop"
    [ -f "$dsk" ] || { echo "not installed: $dsk (did the 'install' check fail?)"; return 1; }
    local exec_val
    exec_val="$(grep -m1 '^Exec=' "$dsk" | cut -d= -f2-)"
    case "$exec_val" in
        /*) ;;
        *) echo "Exec is not an absolute path: '$exec_val'"; return 1 ;;
    esac
    [ -x "$exec_val" ] || { echo "Exec points to something that is not executable: '$exec_val'"; return 1; }
}

# ---------------------------------------------------------------------------
# 10. desktop-valid — the generated .desktop passes the XDG standard's
#     validator.
# ---------------------------------------------------------------------------
c_desktop_valid() {
    command -v desktop-file-validate >/dev/null || {
        echo "desktop-file-validate not found (package desktop-file-utils)"; return 1; }
    local dsk="$PREFIX/share/applications/br.com.cepify.Surr.desktop"
    [ -f "$dsk" ] || { echo "not installed: $dsk (did the 'install' check fail?)"; return 1; }
    desktop-file-validate "$dsk"
}

# ---------------------------------------------------------------------------
# 11. metainfo-valid — validates the REPOSITORY's file, by name.
#     ECM's appstreamtest (which runs inside the 'tests' check) looks at the
#     install_manifest and validates the installed copy; if the manifest does
#     not exist it prints "Not installed yet, skipping" and passes without
#     validating anything. This check cannot be skipped.
# ---------------------------------------------------------------------------
c_metainfo_valid() {
    command -v appstreamcli >/dev/null || {
        echo "appstreamcli not found (package appstream)"; return 1; }
    appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml
}

# ---------------------------------------------------------------------------
# 12. binary-starts — proves the freshly built executable really starts
#     (dynamic linking, KAboutData, i18n) and still offers the two options the
#     README documents.
# ---------------------------------------------------------------------------
c_binary_starts() {
    require_build || return 1
    local bin="$BUILD/bin/surr"
    [ -x "$bin" ] || { echo "$bin not found"; return 1; }
    local output rc
    output="$(QT_QPA_PLATFORM=offscreen timeout 20 "$bin" --help 2>&1)"
    rc=$?
    [ "$rc" -eq 0 ] || { echo "surr --help exited $rc:"; printf '%s\n' "$output"; return 1; }
    printf '%s' "$output" | grep -q -- '--settings' || { echo "--help does not list --settings"; return 1; }
    printf '%s' "$output" | grep -q -- '--preview'  || { echo "--help does not list --preview";  return 1; }
}


# ---------------------------------------------------------------------------
# 13. catalog — every model in the built-in catalog has an HTTPS address on an
#     allowed host, a pinned revision (40-hex commit), a size and a 64-hex
#     SHA-256. It is what stops surr from downloading something that changes
#     underneath it or from an arbitrary host. Read from the repository's
#     JSON, without the network. Since 0.6 it also covers the post-processing
#     models, which additionally need a name Ollama accepts and a recipe made
#     only of plain words (the whole recipe goes to /api/create).
#     The copy on the project's account records the origin (`origin`) with a
#     pinned revision.
# ---------------------------------------------------------------------------
c_catalog() {
    command -v python3 >/dev/null || { echo "python3 not found"; return 1; }
    python3 - src/core/catalog/models.json <<'PYEOF'
import json, re, sys
from urllib.parse import urlparse
doc = json.load(open(sys.argv[1], encoding="utf-8"))
hosts = set(doc.get("hosts", [])) | {"huggingface.co", "hf.co"}
errors = []
models = doc.get("models", [])
if not models:
    errors.append("catalog has no models")
ids = [m.get("id") for m in models]
if len(set(ids)) != len(ids):
    errors.append("duplicate id")
if sum(1 for m in models if m.get("default")) != 1:
    errors.append("needs exactly one default model")
post = doc.get("postProcessModels", [])
post_ids = [m.get("id") for m in post]
if len(set(post_ids)) != len(post_ids):
    errors.append("duplicate id in the post-processing models")
for m in post:
    q = m.get("id", "?")
    if not re.fullmatch(r"[a-z0-9][a-z0-9._-]*(:[a-z0-9][a-z0-9._-]*)?", m.get("ollamaName", "")):
        errors.append("%s: invalid Ollama name" % q)
    recipe = m.get("ollama", {})
    if not all(re.fullmatch(r"[a-z0-9._-]*", recipe.get(k, "")) for k in ("renderer", "parser")):
        errors.append("%s: invalid renderer or parser" % q)
for m in models + post:
    q = m.get("id", "?")
    url = "https://huggingface.co/%s/resolve/%s/%s" % (m.get("repository"), m.get("revision"), m.get("file"))
    u = urlparse(url)
    if u.scheme != "https" or not any(u.hostname == h or u.hostname.endswith("." + h) for h in hosts):
        errors.append("%s: address is not HTTPS or not on an allowed host" % q)
    if not re.fullmatch(r"[0-9a-f]{40}", m.get("revision", "")):
        errors.append("%s: revision is not a pinned 40-hex commit" % q)
    if not re.fullmatch(r"[0-9a-f]{64}", m.get("sha256", "")):
        errors.append("%s: malformed SHA-256" % q)
    if not isinstance(m.get("bytes"), int) or m["bytes"] <= 0:
        errors.append("%s: missing size" % q)
    f = m.get("file", "")
    if "/" in f or ".." in f or f.startswith(".") or not f.endswith(".gguf"):
        errors.append("%s: unsafe file name" % q)
    if not m.get("license"):
        errors.append("%s: missing license" % q)
    # 0.6: the copy records where it came from (repository and pinned
    # revision), for the attribution and to redo the copy
    # (tools/hf-mirror/mirror.py).
    o = m.get("origin")
    if o is not None and (not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", o.get("repository", ""))
                          or not re.fullmatch(r"[0-9a-f]{40}", o.get("revision", ""))):
        errors.append("%s: origin without a repository or without a pinned revision" % q)
for h in hosts:
    if "/" in h or ":" in h:
        errors.append("malformed host: %s" % h)
for e in errors:
    print(e)
sys.exit(1 if errors else 0)
PYEOF
}


# ---------------------------------------------------------------------------
# 14. engine — the installed surr-engine starts and the built-in VAD tells
#     speech from silence: zero segments in the generated silence and noise,
#     at least one in the speech clip. The VAD model has to be IN THE
#     INSTALLATION, with the repository's SHA; the engine receives the
#     installed path explicitly.
# ---------------------------------------------------------------------------
c_engine() {
    require_build || return 1
    local eng vad
    eng="$(find "$PREFIX" -type f -name surr-engine -perm -u+x | head -1)"
    [ -n "$eng" ] || { echo "surr-engine not installed in $PREFIX"; return 1; }
    vad="$PREFIX/share/surr/models/silero-vad-v6.2-F32.gguf"
    [ -f "$vad" ] || { echo "VAD model not installed: ${vad#"$PREFIX"/}"; return 1; }
    local expected actual
    expected="$(sha256sum data/models/silero-vad-v6.2-F32.gguf | cut -d' ' -f1)"
    actual="$(sha256sum "$vad" | cut -d' ' -f1)"
    [ "$expected" = "$actual" ] || { echo "installed VAD model differs from the repository's"; return 1; }
    local output rc
    output="$(timeout 60 "$eng" --accelerator cpu --vad-model "$vad" \
        --selftest tests/fixtures/audio/fleurs-ptbr-1.wav 2>&1)"
    rc=$?
    printf '%s' "$output" | grep -q '^selftest OK$' && [ "$rc" -eq 0 ] || {
        echo "engine selftest failed (rc=$rc):"; printf '%s\n' "$output" | tail -8; return 1; }
}

# ---------------------------------------------------------------------------
# 15. engine-isolated — the engine lives outside src/ (its own CMake project,
#     without the KDE flags on third-party code) and links neither GUI nor
#     D-Bus: a driver crash kills only it, and it runs without a session.
# ---------------------------------------------------------------------------
c_engine_isolated() {
    require_build || return 1
    [ -f engine/CMakeLists.txt ] && [ -f engine/main.cpp ] || { echo "engine/ does not exist"; return 1; }
    local outside
    outside="$(grep -rlE 'transcribe\.h|transcribe_' src/ 2>/dev/null || true)"
    [ -z "$outside" ] || { echo "engine code inside src/:"; printf '%s\n' "$outside"; return 1; }
    local eng="$BUILD/bin/surr-engine"
    [ -x "$eng" ] || { echo "$eng not found"; return 1; }
    local libs
    libs="$(ldd "$eng" | grep -oE 'lib(Qt6(Gui|Widgets|Quick|Qml|DBus|Multimedia|Network)|dbus-1|KF6[A-Za-z]+)\.so[^ ]*' | sort -u)"
    [ -z "$libs" ] || { echo "surr-engine links what it should not:"; printf '%s\n' "$libs"; return 1; }
}

# ---------------------------------------------------------------------------
# 16. contract-preserved — nothing 0.1.0 promised has gone away: surrrc keys
#     with the same default, command-line options (also in the new binary's
#     --help), D-Bus methods and test cases; and the two test files the plan
#     says to keep untouched. After a deliberate edit of those two files, the
#     pinned hashes are re-snapshotted with
#     `python3 tools/contract/contract.py refresh-hashes tests/contract/0.1.0.json`.
# ---------------------------------------------------------------------------
c_contract_preserved() {
    require_build || return 1
    command -v python3 >/dev/null || { echo "python3 not found"; return 1; }
    QT_QPA_PLATFORM=offscreen python3 tools/contract/contract.py check \
        tests/contract/0.1.0.json "$BUILD/bin/surr"
}

# ---------------------------------------------------------------------------
# 17. default-shortcuts — with the optional shortcuts off (the default of an
#     empty surrrc), the list sent to the portal is exactly 0.1.0's. One extra
#     shortcut would make KDE open a dialog on update.
# ---------------------------------------------------------------------------
c_default_shortcuts() {
    require_build || return 1
    local t
    t="$(find "$BUILD" -type f -name shortcutlist -perm -u+x | head -1)"
    [ -n "$t" ] || { echo "shortcutlist test not built"; return 1; }
    local output
    output="$(QT_QPA_PLATFORM=offscreen timeout 60 "$t" defaultListIsTheOneFrom010 freshSettingsGiveThe010List 2>&1)" || {
        printf '%s\n' "$output" | grep -E 'FAIL|Actual|Expected|Loc' ; return 1; }
}

# ---------------------------------------------------------------------------
# 18. no-secrets — the repository is public. No API key, private key, path
#     with a user name, address of the user's own server (read from their
#     surrrc, if it exists, and never printed), nor model, recording or
#     database outside the declared exceptions.
#     It looks at what is versioned and at what would enter the next commit.
# ---------------------------------------------------------------------------
c_no_secrets() {
    command -v python3 >/dev/null || { echo "python3 not found"; return 1; }
    local host=""
    if [ -f "$HOME/.config/surrrc" ]; then
        host="$(sed -n 's/^cepifyBaseUrl=//p' "$HOME/.config/surrrc" | head -1 \
                | python3 -c 'import sys,urllib.parse; u=sys.stdin.read().strip(); print(urllib.parse.urlparse(u).hostname or "")')"
    fi
    git ls-files -co --exclude-standard -z | SURR_HOST="$host" python3 -c '
import os, re, sys
files = [a for a in sys.stdin.buffer.read().decode("utf-8", "replace").split("\0") if a]
KEYS = re.compile(
    r"(gsk_[A-Za-z0-9]{40,}|sk-ant-[A-Za-z0-9_\-]{40,}|sk-(?:proj-)?[A-Za-z0-9_\-]{40,}|hf_[A-Za-z0-9]{30,}"
    r"|AIza[0-9A-Za-z_\-]{35}|xai-[A-Za-z0-9]{40,}|-----BEGIN [A-Z ]*PRIVATE KEY-----)")
HOME_PATH = re.compile(r"/home/[a-z_][a-z0-9_\-]*/")
host = os.environ.get("SURR_HOST", "")
# Loopback (the computer itself) does not identify anyone and shows up on
# purpose in the proxy tests.
try:
    import ipaddress
    if ipaddress.ip_address(host).is_loopback:
        host = ""
except ValueError:
    if host in ("localhost", "localhost.localdomain"):
        host = ""
BINARIES_OK = {"data/models/silero-vad-v6.2-F32.gguf"}
errors = []
for a in files:
    lower = a.lower()
    if lower.endswith(".gguf") and a not in BINARIES_OK:
        errors.append("%s: versioned model" % a)
    if re.search(r"\.sqlite3?(-wal|-shm)?$|\.db$", lower):
        errors.append("%s: versioned database" % a)
    if lower.endswith(".wav") and not (a.startswith("tests/fixtures/") or a == "data/clips/sample-ptbr.wav"):
        errors.append("%s: versioned recording" % a)
    if a.startswith("third_party/") or not os.path.isfile(a):
        continue
    try:
        text = open(a, "rb").read().decode("utf-8")
    except (UnicodeDecodeError, OSError):
        continue
    for n, line in enumerate(text.splitlines(), 1):
        if KEYS.search(line):
            errors.append("%s:%d: looks like a key" % (a, n))
        if HOME_PATH.search(line):
            errors.append("%s:%d: path with a user name" % (a, n))
        if host and host in line:
            errors.append("%s:%d: address of the user'"'"'s own server" % (a, n))
for e in errors:
    print(e)
sys.exit(1 if errors else 0)
'
}

# ---------------------------------------------------------------------------
# 19. qml — every QML file passes qmllint (no warning, apart from context
#     property access, which is the pages' design) and every page and every
#     capsule state renders without a warning, in both themes.
# ---------------------------------------------------------------------------
c_qml() {
    require_build || return 1
    local lint=/usr/lib/qt6/bin/qmllint
    [ -x "$lint" ] || lint="$(command -v qmllint6 || command -v qmllint || true)"
    [ -n "$lint" ] || { echo "qmllint not found"; return 1; }
    "$lint" --unqualified disable -W 0 src/qml/*.qml src/qml/pages/*.qml src/qml/components/*.qml \
        src/qml/capsules/*.qml >"$TMP/qmllint.log" 2>&1 || {
        grep -E '^(Warning|Info|Error)' -A1 "$TMP/qmllint.log" | head -30; return 1; }
    local snap="$BUILD/bin/surr-snapshot" theme
    [ -x "$snap" ] || { echo "$snap not found"; return 1; }
    for theme in light dark; do
        timeout 180 "$snap" "$TMP/snapshots-$theme" --theme "$theme" --samples >"$TMP/snap-$theme.log" 2>&1 || {
            tail -10 "$TMP/snap-$theme.log"; return 1; }
        timeout 120 "$snap" "$TMP/capsule-$theme" --theme "$theme" --capsule >>"$TMP/snap-$theme.log" 2>&1 || {
            tail -10 "$TMP/snap-$theme.log"; return 1; }
    done
}

# ---------------------------------------------------------------------------
# 20. history — the database is born from scratch with 0600 permission (folder
#     0700), migrates from version 0, opens read-only when it is from a future
#     version, and the search never becomes SQL. Runs HistoryStoreTest's cases
#     by name.
# ---------------------------------------------------------------------------
c_history() {
    require_build || return 1
    local t
    t="$(find "$BUILD" -type f -name historystore -perm -u+x | head -1)"
    [ -n "$t" ] || { echo "historystore test not built"; return 1; }
    local output
    output="$(timeout 120 "$t" createsFromScratchWithPrivatePermissions migratesAnEmptyVersionZeroDatabase \
        futureSchemaIsOpenedReadOnlyWithoutDamage searchTextIsNeverSqlOrFtsSyntax \
        adoptRecordingIsPrivateAndRemoveDeletesIt 2>&1)" || {
        printf '%s\n' "$output" | grep -E 'FAIL|Actual|Expected|Loc'; return 1; }
}

# ---------------------------------------------------------------------------
# 21. colors — no loose color in the window: every page and component color is
#     a Brand.js token, where the contrast is measured (tools/design/
#     tokens.py) and the light/dark pair lives together. The exception is a
#     color that is not a design choice (the picker's HSV plane, the window
#     mask): it carries a "fixed color:" comment with the reason, on the line
#     or the one above.
#     The capsule styles have their own tokens file and are left out.
# ---------------------------------------------------------------------------
c_colors() {
    local found
    found="$(awk '
        FNR == 1 { prev = "" }
        /"#[0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f]*"|Qt\.rgba\(|"(white|black|red|green|blue|gray|grey|yellow|orange|purple|pink|cyan|magenta)"/ {
            if ($0 !~ /fixed color:/ && prev !~ /fixed color:/) printf "%s:%d:%s\n", FILENAME, FNR, $0
        }
        { prev = $0 }
    ' src/qml/*.qml src/qml/components/*.qml src/qml/pages/*.qml)"
    [ -z "$found" ] || {
        echo "color outside Brand.js (use a token, or explain with // fixed color: …):"
        printf '%s\n' "$found" | head -20
        return 1
    }
}

# ---------------------------------------------------------------------------
# 22. app-name — the Plasma theme is born with the QApplication and opens the
#     application's main configuration under the name it has at that moment.
#     A name changed afterwards leaves Kirigami reading another configuration,
#     which nobody re-reads when the color scheme changes: the window stayed
#     on the old theme
#     (docs/learning/bug-window-ignored-live-theme-change.md). The
#     transcription and control branches create their own QCoreApplication,
#     which resets the count.
# ---------------------------------------------------------------------------
c_app_name() {
    awk '
        /QCoreApplication app\(argc, argv\);/ { name = 0; domain = 0 }
        /QCoreApplication::setApplicationName\(QStringLiteral\("Surr"\)\);/ { name = 1 }
        /QCoreApplication::setOrganizationDomain\(QStringLiteral\("cepify.com.br"\)\);/ { domain = 1 }
        /QApplication app\(argc, argv\);/ {
            seen = 1
            if (!name || !domain) {
                printf "src/main.cpp:%d: the QApplication is born before the name (Surr) and the domain are the final ones\n", FNR
                err = 1
            }
            exit
        }
        END {
            if (!seen) { print "src/main.cpp: QApplication app(argc, argv); not found"; err = 1 }
            exit err
        }
    ' src/main.cpp
}

# ---------------------------------------------------------------------------
# 23. icon — the app icon is what tools/design/icon.py generates: one drawing
#     per size Plasma asks for, with every straight edge on a whole pixel (the
#     generator checks), and the 48 scalable one. A hand-edited SVG falls off
#     the grid, and the microphone blurs again at small sizes.
# ---------------------------------------------------------------------------
c_icon() {
    local generated
    generated="$(mktemp -d "$TMP/icon.XXXXXX")" || return 1
    python3 -I tools/design/icon.py "$generated" || return 1
    diff -r "$generated" data/icons || {
        echo "data/icons differs from the generator: python3 -I tools/design/icon.py data/icons"
        return 1
    }
}

# ---------------------------------------------------------------------------
# 24. helper-isolated — the update's root helper (0.9) lives in helper/ and
#     links only Qt6::Core: no network, D-Bus, UI or KDE running as root. Of
#     surr's code, only the release format (ReleaseManifest.cpp), which the
#     daemon compiles identically.
# ---------------------------------------------------------------------------
c_helper_isolated() {
    require_build || return 1
    [ -f helper/CMakeLists.txt ] && [ -f helper/main.cpp ] || { echo "helper/ does not exist"; return 1; }
    local bin="$BUILD/bin/surr-update-helper"
    [ -x "$bin" ] || { echo "$bin not found"; return 1; }
    local libs
    libs="$(ldd "$bin" | grep -oE 'lib(Qt6(Gui|Widgets|Quick|Qml|DBus|Multimedia|Network|Sql)|dbus-1|KF6[A-Za-z]+)\.so[^ ]*' | sort -u)"
    [ -z "$libs" ] || { echo "the root helper links what it should not:"; printf '%s\n' "$libs"; return 1; }
    local from_src
    from_src="$(grep -oE '\$\{CMAKE_SOURCE_DIR\}/src/[^ )]+\.cpp' helper/CMakeLists.txt | grep -v '/src/core/ReleaseManifest\.cpp$' || true)"
    [ -z "$from_src" ] || { echo "the helper compiles surr code beyond the release format:"; printf '%s\n' "$from_src"; return 1; }
}

# ---------------------------------------------------------------------------
# 25. update — the update's trust anchors (0.9) agree: the keyring and the
#     fingerprint list name the same key; the releases address is the
#     project's, over https (a test package swaps it in a copy, never in a
#     commit); the polkit policy and the boot unit point to the installed
#     helper, and the policy asks for the administrator password; the public
#     key is installed where the binary looks for it.
# ---------------------------------------------------------------------------
c_update() {
    require_build || return 1
    command -v gpg >/dev/null || { echo "gpg not found"; return 1; }
    local home in_keyring in_list
    home="$(mktemp -d "$TMP/gnupg.XXXXXX")" || return 1
    chmod 700 "$home"
    in_keyring="$(GNUPGHOME="$home" gpg --batch --with-colons --show-keys data/keys/updates.gpg 2>/dev/null \
        | awk -F: '/^fpr:/ {print $10}' | sort)"
    in_list="$(grep -E '^[0-9A-F]+$' data/keys/updates.fpr | sort)"
    if [ -z "$in_list" ] || [ "$in_keyring" != "$in_list" ]; then
        echo "data/keys: the keyring and the fingerprint list do not name the same key"
        echo "  keyring: ${in_keyring:-nothing}"
        echo "  list:    ${in_list:-nothing}"
        return 1
    fi
    grep -Fxq 'set(SURR_UPDATE_RELEASES_URL "https://github.com/DanielFreitasDev/surr/releases")' cmake/SurrUpdate.cmake \
        || { echo "the releases address (cmake/SurrUpdate.cmake) is not the project's, over https"; return 1; }
    local helper policy unit
    helper="$(find "$PREFIX" -type f -name surr-update-helper | head -1)"
    policy="$PREFIX/share/polkit-1/actions/br.com.cepify.surr.atualizar.policy"
    unit="$PREFIX/lib/systemd/system/surr-atualizacao-recuperar.service"
    [ -x "$helper" ] || { echo "the helper was not installed"; return 1; }
    [ -f "$policy" ] && [ -f "$unit" ] || { echo "the installed polkit policy or boot unit is missing"; return 1; }
    grep -Fq "<annotate key=\"org.freedesktop.policykit.exec.path\">$helper</annotate>" "$policy" \
        || { echo "the polkit policy does not point to $helper"; return 1; }
    grep -Fq '<allow_active>auth_admin_keep</allow_active>' "$policy" \
        || { echo "the policy does not ask for the administrator password in the active session"; return 1; }
    if grep -Eq '<allow_(any|inactive|active)>(yes|auth_self[a-z_]*)</allow' "$policy"; then
        echo "the policy lets the helper run without the administrator password"
        return 1
    fi
    if [ -f /usr/share/polkit-1/policyconfig-1.dtd ]; then
        xmllint --noout --dtdvalid /usr/share/polkit-1/policyconfig-1.dtd "$policy" || return 1
    fi
    grep -Fxq "ExecStart=$helper recover" "$unit" \
        || { echo "the boot unit does not call $helper recover"; return 1; }
    cmp -s data/keys/updates.gpg "$PREFIX/share/surr/keys/updates.gpg" \
        || { echo "the installed public key differs from data/keys/updates.gpg"; return 1; }
    # dh_installsystemd's --no-start does not reload systemd: the postinst
    # reloads it, otherwise the swapped boot unit stayed stale until boot
    # (0.9.1).
    grep -Fxq '#DEBHELPER#' debian/surr.postinst 2>/dev/null \
        && grep -Eq '^[[:space:]]*systemctl --system daemon-reload' debian/surr.postinst \
        || { echo "debian/surr.postinst does not reload systemd after swapping the boot unit"; return 1; }
    # The release goes out as a pre-release, outside the releases/latest that
    # the surrs query, and the workflow only promotes it after attaching the
    # files and the signatures. Published directly, latest pointed to it 15 to
    # 17 min before the manifest (0.9.2).
    local workflow=.github/workflows/deb-package.yml attach promote
    attach="$(grep -n -F 'gh release upload "$RELEASE_TAG"' "$workflow" | head -1 | cut -d: -f1)"
    promote="$(grep -n -E 'gh release edit "\$RELEASE_TAG" .*--prerelease=false.*--latest' "$workflow" | head -1 | cut -d: -f1)"
    if [ -z "$attach" ] || [ -z "$promote" ] || [ "$promote" -le "$attach" ]; then
        echo "the workflow does not promote the release to latest after attaching the files"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 26. i18n — the interface stays translatable. Two halves:
#     1. the catalogs are complete and in sync with the sources:
#        `tools/i18n/extract.sh --check` fails on a stale po/surr.pot, an
#        untranslated or fuzzy entry, or an obsolete one;
#     2. no QML file assigns a hard-coded Portuguese (accented) string
#        literal straight to a text/title/description/label property: the
#        source language of the interface is English and every text goes
#        through KI18n.i18n*(). A cheap guard, not a parser: it only catches
#        the literal assigned directly (`text: "Configuração"`).
# ---------------------------------------------------------------------------
c_i18n() {
    command -v python3 >/dev/null || { echo "python3 not found"; return 1; }
    local rc=0
    tools/i18n/extract.sh --check || rc=1
    python3 -I - src/qml <<'PYEOF' || rc=1
import pathlib, re, sys

ACCENTED = "áàâãäéèêëíìîïóòôõöúùûüçñÁÀÂÃÄÉÈÊËÍÌÎÏÓÒÔÕÖÚÙÛÜÇÑ"
# A property (declared or not) assigned a string literal with an accented
# letter, at the start of a line or right after "{" or ";".
LITERAL = re.compile(
    r"""(?:^|[{;])\s*(?:property\s+\w+\s+)?(?:text|title|description|label)\s*:\s*"""
    r"""(?:"[^"\n]*[%s][^"\n]*"|'[^'\n]*[%s][^'\n]*')""" % (ACCENTED, ACCENTED))

failures = []
for path in sorted(pathlib.Path(sys.argv[1]).rglob("*.qml")):
    for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        code = re.sub(r"(^|\s)//.*$", "", line)  # drop a trailing line comment
        if "i18n" in code:
            continue
        if LITERAL.search(code):
            failures.append("%s:%d: hard-coded text, use KI18n.i18n(): %s"
                            % (path, n, line.strip()))
for f in failures:
    print(f)
sys.exit(1 if failures else 0)
PYEOF
    return "$rc"
}

# ---------------------------------------------------------------------------

echo "verify.sh — surr"
echo "root:  $ROOT"
echo "build: $TMP (temporary, deleted at the end)"
echo

check build            "builds from scratch, in Release, with Ninja"                 c_build
check install          "installs binary, .desktop, metainfo, icons and notifyrc"     c_install
check tests            "ctest: 100% of the tests pass (offscreen)"                   c_tests
check layers           "surr_core and surr_store without DBus, GUI, Quick, Multimedia…" c_layers
check no-x11           "no xdotool, XTest, uinput or ydotool in the code"            c_no_x11
check no-blocking      "no nested event loop; 1 blocking call, in main"              c_no_blocking
check clean-log        "no log carries a key, token or dictated text"                c_clean_log
check qml-enum         "C++ State and CapsuleView.qml aligned; styles read the phase" c_qml_enum
check desktop-exec     "Exec= is the absolute path of an existing binary"            c_desktop_exec
check desktop-valid    "desktop-file-validate accepts the installed .desktop"        c_desktop_valid
check metainfo-valid   "appstreamcli accepts the repository's metainfo"              c_metainfo_valid
check binary-starts    "surr --help exits 0 and lists --settings and --preview"      c_binary_starts
check catalog          "catalog: HTTPS, allowed host, pinned revision, size, SHA"    c_catalog
check engine           "installed surr-engine starts and the VAD tells speech from silence" c_engine
check engine-isolated  "engine outside src/, without GUI or D-Bus"                   c_engine_isolated
check contract-preserved "nothing from 0.1.0 is gone (keys, options, D-Bus, tests)"  c_contract_preserved
check default-shortcuts "with the optionals off, the portal list is 0.1.0's"         c_default_shortcuts
check no-secrets       "no key, personal path, model, recording or database"         c_no_secrets
check qml              "qmllint clean; pages and capsule render without a warning"   c_qml
check history          "database born 0600, migrates, opens the future read-only"    c_history
check colors           "every window color is a Brand.js token (or fixed, with a reason)" c_colors
check app-name         "app name set before the QApplication (live theme)"           c_app_name
check icon             "app icon is icon.py's, on each size's grid"                  c_icon
check helper-isolated  "update root helper with Qt6::Core only"                      c_helper_isolated
check update           "key, address, polkit, boot unit and publication of the update" c_update
check i18n             "catalogs complete and in sync; no hard-coded UI text in QML" c_i18n

echo
if [ ${#FAILED_LIST[@]} -eq 0 ]; then
    printf '\033[32mPASSED\033[0m — %d of %d checks\n' "$PASSED" "$TOTAL"
    exit 0
fi
printf '\033[31mFAILED\033[0m — %d of %d checks. Red: %s\n' \
       "$PASSED" "$TOTAL" "${FAILED_LIST[*]}"
exit 1
