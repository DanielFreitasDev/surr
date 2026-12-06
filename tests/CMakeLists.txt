include(ECMAddTests)

ecm_add_test(WavWriterTest.cpp
    TEST_NAME wavwriter
    LINK_LIBRARIES surr_core Qt6::Test)

ecm_add_test(DictationStateMachineTest.cpp
    TEST_NAME statemachine
    LINK_LIBRARIES surr_core Qt6::Test)

ecm_add_test(ProviderTest.cpp
    TEST_NAME provider
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.8: o catálogo da nuvem e o pedido de cada provedor, contra um servidor falso.
ecm_add_test(CloudProviderTest.cpp
    TEST_NAME cloudprovider
    LINK_LIBRARIES surr_core Qt6::Test)

ecm_add_test(PortalPathsTest.cpp
    TEST_NAME portalpaths
    LINK_LIBRARIES surr_core Qt6::Test)

ecm_add_test(PcmConverterTest.cpp
    TEST_NAME pcmconverter
    LINK_LIBRARIES surr_core Qt6::Test)

ecm_add_test(ProxyResolverTest.cpp
    TEST_NAME proxyresolver
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.9: o formato da release para a atualização (versões como o dpkg, manifesto,
# assinatura com chave descartável). Usa dpkg, dpkg-deb, gpg e gpgv quando há.
ecm_add_test(ReleaseManifestTest.cpp
    TEST_NAME releasemanifest
    LINK_LIBRARIES surr_core Qt6::Test)
target_compile_definitions(releasemanifest PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# 0.9: o ajudante root da atualização, sem root: gpgv e dpkg-deb de verdade,
# apt-get e dpkg falsos, e uma queda simulada em cada etapa.
ecm_add_test(UpdateHelperTest.cpp
    TEST_NAME updatehelper
    LINK_LIBRARIES surr_update_helper_core Qt6::Test)
target_compile_definitions(updatehelper PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
# A mesma transação com chave e pasta por argumento, para a prova como root em
# contêiner (tools/atualizacao/e2e-ajudante.sh). Nunca é instalado.
add_executable(surr-update-helper-e2e UpdateHelperE2eMain.cpp)
target_link_libraries(surr-update-helper-e2e PRIVATE surr_update_helper_core)

# 0.9: a verificação de versão nova e a preparação da pasta para o ajudante,
# contra o servidor falso, com assinatura de verdade; e a agenda dos avisos.
ecm_add_test(UpdateCheckerTest.cpp
    TEST_NAME updatechecker
    LINK_LIBRARIES surr_core Qt6::Test)
target_compile_definitions(updatechecker PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# 0.9: o Atualizar procura de novo na hora do clique (releases assinadas no
# servidor falso, XDG temporário, bandeja sem ícone; nenhum processo sobe).
ecm_add_test(UpdateManagerTest.cpp
    TEST_NAME updatemanager
    LINK_LIBRARIES surr_ui Qt6::Test)
target_compile_definitions(updatemanager PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# 0.9: o supervisor da atualização (ordem das coisas, confirmar ou voltar),
# com o backend falso: sem pkexec, D-Bus ou processo nenhum.
ecm_add_test(UpdateSupervisorTest.cpp
    TEST_NAME updatesupervisor
    LINK_LIBRARIES surr_ui Qt6::Test)

# 0.9: a marca de uma atualização que parou no meio, resolvida pelo daemon
# antes de abrir o histórico (devolve o banco migrado, nunca apaga fora).
ecm_add_test(UpdateRecoveryTest.cpp
    TEST_NAME updaterecovery
    LINK_LIBRARIES surr_ui Qt6::Sql Qt6::Test)

# Cada notificação acha o seu evento no notifyrc do repositório (da 0.1 à
# 0.8, nenhuma achava: procuravam o Surr.notifyrc). O barramento de sessão
# aponta para lugar nenhum: nada aparece na área de trabalho de quem testa.
ecm_add_test(NotificationsTest.cpp
    TEST_NAME notifications
    LINK_LIBRARIES surr_ui Qt6::Test)
target_compile_definitions(notifications PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
set_tests_properties(notifications PROPERTIES
    ENVIRONMENT "DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/surr-teste")

# 0.9: o daemon sai limpo pelo quitForUpdate, o caminho de toda atualização
# (instância isolada, XDG temporário, barramento próprio sem ativação).
# Sem dbus-run-session ou gdbus, o teste é pulado (77).
add_test(NAME saida-limpa
    COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/saida_limpa.sh" "$<TARGET_FILE:surr>"
            "${CMAKE_CURRENT_SOURCE_DIR}/barramento-isolado.conf")
set_tests_properties(saida-limpa PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 90)

ecm_add_test(TextReplacerTest.cpp
    TEST_NAME textreplacer
    LINK_LIBRARIES surr_core Qt6::Test)

# Precisa do surr_platform: Settings usa KConfig.
ecm_add_test(SettingsTest.cpp
    TEST_NAME settings
    LINK_LIBRARIES surr_platform Qt6::Test)

# ---------------------------------------------------------------------------
# Motor local (0.2). Rótulo "engine": `ctest -L engine`.
# ---------------------------------------------------------------------------
add_executable(fake-surr-engine FakeEngine.cpp)
target_link_libraries(fake-surr-engine PRIVATE Qt6::Core)

ecm_add_test(EngineClientTest.cpp
    TEST_NAME engineclient
    LINK_LIBRARIES surr_core Qt6::Test)
add_dependencies(engineclient fake-surr-engine)
target_compile_definitions(engineclient PRIVATE
    FAKE_ENGINE_PATH="$<TARGET_FILE:fake-surr-engine>")
set_tests_properties(engineclient PROPERTIES LABELS "engine")

set(SURR_FIXTURES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

ecm_add_test(EngineProtocolTest.cpp
    TEST_NAME engineprotocol
    LINK_LIBRARIES surr_core Qt6::Test)
add_dependencies(engineprotocol surr_engine_build)
target_compile_definitions(engineprotocol PRIVATE
    SURR_ENGINE_BIN="${SURR_ENGINE_BUILD_BIN}"
    SURR_FIXTURES="${SURR_FIXTURES}")
set_tests_properties(engineprotocol PROPERTIES LABELS "engine")

add_test(NAME engineselftest
    COMMAND "${SURR_ENGINE_BUILD_BIN}" --selftest "${SURR_FIXTURES}/audio/fleurs-ptbr-1.wav")
set_tests_properties(engineselftest PROPERTIES LABELS "engine")

add_test(NAME engineorphan
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/engine_orphan.sh" "${SURR_ENGINE_BUILD_BIN}")
set_tests_properties(engineorphan PROPERTIES LABELS "engine")

ecm_add_test(ModelDownloaderTest.cpp
    TEST_NAME modeldownloader
    LINK_LIBRARIES surr_core Qt6::Test)
set_tests_properties(modeldownloader PROPERTIES LABELS "engine")

ecm_add_test(LocalProviderTest.cpp
    TEST_NAME localprovider
    LINK_LIBRARIES surr_core Qt6::Test)
add_dependencies(localprovider fake-surr-engine)
target_compile_definitions(localprovider PRIVATE
    FAKE_ENGINE_PATH="$<TARGET_FILE:fake-surr-engine>")
set_tests_properties(localprovider PROPERTIES LABELS "engine")

# 0.2: as etapas e os modos novos da máquina de estados. Os casos da 0.1.0
# ficam intactos em DictationStateMachineTest.cpp.
ecm_add_test(DictationStateMachineStagesTest.cpp
    TEST_NAME statemachinestages
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.2: a lista de atalhos enviada ao portal, com os opcionais desligados, é a
# da 0.1.0. Linka surr_platform (tipos D-Bus), então roda com offscreen.
ecm_add_test(ShortcutListTest.cpp
    TEST_NAME shortcutlist
    LINK_LIBRARIES surr_platform Qt6::Test)

# 0.2: o histórico (surr_store só linka Qt6::Core e Qt6::Sql).
ecm_add_test(HistoryStoreTest.cpp
    TEST_NAME historystore
    LINK_LIBRARIES surr_store Qt6::Sql Qt6::Test)

# 0.2: etapas de texto, palavras personalizadas (conjunto fixo) e o gancho.
ecm_add_test(TextPipelineTest.cpp
    TEST_NAME textpipeline
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.2: pós-processamento por LLM, contra servidor simulado.
ecm_add_test(LlmClientTest.cpp
    TEST_NAME llmclient
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.6: o botão que baixa o modelo do surr e o instala no Ollama.
ecm_add_test(LlmModelInstallerTest.cpp
    TEST_NAME llmmodelinstaller
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.2: transcrição de arquivo — o núcleo (sem áudio) e o rótulo "media"
# (arquivos de verdade em cada formato, gerados pelo ffmpeg).
ecm_add_test(FileChunksTest.cpp
    TEST_NAME filechunks
    LINK_LIBRARIES surr_core Qt6::Test)
target_compile_definitions(filechunks PRIVATE SURR_FIXTURES="${SURR_FIXTURES}")

ecm_add_test(MediaDecodeTest.cpp
    TEST_NAME mediadecode
    LINK_LIBRARIES surr_platform Qt6::Test)
add_dependencies(mediadecode surr_engine_build)
target_compile_definitions(mediadecode PRIVATE
    SURR_FIXTURES="${SURR_FIXTURES}"
    SURR_ENGINE_BIN="${SURR_ENGINE_BUILD_BIN}")
set_tests_properties(mediadecode PROPERTIES LABELS "media" TIMEOUT 300)

# Bandeja, sons e o modelo da página Histórico (F6.4, F6.5, F10.1, F10.2).
# Os de interface precisam de QT_QPA_PLATFORM=offscreen sem sessão gráfica.
# 0.10: the interface language, switched at runtime in C++ and QML.
ecm_add_test(InterfaceLanguageTest.cpp
    TEST_NAME interfacelanguage
    LINK_LIBRARIES surr_core Qt6::Qml Qt6::Test KF6::I18nQml)
add_dependencies(interfacelanguage surr_translations)

ecm_add_test(TrayMenuTest.cpp
    TEST_NAME traymenu
    LINK_LIBRARIES surr_ui Qt6::Test)
add_dependencies(traymenu surr_translations)
ecm_add_test(FeedbackSoundsTest.cpp
    TEST_NAME feedbacksounds
    LINK_LIBRARIES surr_platform Qt6::Test)
ecm_add_test(HistoryModelTest.cpp
    TEST_NAME historymodel
    LINK_LIBRARIES surr_ui Qt6::Test)

# Lista da página Modelos locais: o modelo avulso com os campos que o QML lê.
ecm_add_test(ModelsPageTest.cpp
    TEST_NAME modelspage
    LINK_LIBRARIES surr_ui Qt6::Test)

# A aparência da cápsula chega à janela: tamanho, borda, estilo e cor (0.4).
ecm_add_test(OverlayAppearanceTest.cpp
    TEST_NAME overlayappearance
    LINK_LIBRARIES surr_ui Qt6::Test)

# A sombra da janela de Configurações (0.6): os ladrilhos refazem a sombra
# inteira, nada por baixo da janela, e os números são os do Brand.js.
ecm_add_test(WindowShadowTest.cpp
    TEST_NAME windowshadow
    LINK_LIBRARIES surr_ui Qt6::Qml Qt6::Test)
target_compile_definitions(windowshadow PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# Chaves de LLM, uma por provedor, fora do surrrc (F8.4).
ecm_add_test(LlmKeysTest.cpp
    TEST_NAME llmkeys
    LINK_LIBRARIES surr_platform Qt6::Test)

# 0.8: modelo e endereço por provedor da nuvem e a chave emprestada.
ecm_add_test(CloudSetupTest.cpp
    TEST_NAME cloudsetup
    LINK_LIBRARIES surr_platform Qt6::Test)

# Standalone QML components, through the project's runner (Qt's qmltestrunner
# plus KI18n; see tests/qml/QmlTestMain.cpp).
add_executable(surr-qmltest qml/QmlTestMain.cpp)
target_link_libraries(surr-qmltest PRIVATE surr_core Qt6::Qml Qt6::QuickTest KF6::I18n KF6::I18nQml)
set_target_properties(surr-qmltest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
add_dependencies(surr-qmltest surr_translations)
add_test(NAME qmlcomponents
    COMMAND surr-qmltest -input "${CMAKE_CURRENT_SOURCE_DIR}/qml")
set_tests_properties(qmlcomponents PROPERTIES
    ENVIRONMENT "QT_QUICK_CONTROLS_STYLE=org.kde.desktop")

# Every test runs in English, whatever the machine's language: the assertions
# compare English source strings. The tests that check a translation set the
# language themselves.
get_property(_surr_tests DIRECTORY PROPERTY TESTS)
foreach(_surr_test ${_surr_tests})
    set_property(TEST ${_surr_test} APPEND PROPERTY ENVIRONMENT "LANGUAGE=en_US")
endforeach()
