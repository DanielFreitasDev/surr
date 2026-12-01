# O motor local (surr-engine) e a transcribe.cpp, compilados como projeto à
# parte — ver engine/CMakeLists.txt para o porquê (flags do KDE não podem
# chegar ao código de terceiros).
include(ExternalProject)

option(SURR_ENGINE_VULKAN "Compila o motor local com Vulkan (GPU)" ON)

set(SURR_VAD_MODEL_NAME "silero-vad-v6.2-F32.gguf")
set(SURR_VAD_MODEL_INSTALLED "${KDE_INSTALL_FULL_DATADIR}/surr/models/${SURR_VAD_MODEL_NAME}")
set(SURR_ENGINE_INSTALLED "${KDE_INSTALL_FULL_LIBEXECDIR}/surr-engine")
set(SURR_ENGINE_BUILD_BIN "${CMAKE_BINARY_DIR}/bin/surr-engine")

ExternalProject_Add(surr_engine_build
    SOURCE_DIR "${CMAKE_SOURCE_DIR}/engine"
    BINARY_DIR "${CMAKE_BINARY_DIR}/engine"
    CMAKE_ARGS
        -DCMAKE_BUILD_TYPE=Release
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}
        -DSURR_ENGINE_VULKAN=${SURR_ENGINE_VULKAN}
        -DSURR_ENGINE_VAD_MODEL=${SURR_VAD_MODEL_INSTALLED}
    BUILD_ALWAYS ON
    INSTALL_COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_BINARY_DIR}/engine/surr-engine" "${SURR_ENGINE_BUILD_BIN}"
    BUILD_BYPRODUCTS "${CMAKE_BINARY_DIR}/engine/surr-engine" "${SURR_ENGINE_BUILD_BIN}"
    USES_TERMINAL_BUILD ON
)

# Fora do PATH: é um ajudante interno, chamado só pelo surr.
install(PROGRAMS "${SURR_ENGINE_BUILD_BIN}" DESTINATION "${KDE_INSTALL_LIBEXECDIR}")
