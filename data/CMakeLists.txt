set(SURR_BIN "${KDE_INSTALL_FULL_BINDIR}/surr")
configure_file(br.com.cepify.Surr.desktop.in
               ${CMAKE_CURRENT_BINARY_DIR}/br.com.cepify.Surr.desktop @ONLY)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/br.com.cepify.Surr.desktop
        DESTINATION ${KDE_INSTALL_APPDIR})

install(FILES br.com.cepify.Surr.metainfo.xml
        DESTINATION ${KDE_INSTALL_METAINFODIR})

# Ícone do aplicativo: o menu, a barra de tarefas, o Alt+Tab e as notificações
# resolvem pelo nome do app-id. Um desenho por tamanho em que o Plasma o pede
# (16, 22, 24 e 32), na grade de pixels daquele tamanho, e o escalável (de 48)
# para os outros: um SVG só, escalado, borra o microfone nos pequenos. Os
# arquivos saem do tools/design/icone.py.
install(FILES icons/br.com.cepify.Surr.svg
        DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps)
foreach(_surr_icon_size 16 22 24 32)
    install(FILES icons/${_surr_icon_size}x${_surr_icon_size}/br.com.cepify.Surr.svg
            DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/${_surr_icon_size}x${_surr_icon_size}/apps)
endforeach()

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

# Atualização (0.9): a chave pública que confere as releases, a ação do
# polkit que autoriza o ajudante root e a unidade que desfaz no boot uma
# atualização interrompida (cmake/SurrUpdate.cmake).
install(FILES chaves/atualizacoes.gpg DESTINATION ${KDE_INSTALL_DATADIR}/surr/chaves)
configure_file(br.com.cepify.surr.atualizar.policy.in
               ${CMAKE_CURRENT_BINARY_DIR}/${SURR_UPDATE_POLKIT_ACTION}.policy @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${SURR_UPDATE_POLKIT_ACTION}.policy
        DESTINATION ${KDE_INSTALL_DATADIR}/polkit-1/actions)
configure_file(surr-atualizacao-recuperar.service.in
               ${CMAKE_CURRENT_BINARY_DIR}/surr-atualizacao-recuperar.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/surr-atualizacao-recuperar.service
        DESTINATION ${SURR_UPDATE_SYSTEMD_UNIT_DIR})
