# O motor local (surr-engine) e a transcribe.cpp, compilados como projeto à
# parte — ver engine/CMakeLists.txt para o porquê (flags do KDE não podem
# chegar ao código de terceiros).
include(ExternalProject)

option(SURR_ENGINE_VULKAN "Compila o motor local com Vulkan (GPU)" ON)
option(SURR_DISTRIBUTION_BUILD "Gera binários para distribuir em outras máquinas" OFF)

set(SURR_VAD_MODEL_NAME "silero-vad-v6.2-F32.gguf")
set(SURR_VAD_MODEL_INSTALLED "${KDE_INSTALL_FULL_DATADIR}/surr/models/${SURR_VAD_MODEL_NAME}")
set(SURR_ENGINE_INSTALLED "${KDE_INSTALL_FULL_LIBEXECDIR}/surr-engine")
set(SURR_ENGINE_BUILD_BIN "${CMAKE_BINARY_DIR}/bin/surr-engine")

# No pacote, o computador que vai rodar o motor pode ter outra CPU e só
# dispõe dos dados instalados. O build de desenvolvimento usa os do checkout.
if(SURR_DISTRIBUTION_BUILD)
    set(SURR_FALLBACK_DATA_DIR "${KDE_INSTALL_FULL_DATADIR}/surr")
else()
    set(SURR_FALLBACK_DATA_DIR "${CMAKE_SOURCE_DIR}/data")
endif()

ExternalProject_Add(surr_engine_build
    SOURCE_DIR "${CMAKE_SOURCE_DIR}/engine"
    BINARY_DIR "${CMAKE_BINARY_DIR}/engine"
    CMAKE_ARGS
        -DCMAKE_BUILD_TYPE=Release
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}
        -DSURR_ENGINE_VULKAN=${SURR_ENGINE_VULKAN}
        -DSURR_ENGINE_VAD_MODEL=${SURR_VAD_MODEL_INSTALLED}
        -DSURR_ENGINE_VAD_MODEL_SOURCE=${SURR_FALLBACK_DATA_DIR}/models/${SURR_VAD_MODEL_NAME}
        -DTRANSCRIBE_X86_CONSERVATIVE=${SURR_DISTRIBUTION_BUILD}
    BUILD_ALWAYS ON
    INSTALL_COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_BINARY_DIR}/engine/surr-engine" "${SURR_ENGINE_BUILD_BIN}"
    BUILD_BYPRODUCTS "${CMAKE_BINARY_DIR}/engine/surr-engine" "${SURR_ENGINE_BUILD_BIN}"
    USES_TERMINAL_BUILD ON
)

# Fora do PATH: é um ajudante interno, chamado só pelo surr.
install(PROGRAMS "${SURR_ENGINE_BUILD_BIN}" DESTINATION "${KDE_INSTALL_LIBEXECDIR}")
