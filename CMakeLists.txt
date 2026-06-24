cmake_minimum_required(VERSION 3.16)
project(city_builder CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- raylib via FetchContent (clean clone, no manual steps) ----
include(FetchContent)
FetchContent_Declare(
  raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 5.5
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES    OFF CACHE BOOL "" FORCE)

# Keep raylib from defining its own WinMain (we provide main)
set(USE_MISC_MODULE ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(raylib)

add_executable(game
  src/main.cpp
  src/world/World.cpp
  src/render/TextureGen.cpp
  src/sim/Pathfind.cpp
  src/sim/Buildings.cpp
  src/sim/Citizens.cpp
  src/sim/AutoBuilder.cpp
)

# includes are path-qualified relative to src/ (e.g. "core/Config.h", "sim/Buildings.h")
target_include_directories(game PRIVATE external src)

# MSVC: use the modern (Windows-subsystem-friendly) console main + UTF-8
if(MSVC)
  target_compile_options(game PRIVATE /W3 /utf-8 /permissive- /Zc:__cplusplus)
  target_compile_definitions(game PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

target_link_libraries(game PRIVATE raylib)

# On Windows we want the GUI app to not pop an extra console — but for debugging
# a console is handy, so we leave it as a console subsystem app for phase 1.
