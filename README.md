# Dragon Quest RPG Engine

A minimal C++17 and raylib 5.5 starter project for a Dragon Quest-inspired 2D RPG engine.

## Technology Stack

- **Language:** C++17
- **Graphics / Windowing / Input:** [raylib](https://www.raylib.com/) 5.5 (downloaded automatically via CMake `FetchContent`)
- **Build System:** CMake (3.16+) with the `MinGW Makefiles` generator
- **Compiler:** GCC (MSYS2 UCRT64)
- **Make Tool:** MinGW Make (`mingw32-make`)
- **Version Control:** Git

## Prerequisites (Windows / MSYS2 UCRT64)

1. **MSYS2** installed (default: `C:\msys64`) with the **UCRT64** toolchain packages:
   ```bash
   pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-make
   ```
2. Ensure `C:\msys64\ucrt64\bin` is on your `PATH` (or run from an MSYS2 UCRT64 shell).
3. **CMake** 3.16 or newer on `PATH`.
4. **Git** on `PATH` (used by CMake `FetchContent` to download raylib 5.5).

## Build Instructions

From the project root (`C:\dragon-quest-engine`):

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
```

If `build/` previously failed to configure (for example, before `mingw32-make` was installed), delete `build\CMakeCache.txt` (or clear `build\`) and run the configure command again.

## Launch the Game

After a successful build, run the compiled executable from the project root:

```powershell
.\build\DragonQuestRPG.exe
```
