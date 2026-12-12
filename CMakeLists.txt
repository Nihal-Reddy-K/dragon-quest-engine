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

set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(raylib nlohmann_json)

add_executable(DragonQuestRPG
    src/main.cpp
    src/Entity.cpp
    src/Character.cpp
    src/Player.cpp
    src/Enemy.cpp
    src/Inventory.cpp
    src/World.cpp
    src/Renderer.cpp
    src/Game.cpp
    src/data/ProjectLoader.cpp
    src/gameplay/QuestSystem.cpp
    src/gameplay/EventSystem.cpp
    src/combat/EnemyAI.cpp
    src/combat/BattleSystem.cpp
    src/rendering/AssetManager.cpp
    src/rendering/WorldRenderer.cpp
    src/runtime/SaveManager.cpp
    src/runtime/GameRuntime.cpp
    src/ui/SimpleUI.cpp
    src/editor/ViewportTransform.cpp
    src/editor/EditorHistory.cpp
    src/editor/DatabaseWindow.cpp
    src/editor/MapEditor.cpp
)

target_compile_features(DragonQuestRPG PRIVATE cxx_std_17)
set_target_properties(DragonQuestRPG PROPERTIES
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(DragonQuestRPG PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
)

target_link_libraries(DragonQuestRPG PRIVATE
    raylib
    nlohmann_json::nlohmann_json
)

if(MINGW)
    target_link_options(DragonQuestRPG PRIVATE
        -static-libgcc
        -static-libstdc++
        -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
    )
endif()

enable_testing()

add_executable(DragonQuestRPGTests
    tests/EngineTests.cpp
    src/Entity.cpp
    src/Character.cpp
    src/Player.cpp
    src/Enemy.cpp
    src/Inventory.cpp
    src/World.cpp
    src/data/ProjectLoader.cpp
    src/gameplay/QuestSystem.cpp
    src/gameplay/EventSystem.cpp
    src/combat/EnemyAI.cpp
    src/combat/BattleSystem.cpp
    src/runtime/SaveManager.cpp
    src/editor/ViewportTransform.cpp
    src/editor/EditorHistory.cpp
)

target_compile_features(DragonQuestRPGTests PRIVATE cxx_std_17)
set_target_properties(DragonQuestRPGTests PROPERTIES
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(DragonQuestRPGTests PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
)

target_link_libraries(DragonQuestRPGTests PRIVATE
    nlohmann_json::nlohmann_json
)

if(MINGW)
    target_link_options(DragonQuestRPGTests PRIVATE
        -static-libgcc
        -static-libstdc++
        -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
    )
endif()

add_test(NAME EngineTests
    COMMAND DragonQuestRPGTests
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
)
