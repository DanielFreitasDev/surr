# Atualização pelo próprio surr (0.9): de onde vem a versão nova, quem assina
# e onde moram as peças instaladas. O desenho está em docs/plano/0.9-ATUALIZACAO.md.
#
# Variáveis comuns de propósito, não de cache: o pacote da release não tem como
# trocar a chave ou o endereço por -D. O pacote de teste (tools/atualizacao/)
# troca os arquivos numa cópia do fonte.

# A impressão digital da chave que assina as releases mora num arquivo só, que
# o workflow da release e o check "atualizacao" do verificar.sh também leem.
file(STRINGS "${CMAKE_SOURCE_DIR}/data/chaves/atualizacoes.fpr" _surr_update_fprs
     REGEX "^[0-9A-F]+$")
if(NOT _surr_update_fprs)
    message(FATAL_ERROR "data/chaves/atualizacoes.fpr não tem impressão digital")
endif()
string(REPLACE ";" "," SURR_UPDATE_KEY_FINGERPRINTS "${_surr_update_fprs}")

set(SURR_UPDATE_RELEASES_URL "https://github.com/DanielFreitasDev/surr/releases")
set(SURR_UPDATE_KEYRING_INSTALLED "${KDE_INSTALL_FULL_DATADIR}/surr/chaves/atualizacoes.gpg")
set(SURR_UPDATE_HELPER_INSTALLED "${KDE_INSTALL_FULL_LIBEXECDIR}/surr-update-helper")
# Só o surr que roda deste caminho, com o dpkg dizendo a mesma versão, se
# instala sozinho: o compilado (~/.local, build) recebe só o aviso.
set(SURR_UPDATE_PACKAGED_BINARY "${KDE_INSTALL_FULL_BINDIR}/surr")
set(SURR_UPDATE_POLKIT_ACTION "br.com.cepify.surr.atualizar")
set(SURR_UPDATE_POLKIT_POLICY_INSTALLED
    "${KDE_INSTALL_FULL_DATADIR}/polkit-1/actions/${SURR_UPDATE_POLKIT_ACTION}.policy")
# Unidade de sistema que desfaz no boot uma atualização interrompida. Fica em
# <prefixo>/lib/systemd/system: /usr/lib/systemd/system no pacote.
set(SURR_UPDATE_SYSTEMD_UNIT_DIR "${CMAKE_INSTALL_PREFIX}/lib/systemd/system")
