#!/usr/bin/env bash
#
# vermelhos.sh — prova que cada check novo do verificar.sh sabe ficar
# vermelho (plano 0.2, F11.1).
#
#   tools/plano/vermelhos.sh [check...]
#
# Monta uma árvore de trabalho temporária no HEAD (o submódulo do motor entra
# por link, só leitura), compila e instala uma vez, e para cada check:
#   1. roda o check no código real: tem de passar;
#   2. planta o defeito da coluna "o que eu teria de quebrar" (§7 do plano);
#   3. roda o check de novo: tem de falhar;
#   4. desfaz o defeito (git checkout / reinstalação) e confere o verde.
# As funções dos checks são lidas do próprio verificar.sh, sem cópia.
#
# Nada fora da árvore temporária é tocado; ela é apagada no fim.

set -u -o pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
W="$(mktemp -d)"
ARVORE="$W/arvore"
TMP="$W/tmp"
BUILD="$W/build"
PREFIXO="$W/prefixo"
mkdir -p "$TMP"
limpar() {
    git -C "$RAIZ" worktree remove --force "$ARVORE" >/dev/null 2>&1
    rm -rf "$W"
}
trap limpar EXIT

git -C "$RAIZ" worktree add --detach "$ARVORE" HEAD >/dev/null 2>&1 || { echo "worktree falhou"; exit 2; }
rmdir "$ARVORE/third_party/transcribe.cpp" 2>/dev/null
ln -s "$RAIZ/third_party/transcribe.cpp" "$ARVORE/third_party/transcribe.cpp"
cd "$ARVORE" || exit 2

# As funções c_* e exige_build do verificar.sh, sem rodar o script.
eval "$(sed -n '/^exige_build() {/,/^}/p; /^c_[a-z_]*() {/,/^}/p' verificar.sh)"

compilar() {
    cmake --build "$BUILD" >"$TMP/build.log" 2>&1 || { tail -20 "$TMP/build.log"; return 1; }
    cmake --install "$BUILD" >"$TMP/install.log" 2>&1 || { tail -20 "$TMP/install.log"; return 1; }
}

echo "árvore temporária: $ARVORE"
cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIXO" \
    >"$TMP/cmake.log" 2>&1 || { tail -20 "$TMP/cmake.log"; exit 2; }
compilar || exit 2
touch "$TMP/build-ok"

RESULTADO=()
# prova <check> <função> <descrição do defeito> <plantar> <desfazer>
prova() {
    local nome="$1" fn="$2" defeito="$3" plantar="$4" desfazer="$5"
    local antes depois volta saida
    "$fn" >"$TMP/$nome.antes" 2>&1; antes=$?
    eval "$plantar" >"$TMP/$nome.plantar" 2>&1 || { echo "plantar falhou: $nome"; tail -5 "$TMP/$nome.plantar"; }
    saida="$("$fn" 2>&1)"; depois=$?
    eval "$desfazer" >"$TMP/$nome.desfazer" 2>&1 || { echo "desfazer falhou: $nome"; tail -5 "$TMP/$nome.desfazer"; }
    "$fn" >"$TMP/$nome.volta" 2>&1; volta=$?
    local ok="NÃO"
    [ "$antes" -eq 0 ] && [ "$depois" -ne 0 ] && [ "$volta" -eq 0 ] && ok="sim"
    RESULTADO+=("| \`$nome\` | $defeito | $antes | $depois | $volta | $ok |")
    printf '\n== %s: verde=%s vermelho=%s de-volta=%s\n' "$nome" "$antes" "$depois" "$volta"
    printf '%s\n' "$saida" | head -6 | sed 's/^/   │ /'
}

