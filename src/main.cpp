#include "editor/MapEditor.hpp"
#include "raylib.h"
#include "runtime/GameRuntime.hpp"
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
  InitWindow(1280, 760, "Dynamic 2D RPG Maker Engine");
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
