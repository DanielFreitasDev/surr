# The root helper of the update (0.9). It runs as root, through pkexec and the
# boot unit, and therefore links only Qt6::Core: no network, D-Bus or user
# interface (check helper-isolated). The release format is the same file that
# surr_core compiles (src/core/ReleaseManifest.cpp): the two sides never
# disagree. Design: docs/plan/0.9-UPDATE.md, D5 to D7.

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

# Outside the PATH, like the engine: only pkexec and the boot unit call it.
install(TARGETS surr-update-helper DESTINATION ${KDE_INSTALL_LIBEXECDIR})
