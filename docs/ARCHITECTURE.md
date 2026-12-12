# Engine Architecture

The **RealmForge 2D RPG Maker Engine** cleanly separates data definitions, raylib-free simulation, visual authoring, and runtime presentation:

1. **Core Simulation (`Entity`, `Character`, `Player`, `Enemy`, `Inventory`, `World`, `Stats`)**: Raylib-free C++17 classes for positions, RPG attributes (`HP`, `MP`, `ATK`, `DEF`, `MATK`, `MDEF`, `SPD`, `Crit`, `Acc`, `Eva`), XP/leveling, equipment slots (`weapon`, `armor`, `accessory`), stackable inventory, and multi-layer walkability.
2. **Data & Persistence (`Definitions.hpp`, `ProjectLoader`)**: JSON serialization (`nlohmann/json`) and structural validation for `ProjectDefinition`, multi-layer `MapDefinition`, `TileDefinition`, `SkillDefinition`, `EnemyTemplate`, `ItemDefinition`, `DialogueDefinition` (with `DialogueChoice`), `QuestDefinition`, and `EventDefinition`.
3. **Gameplay & Combat (`QuestSystem`, `EventSystem`, `BattleSystem`, `SaveManager`)**: Raylib-free state machines for quests, event switches/actions, speed-ordered turn-based combat with skills/status effects/boss phase AI, and JSON save-slot persistence.
4. **Rendering & Authoring (`Theme`, `SimpleUI`, `ViewportTransform`, `EditorHistory`, `DatabaseWindow`, `AssetManager`, `WorldRenderer`, `MapEditor`, `GameRuntime`)**:
   - **`ViewportTransform`** guarantees mathematically identical screen <-> world <-> tile mapping for `Camera2D` (`BeginMode2D`) and mouse picking (`std::floor`).
   - **`WorldRenderer`** renders multi-layer maps (`Ground` -> `Decoration` -> `Objects` -> Characters/Entities -> `Overhead`), animated tiles, and 4-direction character animations.
   - **`MapEditor` + `DatabaseWindow`** provide the Brown Fantasy RPG Maker workspace, undo/redo command history, layer controls, 10 database tabs, visual event command builder, and spritesheet region picker.
   - **`GameRuntime`** runs any loaded `ProjectDefinition` independently with overworld exploration, portrait + choice dialogue, full JRPG battle screen, inventory/equipment, quests, looping BGM, and save/load.

```mermaid
flowchart LR
    JSON["projects/*/*.json"] --> Loader["ProjectLoader (nlohmann/json)"]
    Loader --> Proj["ProjectDefinition"]
    Proj --> Editor["MapEditor + DatabaseWindow + EditorHistory"]
    Editor -->|"SaveProject()"| JSON
    Proj --> Runtime["GameRuntime"]
    Runtime --> World["World (Multi-Layer Walkability)"]
    Runtime --> Battle["BattleSystem"]
    Runtime --> Quest["QuestSystem"]
    Runtime --> Event["EventSystem"]
    Runtime --> Save["SaveManager"]
    Runtime --> WR["WorldRenderer + AssetManager"]
    Editor --> WR
    Editor --> VT["ViewportTransform"]
```
