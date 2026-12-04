#!/usr/bin/env bash
#
# verificar.sh — decide sozinho se o surr cumpre o contrato do ACEITACAO.md.
#
# Sai 0 apenas se TODOS os checks passarem. Um check vermelho não aborta os
# outros: a saída sempre mostra a lista inteira.
#
# Não altera o projeto, nem a instalação em ~/.local, nem ~/.config/surrrc.
# A compilação e a instalação de teste acontecem num diretório temporário que
# é apagado no fim.
#
# Não usa rede: nenhuma chave de API é lida, nenhuma chamada é feita. Isso é
# deliberado — ver "Limitações aceitas" no ACEITACAO.md.

set -u -o pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$RAIZ" || exit 2

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

BUILD="$TMP/build"
PREFIXO="$TMP/prefixo"

TOTAL=0
PASSOU=0
FALHOU_LISTA=()

# ---------------------------------------------------------------------------
# Motor: cada check é uma função que sai 0 (verde) ou != 0 (vermelho).
# A saída da função só é impressa quando ela falha — verde não polui.
# ---------------------------------------------------------------------------
check() {
    local nome="$1" descricao="$2" fn="$3"
    TOTAL=$((TOTAL + 1))
    local saida rc
    saida="$("$fn" 2>&1)"
    rc=$?
    if [ "$rc" -eq 0 ]; then
        PASSOU=$((PASSOU + 1))
        printf '  \033[32m✔\033[0m %-18s %s\n' "$nome" "$descricao"
    else
        FALHOU_LISTA+=("$nome")
        printf '  \033[31m✘\033[0m %-18s %s\n' "$nome" "$descricao"
        printf '%s\n' "$saida" | sed 's/^/        │ /'
    fi
}

