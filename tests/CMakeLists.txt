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

# 0.8: the cloud catalog and each provider's request, against a fake server.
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

# 0.9: the release format for updates (dpkg-style versions, manifest, signature
# with a throwaway key). Uses dpkg, dpkg-deb, gpg and gpgv when available.
ecm_add_test(ReleaseManifestTest.cpp
    TEST_NAME releasemanifest
    LINK_LIBRARIES surr_core Qt6::Test)
target_compile_definitions(releasemanifest PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# 0.9: the root update helper, run without root: real gpgv and dpkg-deb, fake
# apt-get and dpkg, and a simulated crash at each step.
ecm_add_test(UpdateHelperTest.cpp
    TEST_NAME updatehelper
    LINK_LIBRARIES surr_update_helper_core Qt6::Test)
target_compile_definitions(updatehelper PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
# The same transaction with the key and folder passed as arguments, for the
# proof as root in a container (tools/update/e2e-helper.sh). Never installed.
add_executable(surr-update-helper-e2e UpdateHelperE2eMain.cpp)
target_link_libraries(surr-update-helper-e2e PRIVATE surr_update_helper_core)

# 0.9: the check for a new version and the folder preparation for the helper,
# against the fake server, with real signatures; and the notice schedule.
ecm_add_test(UpdateCheckerTest.cpp
    TEST_NAME updatechecker
    LINK_LIBRARIES surr_core Qt6::Test)
target_compile_definitions(updatechecker PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# 0.9: Update checks again at click time (signed releases on the fake server,
# temporary XDG, tray without an icon; no process is started).
ecm_add_test(UpdateManagerTest.cpp
    TEST_NAME updatemanager
    LINK_LIBRARIES surr_ui Qt6::Test)
target_compile_definitions(updatemanager PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# 0.9: the update supervisor (order of steps, confirm or roll back), with the
# fake backend: no pkexec, D-Bus or process of any kind.
ecm_add_test(UpdateSupervisorTest.cpp
    TEST_NAME updatesupervisor
    LINK_LIBRARIES surr_ui Qt6::Test)

# 0.9: the marker of an update that stopped halfway, resolved by the daemon
# before opening the history (returns the migrated database, never deletes
# outside its folder).
ecm_add_test(UpdateRecoveryTest.cpp
    TEST_NAME updaterecovery
    LINK_LIBRARIES surr_ui Qt6::Sql Qt6::Test)

# Each notification finds its event in the repository's notifyrc (from 0.1 to
# 0.8 none did: they looked for Surr.notifyrc). The session bus points nowhere,
# so nothing shows up on the desktop of whoever runs the tests.
ecm_add_test(NotificationsTest.cpp
    TEST_NAME notifications
    LINK_LIBRARIES surr_ui Qt6::Test)
target_compile_definitions(notifications PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
set_tests_properties(notifications PROPERTIES
    ENVIRONMENT "DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/surr-test")

# 0.9: the daemon exits cleanly through quitForUpdate, the path of every update
# (isolated instance, temporary XDG, its own bus without activation).
# Without dbus-run-session or gdbus, the test is skipped (77).
add_test(NAME clean-output
    COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/clean_output.sh" "$<TARGET_FILE:surr>"
            "${CMAKE_CURRENT_SOURCE_DIR}/isolated-bus.conf")
set_tests_properties(clean-output PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 90)

ecm_add_test(TextReplacerTest.cpp
    TEST_NAME textreplacer
    LINK_LIBRARIES surr_core Qt6::Test)

# Needs surr_platform: Settings uses KConfig.
ecm_add_test(SettingsTest.cpp
    TEST_NAME settings
    LINK_LIBRARIES surr_platform Qt6::Test)

# ---------------------------------------------------------------------------
# Local engine (0.2). Label "engine": `ctest -L engine`.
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

# 0.2: the new stages and modes of the state machine. The 0.1.0 cases stay
# untouched in DictationStateMachineTest.cpp.
ecm_add_test(DictationStateMachineStagesTest.cpp
    TEST_NAME statemachinestages
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.2: the shortcut list sent to the portal, with the optional ones off, is the
# 0.1.0 list. Links surr_platform (D-Bus types), so it runs with offscreen.
ecm_add_test(ShortcutListTest.cpp
    TEST_NAME shortcutlist
    LINK_LIBRARIES surr_platform Qt6::Test)

# 0.2: the history (surr_store only links Qt6::Core and Qt6::Sql).
ecm_add_test(HistoryStoreTest.cpp
    TEST_NAME historystore
    LINK_LIBRARIES surr_store Qt6::Sql Qt6::Test)

# 0.2: text stages, custom words (fixed set) and the hook.
ecm_add_test(TextPipelineTest.cpp
    TEST_NAME textpipeline
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.2: LLM post-processing, against a mock server.
ecm_add_test(LlmClientTest.cpp
    TEST_NAME llmclient
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.6: the button that downloads the surr model and installs it into Ollama.
ecm_add_test(LlmModelInstallerTest.cpp
    TEST_NAME llmmodelinstaller
    LINK_LIBRARIES surr_core Qt6::Test)

# 0.2: file transcription: the core (no audio) and the "media" label (real
# files in each format, generated by ffmpeg).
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

# Tray, sounds and the History page model (F6.4, F6.5, F10.1, F10.2).
# The interface ones need QT_QPA_PLATFORM=offscreen without a graphical session.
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

# The Local models page list: the standalone model with the fields QML reads.
ecm_add_test(ModelsPageTest.cpp
    TEST_NAME modelspage
    LINK_LIBRARIES surr_ui Qt6::Test)

# The capsule appearance reaches the window: size, border, style and color (0.4).
ecm_add_test(OverlayAppearanceTest.cpp
    TEST_NAME overlayappearance
    LINK_LIBRARIES surr_ui Qt6::Test)

# The Settings window shadow (0.6): the tiles rebuild the whole shadow, nothing
# goes under the window, and the numbers are the ones in Brand.js.
ecm_add_test(WindowShadowTest.cpp
    TEST_NAME windowshadow
    LINK_LIBRARIES surr_ui Qt6::Qml Qt6::Test)
target_compile_definitions(windowshadow PRIVATE SURR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# LLM keys, one per provider, outside surrrc (F8.4).
ecm_add_test(LlmKeysTest.cpp
    TEST_NAME llmkeys
    LINK_LIBRARIES surr_platform Qt6::Test)

# 0.8: model and address per cloud provider, and the borrowed key.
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
