# RealmForge — Dynamic 2D RPG Maker Engine

A C++17 and raylib 5.5 **RPG Maker-style 2D game creation platform** featuring a dark brown-fantasy visual editor, multi-layer maps, undo/redo history, integrated database & asset studio, visual event sequencing, JRPG turn-based combat with skills/status effects/boss AI, directional sprite animations, save/load slots, and a story-driven 3-area demo RPG (**The Forgotten Realm**).

## Architecture Overview

- **Core Simulation (`include/`, `src/`):** `Entity`, `Character`, `Player`, `Enemy`, `Stats` (HP, MP, ATK, DEF, MATK, MDEF, SPD, Crit, Accuracy, Evasion), `Inventory` (stackable), `World` (multi-layer walkability).
- **Data & Persistence (`include/data/`, `src/data/`):** `Definitions.hpp`, `ProjectLoader` (`nlohmann/json` v3.11.3, MIT) supporting multi-layer maps, skills, branching dialogues, quests, events, switches, and validation.
- **Gameplay & Combat (`include/gameplay/`, `include/combat/`):** `QuestSystem`, `EventSystem`, and `BattleSystem` (speed turn order, physical/magical skills, status effects, rule-based enemy AI & 2-phase boss encounters) — all raylib-free and unit-tested.
- **Rendering & Audio (`include/rendering/`):** `AssetManager` (pixel-art `Texture2D`, `.ogg` SFX, streaming looping `Music`), `WorldRenderer` (central `Camera2D` multi-layer rendering with animated tiles, directional character walk frames, and overhead pass).
- **Editor (`include/editor/`, `include/ui/`):** `Theme` (Brown Fantasy design system), `SimpleUI`, `ViewportTransform` (single source of truth matching `Camera2D`), `EditorHistory` (`Ctrl+Z`/`Ctrl+Y` command pattern), `DatabaseWindow` (10 tabs including Visual Event Editor & Asset Browser), and `MapEditor`.
- **Runtime (`include/runtime/`):** `GameRuntime` & `SaveManager` (overworld exploration, animated characters, portrait dialogue boxes with branching choices, full JRPG battle screen, inventory/equipment UI, quest journal, pause & save/load).
- **Demo RPG (`projects/TheForgottenRealm/`):** 3 multi-layer maps (*Oakhaven Village*, *Whispering Weald*, *Sunken Sanctum*), NPCs with portraits & choices, Main Quest (*The Ashen Concord*) + Side Quest (*Lyra's Lost Codex*), hidden *Moonlit Blade*, and 2-phase Boss *Dread Wyrm Malakor*.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/STUDY_GUIDE.md](docs/STUDY_GUIDE.md), [docs/DEVELOPMENT_ROADMAP.md](docs/DEVELOPMENT_ROADMAP.md), and [ASSET_CREDITS.md](ASSET_CREDITS.md).

## Build & Test Instructions (Windows / MSYS2 UCRT64)

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
ctest --test-dir build --output-on-failure
```

## Launch Modes

- **RealmForge Visual Editor (default):**
  ```powershell
  .\build\DragonQuestRPG.exe
  ```
- **Standalone Demo (*The Forgotten Realm*):**
  ```powershell
  .\build\DragonQuestRPG.exe --demo
  ```
- **Play Any Custom Project:**
  ```powershell
  .\build\DragonQuestRPG.exe --play projects\MyRPG
  ```

## Controls

### Visual Editor
- **Left Click / Drag:** Paint/Erase tiles, Rect Fill, Flood Fill, Select Region, Place/Select Entity
- **Right / Middle Drag:** Pan camera
- **Mouse Wheel:** Zoom smoothly toward cursor (`40%`–`400%`)
- **`Ctrl + Z` / `Ctrl + Y`:** Undo / Redo
- **`Ctrl + C` / `Ctrl + V`:** Copy / Paste selected tile region
- **`Ctrl + D` / `Delete`:** Duplicate / Delete selected entity
- **`G`:** Toggle grid   |   **`Ctrl + S`:** Save project   |   **`F5`:** Save & Play Runtime

### Game Runtime
- **`W`/`A`/`S`/`D` or Arrow Keys:** Move & turn facing direction
- **`E` / `Enter`:** Interact with NPCs, Chests, Doors, Signs
- **`Space`:** Engage adjacent enemy in Battle / Advance dialogue / Confirm action
- **`I`:** Inventory & Equipment (`Up`/`Down`, `U`/`Enter` to use or equip)
- **`Q`:** Toggle Quest Journal   |   **`Esc`:** Pause Menu (Save/Load Slot 1, Resume, Return to Editor)
- **`F5`:** Return to Editor (when launched from Editor)

## Remaining Limitations

- Audio volume/mute sliders and multi-slot save UI (currently saves/loads Slot 1) are not yet exposed in an Options screen.
- Enemy overworld sprites use single-frame icons while Hero/NPCs use 4-direction animated spritesheets (`walk_hero.png`, `walk_npc1.png`, `walk_npc2.png`).
- Entity movement/dragging is edited via X/Y steppers or `Ctrl+D` duplication rather than click-and-drag directly on the canvas.
