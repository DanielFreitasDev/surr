# Self-update by surr itself (0.9): where the new version comes from, who signs
# it and where the installed pieces live. The design is in docs/plan/0.9-UPDATE.md.
#
# Plain variables on purpose, not cache variables: the release package has no
# way to swap the key or the address through -D. The test package
# (tools/update/) swaps the files in a copy of the source.

# The fingerprint of the key that signs the releases lives in a single file,
# which the release workflow and the "update" check of verify.sh also read.
file(STRINGS "${CMAKE_SOURCE_DIR}/data/keys/updates.fpr" _surr_update_fprs
     REGEX "^[0-9A-F]+$")
if(NOT _surr_update_fprs)
    message(FATAL_ERROR "data/keys/updates.fpr has no fingerprint")
endif()
string(REPLACE ";" "," SURR_UPDATE_KEY_FINGERPRINTS "${_surr_update_fprs}")

set(SURR_UPDATE_RELEASES_URL "https://github.com/DanielFreitasDev/surr/releases")
set(SURR_UPDATE_KEYRING_INSTALLED "${KDE_INSTALL_FULL_DATADIR}/surr/keys/updates.gpg")
set(SURR_UPDATE_HELPER_INSTALLED "${KDE_INSTALL_FULL_LIBEXECDIR}/surr-update-helper")
# Only the surr that runs from this path, with dpkg reporting the same version,
# installs itself: a locally built copy (~/.local, build) only gets the notice.
set(SURR_UPDATE_PACKAGED_BINARY "${KDE_INSTALL_FULL_BINDIR}/surr")
set(SURR_UPDATE_POLKIT_ACTION "br.com.cepify.surr.atualizar")
set(SURR_UPDATE_POLKIT_POLICY_INSTALLED
    "${KDE_INSTALL_FULL_DATADIR}/polkit-1/actions/${SURR_UPDATE_POLKIT_ACTION}.policy")
# System unit that rolls back an interrupted update at boot. It lives in
# <prefix>/lib/systemd/system: /usr/lib/systemd/system in the package.
set(SURR_UPDATE_SYSTEMD_UNIT_DIR "${CMAKE_INSTALL_PREFIX}/lib/systemd/system")
