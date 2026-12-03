#!/bin/bash
# Roda DENTRO do contêiner do e2e-ajudante.sh, como root. Cada cenário parte do
# surr 0.9.0-1 instalado e confere, no fim, a versão no dpkg, o arquivo que o
# pacote instalou, o diário da transação e o dpkg --audit.
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive LC_ALL=C.UTF-8

# APT pelo espelho HTTPS, como no workflow do pacote, e pelo proxy se houver.
sed -i -E 's@http://(archive|security)\.ubuntu\.com/ubuntu/?@https://azure.archive.ubuntu.com/ubuntu/@g' \
    /etc/apt/sources.list.d/ubuntu.sources
printf '%s\n' 'Acquire::https::CaInfo "/surr-apt-ca.crt";' 'Acquire::Retries "3";' > /etc/apt/apt.conf.d/85surr-e2e
if [[ -n "${APT_PROXY:-}" ]]; then
    printf 'Acquire::http::Proxy "%s";\nAcquire::https::Proxy "%s";\n' "$APT_PROXY" "$APT_PROXY" \
        > /etc/apt/apt.conf.d/86surr-proxy
fi
apt-get update -qq >/dev/null
apt-get install -y -qq --no-install-recommends libqt6core6t64 gpgv gnupg >/dev/null

AJUDANTE=/surr-bin/surr-update-helper-e2e
ESTADO=/var/lib/surr-e2e
LOG=/tmp/ajudante.log
: > "$LOG"

# Chave descartável e o "chaveiro instalado" com ela.
export GNUPGHOME=$(mktemp -d)
chmod 700 "$GNUPGHOME"
gera_chave() {
    gpg --batch -q --pinentry-mode loopback --passphrase '' --quick-gen-key "$1" ed25519 sign never 2>/dev/null
    gpg --batch --with-colons --list-keys "$1" | awk -F: '/^fpr:/ {print $10; exit}'
}
FPR=$(gera_chave 'E2E do surr <e2e@example.invalid>')
OUTRA=$(gera_chave 'Outra chave <outra@example.invalid>')
CHAVEIRO=/root/chaveiro.gpg
gpg --batch --export "$FPR" > "$CHAVEIRO"

# Pacotes "surr" falsos: cada um instala um arquivo com a própria versão.
pacote() { # versão [preinst|postinst que falha]
    local v=$1 quebra=${2:-} raiz=/tmp/pacote-$1
    rm -rf "$raiz"
    mkdir -p "$raiz/DEBIAN" "$raiz/usr/share/surr-teste"
    echo "$v" > "$raiz/usr/share/surr-teste/versao"
    (cd "$raiz" && md5sum usr/share/surr-teste/versao > DEBIAN/md5sums)
    printf 'Package: surr\nVersion: %s\nArchitecture: amd64\nMaintainer: E2E <e2e@example.invalid>\nDescription: pacote falso do teste do ajudante\n' \
        "$v" > "$raiz/DEBIAN/control"
    if [[ -n "$quebra" ]]; then
        printf '#!/bin/sh\necho "%s falhando de propósito" >&2\nexit 1\n' "$quebra" > "$raiz/DEBIAN/$quebra"
        chmod 755 "$raiz/DEBIAN/$quebra"
    fi
    dpkg-deb --root-owner-group --build "$raiz" "/tmp/surr_${v}_amd64.deb" >/dev/null
}
pacote 0.9.0-1
pacote 0.9.1-1
pacote 0.9.2-1 preinst
pacote 0.9.3-1 postinst
pacote 0.9.4-1

useradd -m -d /srv/teste teste
UID_TESTE=$(id -u teste)
FONTE=/srv/teste/atualizacao

