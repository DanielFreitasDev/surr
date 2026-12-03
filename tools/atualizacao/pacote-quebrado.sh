#!/usr/bin/env bash
# Gera um pacote QUEBRADO de propósito para a prova humana da volta (0.9): a
# partir de um .deb de teste, com outra versão, e o /usr/bin/surr trocado por um
# script que diz a versão nova (passa na conferência dos arquivos) mas não sobe
# (falha na prova do daemon novo). O supervisor tem de parar o novo, mandar o
# ajudante reinstalar o anterior, devolver o histórico e subir o anterior.
#
# Uso: tools/atualizacao/pacote-quebrado.sh <base.deb> <versão nova> <saída>
# Ex.:  tools/atualizacao/pacote-quebrado.sh /tmp/pacotes/surr_0.8.91-1_amd64.deb 0.8.92 /tmp/pacotes
set -euo pipefail

base="${1:?uso: pacote-quebrado.sh <base.deb> <versão nova> <saída>}"
versao="${2:?falta a versão nova}"
saida="${3:?falta a pasta de saída}"
[[ "$versao" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "versão inválida: $versao" >&2; exit 2; }

trabalho=$(mktemp -d)
trap 'rm -rf "$trabalho"' EXIT
dpkg-deb -R "$base" "$trabalho/raiz"
sed -i -E "s/^Version: .*/Version: $versao-1/" "$trabalho/raiz/DEBIAN/control"
cat > "$trabalho/raiz/usr/bin/surr" <<EOF
#!/bin/sh
# Pacote QUEBRADO de propósito (prova da volta da atualização): diz a versão,
# mas o daemon não sobe.
if [ "\$1" = "--version" ]; then
    echo "Surr $versao"
    exit 0
fi
exit 1
EOF
chmod 755 "$trabalho/raiz/usr/bin/surr"
# O dpkg --verify do ajudante confere os arquivos pelo md5sums do pacote.
(cd "$trabalho/raiz" && find . -path ./DEBIAN -prune -o -type f -print | sed 's|^\./||' | sort \
    | xargs -d '\n' md5sum > DEBIAN/md5sums)
mkdir -p "$saida"
dpkg-deb --root-owner-group --build "$trabalho/raiz" "$saida/surr_${versao}-1_amd64.deb" >/dev/null
echo "$saida/surr_${versao}-1_amd64.deb (quebrado de propósito)"
