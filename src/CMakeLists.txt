configure_file(core/surr_config.h.in ${CMAKE_CURRENT_BINARY_DIR}/surr_config.h @ONLY)

# ---------------------------------------------------------------------------
# surr_core: logic without a GUI.
#
# Everything here runs without a graphical session, which is why it exists as a
# separate library: the ctest tests exercise the state machine, the WAV and the
# providers without needing Wayland.
# ---------------------------------------------------------------------------
add_library(surr_core STATIC
    core/SurrDebug.cpp
    core/WavWriter.cpp
    core/DictationStateMachine.cpp
    core/ProviderErrors.cpp
    core/CloudProvider.cpp
    core/TranscriptionProfiles.cpp
    core/GroqProvider.cpp
    core/CepifyProvider.cpp
    core/PortalPaths.cpp
    core/PcmConverter.cpp
    core/ProxyResolver.cpp
    core/TextReplacer.cpp
    core/EngineClient.cpp
    core/ModelCatalog.cpp
    core/ModelStore.cpp
    core/ModelDownloader.cpp
    core/LlmModelInstaller.cpp
    core/LocalProvider.cpp
    core/VadAnalyzer.cpp
    core/EnginePaths.cpp
    core/CustomWords.cpp
    core/TextPipeline.cpp
    core/UserHook.cpp
    core/LlmClient.cpp
    core/PromptLibrary.cpp
    core/PostProcessor.cpp
    core/FileChunks.cpp
    core/ReleaseManifest.cpp
    core/UpdateChecker.cpp
    core/UpdateDownloader.cpp
    core/UpdatePolicy.cpp
    core/InterfaceLanguage.cpp
    core/catalog/catalog.qrc

    # Headers with Q_OBJECT must be listed here: AUTOMOC only generates the moc
    # of a header if it is in the source list or matches a .cpp of the same
    # name. ITranscriptionProvider is purely abstract and has no .cpp.
    core/ITranscriptionProvider.h
    core/CloudProvider.h
    core/TranscriptionProfiles.h
    core/GroqProvider.h
    core/CepifyProvider.h
    core/DictationStateMachine.h
    core/EngineClient.h
    core/ModelStore.h
    core/ModelDownloader.h
    core/LlmModelInstaller.h
    core/LocalProvider.h
    core/VadAnalyzer.h
    core/UserHook.h
    core/LlmClient.h
    core/PostProcessor.h
    core/UpdateChecker.h
    core/UpdateDownloader.h
)

