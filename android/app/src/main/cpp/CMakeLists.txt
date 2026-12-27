cmake_minimum_required(VERSION 3.22.1)
project(qforge_native LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# android/app/src/main/cpp → repository root
get_filename_component(QFORGE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.." ABSOLUTE)

# Vendored nlohmann/json (same target the desktop CMakeLists defines).
add_library(nlohmann_json INTERFACE)
add_library(nlohmann_json::nlohmann_json ALIAS nlohmann_json)
target_include_directories(nlohmann_json INTERFACE "${QFORGE_ROOT}/third_party")

# quantum-core only — no GLFW, ImGui, or OpenGL desktop shell.
add_subdirectory("${QFORGE_ROOT}/quantum-core" quantum-core)

add_library(qforge SHARED
    qforge_jni.cpp
    session.cpp
)
target_link_libraries(qforge PRIVATE quantum-core android log)
