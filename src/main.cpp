#include "editor/MapEditor.hpp"
#include "raylib.h"
#include "runtime/GameRuntime.hpp"
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

enum class AppMode { Editor, Runtime };

int main(int argc, char *argv[]) {
  AppMode mode = AppMode::Editor;
  bool standaloneRuntime = false;
  std::string projectDir = "projects/TheForgottenRealm";

  for (int i = 1; i < argc; i++) {
    const std::string arg = argv[i];
    if (arg == "--demo") {
      mode = AppMode::Runtime;
      standaloneRuntime = true;
      projectDir = "projects/TheForgottenRealm";
    } else if (arg == "--play" && i + 1 < argc) {
      mode = AppMode::Runtime;
      standaloneRuntime = true;
      projectDir = argv[++i];
    } else if (arg == "--editor" && i + 1 < argc) {
      mode = AppMode::Editor;
      projectDir = argv[++i];
    }
  }

  SetConfigFlags(FLAG_WINDOW_RESIZABLE);
  InitWindow(1200, 650, "RealmForge - 2D RPG Maker Engine");

  // Fit window comfortably inside monitor bounds so Windows never clips or
  // clamps client dimensions relative to mouse coordinates.
  const int mon = GetCurrentMonitor();
  const int monW = GetMonitorWidth(mon);
  const int monH = GetMonitorHeight(mon);
  const int targetW = std::min(1360, std::max(960, monW - 40));
  const int targetH = std::min(760, std::max(600, monH - 70));
  SetWindowSize(targetW, targetH);
  SetWindowPosition((monW - targetW) / 2, std::max(24, (monH - targetH) / 2 - 12));

  SetTargetFPS(60);
  InitAudioDevice();

  MapEditor editor;
  GameRuntime runtime;

  if (mode == AppMode::Editor) {
    SetExitKey(KEY_NULL);
    editor.Initialize("projects", projectDir);
  } else {
    std::vector<std::string> errors;
    if (!runtime.LoadProjectFromDir(projectDir, errors)) {
      for (const auto &e : errors) {
        std::cerr << "[Runtime Error] " << e << '\n';
      }
      if (IsAudioDeviceReady()) {
        CloseAudioDevice();
      }
      CloseWindow();
      return 1;
    }
  }

  while (!WindowShouldClose()) {
    if (mode == AppMode::Editor) {
      EditorRunRequest req;
      editor.Update(req);
      if (req.requested) {
        std::vector<std::string> errors;
        bool ok = req.runDemo
                      ? runtime.LoadProjectFromDir(req.projectDir, errors)
                      : runtime.LoadProject(editor.GetProject(), errors);
        if (ok) {
          mode = AppMode::Runtime;
          SetExitKey(KEY_NULL);
          runtime.Render(true);
          continue;
        } else {
          for (const auto &e : errors) {
            std::cerr << "[Play Error] " << e << '\n';
          }
        }
      }
      editor.Render();
    } else {
      bool returnToEditor = false;
      runtime.Update(!standaloneRuntime, returnToEditor);
      if (returnToEditor) {
        runtime.Unload();
        mode = AppMode::Editor;
        SetExitKey(KEY_NULL);
      } else {
        runtime.Render(!standaloneRuntime);
      }
    }
  }

  runtime.Unload();
  editor.Unload();
  if (IsAudioDeviceReady()) {
    CloseAudioDevice();
  }
  CloseWindow();
  return 0;
}
