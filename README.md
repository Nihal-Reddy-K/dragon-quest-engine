# Dynamic 2D RPG Maker Engine

A C++17 and raylib 5.5 **data-driven 2D RPG Maker-style engine** with a visual map/entity editor, JSON project persistence, reusable gameplay systems (combat, inventory, equipment, quests, dialogue, events), licensed CC0 sprites & audio, and a playable 3-area demonstration RPG (**The Forgotten Realm**).

## Architecture Overview

- **Core Simulation (`include/` & `src/`):** `Entity`, `Character`, `Player`, `Enemy`, `Stats`, `Inventory`, `World` (raylib-independent).
- **Data Layer (`include/data/`, `src/data/`):** `Definitions.hpp` & `ProjectLoader` (`nlohmann/json` v3.11.3, MIT) for loading, validating, creating, and saving RPG projects.
- **Gameplay Systems (`include/gameplay/`, `src/gameplay/`):** `QuestSystem` and `EventSystem` (switches, triggers, actions).
- **Rendering (`include/rendering/`, `src/rendering/`):** `AssetManager` (pixel-art `Texture2D` & `.ogg` SFX cache) and `WorldRenderer` (sprite-region tile & entity rendering).
- **Editor (`include/editor/`, `include/ui/`):** `MapEditor` & `SimpleUI` (menu bar, tools, tile palette, grid, pan/zoom, entity placement & inspector, dialogue quick-editor).
- **Runtime (`include/runtime/`):** `GameRuntime` (independent playable RPG runner supporting multi-map teleports, combat, inventory/equipment, quests, and dialogue).
- **Demo Project (`projects/TheForgottenRealm/`):** 3 connected maps (`village`, `forest`, `dungeon`), NPCs, Slimes, Skeleton Knight boss, items/equipment, dialogue, and a full quest.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/STUDY_GUIDE.md](docs/STUDY_GUIDE.md), and [docs/DEVELOPMENT_ROADMAP.md](docs/DEVELOPMENT_ROADMAP.md) for deep dives, and [ASSET_CREDITS.md](ASSET_CREDITS.md) for CC0 asset licenses.

## Build & Test Instructions (Windows / MSYS2 UCRT64)

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
ctest --test-dir build --output-on-failure
```

## Launch Modes

- **Visual Map Editor (default, opens `projects/TheForgottenRealm`):**
  ```powershell
  .\build\DragonQuestRPG.exe
  ```
- **Standalone Demo Game (`The Forgotten Realm`):**
  ```powershell
  .\build\DragonQuestRPG.exe --demo
  ```
- **Play Any Custom Project Folder:**
  ```powershell
  .\build\DragonQuestRPG.exe --play projects\MyRPG
  ```

## Controls

### Visual Editor
- **Left Click / Drag:** Paint tiles, place Spawn/NPC/Enemy/Chest/Door/Sign, or select entity
- **Right / Middle Drag:** Pan camera
- **Mouse Wheel:** Zoom in/out (`50%`–`400%`)
- **`G`:** Toggle grid overlay
- **`Ctrl + S`:** Save project
- **`F5`:** Save and launch current project in Runtime (`F5` again returns to Editor)

### Game Runtime
- **`W`/`A`/`S`/`D` or Arrow Keys:** Move one tile
- **`E` / `Enter`:** Interact with NPC, Chest, Door, or Sign
- **`Space`:** Attack adjacent enemy / advance dialogue
- **`I`:** Open/close Inventory & Equipment (`Up`/`Down` select, `U`/`Enter` use or equip)
- **`Q`:** Toggle Quest Tracker
- **`R`:** Restart if defeated
- **`F5`:** Return to Editor (when launched from Editor) / **`Esc`:** Exit (in `--demo` / `--play`)

## Implemented Features (Day 3)

- JSON-driven project format (`project.json`, tiles, hero, enemies, items, dialogues, quests, maps, events) with validation and error reporting.
- Separation of tile appearance (`spritePath`, `sourceRect`) from behavior (`walkable`, `terrain`).
- Visual Map Editor: create/open/save projects, create/resize/switch maps, paint/erase tiles, place & inspect entities, edit tile walkability & NPC dialogue, launch Runtime directly.
- Gameplay Runtime: multi-map teleports, multiple enemies with configurable templates, attack/defense combat, stackable items, consumables, weapon/armor stat modifiers, quests, dialogue box, switches, doors, chests, CC0 Kenney spritesheets and SFX.

## Remaining Limitations

- Enemy templates, item definitions, quest definitions, and complex multi-action events are authored in JSON files (the Editor currently provides inline editing for map tiles, tile walkability, map dimensions, entity placement/stats, and single-line NPC/sign dialogue).
- Static sprite frames (no multi-frame walking animation yet) and SFX only (no looping background music tracks yet).
- No undo/redo stack in the Map Editor and no player save/load game slot in Runtime yet.