preparar() { # de para [impressão digital de quem assina]
    local de=$1 para=$2 assinante=${3:-$FPR}
    rm -rf "$FONTE"
    mkdir -p "$FONTE"
    for par in "novo:$para" "anterior:$de"; do
        local nome=${par%%:*} versao=${par#*:}
        bash /roteiro/manifesto.sh "/tmp/surr_${versao}_amd64.deb" > "$FONTE/$nome.json"
        gpg --batch -q --yes --pinentry-mode loopback --passphrase '' --local-user "$assinante" \
            --output "$FONTE/$nome.json.sig" --detach-sign "$FONTE/$nome.json"
        cp "/tmp/surr_${versao}_amd64.deb" "$FONTE/$nome.deb"
    done
    chown -R teste: "$FONTE"
}

base() { # surr 0.9.0-1 instalado e nenhuma transação
    rm -rf "$ESTADO"
    dpkg --purge surr >/dev/null 2>&1 || true
    dpkg -i /tmp/surr_0.9.0-1_amd64.deb >/dev/null
}

# Conversa com o ajudante pelo protocolo. $1 responde ao "ready", $2 ao
# "installed": "EOF" fecha o stdin, "KILL" mata o ajudante com SIGKILL ali.
# CRASH_AT simula a morte logo depois de gravar aquela etapa no diário.
conversar() {
    local ao_ready=$1 ao_installed=$2 de=$3 para=$4
    local extra=()
    [[ -n "${CRASH_AT:-}" ]] && extra=(--crash-at "$CRASH_AT")
    coproc AJ { PKEXEC_UID=$UID_TESTE exec "$AJUDANTE" apply --state "$ESTADO" --keyring "$CHAVEIRO" \
        --fingerprint "$FPR" --source "$FONTE" --from "$de" --to "$para" "${extra[@]}" 2>>"$LOG"; }
    local pid=$AJ_PID entrada saida
    # Cópias dos descritores: o bash fecha os do coproc quando ele termina.
    exec {saida}<&"${AJ[0]}" {entrada}>&"${AJ[1]}"
    responder() {
        case $1 in
            EOF) exec {entrada}>&- ;;
            KILL) kill -9 "$pid" ;;
            *) echo "$1" >&"$entrada" ;;
        esac
    }
    while IFS= read -r linha <&"$saida"; do
        echo "    < $linha"
        case $linha in
            ready) responder "$ao_ready" ;;
            "installed "*) responder "$ao_installed" ;;
        esac
    done
    wait "$pid" && RC=0 || RC=$?
    exec {saida}<&- 2>/dev/null || true
    exec {entrada}>&- 2>/dev/null || true
}

recuperar() {
    "$AJUDANTE" recover --state "$ESTADO" --keyring "$CHAVEIRO" --fingerprint "$FPR" 2>>"$LOG" && RC=0 || RC=$?
    echo "    < (recover saiu com $RC)"
}

FALHAS=0
CENARIOS=0
cenario() {
    CENARIOS=$((CENARIOS + 1))
    echo
    echo "## $*"
}
verifica() { # saída esperada, versão esperada, diário (sim|nao)
    local rc_esperado=$1 versao=$2 diario=$3 ok=1
    local dpkg_diz arquivo auditoria
    dpkg_diz=$(dpkg-query -W -f='${db:Status-Abbrev}|${Version}' surr 2>/dev/null || true)
    arquivo=$(cat /usr/share/surr-teste/versao 2>/dev/null || true)
    auditoria=$(dpkg --audit 2>&1 || true)
    [[ "$RC" == "$rc_esperado" ]] || { echo "    ✗ saída $RC, esperava $rc_esperado"; ok=0; }
    [[ "$dpkg_diz" == "ii |$versao" ]] || { echo "    ✗ o dpkg diz '$dpkg_diz', esperava 'ii |$versao'"; ok=0; }
    [[ "$arquivo" == "$versao" ]] || { echo "    ✗ o arquivo instalado é '$arquivo', esperava '$versao'"; ok=0; }
    if [[ "$diario" == sim ]]; then
        [[ -f "$ESTADO/transacao.json" ]] || { echo "    ✗ esperava o diário pendente"; ok=0; }
    else
        [[ ! -e "$ESTADO/transacao.json" ]] || { echo "    ✗ sobrou o diário: $(cat "$ESTADO/transacao.json")"; ok=0; }
        local pastas
        pastas=$(find "$ESTADO" -mindepth 1 -maxdepth 1 -type d 2>/dev/null | wc -l)
        [[ "$pastas" == 0 ]] || { echo "    ✗ sobraram $pastas pastas de transação"; ok=0; }
    fi
    [[ -z "$auditoria" ]] || { echo "    ✗ dpkg --audit: $auditoria"; ok=0; }
    if ((ok)); then
        echo "    ✓ saída $RC, dpkg em $versao, arquivo certo, diário: $diario, dpkg --audit limpo"
    else
        FALHAS=$((FALHAS + 1))
    fi
}

