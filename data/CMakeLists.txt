set(SURR_BIN "${KDE_INSTALL_FULL_BINDIR}/surr")
configure_file(br.com.cepify.Surr.desktop.in
               ${CMAKE_CURRENT_BINARY_DIR}/br.com.cepify.Surr.desktop @ONLY)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/br.com.cepify.Surr.desktop
        DESTINATION ${KDE_INSTALL_APPDIR})

install(FILES br.com.cepify.Surr.metainfo.xml
        DESTINATION ${KDE_INSTALL_METAINFODIR})

# Application icon: the menu, the task bar, Alt+Tab and the notifications
# resolve it by the app-id name. One drawing per size Plasma asks for
# (16, 22, 24 and 32), on that size's pixel grid, and the scalable one (the 48
# drawing) for the others: a single scaled SVG blurs the microphone at small
# sizes. The files come from tools/design/icon.py.
install(FILES icons/br.com.cepify.Surr.svg
        DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps)
foreach(_surr_icon_size 16 22 24 32)
    install(FILES icons/${_surr_icon_size}x${_surr_icon_size}/br.com.cepify.Surr.svg
            DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/${_surr_icon_size}x${_surr_icon_size}/apps)
endforeach()

# KNotification configuration.
install(FILES surr.notifyrc
        DESTINATION ${KDE_INSTALL_DATAROOTDIR}/knotifications6)

# VAD model (Silero v6.2, MIT). The only versioned model: the build checks the
# SHA-256 before installing, so a swapped or corrupted file fails here instead
# of becoming a silence filter that silently discards speech.
set(SURR_VAD_SHA256 "0d871a800c420fdd5d1b17a3aea4296d1c39608f0ff4a9295eb76457eb1c88e6")
file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/models/${SURR_VAD_MODEL_NAME}" _surr_vad_sha)
if(NOT _surr_vad_sha STREQUAL SURR_VAD_SHA256)
    message(FATAL_ERROR "The VAD model SHA-256 does not match: ${_surr_vad_sha}")
endif()
install(FILES models/${SURR_VAD_MODEL_NAME} models/LICENSE.silero-vad
        DESTINATION ${KDE_INSTALL_DATADIR}/surr/models)

# Speech clip (FLEURS, CC-BY 4.0) for the "Test" button of Local mode.
install(FILES clips/sample-ptbr.wav DESTINATION ${KDE_INSTALL_DATADIR}/surr/clips)

# Update (0.9): the public key that verifies the releases, the polkit action
# that authorizes the root helper and the unit that rolls back an interrupted
# update at boot (cmake/SurrUpdate.cmake).
install(FILES keys/updates.gpg DESTINATION ${KDE_INSTALL_DATADIR}/surr/keys)
configure_file(br.com.cepify.surr.atualizar.policy.in
               ${CMAKE_CURRENT_BINARY_DIR}/${SURR_UPDATE_POLKIT_ACTION}.policy @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${SURR_UPDATE_POLKIT_ACTION}.policy
        DESTINATION ${KDE_INSTALL_DATADIR}/polkit-1/actions)
configure_file(surr-atualizacao-recuperar.service.in
               ${CMAKE_CURRENT_BINARY_DIR}/surr-atualizacao-recuperar.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/surr-atualizacao-recuperar.service
        DESTINATION ${SURR_UPDATE_SYSTEMD_UNIT_DIR})
