# surr-engine: a separate CMake project, on purpose (decision D3 of the 0.2 plan).
#
# The surr build includes KDECompilerSettings, which disables exceptions, hides
# symbols and turns warnings into errors. Third-party code (transcribe.cpp and
# ggml) was not written for that and must not inherit those flags. So the
# engine is configured as its own project, called by the main build through
# ExternalProject, with CMake's default flags.
cmake_minimum_required(VERSION 3.22)
project(surr_engine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(SURR_TRANSCRIBE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/transcribe.cpp"
    CACHE PATH "transcribe.cpp source (submodule)")
option(SURR_ENGINE_VULKAN "Build ggml's Vulkan backend" ON)
set(SURR_ENGINE_VAD_MODEL "" CACHE FILEPATH "Installed path of the VAD model")
set(SURR_ENGINE_VAD_MODEL_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../data/models/silero-vad-v6.2-F32.gguf"
    CACHE FILEPATH "VAD model in the source tree (fallback for tests)")

if(NOT EXISTS "${SURR_TRANSCRIBE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "transcribe.cpp is not in ${SURR_TRANSCRIBE_DIR}. "
                        "Run: git submodule update --init third_party/transcribe.cpp")
endif()

# Only the library: no tests, no examples, no install rules for it.
set(TRANSCRIBE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TRANSCRIBE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TRANSCRIBE_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(TRANSCRIBE_INSTALL OFF CACHE BOOL "" FORCE)
set(TRANSCRIBE_VULKAN ${SURR_ENGINE_VULKAN} CACHE BOOL "" FORCE)
set(TRANSCRIBE_CUDA OFF CACHE BOOL "" FORCE)
add_subdirectory("${SURR_TRANSCRIBE_DIR}" transcribe EXCLUDE_FROM_ALL)
# transcribe.cpp builds the header path from CMAKE_SOURCE_DIR, which is only
# right when it is the top-level project. As a subproject, the path is set
# here (measured: without this, "transcribe.h: No such file or directory").
target_include_directories(transcribe PUBLIC "${SURR_TRANSCRIBE_DIR}/include")

find_package(Qt6 6.6 REQUIRED COMPONENTS Core)

add_executable(surr-engine main.cpp Engine.cpp Wav.cpp)
target_link_libraries(surr-engine PRIVATE transcribe Qt6::Core)
target_compile_definitions(surr-engine PRIVATE
    SURR_ENGINE_VAD_MODEL="${SURR_ENGINE_VAD_MODEL}"
    SURR_ENGINE_VAD_MODEL_SOURCE="${SURR_ENGINE_VAD_MODEL_SOURCE}"
    QT_NO_CAST_FROM_ASCII)
