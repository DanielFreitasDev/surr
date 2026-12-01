#!/usr/bin/env bash
#
# reverter.sh — devolve a instalação do surr à 0.1.0 guardada no backup.
#
# Uso:
#   tools/plano/reverter.sh --simular        mostra o que faria, sem mudar nada
#   tools/plano/reverter.sh                  reverte o binário e os arquivos instalados
#   tools/plano/reverter.sh --com-surrrc     também devolve o ~/.config/surrrc antigo
#
# O backup mora em ~/.local/share/surr-backup/0.1.0/ (criado no plano 0.2, F0.4),
# com os caminhos relativos ao $HOME e um SHA256SUMS. Nada é restaurado se as
# somas não baterem: um backup corrompido trocaria um problema por outro.
#
# O surrrc fica de fora por padrão: um surrrc gravado pela 0.2 funciona na
# 0.1.0 (ela ignora chave desconhecida e cai na Groq se o serviço for `local`),
# e devolver o antigo descartaria o que o usuário tiver mudado depois.
#
# Os dados do usuário (~/.local/share/surr: histórico, gravações e modelos)
# nunca são apagados por este script.

set -u -o pipefail

BACKUP="${SURR_BACKUP_DIR:-$HOME/.local/share/surr-backup/0.1.0}"
UNIDADE="app-br.com.cepify.Surr@autostart.service"
SIMULAR=0
COM_SURRRC=0

for arg in "$@"; do
    case "$arg" in
        --simular) SIMULAR=1 ;;
        --com-surrrc) COM_SURRRC=1 ;;
        -h|--help) sed -n '2,20p' "$0"; exit 0 ;;
        *) echo "opção desconhecida: $arg" >&2; exit 2 ;;
    esac
done

faz() {
    if [ "$SIMULAR" -eq 1 ]; then
        printf '[simular] %s\n' "$*"
    else
        printf '%s\n' "$*"
        "$@"
    fi
}

[ -d "$BACKUP" ] || { echo "backup não encontrado: $BACKUP" >&2; exit 1; }

echo "== conferindo o backup em $BACKUP"
( cd "$BACKUP" && sha256sum --quiet -c SHA256SUMS ) || {
    echo "as somas do backup não batem; nada foi alterado" >&2
    exit 1
}
echo "   somas OK"

# Arquivos que só existem a partir da 0.2. Saem para a 0.1.0 não conviver com
# um motor que ela não conhece. A lista vem do manifesto da instalação da 0.2,
# quando existir, mais os caminhos conhecidos.
NOVOS=(
    "$HOME/.local/bin/surr-engine"
    "$HOME/.local/libexec/surr-engine"
    "$HOME/.local/share/surr-engine"
)
for manifesto in build-install/install_manifest.txt; do
    if [ -f "$manifesto" ]; then
        while IFS= read -r caminho; do
            rel="${caminho#"$HOME"/}"
            [ -e "$BACKUP/$rel" ] || NOVOS+=("$caminho")
        done < "$manifesto"
    fi
done

echo "== parando o daemon ($UNIDADE)"
faz systemctl --user stop "$UNIDADE"

echo "== removendo o que é só da 0.2"
for f in "${NOVOS[@]}"; do
    case "$f" in
        "$HOME"/.local/share/surr|"$HOME"/.local/share/surr/*) continue ;;  # dados do usuário
    esac
    [ -e "$f" ] && faz rm -rf -- "$f"
done

echo "== restaurando os arquivos da 0.1.0"
while read -r _soma rel; do
    [ "$rel" = "SHA256SUMS" ] && continue
    if [ "$rel" = ".config/surrrc" ] && [ "$COM_SURRRC" -eq 0 ]; then
        echo "   (surrrc mantido; use --com-surrrc para devolver o antigo)"
        continue
    fi
    faz install -D -p -m "$(stat -c %a "$BACKUP/$rel")" "$BACKUP/$rel" "$HOME/$rel"
done < "$BACKUP/SHA256SUMS"

echo "== iniciando o daemon"
faz systemctl --user start "$UNIDADE"

if [ "$SIMULAR" -eq 0 ]; then
    echo "== versão instalada agora"
    "$HOME/.local/bin/surr" --version 2>/dev/null || true
fi
echo "pronto"
