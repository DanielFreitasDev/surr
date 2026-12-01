# surr-engine — projeto CMake à parte, de propósito (decisão D3 do plano 0.2).
#
# O build do surr inclui o KDECompilerSettings, que desliga exceções, esconde
# símbolos e transforma avisos em erro. Código de terceiros (a transcribe.cpp e
# a ggml) não foi escrito para isso e não pode herdar essas flags. Por isso o
# motor é configurado como projeto próprio, chamado pelo build principal via
# ExternalProject, com as flags padrão do CMake.
cmake_minimum_required(VERSION 3.22)
project(surr_engine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(SURR_TRANSCRIBE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/transcribe.cpp"
    CACHE PATH "Fonte da transcribe.cpp (submódulo)")
option(SURR_ENGINE_VULKAN "Compila o backend Vulkan da ggml" ON)
set(SURR_ENGINE_VAD_MODEL "" CACHE FILEPATH "Caminho instalado do modelo do VAD")
set(SURR_ENGINE_VAD_MODEL_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../data/models/silero-vad-v6.2-F32.gguf"
    CACHE FILEPATH "Modelo do VAD na árvore de fontes (recuo para testes)")

if(NOT EXISTS "${SURR_TRANSCRIBE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "A transcribe.cpp não está em ${SURR_TRANSCRIBE_DIR}. "
                        "Rode: git submodule update --init third_party/transcribe.cpp")
endif()

# Só a biblioteca: nem testes, nem exemplos, nem regras de instalação dela.
set(TRANSCRIBE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TRANSCRIBE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TRANSCRIBE_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(TRANSCRIBE_INSTALL OFF CACHE BOOL "" FORCE)
set(TRANSCRIBE_VULKAN ${SURR_ENGINE_VULKAN} CACHE BOOL "" FORCE)
set(TRANSCRIBE_CUDA OFF CACHE BOOL "" FORCE)
add_subdirectory("${SURR_TRANSCRIBE_DIR}" transcribe EXCLUDE_FROM_ALL)
# A transcribe.cpp monta o caminho dos cabeçalhos com CMAKE_SOURCE_DIR, que só
# está certo quando ela é o projeto de topo. Como subprojeto, o caminho é
# reposto aqui (medido: sem isto, "transcribe.h: arquivo inexistente").
target_include_directories(transcribe PUBLIC "${SURR_TRANSCRIBE_DIR}/include")

find_package(Qt6 6.6 REQUIRED COMPONENTS Core)

add_executable(surr-engine main.cpp Engine.cpp Wav.cpp)
target_link_libraries(surr-engine PRIVATE transcribe Qt6::Core)
target_compile_definitions(surr-engine PRIVATE
    SURR_ENGINE_VAD_MODEL="${SURR_ENGINE_VAD_MODEL}"
    SURR_ENGINE_VAD_MODEL_SOURCE="${SURR_ENGINE_VAD_MODEL_SOURCE}"
    QT_NO_CAST_FROM_ASCII)
