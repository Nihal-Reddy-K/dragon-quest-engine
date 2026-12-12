#pragma once

#include "data/Definitions.hpp"
#include "data/ProjectLoader.hpp"
#include "raylib.h"
#include "rendering/AssetManager.hpp"
#include "rendering/WorldRenderer.hpp"
#include <string>
#include <vector>

enum class EditorTool {
  PaintTile,
  EraseTile,
  SetSpawn,
  PlaceNpc,
  PlaceEnemy,
  PlaceChest,
  PlaceDoor,
  PlaceSign,
  SelectEntity
};

enum class EditorModal { None, NewProject, OpenProject, NewMap };

struct EditorRunRequest {
  bool requested = false;
  bool runDemo = false;
  std::string projectDir;
};

class MapEditor {
public:
  void Initialize(const std::string &projectsRootDir,
                  const std::string &initialProjectDir);
  void Update(EditorRunRequest &runRequestOut);
  void Render();
  void Unload();

  bool OpenProject(const std::string &projectDir);
  bool SaveCurrentProject();

  const ProjectDefinition &GetProject() const;

private:
  void ResetCamera();
  void ResizeActiveMap(int newW, int newH);
  void PlaceOrPaintAtTile(int tx, int ty, bool isInitialClick);
  int FindEntityAt(int tx, int ty) const;
  std::string GenerateUniqueEntityId(const std::string &prefix) const;
  void PushStatus(const std::string &msg, bool isError = false);

  void DrawMenuBar(EditorRunRequest &runRequestOut);
  void DrawLeftPanel(Rectangle bounds);
  void DrawViewport(Rectangle bounds);
  void DrawRightPanel(Rectangle bounds);
  void DrawBottomPanel(Rectangle bounds);
  void DrawModal(EditorRunRequest &runRequestOut);

  std::string projectsRoot = "projects";
  ProjectDefinition project;
  bool projectLoaded = false;
  std::string activeMapId;

  AssetManager assets;
  RenderCamera2D camera{24.0f, 24.0f, 1.0f};
  bool showGrid = true;

  EditorTool currentTool = EditorTool::PaintTile;
  std::string selectedTileId = "grass";
  int selectedEnemyTplIdx = 0;
  int selectedItemTplIdx = 0;
  int selectedEntityIndex = -1;

  // Map property staging fields
  int editMapWidth = 20;
  int editMapHeight = 15;
  int editTileSize = 32;

  // Quick dialogue editor staging
  std::string editDialogueSpeaker = "NPC";
  std::string editDialogueText = "Hello adventurer!";

  int focusedFieldId = -1;
  int openMenuIndex = -1; // 0:File, 1:Edit, 2:Project, 3:View, 4:Run
  EditorModal modal = EditorModal::None;
  std::string modalInputName = "MyRPG";
  std::string modalMapId = "map_2";
  int modalMapW = 20;
  int modalMapH = 15;
  std::vector<std::string> availableProjects;

  int hoverTileX = -1;
  int hoverTileY = -1;
  bool draggingPan = false;
  Vector2 lastMouse{0.0f, 0.0f};

  std::vector<std::string> statusLogs;
  std::vector<std::string> validationErrors;
  EditorRunRequest pendingRunRequest;
};
