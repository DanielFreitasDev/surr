# O ajudante root da atualização (0.9). Roda como root, pelo pkexec e pela
# unidade de boot, e por isso linka só o Qt6::Core: nada de rede, D-Bus ou
# interface (check ajudante-isolado). O formato da release é o mesmo arquivo
# que o surr_core compila (src/core/ReleaseManifest.cpp): os dois lados nunca
# discordam. Desenho: docs/plano/0.9-ATUALIZACAO.md, D5 a D7.

add_library(surr_update_helper_core STATIC
    Transaction.cpp
    Transaction.h
    HelperSystem.cpp
    HelperSystem.h
    ${CMAKE_SOURCE_DIR}/src/core/ReleaseManifest.cpp
)
target_include_directories(surr_update_helper_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_BINARY_DIR}/src
)
target_link_libraries(surr_update_helper_core PUBLIC Qt6::Core)

add_executable(surr-update-helper main.cpp)
target_link_libraries(surr-update-helper PRIVATE surr_update_helper_core)

# Fora do PATH, como o motor: só o pkexec e a unidade de boot o chamam.
install(TARGETS surr-update-helper DESTINATION ${KDE_INSTALL_LIBEXECDIR})
