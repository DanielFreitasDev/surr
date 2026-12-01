set(SURR_BIN "${KDE_INSTALL_FULL_BINDIR}/surr")
configure_file(br.com.cepify.Surr.desktop.in
               ${CMAKE_CURRENT_BINARY_DIR}/br.com.cepify.Surr.desktop @ONLY)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/br.com.cepify.Surr.desktop
        DESTINATION ${KDE_INSTALL_APPDIR})

install(FILES br.com.cepify.Surr.metainfo.xml
        DESTINATION ${KDE_INSTALL_METAINFODIR})

# Ícone escalável: a bandeja e o menu resolvem pelo nome do app-id.
install(FILES icons/br.com.cepify.Surr.svg
        DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps)

# Configuração das notificações do KNotification.
install(FILES surr.notifyrc
        DESTINATION ${KDE_INSTALL_DATAROOTDIR}/knotifications6)

# Modelo do VAD (Silero v6.2, MIT). O único modelo versionado: o build confere
# o SHA-256 antes de instalar, para um arquivo trocado ou corrompido falhar
# aqui e não virar um filtro de silêncio que descarta fala em silêncio.
set(SURR_VAD_SHA256 "0d871a800c420fdd5d1b17a3aea4296d1c39608f0ff4a9295eb76457eb1c88e6")
file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/models/${SURR_VAD_MODEL_NAME}" _surr_vad_sha)
if(NOT _surr_vad_sha STREQUAL SURR_VAD_SHA256)
    message(FATAL_ERROR "SHA-256 do modelo do VAD não confere: ${_surr_vad_sha}")
endif()
install(FILES models/${SURR_VAD_MODEL_NAME} models/LICENSE.silero-vad
        DESTINATION ${KDE_INSTALL_DATADIR}/surr/models)

# Clipe de fala (FLEURS, CC-BY 4.0) para o botão "Testar" do modo Local.
install(FILES clips/teste-ptbr.wav DESTINATION ${KDE_INSTALL_DATADIR}/surr/clips)