target_include_directories(surr_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(surr_core PUBLIC
    Qt6::Core
    Qt6::Network
    # i18n() for the messages the core hands to the interface. KI18n links
    # only QtCore, so the core still runs without a graphical session.
    KF6::I18n
)

set_target_properties(surr_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# surr_store: the history (SQLite) and the recordings. Only Qt6::Core and
# Qt6::Sql: the same promise as surr_core (testable without a graphical
# session), now enforced by the linker here too.
# ---------------------------------------------------------------------------
add_library(surr_store STATIC
    store/HistoryStore.cpp
    store/HistoryStore.h
    store/StoreDebug.h
)
target_include_directories(surr_store PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/store)
target_link_libraries(surr_store PUBLIC Qt6::Core Qt6::Sql)
set_target_properties(surr_store PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# surr_platform: needs the session bus, but not a display.
#
# The separation is enforcement, not decoration: since surr_core does not link
# Qt6::DBus, a stray #include <QDBusMessage> in the state machine becomes a
# compile error, and the headless suite stays headless.
# ---------------------------------------------------------------------------
add_library(surr_platform STATIC
    platform/portal/PortalTypes.cpp
    platform/portal/PortalRequest.cpp
    platform/portal/RemoteDesktopSession.cpp
    platform/portal/ClipboardManager.cpp
    platform/portal/GlobalShortcutManager.cpp
    platform/input/EisInjector.cpp
    platform/audio/AudioEngine.cpp
    platform/audio/AudioRecorder.cpp
    platform/secrets/SecretStore.cpp
    platform/Settings.cpp
    platform/DeliveryCoordinator.cpp
    platform/ControlClient.cpp
    platform/audio/AudioFileDecoder.cpp
    platform/audio/FeedbackSounds.cpp
    platform/FileTranscriptionJob.cpp
    platform/FileTranscriber.cpp
    platform/Services.cpp

    platform/portal/PortalTypes.h
    platform/portal/PortalRequest.h
    platform/portal/RemoteDesktopSession.h
    platform/portal/ClipboardManager.h
    platform/portal/GlobalShortcutManager.h
    platform/input/EisInjector.h
    platform/audio/AudioEngine.h
    platform/audio/AudioRecorder.h
    platform/secrets/SecretStore.h
    platform/Settings.h
    platform/DeliveryCoordinator.h
    platform/ControlClient.h
    platform/audio/AudioFileDecoder.h
    platform/audio/FeedbackSounds.h
    platform/FileTranscriptionJob.h
    platform/FileTranscriber.h
    platform/Services.h
)

target_include_directories(surr_platform PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/platform
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/portal
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/input
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/audio
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/secrets
)

target_link_libraries(surr_platform PUBLIC
    surr_core
    surr_store
    Qt6::DBus
    PkgConfig::LIBEI
    PkgConfig::XKBCOMMON
    Qt6::Multimedia
    KF6::Wallet
    KF6::ConfigCore
    Qt6::Gui
)

# ---------------------------------------------------------------------------
# Diagnostic tool: validates the portals in the real environment.
# ---------------------------------------------------------------------------
add_executable(surr-probe ${CMAKE_SOURCE_DIR}/tools/surr-probe.cpp)
target_link_libraries(surr-probe PRIVATE surr_platform)

add_executable(surr-probe-paste ${CMAKE_SOURCE_DIR}/tools/surr-probe-paste.cpp)
target_link_libraries(surr-probe-paste PRIVATE surr_platform)

add_executable(surr-probe-audio ${CMAKE_SOURCE_DIR}/tools/surr-probe-audio.cpp)
target_link_libraries(surr-probe-audio PRIVATE surr_platform)

add_executable(surr-probe-transcribe ${CMAKE_SOURCE_DIR}/tools/surr-probe-transcribe.cpp)
target_link_libraries(surr-probe-transcribe PRIVATE surr_platform)

# ---------------------------------------------------------------------------
# surr_ui: needs a display.
# ---------------------------------------------------------------------------
qt_add_library(surr_ui STATIC
    ui/PagesBackend.cpp
    ui/PagesBackend.h
    ui/OverlayController.cpp
    ui/TrayIcon.cpp
    ui/SettingsWindow.cpp
    ui/WindowShadow.cpp
    ui/ApplicationController.cpp
    ui/UpdateManager.cpp
    ui/UpdateSupervisor.cpp

    ui/OverlayController.h
    ui/TrayIcon.h
    ui/Notifications.h
    ui/SettingsWindow.h
    ui/WindowShadow.h
    ui/ApplicationController.h
    ui/UpdateManager.h
    ui/UpdateSupervisor.h
)

qt_add_qml_module(surr_ui
    URI surr
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Overlay.qml
        qml/Settings.qml
        qml/pages/SurrPage.qml
        qml/pages/GrowingTextArea.qml
        qml/pages/PageTranscription.qml
        qml/pages/PageModels.qml
        qml/pages/PageDictation.qml
        qml/pages/PageVocabulary.qml
        qml/pages/PagePostProcess.qml
        qml/pages/PageHistory.qml
        qml/pages/PageFile.qml
        qml/pages/PageAudio.qml
        qml/pages/PagePaste.qml
        qml/pages/PageApp.qml
        qml/pages/PageCapsule.qml
        qml/pages/CapsuleStage.qml
        qml/pages/StyleCard.qml
        # The capsule: CapsuleView translates the state and loads the style; each
        # style only draws (contract in CapsuleStyle.qml).
        qml/capsules/Styles.js
        qml/capsules/CapsuleTokens.js
        qml/capsules/CapsuleStyle.qml
        qml/capsules/CapsuleView.qml
        qml/capsules/CapsuleClassic.qml
        qml/capsules/CapsuleAurora.qml
        qml/capsules/CapsuleIsland.qml
        qml/capsules/CapsuleMinimal.qml
        qml/capsules/CapsuleGlass.qml
        qml/capsules/CapsuleTerminal.qml
        qml/capsules/CapsuleWave.qml
        qml/capsules/CapsuleSpectrum.qml
        qml/capsules/CapsuleOrb.qml
        qml/capsules/CapsuleNeon.qml
        # The window's design system (palette in Brand.js, own controls on top of
        # QtQuick.Templates).
        qml/components/ActionButton.qml
        qml/components/ActionRow.qml
        qml/components/Aurora.qml
        qml/components/Banner.qml
        qml/components/Brand.js
        qml/components/BrandMark.qml
        qml/components/Card.qml
        qml/components/Chip.qml
        qml/components/ChoiceCard.qml
        qml/components/ColorPicker.qml
        qml/components/ColorSwatch.qml
        qml/components/ConfirmDialog.qml
        qml/components/EmptyState.qml
        qml/components/Field.qml
        qml/components/FocusRing.qml
        qml/components/Glow.qml
        qml/components/HelpText.qml
        qml/components/IconButton.qml
        qml/components/KeyCombo.qml
        qml/components/Keycap.qml
        qml/components/PageGlyph.qml
        qml/components/PasswordField.qml
        qml/components/ProgressLine.qml
        qml/components/RowDivider.qml
        qml/components/RowText.qml
        qml/components/ScrollBarThin.qml
        qml/components/SearchBox.qml
        qml/components/SectionTitle.qml
        qml/components/Segmented.qml
        qml/components/Select.qml
        qml/components/SettingRow.qml
        qml/components/ShadowLayer.qml
        qml/components/Sheen.qml
        qml/components/SliderControl.qml
        qml/components/Spinner.qml
        qml/components/Spotlight.qml
        qml/components/Stepper.qml
        qml/components/StepperButton.qml
        qml/components/SwitchRow.qml
        qml/components/Toast.qml
        qml/components/ToggleLabel.qml
        qml/components/ToggleTrack.qml
        qml/components/Waveform.qml
        qml/components/WindowButton.qml
        qml/components/WindowDragArea.qml
        qml/components/WindowResizeFrame.qml
)

target_include_directories(surr_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/ui)

target_link_libraries(surr_ui PUBLIC
    surr_platform
    Qt6::Gui
    Qt6::Widgets
    Qt6::Quick
    Qt6::QuickControls2
    KF6::StatusNotifierItem
    KF6::Notifications
    KF6::I18n
    KF6::I18nQml
    KF6::CoreAddons
    # Blur behind the Settings sidebar (KWindowEffects).
    KF6::WindowSystem
)
if(LayerShellQt_FOUND)
    target_link_libraries(surr_ui PUBLIC LayerShellQt::Interface)
endif()

# ---------------------------------------------------------------------------
# Executable
# ---------------------------------------------------------------------------
add_executable(surr main.cpp)
target_link_libraries(surr PRIVATE surr_ui KF6::DBusAddons)

install(TARGETS surr ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})

# Local models through the same path as the daemon: list, download (with resume) and import.
add_executable(surr-probe-models ${CMAKE_SOURCE_DIR}/tools/surr-probe-models.cpp)
target_link_libraries(surr-probe-models PRIVATE surr_core)

# The history without needing sqlite3: count, last record, JSON.
add_executable(surr-probe-history ${CMAKE_SOURCE_DIR}/tools/surr-probe-history.cpp)
target_link_libraries(surr-probe-history PRIVATE surr_store)

# Snapshots of Settings and the capsule, with no screen (check `qml`).
add_executable(surr-snapshot ${CMAKE_SOURCE_DIR}/tools/surr-snapshot.cpp)
target_link_libraries(surr-snapshot PRIVATE surr_ui KF6::ColorScheme KF6::ConfigCore)

# Post-processing through the same path as the daemon: one sentence, the model
# list or the fixed evaluation in tools/eval/.
add_executable(surr-probe-llm ${CMAKE_SOURCE_DIR}/tools/surr-probe-llm.cpp)
target_link_libraries(surr-probe-llm PRIVATE surr_platform)