# Checks que dependem de artefatos do build ficam vermelhos, não pulados.
#
# O marcador é arquivo, não variável: o check() roda cada função dentro de
# $(...), ou seja, num subshell — uma variável setada lá dentro não voltaria.
exige_build() {
    if [ ! -f "$TMP/build-ok" ]; then
        echo "depende do check 'build', que falhou"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 1. build — compila do zero, em Release, com Ninja.
# ---------------------------------------------------------------------------
c_build() {
    cmake -S "$RAIZ" -B "$BUILD" -G Ninja \
          -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX="$PREFIXO" >"$TMP/cmake.log" 2>&1 || {
        tail -30 "$TMP/cmake.log"; return 1; }
    cmake --build "$BUILD" >"$TMP/build.log" 2>&1 || {
        tail -40 "$TMP/build.log"; return 1; }
    touch "$TMP/build-ok"
}

# ---------------------------------------------------------------------------
# 2. instala — o install produz os cinco artefatos que o portal e o Plasma
#    precisam encontrar. Sem o .desktop instalado, o Registry.Register falha e
#    a permissão de colagem vai parar sob o app-id errado.
# ---------------------------------------------------------------------------
c_instala() {
    exige_build || return 1
    cmake --install "$BUILD" >"$TMP/install.log" 2>&1 || {
        tail -20 "$TMP/install.log"; return 1; }
    local faltando=()
    local esperados=(
        "$PREFIXO/bin/surr"
        "$PREFIXO/share/applications/br.com.cepify.Surr.desktop"
        "$PREFIXO/share/metainfo/br.com.cepify.Surr.metainfo.xml"
        "$PREFIXO/share/icons/hicolor/scalable/apps/br.com.cepify.Surr.svg"
        "$PREFIXO/share/icons/hicolor/16x16/apps/br.com.cepify.Surr.svg"
        "$PREFIXO/share/icons/hicolor/22x22/apps/br.com.cepify.Surr.svg"
        "$PREFIXO/share/icons/hicolor/24x24/apps/br.com.cepify.Surr.svg"
        "$PREFIXO/share/icons/hicolor/32x32/apps/br.com.cepify.Surr.svg"
        "$PREFIXO/share/knotifications6/surr.notifyrc"
    )
    local f
    for f in "${esperados[@]}"; do
        [ -e "$f" ] || faltando+=("${f#"$PREFIXO"/}")
    done
    if [ ${#faltando[@]} -gt 0 ]; then
        printf 'não instalado: %s\n' "${faltando[@]}"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 3. testes — a suíte inteira do ctest.
#
#    offscreen porque o teste `settings` linka surr_platform, que puxa
#    Qt6::Gui: sem plugin QPA ele aborta antes do primeiro caso.
#    Roda DEPOIS do install de propósito: só assim o `appstreamtest` do ECM
#    encontra o install_manifest.txt e valida de verdade, em vez de imprimir
#    "Not installed yet, skipping" e passar sem olhar nada.
# ---------------------------------------------------------------------------
c_testes() {
    exige_build || return 1
    QT_QPA_PLATFORM=offscreen ctest --test-dir "$BUILD" --output-on-failure \
        >"$TMP/ctest.log" 2>&1 || { tail -40 "$TMP/ctest.log"; return 1; }
    grep -q "100% tests passed" "$TMP/ctest.log" || {
        tail -20 "$TMP/ctest.log"; return 1; }
}

# ---------------------------------------------------------------------------
# 4. camadas — surr_core não pode arrastar DBus, GUI, Quick, Multimedia,
#    KConfig ou KWallet. É essa fronteira que mantém a suíte rodando sem
#    sessão gráfica; ela é verificada nos símbolos indefinidos do .a, não no
#    CMakeLists, porque o que vale é o que o linker vai cobrar.
# ---------------------------------------------------------------------------
c_camadas() {
    exige_build || return 1
    local lib="$BUILD/lib/libsurr_core.a"
    [ -f "$lib" ] || { echo "não achei $lib"; return 1; }
    local sujeira
    sujeira="$(nm --undefined-only -C "$lib" 2>/dev/null \
        | grep -oE '\b(QDBus|QGuiApplication|QQuick|QQml|QAudio|QMediaDevices|KConfig|KWallet|LayerShell)[A-Za-z]*' \
        | sort -u)"
    if [ -n "$sujeira" ]; then
        echo "surr_core depende de símbolos proibidos:"
        printf '%s\n' "$sujeira"
        return 1
    fi
    # Desde a 0.2: a surr_store (histórico) também só fala Core e Sql. É o
    # que deixa o teste do banco rodar sem sessão e o histórico ser aberto
    # por qualquer processo do surr.
    local store="$BUILD/lib/libsurr_store.a"
    [ -f "$store" ] || { echo "não achei $store"; return 1; }
    sujeira="$(nm --undefined-only -C "$store" 2>/dev/null \
        | grep -oE '\b(QDBus|QGuiApplication|QQuick|QQml|QAudio|QMediaDevices|QNetwork|KConfig|KWallet|LayerShell)[A-Za-z]*' \
        | sort -u)"
    if [ -n "$sujeira" ]; then
        echo "surr_store depende de símbolos proibidos:"
        printf '%s\n' "$sujeira"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 5. sem-x11 — o ferramental de X11 falha EM SILÊNCIO no Wayland do Plasma 6.
#    Nenhum erro, nenhuma exceção: a colagem só não acontece. É a armadilha
#    que motivou o projeto inteiro, e a que uma sessão futura mais tende a
#    reintroduzir "para consertar a colagem".
# ---------------------------------------------------------------------------
c_sem_x11() {
    local achado
    achado="$(grep -rniE 'xdotool|XTestFake|/dev/uinput|ydotool' src/ tools/ || true)"
    if [ -n "$achado" ]; then
        echo "ferramental de X11 reintroduzido:"
        printf '%s\n' "$achado"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 6. sem-bloqueio — event loop aninhado na thread principal reordena os sinais
#    Activated/Deactivated do portal, ou seja, quebra o push-to-talk.
#    Exceção única e deliberada: o Registry.Register do main.cpp, que precisa
#    terminar antes de qualquer outra conversa com o portal.
# ---------------------------------------------------------------------------
c_sem_bloqueio() {
    local erros=""
    local loops
    loops="$(grep -rnE 'QEventLoop|waitForFinished' src/ || true)"
    [ -n "$loops" ] && erros+="event loop aninhado / espera bloqueante:"$'\n'"$loops"$'\n'

    local blocks
    blocks="$(grep -rn 'QDBus::Block' src/ || true)"
    local n
    n="$(printf '%s' "$blocks" | grep -c . )"
    if [ "$n" -ne 1 ] || ! printf '%s' "$blocks" | grep -q '^src/main\.cpp:'; then
        erros+="esperava exatamente 1 chamada D-Bus bloqueante, no src/main.cpp; achei $n:"$'\n'"$blocks"$'\n'
    fi

    if [ -n "$erros" ]; then
        printf '%s' "$erros"
        return 1
    fi
}

# ---------------------------------------------------------------------------
# 7. log-limpo — nenhum qCDebug/qCInfo/qCWarning/qCCritical pode transmitir o
#    valor de uma chave, de um restore token ou do texto ditado. Tamanho,
#    duração e código continuam permitidos.
# ---------------------------------------------------------------------------
c_log_limpo() {
    command -v python3 >/dev/null || { echo "python3 não encontrado"; return 1; }
    python3 - src <<'PYEOF'
import pathlib, re, sys

RAIZ = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "src")

PROIBIDO = re.compile(
    r"\b(apikey|api_key|restoretoken|restore_token|token|secret|password|senha"
    r"|text|plaintext|transcript\w*|samples|pcm|payload"
    # Desde a 0.2: prompt, resposta do LLM e texto do histórico.
    r"|prompt\w*|rawtext|finaltext|content|completion|reasoning|entry|entries)\b", re.I)

# .size()/.length()/... revelam contagem, não conteúdo: some com eles antes.
ACESSOR_OK = re.compile(
    r"[A-Za-z_][\w.>\-]*\.(size|length|count|isEmpty|duration|elapsed)\s*\(\s*\)")


def sem_literais_e_comentarios(txt):
    fora, i, n = [], 0, len(txt)
    while i < n:
        c = txt[i]
        if c == '"':
            i += 1
            while i < n and txt[i] != '"':
                i += 2 if txt[i] == '\\' else 1
            i += 1
            fora.append('""')
        elif c == "'" and not (i and (txt[i - 1].isalnum() or txt[i - 1] == "_")):
            # 90'000 é separador de dígito do C++, não literal de caractere.
            i += 1
            while i < n and txt[i] != "'":
                i += 2 if txt[i] == '\\' else 1
            i += 1
            fora.append("''")
        elif txt.startswith("//", i):
            j = txt.find("\n", i)
            i = n if j < 0 else j
        elif txt.startswith("/*", i):
            j = txt.find("*/", i + 2)
            i = n if j < 0 else j + 2
        else:
            fora.append(c)
            i += 1
    return "".join(fora)


falhas = []
for arq in sorted(list(RAIZ.rglob("*.cpp")) + list(RAIZ.rglob("*.h"))):
    limpo = sem_literais_e_comentarios(
        arq.read_text(encoding="utf-8", errors="replace"))
    for m in re.finditer(r"\bqC(?:Debug|Info|Warning|Critical)\s*\(", limpo):
        # pula o argumento de categoria: qCDebug(SURR_AUDIO) não é vazamento.
        i, prof = m.end(), 1
        while i < len(limpo) and prof:
            prof += (limpo[i] == "(") - (limpo[i] == ")")
            i += 1
        fim = limpo.find(";", i)
        corpo = ACESSOR_OK.sub(" ", limpo[i:fim if fim > 0 else len(limpo)])
        for achado in PROIBIDO.findall(corpo):
            linha = limpo.count("\n", 0, m.start()) + 1
            falhas.append("%s:%d: log transmite '%s'" % (arq, linha, achado))

for f in falhas:
    print(f)
sys.exit(1 if falhas else 0)
PYEOF
}

# ---------------------------------------------------------------------------
# 8. qml-enum — a única fronteira do projeto sem rede de proteção do
#    compilador. O estado atravessa como inteiro cru; reordenar o enum não
#    gera erro nenhum, a cápsula só passa a mostrar o estado errado. Desde a
#    0.4 o inteiro vira fase num lugar só (capsules/CapsuleView.qml), e os
#    estilos só leem a fase: estilo que compara o inteiro cru reprova.
# ---------------------------------------------------------------------------
c_qml_enum() {
    command -v python3 >/dev/null || { echo "python3 não encontrado"; return 1; }
    python3 - . <<'PYEOF'
import pathlib, re, sys

raiz = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
h = (raiz / "src/ui/OverlayController.h").read_text(encoding="utf-8")
q = (raiz / "src/qml/capsules/CapsuleView.qml").read_text(encoding="utf-8")

m = re.search(r"enum\s+class\s+State\s*\{([^}]*)\}", h)
if not m:
    print("não achei 'enum class State' em src/ui/OverlayController.h")
    sys.exit(1)
cpp = [v.split("=")[0].strip() for v in m.group(1).split(",") if v.strip()]

linha = re.search(r"//\s*((?:\d+\s+\w+\s*(?:·|\|)?\s*)+)", q)
if not linha:
    print("não achei a tabela de mapeamento (// 0 Hidden · 1 …) em CapsuleView.qml")
    sys.exit(1)
qml = re.findall(r"(\d+)\s+(\w+)", linha.group(1))

erros = []
if [n for _, n in qml] != cpp:
    erros.append("ordem divergente:\n  C++ = %s\n  QML = %s"
                 % (cpp, [n for _, n in qml]))
if [int(i) for i, _ in qml] != list(range(len(cpp))):
    erros.append("índices do QML não são 0..%d: %s"
                 % (len(cpp) - 1, [i for i, _ in qml]))
usados = {int(x) for x in re.findall(r"state\s*===\s*(\d+)", q)}
faltando = sorted(set(range(len(cpp))) - usados)
if faltando:
    erros.append("CapsuleView.qml não trata os estados %s (%s)"
                 % (faltando, [cpp[i] for i in faltando]))

# Os estilos só leem a fase: o inteiro mora no CapsuleView.
for estilo in sorted((raiz / "src/qml/capsules").glob("Capsule*.qml")):
    if estilo.name == "CapsuleView.qml":
        continue
    if re.search(r"\bstate\s*[!=]==?\s*\d", estilo.read_text(encoding="utf-8")):
        erros.append("%s compara o estado cru; leia phase (CapsuleStyle.qml)" % estilo.name)

for e in erros:
    print(e)
sys.exit(1 if erros else 0)
PYEOF
}

# ---------------------------------------------------------------------------
# 9. desktop-exec — o Exec do .desktop instalado tem de ser caminho absoluto
#    de um binário que existe. O PATH do portal (serviço systemd de usuário)
#    não inclui ~/.local/bin; com Exec relativo o g_desktop_app_info_new()
#    devolve NULL e a permissão de colagem é guardada sob o app-id errado.
# ---------------------------------------------------------------------------
c_desktop_exec() {
    local dsk="$PREFIXO/share/applications/br.com.cepify.Surr.desktop"
    [ -f "$dsk" ] || { echo "não instalado: $dsk (o check 'instala' falhou?)"; return 1; }
    local exec_val
    exec_val="$(grep -m1 '^Exec=' "$dsk" | cut -d= -f2-)"
    case "$exec_val" in
        /*) ;;
        *) echo "Exec não é caminho absoluto: '$exec_val'"; return 1 ;;
    esac
    [ -x "$exec_val" ] || { echo "Exec aponta para algo que não é executável: '$exec_val'"; return 1; }
}

# ---------------------------------------------------------------------------
# 10. desktop-valido — o .desktop gerado passa no validador do padrão XDG.
# ---------------------------------------------------------------------------
c_desktop_valido() {
    command -v desktop-file-validate >/dev/null || {
        echo "desktop-file-validate não encontrado (pacote desktop-file-utils)"; return 1; }
    local dsk="$PREFIXO/share/applications/br.com.cepify.Surr.desktop"
    [ -f "$dsk" ] || { echo "não instalado: $dsk (o check 'instala' falhou?)"; return 1; }
    desktop-file-validate "$dsk"
}

# ---------------------------------------------------------------------------
# 11. metainfo-valido — valida o arquivo DO REPOSITÓRIO, pelo nome.
#     O appstreamtest do ECM (que roda dentro do check 'testes') olha o
#     install_manifest e valida a cópia instalada; se o manifesto não existir
#     ele imprime "Not installed yet, skipping" e passa sem validar nada.
#     Este check não tem como ser pulado.
# ---------------------------------------------------------------------------
c_metainfo_valido() {
    command -v appstreamcli >/dev/null || {
        echo "appstreamcli não encontrado (pacote appstream)"; return 1; }
    appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml
}

# ---------------------------------------------------------------------------
# 12. binario-sobe — prova que o executável recém-compilado inicializa de
#     verdade (linkagem dinâmica, KAboutData, i18n) e ainda oferece as duas
#     opções que o README documenta.
# ---------------------------------------------------------------------------
c_binario_sobe() {
    exige_build || return 1
    local bin="$BUILD/bin/surr"
    [ -x "$bin" ] || { echo "não achei $bin"; return 1; }
    local saida rc
    saida="$(QT_QPA_PLATFORM=offscreen timeout 20 "$bin" --help 2>&1)"
    rc=$?
    [ "$rc" -eq 0 ] || { echo "surr --help saiu $rc:"; printf '%s\n' "$saida"; return 1; }
    printf '%s' "$saida" | grep -q -- '--settings' || { echo "--help não lista --settings"; return 1; }
    printf '%s' "$saida" | grep -q -- '--preview'  || { echo "--help não lista --preview";  return 1; }
}


# ---------------------------------------------------------------------------
# 13. catalogo — todo modelo do catálogo embutido tem endereço HTTPS num host
#     permitido, revisão fixa (commit de 40 hex), tamanho e SHA-256 de 64 hex.
#     É o que impede o surr de baixar algo que muda por baixo ou de um host
#     qualquer. Lido do JSON do repositório, sem rede. Desde a 0.6 vale também
#     para os modelos de pós-processamento, que ainda precisam de um nome que
#     o Ollama aceite e de uma receita só com palavras simples (ela vai
#     inteira para o /api/create).
#     A cópia na conta do projeto guarda a origem (`origin`) com revisão fixa.
# ---------------------------------------------------------------------------
c_catalogo() {
    command -v python3 >/dev/null || { echo "python3 não encontrado"; return 1; }
    python3 - src/core/catalog/models.json <<'PYEOF'
import json, re, sys
from urllib.parse import urlparse
doc = json.load(open(sys.argv[1], encoding="utf-8"))
hosts = set(doc.get("hosts", [])) | {"huggingface.co", "hf.co"}
erros = []
modelos = doc.get("models", [])
if not modelos:
    erros.append("catálogo sem modelos")
ids = [m.get("id") for m in modelos]
if len(set(ids)) != len(ids):
    erros.append("id repetido")
if sum(1 for m in modelos if m.get("default")) != 1:
    erros.append("precisa de exatamente um modelo padrão")
pos = doc.get("postProcessModels", [])
pids = [m.get("id") for m in pos]
if len(set(pids)) != len(pids):
    erros.append("id repetido nos modelos de pós-processamento")
for m in pos:
    q = m.get("id", "?")
    if not re.fullmatch(r"[a-z0-9][a-z0-9._-]*(:[a-z0-9][a-z0-9._-]*)?", m.get("ollamaName", "")):
        erros.append("%s: nome no Ollama inválido" % q)
    receita = m.get("ollama", {})
    if not all(re.fullmatch(r"[a-z0-9._-]*", receita.get(k, "")) for k in ("renderer", "parser")):
        erros.append("%s: renderer ou parser inválido" % q)
for m in modelos + pos:
    q = m.get("id", "?")
    url = "https://huggingface.co/%s/resolve/%s/%s" % (m.get("repository"), m.get("revision"), m.get("file"))
    u = urlparse(url)
    if u.scheme != "https" or not any(u.hostname == h or u.hostname.endswith("." + h) for h in hosts):
        erros.append("%s: endereço fora de HTTPS ou de host permitido" % q)
    if not re.fullmatch(r"[0-9a-f]{40}", m.get("revision", "")):
        erros.append("%s: revisão não é commit fixo de 40 hex" % q)
    if not re.fullmatch(r"[0-9a-f]{64}", m.get("sha256", "")):
        erros.append("%s: SHA-256 malformado" % q)
    if not isinstance(m.get("bytes"), int) or m["bytes"] <= 0:
        erros.append("%s: tamanho ausente" % q)
    f = m.get("file", "")
    if "/" in f or ".." in f or f.startswith(".") or not f.endswith(".gguf"):
        erros.append("%s: nome de arquivo inseguro" % q)
    if not m.get("license"):
        erros.append("%s: licença ausente" % q)
    # 0.6: a cópia guarda de onde veio (repositório e revisão fixa), para a
    # atribuição e para refazer a cópia (tools/espelho-hf/espelha.py).
    o = m.get("origin")
    if o is not None and (not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", o.get("repository", ""))
                          or not re.fullmatch(r"[0-9a-f]{40}", o.get("revision", ""))):
        erros.append("%s: origem sem repositório ou sem revisão fixa" % q)
for h in hosts:
    if "/" in h or ":" in h:
        erros.append("host malformado: %s" % h)
for e in erros:
    print(e)
sys.exit(1 if erros else 0)
PYEOF
}


# ---------------------------------------------------------------------------
# 14. motor — o surr-engine instalado sobe e o VAD embutido separa fala de
#     silêncio: zero segmentos no silêncio e no ruído gerados, pelo menos um
#     no clipe de fala. O modelo do VAD precisa estar NA INSTALAÇÃO, com o
#     SHA do repositório; o motor recebe o caminho instalado explicitamente.
# ---------------------------------------------------------------------------
c_motor() {
    exige_build || return 1
    local eng vad
    eng="$(find "$PREFIXO" -type f -name surr-engine -perm -u+x | head -1)"
    [ -n "$eng" ] || { echo "surr-engine não instalado em $PREFIXO"; return 1; }
    vad="$PREFIXO/share/surr/models/silero-vad-v6.2-F32.gguf"
    [ -f "$vad" ] || { echo "modelo do VAD não instalado: ${vad#"$PREFIXO"/}"; return 1; }
    local esperado real
    esperado="$(sha256sum data/models/silero-vad-v6.2-F32.gguf | cut -d' ' -f1)"
    real="$(sha256sum "$vad" | cut -d' ' -f1)"
    [ "$esperado" = "$real" ] || { echo "modelo do VAD instalado difere do repositório"; return 1; }
    local saida rc
    saida="$(timeout 60 "$eng" --accelerator cpu --vad-model "$vad" \
        --selftest tests/fixtures/audio/fleurs-ptbr-1.wav 2>&1)"
    rc=$?
    printf '%s' "$saida" | grep -q '^autoteste OK$' && [ "$rc" -eq 0 ] || {
        echo "autoteste do motor falhou (rc=$rc):"; printf '%s\n' "$saida" | tail -8; return 1; }
}

# ---------------------------------------------------------------------------
# 15. motor-isolado — o motor mora fora de src/ (projeto CMake próprio, sem as
#     flags do KDE no código de terceiros) e não linka GUI nem D-Bus: um crash
#     de driver mata só ele, e ele roda sem sessão.
# ---------------------------------------------------------------------------
c_motor_isolado() {
    exige_build || return 1
    [ -f engine/CMakeLists.txt ] && [ -f engine/main.cpp ] || { echo "engine/ não existe"; return 1; }
    local fora
    fora="$(grep -rlE 'transcribe\.h|transcribe_' src/ 2>/dev/null || true)"
    [ -z "$fora" ] || { echo "código do motor dentro de src/:"; printf '%s\n' "$fora"; return 1; }
    local eng="$BUILD/bin/surr-engine"
    [ -x "$eng" ] || { echo "não achei $eng"; return 1; }
    local libs
    libs="$(ldd "$eng" | grep -oE 'lib(Qt6(Gui|Widgets|Quick|Qml|DBus|Multimedia|Network)|dbus-1|KF6[A-Za-z]+)\.so[^ ]*' | sort -u)"
    [ -z "$libs" ] || { echo "surr-engine linka o que não devia:"; printf '%s\n' "$libs"; return 1; }
}

# ---------------------------------------------------------------------------
# 16. contrato-preservado — nada do que a 0.1.0 prometeu sumiu: chaves do
#     surrrc com o mesmo padrão, opções de linha de comando (também no
#     --help do binário novo), métodos D-Bus e casos de teste; e os dois
#     arquivos de teste que o plano manda manter intactos.
# ---------------------------------------------------------------------------
c_contrato_preservado() {
    exige_build || return 1
    command -v python3 >/dev/null || { echo "python3 não encontrado"; return 1; }
    QT_QPA_PLATFORM=offscreen python3 tools/contract/contrato.py conferir \
        tests/contract/0.1.0.json "$BUILD/bin/surr"
}

# ---------------------------------------------------------------------------
# 17. atalhos-padrao — com os atalhos opcionais desligados (o padrão de um
#     surrrc vazio), a lista enviada ao portal é exatamente a da 0.1.0. Um
#     atalho a mais faria o KDE abrir um diálogo na atualização.
# ---------------------------------------------------------------------------
c_atalhos_padrao() {
    exige_build || return 1
    local t
    t="$(find "$BUILD" -type f -name shortcutlist -perm -u+x | head -1)"
    [ -n "$t" ] || { echo "teste shortcutlist não compilado"; return 1; }
    local saida
    saida="$(QT_QPA_PLATFORM=offscreen timeout 60 "$t" defaultListIsTheOneFrom010 freshSettingsGiveThe010List 2>&1)" || {
        printf '%s\n' "$saida" | grep -E 'FAIL|Actual|Expected|Loc' ; return 1; }
}

# ---------------------------------------------------------------------------
# 18. sem-segredos — o repositório é público. Nada de chave de API, chave
#     privada, caminho com nome de usuário, endereço do servidor próprio do
#     usuário (lido do surrrc dele, se existir, e nunca impresso), nem
#     modelo, gravação ou banco fora das exceções declaradas.
#     Olha o que está versionado e o que entraria no próximo commit.
# ---------------------------------------------------------------------------
c_sem_segredos() {
    command -v python3 >/dev/null || { echo "python3 não encontrado"; return 1; }
    local host=""
    if [ -f "$HOME/.config/surrrc" ]; then
        host="$(sed -n 's/^cepifyBaseUrl=//p' "$HOME/.config/surrrc" | head -1 \
                | python3 -c 'import sys,urllib.parse; u=sys.stdin.read().strip(); print(urllib.parse.urlparse(u).hostname or "")')"
    fi
    git ls-files -co --exclude-standard -z | SURR_HOST="$host" python3 -c '
import os, re, sys
arquivos = [a for a in sys.stdin.buffer.read().decode("utf-8", "replace").split("\0") if a]
CHAVES = re.compile(
    r"(gsk_[A-Za-z0-9]{40,}|sk-ant-[A-Za-z0-9_\-]{40,}|sk-(?:proj-)?[A-Za-z0-9_\-]{40,}|hf_[A-Za-z0-9]{30,}"
    r"|AIza[0-9A-Za-z_\-]{35}|xai-[A-Za-z0-9]{40,}|-----BEGIN [A-Z ]*PRIVATE KEY-----)")
CASA = re.compile(r"/home/[a-z_][a-z0-9_\-]*/")
host = os.environ.get("SURR_HOST", "")
# Loopback (o próprio computador) não identifica ninguém e aparece de
# propósito nos testes de proxy.
try:
    import ipaddress
    if ipaddress.ip_address(host).is_loopback:
        host = ""
except ValueError:
    if host in ("localhost", "localhost.localdomain"):
        host = ""
BINARIOS_OK = {"data/models/silero-vad-v6.2-F32.gguf"}
erros = []
for a in arquivos:
    baixo = a.lower()
    if baixo.endswith(".gguf") and a not in BINARIOS_OK:
        erros.append("%s: modelo versionado" % a)
    if re.search(r"\.sqlite3?(-wal|-shm)?$|\.db$", baixo):
        erros.append("%s: banco versionado" % a)
    if baixo.endswith(".wav") and not (a.startswith("tests/fixtures/") or a == "data/clips/teste-ptbr.wav"):
        erros.append("%s: gravação versionada" % a)
    if a.startswith("third_party/") or not os.path.isfile(a):
        continue
    try:
        texto = open(a, "rb").read().decode("utf-8")
    except (UnicodeDecodeError, OSError):
        continue
    for n, linha in enumerate(texto.splitlines(), 1):
        if CHAVES.search(linha):
            erros.append("%s:%d: parece uma chave" % (a, n))
        if CASA.search(linha):
            erros.append("%s:%d: caminho com nome de usuário" % (a, n))
        if host and host in linha:
            erros.append("%s:%d: endereço do servidor próprio do usuário" % (a, n))
for e in erros:
    print(e)
sys.exit(1 if erros else 0)
'
}

# ---------------------------------------------------------------------------
# 19. qml — todo QML passa no qmllint (sem aviso, fora o acesso a propriedades
#     de contexto, que é o desenho das páginas) e toda página e todo estado da
#     cápsula renderizam sem aviso, nos dois temas.
# ---------------------------------------------------------------------------
c_qml() {
    exige_build || return 1
    local lint=/usr/lib/qt6/bin/qmllint
    [ -x "$lint" ] || lint="$(command -v qmllint6 || command -v qmllint || true)"
    [ -n "$lint" ] || { echo "qmllint não encontrado"; return 1; }
    "$lint" --unqualified disable -W 0 src/qml/*.qml src/qml/pages/*.qml src/qml/components/*.qml \
        src/qml/capsules/*.qml >"$TMP/qmllint.log" 2>&1 || {
        grep -E '^(Warning|Info|Error)' -A1 "$TMP/qmllint.log" | head -30; return 1; }
    local snap="$BUILD/bin/surr-snapshot" tema
    [ -x "$snap" ] || { echo "não achei $snap"; return 1; }
    for tema in claro escuro; do
        timeout 180 "$snap" "$TMP/instantaneos-$tema" --tema "$tema" --exemplos >"$TMP/snap-$tema.log" 2>&1 || {
            tail -10 "$TMP/snap-$tema.log"; return 1; }
        timeout 120 "$snap" "$TMP/capsula-$tema" --tema "$tema" --capsula >>"$TMP/snap-$tema.log" 2>&1 || {
            tail -10 "$TMP/snap-$tema.log"; return 1; }
    done
}

# ---------------------------------------------------------------------------
# 20. historico — o banco nasce do zero com permissão 0600 (pasta 0700), migra
#     da versão 0, abre só para leitura quando é de uma versão futura e a
#     busca nunca vira SQL. Roda os casos do HistoryStoreTest por nome.
# ---------------------------------------------------------------------------
c_historico() {
    exige_build || return 1
    local t
    t="$(find "$BUILD" -type f -name historystore -perm -u+x | head -1)"
    [ -n "$t" ] || { echo "teste historystore não compilado"; return 1; }
    local saida
    saida="$(timeout 120 "$t" createsFromScratchWithPrivatePermissions migratesAnEmptyVersionZeroDatabase \
        futureSchemaIsOpenedReadOnlyWithoutDamage searchTextIsNeverSqlOrFtsSyntax \
        adoptRecordingIsPrivateAndRemoveDeletesIt 2>&1)" || {
        printf '%s\n' "$saida" | grep -E 'FAIL|Actual|Expected|Loc'; return 1; }
}

# ---------------------------------------------------------------------------
# 21. cores — nenhuma cor solta na janela: toda cor de página e de componente
#     é um token do Brand.js, onde o contraste é medido (tools/design/
#     tokens.py) e o par claro/escuro mora junto. A exceção é a cor que não é
#     escolha de desenho (o plano HSV do seletor, a máscara da janela): ela
#     leva um comentário "cor fixa:" com o motivo, na linha ou na de cima.
#     Os estilos da cápsula têm o próprio arquivo de tokens e ficam de fora.
# ---------------------------------------------------------------------------
c_cores() {
    local achados
    achados="$(awk '
        FNR == 1 { prev = "" }
        /"#[0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f]*"|Qt\.rgba\(|"(white|black|red|green|blue|gray|grey|yellow|orange|purple|pink|cyan|magenta)"/ {
            if ($0 !~ /cor fixa:/ && prev !~ /cor fixa:/) printf "%s:%d:%s\n", FILENAME, FNR, $0
        }
        { prev = $0 }
    ' src/qml/*.qml src/qml/components/*.qml src/qml/pages/*.qml)"
    [ -z "$achados" ] || {
        echo "cor fora do Brand.js (use um token, ou explique com // cor fixa: …):"
        printf '%s\n' "$achados" | head -20
        return 1
    }
}

c_nome_do_app() {
    # O tema do Plasma nasce com o QApplication e abre a configuração principal
    # do aplicativo pelo nome que ele tem nessa hora. Nome trocado depois deixa
    # o Kirigami lendo outra configuração, que ninguém relê quando o esquema de
    # cores muda: a janela ficava no tema antigo
    # (docs/learning/bug-janela-nao-seguia-o-tema-ao-vivo.md). Os ramos de
    # transcrição e de controle criam o QCoreApplication deles, que zera a conta.
    awk '
        /QCoreApplication app\(argc, argv\);/ { nome = 0; dominio = 0 }
        /QCoreApplication::setApplicationName\(QStringLiteral\("Surr"\)\);/ { nome = 1 }
        /QCoreApplication::setOrganizationDomain\(QStringLiteral\("cepify.com.br"\)\);/ { dominio = 1 }
        /QApplication app\(argc, argv\);/ {
            visto = 1
            if (!nome || !dominio) {
                printf "src/main.cpp:%d: o QApplication nasce antes de o nome (Surr) e o domínio serem os definitivos\n", FNR
                erro = 1
            }
            exit
        }
        END {
            if (!visto) { print "src/main.cpp: QApplication app(argc, argv); não encontrado"; erro = 1 }
            exit erro
        }
    ' src/main.cpp
}

# ---------------------------------------------------------------------------
# 23. icone — o ícone do aplicativo é o que o tools/design/icone.py gera: um
#     desenho por tamanho em que o Plasma o pede, com cada borda reta em pixel
#     inteiro (o gerador confere), e o escalável de 48. Um SVG editado à mão
#     sai da grade, e o microfone volta a borrar nos tamanhos pequenos.
# ---------------------------------------------------------------------------
c_icone() {
    local gerado
    gerado="$(mktemp -d "$TMP/icone.XXXXXX")" || return 1
    python3 -I tools/design/icone.py "$gerado" || return 1
    diff -r "$gerado" data/icons || {
        echo "data/icons difere do gerador: python3 -I tools/design/icone.py data/icons"
        return 1
    }
}

# ---------------------------------------------------------------------------
# 24. ajudante-isolado — o ajudante root da atualização (0.9) mora em helper/ e
#     linka só o Qt6::Core: nada de rede, D-Bus, interface ou KDE rodando como
#     root. Do código do surr, só o formato da release (ReleaseManifest.cpp),
#     que o daemon compila igual.
# ---------------------------------------------------------------------------
c_ajudante_isolado() {
    exige_build || return 1
    [ -f helper/CMakeLists.txt ] && [ -f helper/main.cpp ] || { echo "helper/ não existe"; return 1; }
    local bin="$BUILD/bin/surr-update-helper"
    [ -x "$bin" ] || { echo "não achei $bin"; return 1; }
    local libs
    libs="$(ldd "$bin" | grep -oE 'lib(Qt6(Gui|Widgets|Quick|Qml|DBus|Multimedia|Network|Sql)|dbus-1|KF6[A-Za-z]+)\.so[^ ]*' | sort -u)"
    [ -z "$libs" ] || { echo "o ajudante root linka o que não devia:"; printf '%s\n' "$libs"; return 1; }
    local de_src
    de_src="$(grep -oE '\$\{CMAKE_SOURCE_DIR\}/src/[^ )]+\.cpp' helper/CMakeLists.txt | grep -v '/src/core/ReleaseManifest\.cpp$' || true)"
    [ -z "$de_src" ] || { echo "o ajudante compila código do surr além do formato da release:"; printf '%s\n' "$de_src"; return 1; }
}

# ---------------------------------------------------------------------------
# 25. atualizacao — as âncoras de confiança da atualização (0.9) batem: o
#     chaveiro e a lista de impressões digitais dizem a mesma chave; o
#     endereço das releases é o do projeto, em https (um pacote de teste troca
#     isso numa cópia, nunca num commit); a política do polkit e a unidade de
#     boot apontam para o ajudante instalado, e a política pede senha de
#     administrador; a chave pública vai instalada onde o binário procura.
# ---------------------------------------------------------------------------
c_atualizacao() {
    exige_build || return 1
    command -v gpg >/dev/null || { echo "gpg não encontrado"; return 1; }
    local casa no_chaveiro na_lista
    casa="$(mktemp -d "$TMP/gnupg.XXXXXX")" || return 1
    chmod 700 "$casa"
    no_chaveiro="$(GNUPGHOME="$casa" gpg --batch --with-colons --show-keys data/chaves/atualizacoes.gpg 2>/dev/null \
        | awk -F: '/^fpr:/ {print $10}' | sort)"
    na_lista="$(grep -E '^[0-9A-F]+$' data/chaves/atualizacoes.fpr | sort)"
    if [ -z "$na_lista" ] || [ "$no_chaveiro" != "$na_lista" ]; then
        echo "data/chaves: o chaveiro e a lista de impressões digitais não dizem a mesma chave"
        echo "  chaveiro: ${no_chaveiro:-nada}"
        echo "  lista:    ${na_lista:-nada}"
        return 1
    fi
    grep -Fxq 'set(SURR_UPDATE_RELEASES_URL "https://github.com/DanielFreitasDev/surr/releases")' cmake/SurrUpdate.cmake \
        || { echo "o endereço das releases (cmake/SurrUpdate.cmake) não é o do projeto em https"; return 1; }
    local ajudante politica unidade
    ajudante="$(find "$PREFIXO" -type f -name surr-update-helper | head -1)"
    politica="$PREFIXO/share/polkit-1/actions/br.com.cepify.surr.atualizar.policy"
    unidade="$PREFIXO/lib/systemd/system/surr-atualizacao-recuperar.service"
    [ -x "$ajudante" ] || { echo "o ajudante não foi instalado"; return 1; }
    [ -f "$politica" ] && [ -f "$unidade" ] || { echo "faltam a política do polkit ou a unidade de boot instaladas"; return 1; }
    grep -Fq "<annotate key=\"org.freedesktop.policykit.exec.path\">$ajudante</annotate>" "$politica" \
        || { echo "a política do polkit não aponta para $ajudante"; return 1; }
    grep -Fq '<allow_active>auth_admin_keep</allow_active>' "$politica" \
        || { echo "a política não pede a senha de administrador na sessão ativa"; return 1; }
    if grep -Eq '<allow_(any|inactive|active)>(yes|auth_self[a-z_]*)</allow' "$politica"; then
        echo "a política libera o ajudante sem a senha de administrador"
        return 1
    fi
    if [ -f /usr/share/polkit-1/policyconfig-1.dtd ]; then
        xmllint --noout --dtdvalid /usr/share/polkit-1/policyconfig-1.dtd "$politica" || return 1
    fi
    grep -Fxq "ExecStart=$ajudante recover" "$unidade" \
        || { echo "a unidade de boot não chama $ajudante recover"; return 1; }
    cmp -s data/chaves/atualizacoes.gpg "$PREFIXO/share/surr/chaves/atualizacoes.gpg" \
        || { echo "a chave pública instalada difere de data/chaves/atualizacoes.gpg"; return 1; }
    # O --no-start do dh_installsystemd não recarrega o systemd: o postinst
    # recarrega, senão a unidade de boot trocada ficava velha até o boot (0.9.1).
    grep -Fxq '#DEBHELPER#' debian/surr.postinst 2>/dev/null \
        && grep -Eq '^[[:space:]]*systemctl --system daemon-reload' debian/surr.postinst \
        || { echo "o debian/surr.postinst não recarrega o systemd depois de trocar a unidade de boot"; return 1; }
    # A release sai como pré-release, fora do releases/latest que os surrs
    # consultam, e o workflow só a promove depois de anexar os arquivos e as
    # assinaturas. Publicada direto, o latest apontava para ela 15 a 17 min
    # antes do manifesto (0.9.2).
    local fluxo=.github/workflows/pacote-deb.yml anexa promove
    anexa="$(grep -n -F 'gh release upload "$RELEASE_TAG"' "$fluxo" | head -1 | cut -d: -f1)"
    promove="$(grep -n -E 'gh release edit "\$RELEASE_TAG" .*--prerelease=false.*--latest' "$fluxo" | head -1 | cut -d: -f1)"
    if [ -z "$anexa" ] || [ -z "$promove" ] || [ "$promove" -le "$anexa" ]; then
        echo "o workflow não promove a release a mais nova depois de anexar os arquivos"
        return 1
    fi
}

# ---------------------------------------------------------------------------

echo "verificar.sh — surr"
echo "raiz:  $RAIZ"
echo "build: $TMP (temporário, apagado no fim)"
echo

check build            "compila do zero, em Release, com Ninja"                      c_build
check instala          "instala binário, .desktop, metainfo, ícones e notifyrc"      c_instala
check testes           "ctest: 100% dos testes passam (offscreen)"                   c_testes
check camadas          "surr_core e surr_store sem DBus, GUI, Quick, Multimedia…"    c_camadas
check sem-x11          "nenhum xdotool, XTest, uinput ou ydotool no código"          c_sem_x11
check sem-bloqueio     "nenhum event loop aninhado; 1 chamada bloqueante, no main"   c_sem_bloqueio
check log-limpo        "nenhum log transmite chave, token ou texto ditado"           c_log_limpo
check qml-enum         "State do C++ e CapsuleView.qml alinhados; estilos leem a fase" c_qml_enum
check desktop-exec     "Exec= é caminho absoluto de um binário existente"            c_desktop_exec
check desktop-valido   "desktop-file-validate aceita o .desktop instalado"           c_desktop_valido
check metainfo-valido  "appstreamcli aceita o metainfo do repositório"               c_metainfo_valido
check binario-sobe     "surr --help sai 0 e lista --settings e --preview"            c_binario_sobe
check catalogo         "catálogo: HTTPS, host permitido, revisão fixa, tamanho, SHA" c_catalogo
check motor            "surr-engine instalado sobe e o VAD separa fala de silêncio"  c_motor
check motor-isolado    "motor fora de src/, sem GUI nem D-Bus"                        c_motor_isolado
check contrato-preservado "nada da 0.1.0 sumiu (chaves, opções, D-Bus, testes)"       c_contrato_preservado
check atalhos-padrao   "com os opcionais desligados, a lista do portal é a da 0.1.0"  c_atalhos_padrao
check sem-segredos     "nada de chave, caminho pessoal, modelo, gravação ou banco"    c_sem_segredos
check qml              "qmllint limpo; páginas e cápsula renderizam sem aviso"        c_qml
check historico        "banco nasce 0600, migra, abre o futuro só para leitura"       c_historico
check cores            "toda cor da janela é token do Brand.js (ou fixa, com motivo)" c_cores
check nome-do-app      "nome do app definido antes do QApplication (tema ao vivo)"  c_nome_do_app
check icone            "ícone do app é o do icone.py, na grade de cada tamanho"      c_icone
check ajudante-isolado "ajudante root da atualização só com Qt6::Core"              c_ajudante_isolado
check atualizacao      "chave, endereço, polkit, unidade de boot e publicação da atualização" c_atualizacao

echo
if [ ${#FALHOU_LISTA[@]} -eq 0 ]; then
    printf '\033[32mPASSOU\033[0m — %d de %d checks\n' "$PASSOU" "$TOTAL"
    exit 0
fi
printf '\033[31mFALHOU\033[0m — %d de %d checks. Vermelhos: %s\n' \
       "$PASSOU" "$TOTAL" "${FALHOU_LISTA[*]}"
exit 1