quer() { [ $# -eq 0 ] && return 0; local c; for c in "${ALVOS[@]}"; do [ "$c" = "$1" ] && return 0; done; return 1; }
ALVOS=("$@")
qualquer() { [ ${#ALVOS[@]} -eq 0 ] || quer "$1"; }

qualquer motor && prova motor c_motor "modelo do VAD fora da instalação" \
    'rm "$PREFIXO/share/surr/models/silero-vad-v6.2-F32.gguf"' \
    'cmake --install "$BUILD"'
qualquer motor && prova motor-limiar c_motor "limiar do VAD invertido (0,30 → 1,01: nada é fala)" \
    'sed -i "s/toDouble(0.30)/toDouble(1.01)/" engine/Engine.cpp && compilar' \
    'git checkout -- engine/Engine.cpp && compilar'
qualquer motor-isolado && prova motor-isolado c_motor_isolado "Qt6::Gui linkado e usado no surr-engine" \
    'sed -i "s/^\(target_link_libraries(surr-engine[^)]*\))/\1 Qt6::Gui)/; s/COMPONENTS Core)/COMPONENTS Core Gui)/" engine/CMakeLists.txt \
     && sed -i "0,/^int main/s//#include <QGuiApplication>\nstatic const QString kPlantado = QGuiApplication::platformName();\nint main/" engine/main.cpp && compilar' \
    'git checkout -- engine/CMakeLists.txt engine/main.cpp && compilar'
qualquer catalogo && prova catalogo c_catalogo "SHA-256 com 63 caracteres" \
    'python3 -c "import json;p=\"src/core/catalog/models.json\";d=json.load(open(p));d[\"models\"][0][\"sha256\"]=d[\"models\"][0][\"sha256\"][:63];json.dump(d,open(p,\"w\"),indent=4)"' \
    'git checkout -- src/core/catalog/models.json'
qualquer catalogo && prova catalogo-pos c_catalogo "modelo de pós-processamento com revisão \"main\"" \
    'python3 -c "import json;p=\"src/core/catalog/models.json\";d=json.load(open(p));d[\"postProcessModels\"][0][\"revision\"]=\"main\";json.dump(d,open(p,\"w\"),indent=4)"' \
    'git checkout -- src/core/catalog/models.json'
qualquer catalogo && prova catalogo-origem c_catalogo "cópia com a origem na revisão \"main\"" \
    'python3 -c "import json;p=\"src/core/catalog/models.json\";d=json.load(open(p));d[\"models\"][0][\"origin\"]={\"repository\":\"handy-computer/x\",\"revision\":\"main\"};json.dump(d,open(p,\"w\"),indent=4)"' \
    'git checkout -- src/core/catalog/models.json'
qualquer contrato-preservado && prova contrato-preservado c_contrato_preservado "chave minimumHoldMs renomeada" \
    'sed -i "s/\"minimumHoldMs\"/\"minHoldMs\"/g" src/platform/Settings.cpp' \
    'git checkout -- src/platform/Settings.cpp'
qualquer contrato-preservado && prova contrato-preservado-preview c_contrato_preservado "opção --preview removida" \
    'sed -i "s/QStringLiteral(\"preview\")/QStringLiteral(\"previa\")/" src/main.cpp && compilar' \
    'git checkout -- src/main.cpp && compilar'
qualquer atalhos-padrao && prova atalhos-padrao c_atalhos_padrao "atalho de cancelar ligado por padrão" \
    'sed -i "s/SURR_GET(\"Shortcut\", \"cancelShortcutEnabled\", false)/SURR_GET(\"Shortcut\", \"cancelShortcutEnabled\", true)/" src/platform/Settings.cpp && compilar' \
    'git checkout -- src/platform/Settings.cpp && compilar'
qualquer sem-segredos && prova sem-segredos c_sem_segredos "chave de exemplo colada num teste" \
    'printf "// exemplo\nconst char *k = \"gsk_%s\";\n" "$(head -c 64 /dev/urandom | base64 | tr -dc A-Za-z0-9 | head -c 52)" > tests/ChaveDeExemplo.cpp' \
    'rm -f tests/ChaveDeExemplo.cpp'
qualquer qml && prova qml c_qml "import inexistente numa página" \
    'sed -i "1i import Nao.Existe" src/qml/pages/PageApp.qml' \
    'git checkout -- src/qml/pages/PageApp.qml'
qualquer historico && prova historico c_historico "banco criado com a permissão padrão" \
    'sed -i "s/kFile0600)/QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther)/g" src/store/HistoryStore.cpp && compilar' \
    'git checkout -- src/store/HistoryStore.cpp && compilar'
qualquer camadas && prova camadas-store c_camadas "surr_store usando QGuiApplication" \
    'sed -i "s/target_link_libraries(surr_store PUBLIC Qt6::Core Qt6::Sql)/target_link_libraries(surr_store PUBLIC Qt6::Core Qt6::Sql Qt6::Gui)/" src/CMakeLists.txt \
     && sed -i "0,/^namespace surr {/s//#include <QGuiApplication>\nnamespace surr {\nQString plantado() { return QGuiApplication::platformName(); }/" src/store/HistoryStore.cpp && compilar' \
    'git checkout -- src/CMakeLists.txt src/store/HistoryStore.cpp && compilar'
qualquer log-limpo && prova log-limpo c_log_limpo "texto final do histórico num log" \
    'printf "\nvoid plantado(const surr::HistoryEntry &e) { qCInfo(SURR_STORE) << e.finalText; }\n" >> src/store/HistoryStore.cpp' \
    'git checkout -- src/store/HistoryStore.cpp'
qualquer cores && prova cores c_cores "cor hexadecimal solta num componente" \
    'sed -i "0,/^    id: card$/s//    id: card\n    property color plantada: \"#123456\"/" src/qml/components/Card.qml' \
    'git checkout -- src/qml/components/Card.qml'
qualquer cores && prova cores-rgba c_cores "Qt.rgba solto numa página" \
    'sed -i "0,/^    id: page$/s//    id: page\n    property color plantada: Qt.rgba(1, 0, 0, 1)/" src/qml/pages/PageApp.qml' \
    'git checkout -- src/qml/pages/PageApp.qml'

qualquer nome-do-app && prova nome-do-app c_nome_do_app "nome e domínio definidos só depois do QApplication" \
    'awk "/^    QApplication app\\(argc, argv\\);/{vista=1} !(!vista && /^    QCoreApplication::set(ApplicationName|OrganizationDomain)\\(/)" src/main.cpp > "$TMP/main.cpp" && cp "$TMP/main.cpp" src/main.cpp' \
    'git checkout -- src/main.cpp'
qualquer icone && prova icone c_icone "SVG do ícone de 22 px editado à mão, fora da grade" \
    'sed -i "s/<rect x=\"9\" y=\"5\" width=\"4\"/<rect x=\"8.5\" y=\"5\" width=\"4\"/" data/icons/22x22/br.com.cepify.Surr.svg' \
    'git checkout -- data/icons'
qualquer instala && prova instala-icones c_instala "ícones por tamanho fora da instalação" \
    'sed -i "/^foreach(_surr_icon_size/,/^endforeach()/d" data/CMakeLists.txt && rm -f "$PREFIXO"/share/icons/hicolor/*x*/apps/br.com.cepify.Surr.svg && compilar' \
    'git checkout -- data/CMakeLists.txt && compilar'
qualquer ajudante-isolado && prova ajudante-isolado c_ajudante_isolado "Qt6::Network linkado e usado no ajudante root" \
    'sed -i "s/target_link_libraries(surr_update_helper_core PUBLIC Qt6::Core)/target_link_libraries(surr_update_helper_core PUBLIC Qt6::Core Qt6::Network)/" helper/CMakeLists.txt \
     && sed -i "0,/^int main/s//#include <QNetworkAccessManager>\nstatic QNetworkAccessManager *kPlantado = nullptr;\nstatic auto kUsado = [] { return QNetworkAccessManager().supportedSchemes(); }();\nint main/" helper/main.cpp && compilar' \
    'git checkout -- helper/CMakeLists.txt helper/main.cpp && compilar'
qualquer ajudante-isolado && prova ajudante-isolado-src c_ajudante_isolado "código do daemon compilado no ajudante root" \
    'sed -i "s|    \${CMAKE_SOURCE_DIR}/src/core/ReleaseManifest.cpp|    \${CMAKE_SOURCE_DIR}/src/core/ReleaseManifest.cpp\n    \${CMAKE_SOURCE_DIR}/src/core/TextReplacer.cpp|" helper/CMakeLists.txt' \
    'git checkout -- helper/CMakeLists.txt'
qualquer atualizacao && prova atualizacao-chave c_atualizacao "impressão digital da lista diferente da do chaveiro" \
    'sed -i "s/^5/6/" data/chaves/atualizacoes.fpr' \
    'git checkout -- data/chaves/atualizacoes.fpr'
qualquer atualizacao && prova atualizacao-endereco c_atualizacao "endereço das releases de um pacote de teste" \
    'sed -i "s|https://github.com/DanielFreitasDev/surr/releases|http://127.0.0.1:8000/releases|" cmake/SurrUpdate.cmake' \
    'git checkout -- cmake/SurrUpdate.cmake'
qualquer atualizacao && prova atualizacao-polkit c_atualizacao "polkit liberando o ajudante sem senha" \
    'sed -i "s|<allow_active>auth_admin_keep</allow_active>|<allow_active>yes</allow_active>|" data/br.com.cepify.surr.atualizar.policy.in && compilar' \
    'git checkout -- data/br.com.cepify.surr.atualizar.policy.in && compilar'
qualquer atualizacao && prova atualizacao-postinst c_atualizacao "postinst sem o daemon-reload" \
    'sed -i "/systemctl --system daemon-reload/d" debian/surr.postinst' \
    'git checkout -- debian/surr.postinst'
qualquer atualizacao && prova atualizacao-promocao c_atualizacao "workflow que não promove a release" \
    'sed -i "/gh release edit \"\$RELEASE_TAG\"/d" .github/workflows/pacote-deb.yml' \
    'git checkout -- .github/workflows/pacote-deb.yml'
qualquer atualizacao && prova atualizacao-ordem c_atualizacao "release promovida antes de anexar os arquivos" \
    'sed -i "s|gh release upload \"\$RELEASE_TAG\"|gh release edit \"\$RELEASE_TAG\" --prerelease=false --latest\n          &|" .github/workflows/pacote-deb.yml' \
    'git checkout -- .github/workflows/pacote-deb.yml'

echo
echo "| Check | Defeito plantado | rc no real | rc com o defeito | rc desfeito | sabe ficar vermelho |"
echo "|---|---|---|---|---|---|"
printf '%s\n' "${RESULTADO[@]}"
for r in "${RESULTADO[@]}"; do
    case "$r" in *"| NÃO |") exit 1 ;; esac
done
exit 0
