cmake_minimum_required(VERSION 3.16)

project(DragonQuestRPG LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(raylib)

add_executable(DragonQuestRPG
    src/main.cpp
    src/Entity.cpp
    src/Game.cpp
    src/Player.cpp
    src/Renderer.cpp
    src/World.cpp
)

target_compile_features(DragonQuestRPG PRIVATE cxx_std_17)
set_target_properties(DragonQuestRPG PROPERTIES
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(DragonQuestRPG PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
)

target_link_libraries(DragonQuestRPG PRIVATE raylib)