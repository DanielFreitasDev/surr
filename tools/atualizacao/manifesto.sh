#!/usr/bin/env bash
# Gera o manifesto de atualização (surr-atualizacao.json) de um .deb do surr,
# na saída padrão. Quem lê é o src/core/ReleaseManifest.cpp: os dois mudam
# juntos, e o teste releasemanifest passa o que este script gera pelo leitor.
#
# Uso: tools/atualizacao/manifesto.sh dist/surr_0.9.0-1_amd64.deb > surr-atualizacao.json
set -euo pipefail

deb="${1:?uso: manifesto.sh <surr_VERSÃO_ARQ.deb>}"
[[ -f "$deb" ]] || { echo "não achei $deb" >&2; exit 2; }

pacote=$(dpkg-deb --field "$deb" Package)
versao_pacote=$(dpkg-deb --field "$deb" Version)
arquitetura=$(dpkg-deb --field "$deb" Architecture)
arquivo=$(basename "$deb")
versao=${versao_pacote%-*}
sha256=$(sha256sum "$deb" | cut -d' ' -f1)
bytes=$(stat -c %s "$deb")

# As mesmas regras do leitor: o que sair daqui ele aceita, e nada mais.
falha() { echo "manifesto recusado: $*" >&2; exit 1; }
[[ "$pacote" == surr ]] || falha "o pacote é $pacote, não surr"
[[ "$versao" =~ ^[0-9]+\.[0-9]+\.[0-9]+(~[0-9A-Za-z.]+)?$ ]] || falha "versão do aplicativo inválida: $versao"
[[ "${versao_pacote#"$versao"}" =~ ^-[0-9]+$ ]] || falha "revisão do pacote inválida: $versao_pacote"
[[ "$arquitetura" =~ ^[a-z0-9]+$ ]] || falha "arquitetura inválida: $arquitetura"
[[ "$arquivo" == "surr_${versao_pacote}_${arquitetura}.deb" ]] || falha "o nome $arquivo não corresponde à versão $versao_pacote"
[[ "$sha256" =~ ^[0-9a-f]{64}$ ]] || falha "SHA-256 inválido"
(( bytes > 0 && bytes <= 268435456 )) || falha "tamanho fora do limite: $bytes"

printf '{\n  "format": 1,\n  "version": "%s",\n  "package": {\n    "file": "%s",\n    "version": "%s",\n    "architecture": "%s",\n    "sha256": "%s",\n    "bytes": %s\n  }\n}\n' \
    "$versao" "$arquivo" "$versao_pacote" "$arquitetura" "$sha256" "$bytes"
