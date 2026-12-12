# Engine Architecture

The **Dynamic 2D RPG Maker Engine** is organized into four distinct layers so that game content is external data rather than hardcoded C++ code:

1. **Core Simulation (`Entity`, `Character`, `Player`, `Enemy`, `Inventory`, `World`, `Stats`)**: Raylib-independent C++17 classes managing positions, combat stats, movement/walkability, XP/leveling, equipment slots, and stackable inventory.
2. **Data & Persistence (`include/data/Definitions.hpp`, `ProjectLoader`)**: Plain C++ structs (`ProjectDefinition`, `MapDefinition`, `TileDefinition`, `EnemyTemplate`, `ItemDefinition`, `DialogueDefinition`, `QuestDefinition`, `EventDefinition`) serialized to/from JSON via `nlohmann/json`, with structural validation and error reporting.
3. **Gameplay Systems (`QuestSystem`, `EventSystem`)**: Raylib-independent state machines tracking quest objectives (`talk`, `kill`, `collect`, `reach`), event switches, one-shot events, and event actions (`dialogue`, `give_item`, `remove_item`, `start_quest`, `complete_quest`, `open_door`, `set_switch`, `battle`, `teleport`).
4. **Presentation & Modes (`AssetManager`, `WorldRenderer`, `SimpleUI`, `MapEditor`, `GameRuntime`)**:
   - **`MapEditor`**: Interactive RPG Maker desktop UI (menu bar, tile palette, mouse paint/erase, entity placement & inspector, dialogue quick-editor, project/map creation & validation).
   - **`GameRuntime`**: Independent playable RPG runtime loading any `ProjectDefinition` (including `projects/TheForgottenRealm`), handling multi-map transitions, multi-enemy turn-based combat, NPCs/chests/doors/signs, inventory/equipment UI, quests, and SFX.

## Class & Layer Diagram

```mermaid
classDiagram
    class Entity {
        #int x
        #int y
        +GetX() int
        +GetY() int
    }
    class Character {
        #string name
        #Stats stats
        +TakeDamage(int) int
        +Heal(int) void
        +IsAlive() bool
    }
    class Player {
        -int level
        -int experience
        -string weaponId
        -string armorId
        -Inventory inventory
        +Move(dx, dy, World) void
        +GainExperience(int) void
    }
    class Enemy {
        -string id
        -int experienceReward
        +GetId() string
        +GetExperienceReward() int
    }
    Entity <|-- Character
    Character <|-- Player
    Character <|-- Enemy
    Player *-- Inventory
    Character *-- Stats
```

```mermaid
flowchart LR
    JSON["projects/TheForgottenRealm/*.json"] --> Loader["ProjectLoader (nlohmann/json)"]
    Loader --> Proj["ProjectDefinition"]
    Proj --> Editor["MapEditor (Visual Tool)"]
    Editor -->|"SaveProject()"| JSON
    Proj --> Runtime["GameRuntime (Playable RPG)"]
    Runtime --> World["World (Walkability)"]
    Runtime --> Quest["QuestSystem"]
    Runtime --> Event["EventSystem"]
    Runtime --> WR["WorldRenderer + AssetManager"]
    Editor --> WR
```

## Directory Structure

```text
dragon-quest-engine/
├── CMakeLists.txt               # Builds DragonQuestRPG + DragonQuestRPGTests (raylib 5.5 + nlohmann_json)
├── ASSET_CREDITS.md             # CC0 attribution and local license references
├── README.md
├── assets/                      # Shared CC0 spritesheets and SFX
│   ├── tilesets/                # roguelikeSheet_transparent.png + License.txt
│   ├── characters/              # micro_roguelike_packed.png + License.txt
│   └── sfx/                     # Kenney RPG Audio .ogg files + License.txt
├── projects/
│   └── TheForgottenRealm/       # Data-driven 3-map demo RPG
│       ├── project.json
│       ├── characters/hero.json
│       ├── tiles/tiles.json
│       ├── enemies/enemies.json
│       ├── items/items.json
│       ├── dialogues/dialogues.json
│       ├── quests/quests.json
│       └── maps/{village,forest,dungeon}.json
├── include/
│   ├── Entity.hpp, Character.hpp, Player.hpp, Enemy.hpp, Stats.hpp, Inventory.hpp, World.hpp, Game.hpp, Renderer.hpp
│   ├── data/{Definitions.hpp, ProjectLoader.hpp}
│   ├── gameplay/{QuestSystem.hpp, EventSystem.hpp}
│   ├── rendering/{AssetManager.hpp, WorldRenderer.hpp}
│   ├── runtime/GameRuntime.hpp
│   ├── ui/SimpleUI.hpp
│   └── editor/MapEditor.hpp
├── src/                         # Matching .cpp implementations + main.cpp
├── tests/EngineTests.cpp        # Headless CTest suite
└── docs/                        # STUDY_GUIDE.md, ARCHITECTURE.md, DEVELOPMENT_ROADMAP.md
```

## Application Startup & Execution Flow

1. `src/main.cpp` parses CLI flags (`--demo`, `--play <dir>`, `--editor <dir>`, or default Editor mode) and initializes the resizable raylib window (`1280x760`) and audio device.
2. In **Editor mode**, `MapEditor` opens the target project (default `projects/TheForgottenRealm`), renders the 4-panel workspace (Menu Bar, Tools/Tile Palette, Map Viewport, Properties Inspector, Bottom Status Bar), and handles mouse painting, camera pan/zoom, entity placement, and project saving.
3. Pressing **Play Project (`F5`)** or choosing **Run -> Play Demo: Forgotten Realm** transitions cleanly to `GameRuntime`, which initializes `Player`, `World`, `QuestSystem`, `EventSystem`, and `ActiveEnemies` from the `ProjectDefinition` in memory or on disk. Pressing **`F5`** inside Runtime returns to `MapEditor`.
4. Launching with `--demo` or `--play <dir>` runs `GameRuntime` standalone without loading `MapEditor`.