cenario "1. sucesso: 0.9.0 → 0.9.1, confirmada"
base; preparar 0.9.0-1 0.9.1-1
conversar install commit 0.9.0-1 0.9.1-1
verifica 0 0.9.1-1 nao

cenario "2. o supervisor manda voltar depois de instalar"
base; preparar 0.9.0-1 0.9.1-1
conversar install rollback 0.9.0-1 0.9.1-1
verifica 4 0.9.0-1 nao

cenario "3. o supervisor some depois de instalar (fim do stdin)"
base; preparar 0.9.0-1 0.9.1-1
conversar install EOF 0.9.0-1 0.9.1-1
verifica 4 0.9.0-1 nao

cenario "4. cancelada antes de instalar (fim do stdin no ready)"
base; preparar 0.9.0-1 0.9.1-1
conversar EOF commit 0.9.0-1 0.9.1-1
verifica 3 0.9.0-1 nao

cenario "5. o preinst da versão nova falha"
base; preparar 0.9.0-1 0.9.2-1
conversar install commit 0.9.0-1 0.9.2-1
verifica 4 0.9.0-1 nao

cenario "6. o postinst da versão nova falha (o dpkg fica pela metade)"
base; preparar 0.9.0-1 0.9.3-1
conversar install commit 0.9.0-1 0.9.3-1
verifica 4 0.9.0-1 nao

cenario "7. o ajudante morre (SIGKILL) com a versão nova instalada; o recover do boot desfaz"
base; preparar 0.9.0-1 0.9.1-1
conversar install KILL 0.9.0-1 0.9.1-1
verifica 137 0.9.1-1 sim
recuperar
verifica 0 0.9.0-1 nao

for etapa in preparing prepared installing installed committed; do
    esperada=0.9.0-1
    [[ $etapa == committed ]] && esperada=0.9.1-1
    cenario "8. morte simulada logo depois de gravar \"$etapa\"; o recover deixa a $esperada"
    base; preparar 0.9.0-1 0.9.1-1
    CRASH_AT=$etapa conversar install commit 0.9.0-1 0.9.1-1
    recuperar
    verifica 0 "$esperada" nao
done

cenario "9. manifesto assinado por uma chave que não está no chaveiro"
base; preparar 0.9.0-1 0.9.1-1 "$OUTRA"
conversar install commit 0.9.0-1 0.9.1-1
verifica 2 0.9.0-1 nao

cenario "10. pacote trocado depois de assinado"
base; preparar 0.9.0-1 0.9.1-1
cp /tmp/surr_0.9.2-1_amd64.deb "$FONTE/novo.deb"
chown teste: "$FONTE/novo.deb"
conversar install commit 0.9.0-1 0.9.1-1
verifica 2 0.9.0-1 nao

cenario "11. depois de uma queda, a pessoa instalou outra versão à mão: o recover não desfaz a escolha dela"
base; preparar 0.9.0-1 0.9.1-1
CRASH_AT=installed conversar install commit 0.9.0-1 0.9.1-1
dpkg -i /tmp/surr_0.9.4-1_amd64.deb >/dev/null
recuperar
verifica 0 0.9.4-1 nao

cenario "12. a versão nova trocou o chaveiro: a volta confere o .deb anterior pela soma do diário"
base; preparar 0.9.0-1 0.9.1-1
CRASH_AT=installed conversar install commit 0.9.0-1 0.9.1-1
cp "$CHAVEIRO" /root/chaveiro.guardado
echo "chaveiro da versão nova, sem a chave antiga" > "$CHAVEIRO"
recuperar
verifica 0 0.9.0-1 nao
cp /root/chaveiro.guardado "$CHAVEIRO"

echo
echo "== $((CENARIOS - FALHAS)) de $CENARIOS cenários certos"
if ((FALHAS)); then
    echo "== log do ajudante:"
    tail -60 "$LOG"
fi
exit "$FALHAS"
