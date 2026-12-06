cmake_minimum_required(VERSION 3.20)
project(VoxelEngine C CXX)

# Default to an optimised build. Without this, a plain `cmake -S . -B build`
# produces an unoptimised binary, which makes chunk loading noticeably slower.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

# GLAD is third-party code: build it separately so our warning flags don't apply to it.
add_library(glad STATIC vendor/glad/src/gl.c)
target_include_directories(glad SYSTEM PUBLIC vendor/glad/include)

add_executable(VoxelEngine
    src/main.cpp
    src/Window.cpp
    src/Shader.cpp
    src/Camera.cpp
    src/Chunk.cpp
    src/World.cpp
    src/TextureLoader.cpp
)

target_include_directories(VoxelEngine PRIVATE src)
# SYSTEM silences warnings from the vendored single-header libraries.
target_include_directories(VoxelEngine SYSTEM PRIVATE vendor)

# Absolute path to the assets folder, so the program runs from any working directory.
target_compile_definitions(VoxelEngine PRIVATE ASSET_DIR="${CMAKE_SOURCE_DIR}/assets/")

if(MSVC)
    target_compile_options(VoxelEngine PRIVATE /W4)
else()
    target_compile_options(VoxelEngine PRIVATE -Wall -Wextra)
endif()

target_link_libraries(VoxelEngine PRIVATE
    glad
    glfw
    glm::glm
)
