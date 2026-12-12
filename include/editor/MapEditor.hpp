#pragma once

#include "data/Definitions.hpp"
#include "data/ProjectLoader.hpp"
#include "editor/DatabaseWindow.hpp"
#include "editor/EditorHistory.hpp"
#include "editor/ViewportTransform.hpp"
#include "raylib.h"
#include "rendering/AssetManager.hpp"
#include "rendering/WorldRenderer.hpp"
#include <string>
#include <vector>

enum class EditorTool {
  PaintTile,
  EraseTile,
  RectFill,
  FloodFill,
  RegionSelect,
  SetSpawn,
  PlaceNpc,
  PlaceEnemy,
  PlaceChest,
  PlaceDoor,
  PlaceSign,
  PlaceObject,
  SelectEntity
};

enum class EditorModal { None, NewProject, OpenProject, NewMap, HelpShortcuts };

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
  struct EditorLayout {
    Rectangle topBar;
    Rectangle leftPanel;
    Rectangle mapTabs;
    Rectangle viewport;
    Rectangle rightPanel;
    Rectangle bottomPanel;
  };

  EditorLayout ComputeLayout() const;
  void ResetCamera();
  void ResizeActiveMap(int newW, int newH);
  void HandleViewportInput(const Rectangle &viewBounds);
  void PaintSingleTile(int tx, int ty);
  void CommitActiveStroke();
  void ApplyRectFill(int x0, int y0, int x1, int y1, const std::string &tileId);
  void ApplyFloodFill(int startX, int startY, const std::string &replacementId);
  void CopySelectedRegion();
  void PasteClipboardAt(int destX, int destY);
  void HandleEntityPlacementOrSelect(int tx, int ty);
  int FindEntityAt(int tx, int ty) const;
  std::string GenerateUniqueEntityId(const std::string &prefix) const;
  void PushStatus(const std::string &msg, bool isError = false);
  void RefreshValidation();

  void DrawMenuBar(EditorRunRequest &runRequestOut);
  void DrawLeftPanel(Rectangle bounds);
  void DrawMapTabs(Rectangle bounds);
  void DrawViewport(Rectangle bounds);
  void DrawRightPanel(Rectangle bounds);
  void DrawBottomPanel(Rectangle bounds);
  void DrawModal(EditorRunRequest &runRequestOut);

  std::string projectsRoot = "projects";
  ProjectDefinition project;
  bool projectLoaded = false;
  bool dirty = false;
  std::string activeMapId;
  int activeLayerIndex = 0;

  AssetManager assets;
  ViewportTransform viewportTransform;
  bool showGrid = true;
  float animTime = 0.0f;

  EditorTool currentTool = EditorTool::PaintTile;
  std::string selectedTileId = "grass";
  std::string explorerFilter;
  int selectedEnemyTplIdx = 0;
  int selectedItemTplIdx = 0;
  int selectedEntityIndex = -1;

  // Undo / Redo & stroke accumulation
  EditorHistory history;
  bool strokeActive = false;
  std::vector<TileChange> pendingStrokeChanges;

  // Rect / Region selection & clipboard
  bool rectDragActive = false;
  int rectStartX = -1;
  int rectStartY = -1;
  bool hasSelection = false;
  int selMinX = 0, selMinY = 0, selMaxX = 0, selMaxY = 0;
  std::vector<std::vector<std::string>> clipboardTiles;

  // Map property staging fields
  int editMapWidth = 20;
  int editMapHeight = 15;
  int editTileSize = 32;

  // Quick dialogue editor staging
  std::string editDialogueSpeaker = "NPC";
  std::string editDialogueText = "Hello adventurer!";

  int focusedFieldId = -1;
  int openMenuIndex = -1; // 0:File..7:Help
  int bottomTab = 0;      // 0:Console, 1:Validation, 2:Events
  EditorModal modal = EditorModal::None;
  std::string modalInputName = "MyRPG";
  std::string modalMapId = "map_2";
  int modalMapW = 20;
  int modalMapH = 15;
  std::vector<std::string> availableProjects;

  DatabaseWindow database;

  int hoverTileX = -1;
  int hoverTileY = -1;
  bool draggingPan = false;
  Vector2 lastMouse{0.0f, 0.0f};

  std::vector<std::string> statusLogs;
  std::vector<std::string> validationErrors;
  EditorRunRequest pendingRunRequest;
};
