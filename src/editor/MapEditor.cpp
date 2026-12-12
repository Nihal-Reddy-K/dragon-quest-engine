#include "editor/MapEditor.hpp"
#include "ui/SimpleUI.hpp"
#include "ui/Theme.hpp"
#include <algorithm>
#include <filesystem>
#include <queue>

namespace fs = std::filesystem;

void MapEditor::Initialize(const std::string &projectsRootDir,
                           const std::string &initialProjectDir) {
  projectsRoot = projectsRootDir;
  if (!OpenProject(initialProjectDir)) {
    std::string err;
    const std::string fallbackDir =
        (fs::path(projectsRoot) / "StarterProject").string();
    project =
        ProjectLoader::CreateTemplateProject("Starter RPG", fallbackDir, err);
    projectLoaded = true;
    activeMapId = project.startMapId;
    assets.SetProjectRoot(project.rootPath);
    PushStatus("Created starter project at " + fallbackDir);
  }
}

void MapEditor::Unload() { assets.UnloadAll(); }

const ProjectDefinition &MapEditor::GetProject() const { return project; }

MapEditor::EditorLayout MapEditor::ComputeLayout() const {
  const float sw = static_cast<float>(GetScreenWidth());
  const float sh = static_cast<float>(GetScreenHeight());
  const float topH = 36.0f;
  const float leftW = 272.0f;
  const float rightW = 304.0f;
  const float bottomH = 96.0f;
  const float pad = 8.0f;
  const float bodyH = std::max(200.0f, sh - topH - bottomH - pad * 2.0f);
  const float centerX = leftW + pad * 2.0f;
  const float centerW = std::max(240.0f, sw - leftW - rightW - pad * 4.0f);

  return {{0.0f, 0.0f, sw, topH},
          {pad, topH + pad, leftW, bodyH},
          {centerX, topH + pad, centerW, 28.0f},
          {centerX, topH + pad + 32.0f, centerW, bodyH - 32.0f},
          {sw - rightW - pad, topH + pad, rightW, bodyH},
          {pad, sh - bottomH - pad * 0.5f, sw - pad * 2.0f, bottomH}};
}

bool MapEditor::OpenProject(const std::string &projectDir) {
  ValidationResult res;
  ProjectDefinition loaded = ProjectLoader::LoadProject(projectDir, res);
  validationErrors = res.errors;
  for (const auto &w : res.warnings) {
    PushStatus("Warning: " + w);
  }

  if (!res.ok) {
    for (const auto &e : res.errors) {
      PushStatus("Error: " + e, true);
    }
    return false;
  }

  project = std::move(loaded);
  projectLoaded = true;
  dirty = false;
  history.Clear();
  activeMapId = project.startMapId;
  activeLayerIndex = 0;
  selectedEntityIndex = -1;
  hasSelection = false;
  if (!project.tileOrder.empty()) {
    selectedTileId = project.tileOrder[0];
  }
  const auto &m = project.maps.at(activeMapId);
  editMapWidth = m.width;
  editMapHeight = m.height;
  editTileSize = m.tileSize;
  assets.SetProjectRoot(project.rootPath);
  ResetCamera();
  PushStatus("Opened '" + project.name + "' (" +
             std::to_string(project.maps.size()) + " maps).");
  return true;
}

void MapEditor::RefreshValidation() {
  ValidationResult res = ProjectLoader::ValidateProject(project);
  validationErrors = res.errors;
}

bool MapEditor::SaveCurrentProject() {
  if (!projectLoaded) {
    return false;
  }
  ValidationResult res = ProjectLoader::ValidateProject(project);
  validationErrors = res.errors;
  if (!res.ok) {
    for (const auto &e : res.errors) {
      PushStatus("Validation Error: " + e, true);
    }
    return false;
  }

  std::string err;
  if (!ProjectLoader::SaveProject(project, project.rootPath, err)) {
    PushStatus("Save failed: " + err, true);
    return false;
  }
  dirty = false;
  PushStatus("Saved '" + project.name + "' cleanly.");
  return true;
}

void MapEditor::ResetCamera() {
  viewportTransform.panX = 24.0f;
  viewportTransform.panY = 24.0f;
  viewportTransform.zoom = 1.0f;
}

void MapEditor::PushStatus(const std::string &msg, bool isError) {
  statusLogs.push_back((isError ? "[ERR] " : "[OK] ") + msg);
  if (statusLogs.size() > 8) {
    statusLogs.erase(statusLogs.begin());
  }
}

void MapEditor::ResizeActiveMap(int newW, int newH) {
  if (!projectLoaded || newW < 5 || newH < 5 || newW > 64 || newH > 64) {
    return;
  }
  MapDefinition before = project.maps.at(activeMapId);
  auto &m = project.maps.at(activeMapId);
  const std::string baseFill =
      project.tileOrder.empty() ? "grass" : project.tileOrder[0];

  for (std::size_t li = 0; li < m.layers.size(); li++) {
    const std::string fillId = (li == 0) ? baseFill : "";
    std::vector<std::vector<std::string>> resized(
        newH, std::vector<std::string>(newW, fillId));
    const int copyH =
        std::min(newH, static_cast<int>(m.layers[li].tiles.size()));
    for (int y = 0; y < copyH; y++) {
      const int copyW =
          std::min(newW, static_cast<int>(m.layers[li].tiles[y].size()));
      for (int x = 0; x < copyW; x++) {
        resized[y][x] = m.layers[li].tiles[y][x];
      }
    }
    m.layers[li].tiles = std::move(resized);
  }
  if (!m.layers.empty()) {
    m.tiles = m.layers[0].tiles;
  }
  m.width = newW;
  m.height = newH;
  m.spawnX = std::clamp(m.spawnX, 0, m.width - 1);
  m.spawnY = std::clamp(m.spawnY, 0, m.height - 1);
  m.entities.erase(
      std::remove_if(m.entities.begin(), m.entities.end(),
                     [&](const MapEntityPlacement &e) {
                       return e.x < 0 || e.x >= m.width || e.y < 0 ||
                              e.y >= m.height;
                     }),
      m.entities.end());
  selectedEntityIndex = -1;

  history.PushExecuted(std::make_unique<MapSnapshotCommand>(
      activeMapId, before, m, "Resize Map"));
  dirty = true;
  PushStatus("Resized map '" + m.id + "' to " + std::to_string(newW) + "x" +
             std::to_string(newH));
}

int MapEditor::FindEntityAt(int tx, int ty) const {
  const auto &m = project.maps.at(activeMapId);
  for (int i = static_cast<int>(m.entities.size()) - 1; i >= 0; i--) {
    if (m.entities[i].x == tx && m.entities[i].y == ty) {
      return i;
    }
  }
  return -1;
}

std::string MapEditor::GenerateUniqueEntityId(const std::string &prefix) const {
  const auto &m = project.maps.at(activeMapId);
  for (int n = 1; n < 9999; n++) {
    std::string candidate = prefix + "_" + std::to_string(n);
    bool used = false;
    for (const auto &e : m.entities) {
      if (e.id == candidate) {
        used = true;
        break;
      }
    }
    if (!used) {
      return candidate;
    }
  }
  return prefix + "_x";
}

void MapEditor::PaintSingleTile(int tx, int ty) {
  auto &m = project.maps.at(activeMapId);
  if (activeLayerIndex < 0 ||
      activeLayerIndex >= static_cast<int>(m.layers.size())) {
    return;
  }
  auto &layer = m.layers[activeLayerIndex];
  if (layer.locked) {
    return;
  }

  std::string newId;
  if (currentTool == EditorTool::PaintTile) {
    newId = selectedTileId;
  } else if (currentTool == EditorTool::EraseTile) {
    newId = (activeLayerIndex == 0 && !project.tileOrder.empty())
                ? project.tileOrder[0]
                : "";
  }

  const std::string oldId = layer.tiles[ty][tx];
  if (oldId == newId) {
    return;
  }

  layer.tiles[ty][tx] = newId;
  if (activeLayerIndex == 0 && ty < static_cast<int>(m.tiles.size()) &&
      tx < static_cast<int>(m.tiles[ty].size())) {
    m.tiles[ty][tx] = newId;
  }

  // Record in active stroke (avoid duplicate coords in same stroke)
  for (auto &ch : pendingStrokeChanges) {
    if (ch.layerIndex == activeLayerIndex && ch.x == tx && ch.y == ty) {
      ch.newTileId = newId;
      return;
    }
  }
  pendingStrokeChanges.push_back({activeLayerIndex, tx, ty, oldId, newId});
  dirty = true;
}

void MapEditor::CommitActiveStroke() {
  if (!strokeActive) {
    return;
  }
  strokeActive = false;
  if (!pendingStrokeChanges.empty()) {
    history.PushExecuted(std::make_unique<TileBatchCommand>(
        activeMapId, std::move(pendingStrokeChanges),
        currentTool == EditorTool::EraseTile ? "Erase Tiles" : "Paint Tiles"));
    pendingStrokeChanges.clear();
  }
}

void MapEditor::ApplyRectFill(int x0, int y0, int x1, int y1,
                              const std::string &tileId) {
  auto &m = project.maps.at(activeMapId);
  if (activeLayerIndex < 0 ||
      activeLayerIndex >= static_cast<int>(m.layers.size())) {
    return;
  }
  auto &layer = m.layers[activeLayerIndex];
  if (layer.locked) {
    PushStatus("Active layer is locked.", true);
    return;
  }
  const int minX = std::max(0, std::min(x0, x1));
  const int maxX = std::min(m.width - 1, std::max(x0, x1));
  const int minY = std::max(0, std::min(y0, y1));
  const int maxY = std::min(m.height - 1, std::max(y0, y1));

  std::vector<TileChange> changes;
  for (int y = minY; y <= maxY; y++) {
    for (int x = minX; x <= maxX; x++) {
      if (layer.tiles[y][x] != tileId) {
        changes.push_back(
            {activeLayerIndex, x, y, layer.tiles[y][x], tileId});
      }
    }
  }
  if (!changes.empty()) {
    history.ExecuteAndPush(std::make_unique<TileBatchCommand>(
                               activeMapId, std::move(changes), "Rect Fill"),
                           project);
    dirty = true;
  }
}

void MapEditor::ApplyFloodFill(int startX, int startY,
                               const std::string &replacementId) {
  auto &m = project.maps.at(activeMapId);
  if (activeLayerIndex < 0 ||
      activeLayerIndex >= static_cast<int>(m.layers.size())) {
    return;
  }
  auto &layer = m.layers[activeLayerIndex];
  if (layer.locked) {
    PushStatus("Active layer is locked.", true);
    return;
  }
  const std::string targetId = layer.tiles[startY][startX];
  if (targetId == replacementId) {
    return;
  }

  std::vector<std::vector<bool>> visited(
      m.height, std::vector<bool>(m.width, false));
  std::queue<std::pair<int, int>> q;
  q.push({startX, startY});
  visited[startY][startX] = true;

  std::vector<TileChange> changes;
  static constexpr int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  while (!q.empty()) {
    auto [cx, cy] = q.front();
    q.pop();
    changes.push_back({activeLayerIndex, cx, cy, targetId, replacementId});
    for (const auto &d : dirs) {
      const int nx = cx + d[0];
      const int ny = cy + d[1];
      if (nx >= 0 && nx < m.width && ny >= 0 && ny < m.height &&
          !visited[ny][nx] && layer.tiles[ny][nx] == targetId) {
        visited[ny][nx] = true;
        q.push({nx, ny});
      }
    }
  }
  if (!changes.empty()) {
    history.ExecuteAndPush(std::make_unique<TileBatchCommand>(
                               activeMapId, std::move(changes), "Flood Fill"),
                           project);
    dirty = true;
  }
}

void MapEditor::CopySelectedRegion() {
  if (!hasSelection || !projectLoaded) {
    return;
  }
  const auto &m = project.maps.at(activeMapId);
  if (activeLayerIndex < 0 ||
      activeLayerIndex >= static_cast<int>(m.layers.size())) {
    return;
  }
  const auto &layer = m.layers[activeLayerIndex];
  clipboardTiles.clear();
  for (int y = selMinY; y <= selMaxY; y++) {
    std::vector<std::string> row;
    for (int x = selMinX; x <= selMaxX; x++) {
      row.push_back(layer.tiles[y][x]);
    }
    clipboardTiles.push_back(std::move(row));
  }
  PushStatus("Copied " + std::to_string(selMaxX - selMinX + 1) + "x" +
             std::to_string(selMaxY - selMinY + 1) + " region.");
}

void MapEditor::PasteClipboardAt(int destX, int destY) {
  if (clipboardTiles.empty() || !projectLoaded || destX < 0 || destY < 0) {
    return;
  }
  const auto &m = project.maps.at(activeMapId);
  if (activeLayerIndex < 0 ||
      activeLayerIndex >= static_cast<int>(m.layers.size())) {
    return;
  }
  const auto &layer = m.layers[activeLayerIndex];
  if (layer.locked) {
    PushStatus("Active layer is locked.", true);
    return;
  }
  std::vector<TileChange> changes;
  for (int ry = 0; ry < static_cast<int>(clipboardTiles.size()); ry++) {
    for (int rx = 0; rx < static_cast<int>(clipboardTiles[ry].size()); rx++) {
      const int tx = destX + rx;
      const int ty = destY + ry;
      if (tx >= 0 && tx < m.width && ty >= 0 && ty < m.height) {
        if (layer.tiles[ty][tx] != clipboardTiles[ry][rx]) {
          changes.push_back({activeLayerIndex, tx, ty, layer.tiles[ty][tx],
                             clipboardTiles[ry][rx]});
        }
      }
    }
  }
  if (!changes.empty()) {
    history.ExecuteAndPush(std::make_unique<TileBatchCommand>(
                               activeMapId, std::move(changes), "Paste Region"),
                           project);
    dirty = true;
    PushStatus("Pasted region at (" + std::to_string(destX) + "," +
               std::to_string(destY) + ").");
  }
}

void MapEditor::HandleEntityPlacementOrSelect(int tx, int ty) {
  MapDefinition before = project.maps.at(activeMapId);
  auto &m = project.maps.at(activeMapId);

  if (currentTool == EditorTool::SetSpawn) {
    m.spawnX = tx;
    m.spawnY = ty;
    history.PushExecuted(std::make_unique<MapSnapshotCommand>(
        activeMapId, before, m, "Set Spawn"));
    dirty = true;
    PushStatus("Set spawn to (" + std::to_string(tx) + "," +
               std::to_string(ty) + ")");
    return;
  }

  if (currentTool == EditorTool::SelectEntity) {
    selectedEntityIndex = FindEntityAt(tx, ty);
    if (selectedEntityIndex >= 0) {
      const auto &ent = m.entities[selectedEntityIndex];
      auto dit = project.dialogues.find(ent.dialogueId);
      if (dit != project.dialogues.end() && !dit->second.lines.empty()) {
        editDialogueSpeaker = dit->second.lines[0].speaker;
        editDialogueText = dit->second.lines[0].text;
      }
    }
    return;
  }

  MapEntityPlacement ent;
  ent.x = tx;
  ent.y = ty;
  ent.spritePath = "assets/characters/micro_roguelike_packed.png";

  if (currentTool == EditorTool::PlaceNpc) {
    ent.id = GenerateUniqueEntityId("npc");
    ent.type = "npc";
    ent.name = "Villager";
    ent.spritePath = "assets/characters/walk_npc1.png";
    ent.sourceRect = {0, 0, 16, 16};
    ent.anim = {4, 0.2f, true, 16, 16};
    ent.portraitPath = "assets/characters/portrait_elder.png";
    ent.dialogueId = ent.id + "_dlg";
    project.dialogues[ent.dialogueId] = {
        ent.dialogueId,
        {{ent.name, "Greetings, traveler!", ent.portraitPath}},
        {}};
    editDialogueSpeaker = ent.name;
    editDialogueText = "Greetings, traveler!";
  } else if (currentTool == EditorTool::PlaceEnemy) {
    ent.id = GenerateUniqueEntityId("enemy");
    ent.type = "enemy";
    if (!project.enemyOrder.empty()) {
      const auto &tpl = project.enemies.at(
          project.enemyOrder[selectedEnemyTplIdx % project.enemyOrder.size()]);
      ent.definitionId = tpl.id;
      ent.name = tpl.name;
      ent.health = tpl.stats.maxHealth;
      ent.attack = tpl.stats.attack;
      ent.defense = tpl.stats.defense;
      ent.experienceReward = tpl.experienceReward;
      ent.spritePath = tpl.spritePath;
      ent.sourceRect = tpl.sourceRect;
    } else {
      ent.name = "Slime";
      ent.definitionId = "slime";
      ent.sourceRect = {64, 8, 8, 8};
    }
  } else if (currentTool == EditorTool::PlaceChest) {
    ent.id = GenerateUniqueEntityId("chest");
    ent.type = "chest";
    ent.name = "Treasure Chest";
    ent.sourceRect = {72, 24, 8, 8};
    if (!project.itemOrder.empty()) {
      ent.itemId =
          project.itemOrder[selectedItemTplIdx % project.itemOrder.size()];
    }
    ent.itemQty = 1;
  } else if (currentTool == EditorTool::PlaceDoor) {
    ent.id = GenerateUniqueEntityId("door");
    ent.type = "door";
    ent.name = "Locked Gate";
    ent.sourceRect = {56, 16, 8, 8};
    ent.requiredSwitch = "dungeon_key";
  } else if (currentTool == EditorTool::PlaceSign) {
    ent.id = GenerateUniqueEntityId("sign");
    ent.type = "sign";
    ent.name = "Signpost";
    ent.sourceRect = {32, 56, 8, 8};
    ent.dialogueId = ent.id + "_dlg";
    project.dialogues[ent.dialogueId] = {
        ent.dialogueId, {{"Sign", "Danger lies ahead!", ""}}, {}};
    editDialogueSpeaker = "Sign";
    editDialogueText = "Danger lies ahead!";
  } else if (currentTool == EditorTool::PlaceObject) {
    ent.id = GenerateUniqueEntityId("obj");
    ent.type = "object";
    ent.name = "Shrine";
    ent.sourceRect = {104, 48, 8, 8};
  }

  m.entities.push_back(ent);
  selectedEntityIndex = static_cast<int>(m.entities.size()) - 1;
  history.PushExecuted(std::make_unique<MapSnapshotCommand>(
      activeMapId, before, m, "Place " + ent.type));
  dirty = true;
  PushStatus("Placed " + ent.type + " '" + ent.id + "' at (" +
             std::to_string(tx) + "," + std::to_string(ty) + ")");
}

void MapEditor::HandleViewportInput(const Rectangle &viewBounds) {
  if (!projectLoaded || project.maps.find(activeMapId) == project.maps.end()) {
    return;
  }
  auto &map = project.maps.at(activeMapId);
  viewportTransform.viewportX = viewBounds.x;
  viewportTransform.viewportY = viewBounds.y;
  viewportTransform.viewportW = viewBounds.width;
  viewportTransform.viewportH = viewBounds.height;
  viewportTransform.tileSize = map.tileSize;

  const Vector2 mouse = GetMousePosition();
  const bool mouseInside =
      modal == EditorModal::None && openMenuIndex == -1 && !database.IsOpen() &&
      viewportTransform.ContainsScreenPoint(mouse.x, mouse.y);

  if (mouseInside) {
    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
      viewportTransform.ZoomAtScreenPoint(
          mouse.x, mouse.y, viewportTransform.zoom + wheel * 0.15f);
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
        IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)) {
      draggingPan = true;
      lastMouse = mouse;
    }
  }

  if (draggingPan) {
    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) ||
        IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
      viewportTransform.panX += mouse.x - lastMouse.x;
      viewportTransform.panY += mouse.y - lastMouse.y;
      lastMouse = mouse;
    } else {
      draggingPan = false;
    }
  }

  const TileCoord tc =
      viewportTransform.ScreenToTile(mouse.x, mouse.y, map.width, map.height);
  hoverTileX = tc.valid ? tc.x : -1;
  hoverTileY = tc.valid ? tc.y : -1;

  if (mouseInside && tc.valid) {
    if (currentTool == EditorTool::PaintTile ||
        currentTool == EditorTool::EraseTile) {
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        focusedFieldId = -1;
        strokeActive = true;
        pendingStrokeChanges.clear();
        PaintSingleTile(tc.x, tc.y);
      } else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && strokeActive) {
        PaintSingleTile(tc.x, tc.y);
      }
    } else if (currentTool == EditorTool::RectFill ||
               currentTool == EditorTool::RegionSelect) {
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        focusedFieldId = -1;
        rectDragActive = true;
        rectStartX = tc.x;
        rectStartY = tc.y;
      }
    } else if (currentTool == EditorTool::FloodFill) {
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        focusedFieldId = -1;
        ApplyFloodFill(tc.x, tc.y, selectedTileId);
      }
    } else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      focusedFieldId = -1;
      HandleEntityPlacementOrSelect(tc.x, tc.y);
    }
  }

  if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
    CommitActiveStroke();
    if (rectDragActive) {
      rectDragActive = false;
      const int endX = hoverTileX >= 0 ? hoverTileX : rectStartX;
      const int endY = hoverTileY >= 0 ? hoverTileY : rectStartY;
      if (currentTool == EditorTool::RectFill) {
        ApplyRectFill(rectStartX, rectStartY, endX, endY, selectedTileId);
      } else if (currentTool == EditorTool::RegionSelect) {
        hasSelection = true;
        selMinX = std::min(rectStartX, endX);
        selMaxX = std::max(rectStartX, endX);
        selMinY = std::min(rectStartY, endY);
        selMaxY = std::max(rectStartY, endY);
      }
    }
  }
}

void MapEditor::Update(EditorRunRequest &runRequestOut) {
  animTime += GetFrameTime();
  runRequestOut = pendingRunRequest;
  pendingRunRequest = EditorRunRequest{};

  if (database.IsOpen() || modal != EditorModal::None) {
    if (IsKeyPressed(KEY_ESCAPE)) {
      database.Close();
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
    return;
  }

  const EditorLayout layout = ComputeLayout();
  HandleViewportInput(layout.viewport);

  if (IsKeyDown(KEY_LEFT_CONTROL)) {
    if (IsKeyPressed(KEY_S)) {
      SaveCurrentProject();
    } else if (IsKeyPressed(KEY_Z)) {
      std::string d = history.Undo(project);
      if (!d.empty()) {
        dirty = true;
        PushStatus("Undo: " + d);
      }
    } else if (IsKeyPressed(KEY_Y)) {
      std::string d = history.Redo(project);
      if (!d.empty()) {
        dirty = true;
        PushStatus("Redo: " + d);
      }
    } else if (IsKeyPressed(KEY_C)) {
      CopySelectedRegion();
    } else if (IsKeyPressed(KEY_V)) {
      PasteClipboardAt(hoverTileX >= 0 ? hoverTileX : 0,
                       hoverTileY >= 0 ? hoverTileY : 0);
    } else if (IsKeyPressed(KEY_D) && selectedEntityIndex >= 0) {
      MapDefinition before = project.maps.at(activeMapId);
      auto &m = project.maps.at(activeMapId);
      MapEntityPlacement copy = m.entities[selectedEntityIndex];
      copy.id = GenerateUniqueEntityId(copy.type);
      copy.x = std::min(m.width - 1, copy.x + 1);
      m.entities.push_back(copy);
      selectedEntityIndex = static_cast<int>(m.entities.size()) - 1;
      history.PushExecuted(std::make_unique<MapSnapshotCommand>(
          activeMapId, before, m, "Duplicate Entity"));
      dirty = true;
      PushStatus("Duplicated entity '" + copy.id + "'.");
    }
  }

  if (focusedFieldId == -1) {
    if (IsKeyPressed(KEY_G)) {
      showGrid = !showGrid;
    }
    if (IsKeyPressed(KEY_DELETE) && selectedEntityIndex >= 0) {
      MapDefinition before = project.maps.at(activeMapId);
      auto &m = project.maps.at(activeMapId);
      m.entities.erase(m.entities.begin() + selectedEntityIndex);
      selectedEntityIndex = -1;
      history.PushExecuted(std::make_unique<MapSnapshotCommand>(
          activeMapId, before, m, "Delete Entity"));
      dirty = true;
    }
    if (IsKeyPressed(KEY_F5)) {
      SaveCurrentProject();
      runRequestOut = {true, false, project.rootPath};
    }
  }
}

void MapEditor::Render() {
  BeginDrawing();
  ClearBackground(theme::AppBg);

  const EditorLayout layout = ComputeLayout();
  DrawMapTabs(layout.mapTabs);
  DrawViewport(layout.viewport);
  DrawLeftPanel(layout.leftPanel);
  DrawRightPanel(layout.rightPanel);
  DrawBottomPanel(layout.bottomPanel);
  DrawMenuBar(pendingRunRequest);

  if (modal != EditorModal::None) {
    DrawModal(pendingRunRequest);
  }
  if (database.IsOpen()) {
    std::string dbStatus;
    database.Render(project, assets, activeMapId, dirty, focusedFieldId,
                    dbStatus);
    if (!dbStatus.empty()) {
      PushStatus(dbStatus);
    }
  }

  EndDrawing();
}

void MapEditor::DrawMapTabs(Rectangle bounds) {
  DrawRectangleRounded(bounds, 0.1f, 4, theme::PanelBg);
  DrawRectangleRoundedLinesEx(bounds, 0.1f, 4, 1.0f, theme::Border);

  float tx = bounds.x + 6.0f;
  for (const auto &mId : project.mapOrder) {
    const auto &m = project.maps.at(mId);
    const float w = std::min(150.0f, static_cast<float>(MeasureText(m.name.c_str(), 14) + 22));
    if (tx + w > bounds.x + bounds.width - 36.0f) {
      break;
    }
    if (ui::Button({tx, bounds.y + 3.0f, w, 22.0f}, m.name.c_str(),
                   mId == activeMapId)) {
      activeMapId = mId;
      selectedEntityIndex = -1;
      hasSelection = false;
      editMapWidth = m.width;
      editMapHeight = m.height;
      editTileSize = m.tileSize;
      ResetCamera();
    }
    tx += w + 4.0f;
  }
  if (ui::Button({tx, bounds.y + 3.0f, 26.0f, 22.0f}, "+")) {
    modal = EditorModal::NewMap;
    modalMapId = "map_" + std::to_string(project.mapOrder.size() + 1);
  }
}

void MapEditor::DrawViewport(Rectangle bounds) {
  DrawRectangleRounded(bounds, 0.01f, 4, theme::ViewportBg);

  if (!projectLoaded || project.maps.find(activeMapId) == project.maps.end()) {
    DrawText("No active map.", static_cast<int>(bounds.x + 20),
             static_cast<int>(bounds.y + 20), 18, theme::Crimson);
    DrawRectangleRoundedLinesEx(bounds, 0.01f, 4, 1.0f, theme::Border);
    return;
  }

  const auto &map = project.maps.at(activeMapId);
  const float ts = static_cast<float>(map.tileSize);
  const Camera2D cam = WorldRenderer::ToRaylibCamera(viewportTransform);

  BeginScissorMode(static_cast<int>(bounds.x), static_cast<int>(bounds.y),
                   static_cast<int>(bounds.width),
                   static_cast<int>(bounds.height));
  BeginMode2D(cam);

  WorldRenderer::DrawMapLayers(map, project.tiles, assets, viewportTransform,
                               false, showGrid, animTime);

  // Spawn marker
  Rectangle spawnRect{static_cast<float>(map.spawnX) * ts,
                      static_cast<float>(map.spawnY) * ts, ts, ts};
  DrawRectangleLinesEx(spawnRect, 2.0f, Color{110, 210, 120, 255});
  DrawText("S", static_cast<int>(spawnRect.x + 4),
           static_cast<int>(spawnRect.y + 2), 12, Color{110, 210, 120, 255});

  for (int i = 0; i < static_cast<int>(map.entities.size()); i++) {
    WorldRenderer::DrawEntityPlacement(map.entities[i], map.tileSize, assets,
                                       i == selectedEntityIndex, animTime);
  }

  WorldRenderer::DrawMapLayers(map, project.tiles, assets, viewportTransform,
                               true, false, animTime);

  if (hasSelection) {
    Rectangle selR{static_cast<float>(selMinX) * ts,
                   static_cast<float>(selMinY) * ts,
                   static_cast<float>(selMaxX - selMinX + 1) * ts,
                   static_cast<float>(selMaxY - selMinY + 1) * ts};
    DrawRectangleLinesEx(selR, 2.0f, SKYBLUE);
  }
  if (rectDragActive && hoverTileX >= 0 && hoverTileY >= 0) {
    const int x0 = std::min(rectStartX, hoverTileX);
    const int y0 = std::min(rectStartY, hoverTileY);
    const int x1 = std::max(rectStartX, hoverTileX);
    const int y1 = std::max(rectStartY, hoverTileY);
    DrawRectangleLinesEx(
        {static_cast<float>(x0) * ts, static_cast<float>(y0) * ts,
         static_cast<float>(x1 - x0 + 1) * ts,
         static_cast<float>(y1 - y0 + 1) * ts},
        2.0f, theme::Gold);
  }

  if (hoverTileX >= 0 && hoverTileY >= 0) {
    DrawRectangleLinesEx(
        {static_cast<float>(hoverTileX) * ts,
         static_cast<float>(hoverTileY) * ts, ts, ts},
        2.0f, theme::Gold);
  }

  EndMode2D();
  EndScissorMode();
  DrawRectangleRoundedLinesEx(bounds, 0.01f, 4, 1.0f, theme::Bronze);
}

void MapEditor::DrawLeftPanel(Rectangle bounds) {
  ui::DrawPanel(bounds, "Explorer, Tools & Layers");

  float y = bounds.y + 34.0f;
  const float x = bounds.x + 10.0f;
  const float w = bounds.width - 20.0f;

  // Quick Project Database shortcuts
  ui::TextField({x, y, w, 34.0f}, "Filter Palette", explorerFilter, 1,
                focusedFieldId);
  y += 38.0f;

  const char *dbShort[4] = {"Tiles", "Enemies", "Items", "Events"};
  const DatabaseTab dbTabs[4] = {DatabaseTab::Tiles, DatabaseTab::Enemies,
                                 DatabaseTab::Items, DatabaseTab::Events};
  const float dbW = (w - 12.0f) / 4.0f;
  for (int i = 0; i < 4; i++) {
    if (ui::Button({x + static_cast<float>(i) * (dbW + 4.0f), y, dbW, 21.0f},
                   dbShort[i])) {
      database.Open(dbTabs[i], activeMapId);
    }
  }
  y += 26.0f;

  // Tools Grid (12 tools, 3 cols x 4 rows)
  struct ToolBtn {
    EditorTool tool;
    const char *label;
  };
  static constexpr ToolBtn toolBtns[12] = {
      {EditorTool::PaintTile, "Paint"},   {EditorTool::EraseTile, "Erase"},
      {EditorTool::RectFill, "Rect"},     {EditorTool::FloodFill, "Fill"},
      {EditorTool::RegionSelect, "Sel"},  {EditorTool::SetSpawn, "Spawn"},
      {EditorTool::PlaceNpc, "NPC"},      {EditorTool::PlaceEnemy, "Enemy"},
      {EditorTool::PlaceChest, "Chest"},  {EditorTool::PlaceDoor, "Door"},
      {EditorTool::PlaceSign, "Sign"},    {EditorTool::SelectEntity, "Edit"}};

  const float colW = (w - 10.0f) / 3.0f;
  for (int i = 0; i < 12; i++) {
    const int col = i % 3;
    const int row = i / 3;
    Rectangle r{x + static_cast<float>(col) * (colW + 5.0f),
                y + static_cast<float>(row) * 24.0f, colW, 21.0f};
    if (ui::Button(r, toolBtns[i].label, currentTool == toolBtns[i].tool)) {
      currentTool = toolBtns[i].tool;
    }
  }
  y += 100.0f;

  // Layers list
  if (projectLoaded && project.maps.find(activeMapId) != project.maps.end()) {
    auto &m = project.maps.at(activeMapId);
    DrawText("Layers:", static_cast<int>(x), static_cast<int>(y), 13,
             theme::Gold);
    y += 17.0f;
    for (int li = 0; li < static_cast<int>(m.layers.size()); li++) {
      auto &layer = m.layers[li];
      if (ui::Button({x, y, w - 58.0f, 20.0f}, layer.name.c_str(),
                     li == activeLayerIndex)) {
        activeLayerIndex = li;
      }
      if (ui::Button({x + w - 54.0f, y, 25.0f, 20.0f},
                     layer.visible ? "V" : "-", layer.visible)) {
        layer.visible = !layer.visible;
        dirty = true;
      }
      if (ui::Button({x + w - 26.0f, y, 25.0f, 20.0f},
                     layer.locked ? "L" : "U", layer.locked)) {
        layer.locked = !layer.locked;
        dirty = true;
      }
      y += 22.0f;
    }
    y += 4.0f;
  }

  // Template cycling for Enemy/Chest
  if (currentTool == EditorTool::PlaceEnemy && !project.enemyOrder.empty()) {
    const auto &tpl = project.enemies.at(
        project.enemyOrder[selectedEnemyTplIdx % project.enemyOrder.size()]);
    DrawText(TextFormat("Enemy: %s", tpl.name.c_str()), static_cast<int>(x),
             static_cast<int>(y + 2), 12, theme::Gold);
    if (ui::Button({x + w - 54.0f, y, 54.0f, 20.0f}, "Next")) {
      selectedEnemyTplIdx =
          (selectedEnemyTplIdx + 1) % static_cast<int>(project.enemyOrder.size());
    }
    y += 24.0f;
  } else if (currentTool == EditorTool::PlaceChest &&
             !project.itemOrder.empty()) {
    const auto &tpl = project.items.at(
        project.itemOrder[selectedItemTplIdx % project.itemOrder.size()]);
    DrawText(TextFormat("Item: %s", tpl.name.c_str()), static_cast<int>(x),
             static_cast<int>(y + 2), 12, theme::Gold);
    if (ui::Button({x + w - 54.0f, y, 54.0f, 20.0f}, "Next")) {
      selectedItemTplIdx =
          (selectedItemTplIdx + 1) % static_cast<int>(project.itemOrder.size());
    }
    y += 24.0f;
  }

  DrawText("Tile Palette:", static_cast<int>(x), static_cast<int>(y), 13,
           theme::Gold);
  y += 18.0f;

  for (const auto &tileId : project.tileOrder) {
    if (y + 26.0f > bounds.y + bounds.height - 6.0f) {
      break;
    }
    const auto &td = project.tiles.at(tileId);
    if (!explorerFilter.empty()) {
      std::string hay = td.name + " " + td.id + " " + td.terrain;
      std::string flt = explorerFilter;
      std::transform(hay.begin(), hay.end(), hay.begin(), ::tolower);
      std::transform(flt.begin(), flt.end(), flt.begin(), ::tolower);
      if (hay.find(flt) == std::string::npos) {
        continue;
      }
    }
    const bool selected = (tileId == selectedTileId);
    Rectangle rowRect{x, y, w, 25.0f};
    if (ui::Button(rowRect, "", selected, theme::Surface)) {
      selectedTileId = tileId;
      if (currentTool != EditorTool::RectFill &&
          currentTool != EditorTool::FloodFill) {
        currentTool = EditorTool::PaintTile;
      }
    }
    Color fallback{td.fallbackColor.r, td.fallbackColor.g, td.fallbackColor.b,
                   td.fallbackColor.a};
    WorldRenderer::DrawSpriteRegion(assets, td.spritePath, td.sourceRect,
                                    {x + 4.0f, y + 3.0f, 19.0f, 19.0f},
                                    fallback);
    DrawText(td.name.c_str(), static_cast<int>(x + 28),
             static_cast<int>(y + 6), 13,
             selected ? theme::Gold : theme::Parchment);
    DrawText(td.walkable ? "[W]" : "[X]",
             static_cast<int>(bounds.x + bounds.width - 36),
             static_cast<int>(y + 6), 12,
             td.walkable ? theme::ForestGreen : theme::Crimson);
    y += 27.0f;
  }
}

void MapEditor::DrawRightPanel(Rectangle bounds) {
  ui::DrawPanel(bounds, "Inspector");
  if (!projectLoaded || project.maps.find(activeMapId) == project.maps.end()) {
    return;
  }

  auto &map = project.maps.at(activeMapId);
  const float x = bounds.x + 12.0f;
  const float w = bounds.width - 24.0f;
  float y = bounds.y + 34.0f;

  if (selectedEntityIndex >= 0 &&
      selectedEntityIndex < static_cast<int>(map.entities.size())) {
    auto &ent = map.entities[selectedEntityIndex];
    DrawText(TextFormat("Entity [%s]", ent.type.c_str()), static_cast<int>(x),
             static_cast<int>(y), 15, theme::Gold);
    y += 22.0f;

    dirty |= ui::TextField({x, y, w, 36.0f}, "ID", ent.id, 10, focusedFieldId);
    y += 40.0f;
    dirty |=
        ui::TextField({x, y, w, 36.0f}, "Name", ent.name, 11, focusedFieldId);
    y += 40.0f;

    dirty |= ui::IntStepper({x, y, w, 21.0f}, "X", ent.x, 1, 0, map.width - 1);
    y += 24.0f;
    dirty |= ui::IntStepper({x, y, w, 21.0f}, "Y", ent.y, 1, 0, map.height - 1);
    y += 26.0f;

    if (ent.type == "enemy") {
      dirty |= ui::IntStepper({x, y, w, 21.0f}, "HP", ent.health, 5, 1, 9999);
      y += 24.0f;
      dirty |= ui::IntStepper({x, y, w, 21.0f}, "ATK", ent.attack, 1, 1, 500);
      y += 24.0f;
      dirty |= ui::IntStepper({x, y, w, 21.0f}, "DEF", ent.defense, 1, 0, 500);
      y += 24.0f;
      dirty |= ui::IntStepper({x, y, w, 21.0f}, "XP", ent.experienceReward, 10,
                              0, 9999);
      y += 26.0f;
    } else if (ent.type == "chest") {
      dirty |= ui::TextField({x, y, w, 36.0f}, "Item ID", ent.itemId, 12,
                             focusedFieldId);
      y += 40.0f;
    } else if (ent.type == "door") {
      dirty |= ui::TextField({x, y, w, 36.0f}, "Key / Switch",
                             ent.requiredSwitch, 13, focusedFieldId);
      y += 40.0f;
    }

    if (ent.type == "npc" || ent.type == "enemy") {
      bool wanders = (ent.movement == "wander");
      if (ui::Checkbox({x, y, w, 22.0f}, "Wander Movement", wanders)) {
        ent.movement = wanders ? "wander" : "static";
        dirty = true;
      }
      y += 24.0f;
    }

    if (ent.type == "npc" || ent.type == "sign") {
      dirty |= ui::TextField({x, y, w, 36.0f}, "Dialogue ID", ent.dialogueId,
                             14, focusedFieldId);
      y += 40.0f;
      if (ui::TextField({x, y, w, 36.0f}, "Speaker", editDialogueSpeaker, 15,
                        focusedFieldId) ||
          ui::TextField({x, y + 40.0f, w, 36.0f}, "Line Text", editDialogueText,
                        16, focusedFieldId)) {
        if (!ent.dialogueId.empty()) {
          project.dialogues[ent.dialogueId] = {
              ent.dialogueId,
              {{editDialogueSpeaker, editDialogueText, ent.portraitPath}},
              {}};
          dirty = true;
        }
      }
      y += 84.0f;
    }

    if (ui::Button({x, y, w * 0.48f, 24.0f}, "Duplicate")) {
      MapEntityPlacement copy = ent;
      copy.id = GenerateUniqueEntityId(copy.type);
      copy.x = std::min(map.width - 1, copy.x + 1);
      map.entities.push_back(copy);
      selectedEntityIndex = static_cast<int>(map.entities.size()) - 1;
      dirty = true;
    }
    if (ui::Button({x + w * 0.52f, y, w * 0.48f, 24.0f}, "Delete", false,
                   theme::Crimson)) {
      map.entities.erase(map.entities.begin() + selectedEntityIndex);
      selectedEntityIndex = -1;
      dirty = true;
    }
    return;
  }

  // Tile Inspector
  auto tileIt = project.tiles.find(selectedTileId);
  if (tileIt != project.tiles.end()) {
    auto &td = tileIt->second;
    DrawText(TextFormat("Tile: %s", td.name.c_str()), static_cast<int>(x),
             static_cast<int>(y), 14, theme::Gold);
    y += 18.0f;
    DrawText(TextFormat("ID: %s  |  Terrain: %s", td.id.c_str(),
                        td.terrain.c_str()),
             static_cast<int>(x), static_cast<int>(y), 12,
             theme::ParchmentMuted);
    y += 20.0f;
    if (ui::Checkbox({x, y, w, 22.0f}, "Walkable", td.walkable)) {
      dirty = true;
    }
    y += 28.0f;
  }

  DrawLine(static_cast<int>(x), static_cast<int>(y), static_cast<int>(x + w),
           static_cast<int>(y), theme::Border);
  y += 10.0f;

  DrawText("Map Properties", static_cast<int>(x), static_cast<int>(y), 14,
           theme::Gold);
  y += 20.0f;
  dirty |=
      ui::TextField({x, y, w, 36.0f}, "Map Name", map.name, 20, focusedFieldId);
  y += 40.0f;
  dirty |= ui::TextField({x, y, w, 36.0f}, "BGM Music Path", map.musicPath, 21,
                         focusedFieldId);
  y += 42.0f;
  ui::IntStepper({x, y, w, 21.0f}, "Width", editMapWidth, 1, 8, 64);
  y += 24.0f;
  ui::IntStepper({x, y, w, 21.0f}, "Height", editMapHeight, 1, 8, 64);
  y += 24.0f;
  ui::IntStepper({x, y, w, 21.0f}, "Tile Px", editTileSize, 4, 16, 64);
  y += 28.0f;

  if (ui::Button({x, y, w, 24.0f}, "Apply Size / Tile Px")) {
    map.tileSize = editTileSize;
    ResizeActiveMap(editMapWidth, editMapHeight);
  }
}

void MapEditor::DrawBottomPanel(Rectangle bounds) {
  DrawRectangleRounded(bounds, 0.04f, 4, theme::PanelBg);
  DrawRectangleRoundedLinesEx(bounds, 0.04f, 4, 1.0f, theme::Border);

  const char *tabs[3] = {"Console", "Validation", "Shortcuts"};
  for (int i = 0; i < 3; i++) {
    if (ui::Button({bounds.x + 8.0f + static_cast<float>(i) * 86.0f,
                    bounds.y + 5.0f, 82.0f, 20.0f},
                   tabs[i], bottomTab == i)) {
      bottomTab = i;
      if (bottomTab == 1) {
        RefreshValidation();
      }
    }
  }

  const std::string tileInfo =
      (hoverTileX >= 0 && hoverTileY >= 0)
          ? ("Tile (" + std::to_string(hoverTileX) + ", " +
             std::to_string(hoverTileY) + ")")
          : "Tile (-, -)";
  DrawText(TextFormat("%s  |  Zoom: %.0f%%  |  Undo: %s  Redo: %s",
                      tileInfo.c_str(), viewportTransform.zoom * 100.0f,
                      history.CanUndo() ? "Yes" : "No",
                      history.CanRedo() ? "Yes" : "No"),
           static_cast<int>(bounds.x + 280), static_cast<int>(bounds.y + 8), 13,
           theme::Gold);

  int ly = static_cast<int>(bounds.y + 30);
  if (bottomTab == 0) {
    const int startIdx =
        statusLogs.size() > 3 ? static_cast<int>(statusLogs.size()) - 3 : 0;
    for (int i = startIdx; i < static_cast<int>(statusLogs.size()); i++) {
      const bool isErr = statusLogs[i].rfind("[ERR]", 0) == 0;
      DrawText(statusLogs[i].c_str(), static_cast<int>(bounds.x + 12), ly, 13,
               isErr ? theme::Crimson : theme::Parchment);
      ly += 17;
    }
  } else if (bottomTab == 1) {
    if (validationErrors.empty()) {
      DrawText("[OK] Project validation passed with 0 errors.",
               static_cast<int>(bounds.x + 12), ly, 13, theme::ForestGreen);
    } else {
      for (std::size_t i = 0; i < validationErrors.size() && i < 3; i++) {
        DrawText(validationErrors[i].c_str(), static_cast<int>(bounds.x + 12),
                 ly, 13, theme::Crimson);
        ly += 17;
      }
    }
  } else {
    DrawText("[Ctrl+S] Save   [Ctrl+Z/Y] Undo/Redo   [Ctrl+C/V] Copy/Paste Region   [Ctrl+D] Duplicate Entity",
             static_cast<int>(bounds.x + 12), ly, 13, theme::Parchment);
    DrawText("[G] Grid   [Wheel] Zoom to Cursor   [Right/Mid Drag] Pan   [F5] Save & Play Runtime",
             static_cast<int>(bounds.x + 12), ly + 19, 13,
             theme::ParchmentMuted);
  }
}

void MapEditor::DrawMenuBar(EditorRunRequest &runRequestOut) {
  const int screenW = GetScreenWidth();
  DrawRectangle(0, 0, screenW, 36, theme::PanelHeader);
  DrawLine(0, 36, screenW, 36, theme::Bronze);

  // Brand Badge
  DrawText("REALMFORGE", 12, 9, 16, theme::Gold);

  const char *labels[8] = {"File",     "Edit", "Project", "Assets",
                           "Database", "View", "Tools",   "Help"};
  float mx = 132.0f;
  for (int i = 0; i < 8; i++) {
    const float bw = static_cast<float>(MeasureText(labels[i], 14) + 18);
    if (ui::Button({mx, 5.0f, bw, 25.0f}, labels[i], openMenuIndex == i)) {
      openMenuIndex = (openMenuIndex == i) ? -1 : i;
    }
    mx += bw + 4.0f;
  }

  // Save status indicator & quick Run button
  DrawText(dirty ? "* Unsaved" : "Saved", screenW - 355, 10, 14,
           dirty ? theme::Gold : theme::ForestGreen);
  if (ui::Button({static_cast<float>(screenW - 265), 5.0f, 80.0f, 25.0f},
                 "Save")) {
    SaveCurrentProject();
  }
  if (ui::Button({static_cast<float>(screenW - 178), 5.0f, 168.0f, 25.0f},
                 "Play Project [F5]", false, theme::ForestGreen)) {
    SaveCurrentProject();
    runRequestOut = {true, false, project.rootPath};
  }

  if (openMenuIndex < 0) {
    return;
  }

  float dropX = 132.0f;
  for (int i = 0; i < openMenuIndex; i++) {
    dropX += static_cast<float>(MeasureText(labels[i], 14) + 22);
  }
  const float dropY = 36.0f;
  const float itemW = 220.0f;
  const float itemH = 26.0f;

  if (openMenuIndex == 0) { // File
    ui::DrawShadowedBox({dropX, dropY, itemW, itemH * 3.0f + 6.0f});
    if (ui::Button({dropX + 3, dropY + 3, itemW - 6, itemH - 2},
                   "New Project...")) {
      modal = EditorModal::NewProject;
      modalInputName = "MyRPG";
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH, itemW - 6, itemH - 2},
                   "Open Project...")) {
      availableProjects = ProjectLoader::ListProjects(projectsRoot);
      modal = EditorModal::OpenProject;
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH * 2, itemW - 6, itemH - 2},
                   "Save Project [Ctrl+S]")) {
      SaveCurrentProject();
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 1) { // Edit
    ui::DrawShadowedBox({dropX, dropY, itemW, itemH * 4.0f + 6.0f});
    if (ui::Button({dropX + 3, dropY + 3, itemW - 6, itemH - 2},
                   "Undo [Ctrl+Z]", false, theme::Surface, !history.CanUndo())) {
      history.Undo(project);
      dirty = true;
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH, itemW - 6, itemH - 2},
                   "Redo [Ctrl+Y]", false, theme::Surface, !history.CanRedo())) {
      history.Redo(project);
      dirty = true;
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH * 2, itemW - 6, itemH - 2},
                   "Copy Region [Ctrl+C]")) {
      CopySelectedRegion();
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH * 3, itemW - 6, itemH - 2},
                   "Clear Entities")) {
      MapDefinition before = project.maps.at(activeMapId);
      project.maps.at(activeMapId).entities.clear();
      history.PushExecuted(std::make_unique<MapSnapshotCommand>(
          activeMapId, before, project.maps.at(activeMapId), "Clear Entities"));
      selectedEntityIndex = -1;
      dirty = true;
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 2) { // Project
    ui::DrawShadowedBox({dropX, dropY, itemW, itemH * 4.0f + 6.0f});
    if (ui::Button({dropX + 3, dropY + 3, itemW - 6, itemH - 2},
                   "New Map...")) {
      modal = EditorModal::NewMap;
      modalMapId = "map_" + std::to_string(project.mapOrder.size() + 1);
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH, itemW - 6, itemH - 2},
                   "Validate Project")) {
      RefreshValidation();
      bottomTab = 1;
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH * 2, itemW - 6, itemH - 2},
                   "Play Current Project [F5]")) {
      SaveCurrentProject();
      runRequestOut = {true, false, project.rootPath};
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH * 3, itemW - 6, itemH - 2},
                   "Play Demo: Forgotten Realm")) {
      runRequestOut = {true, true,
                       (fs::path(projectsRoot) / "TheForgottenRealm").string()};
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 3) { // Assets
    ui::DrawShadowedBox({dropX, dropY, itemW, itemH + 6.0f});
    if (ui::Button({dropX + 3, dropY + 3, itemW - 6, itemH - 2},
                   "Open Asset Browser")) {
      database.Open(DatabaseTab::Assets, activeMapId);
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 4) { // Database
    ui::DrawShadowedBox({dropX, dropY, itemW, itemH * 6.0f + 6.0f});
    const char *dbLabels[6] = {"Tilesets", "Hero & Stats", "Enemies",
                               "Items & Gear", "Skills", "Quests / Dialog / Events"};
    const DatabaseTab tabs[6] = {DatabaseTab::Tiles,  DatabaseTab::Hero,
                                 DatabaseTab::Enemies, DatabaseTab::Items,
                                 DatabaseTab::Skills, DatabaseTab::Quests};
    for (int i = 0; i < 6; i++) {
      if (ui::Button({dropX + 3, dropY + 3 + itemH * i, itemW - 6, itemH - 2},
                     dbLabels[i])) {
        database.Open(tabs[i], activeMapId);
        openMenuIndex = -1;
      }
    }
  } else if (openMenuIndex == 5) { // View
    ui::DrawShadowedBox({dropX, dropY, itemW, itemH * 2.0f + 6.0f});
    if (ui::Button({dropX + 3, dropY + 3, itemW - 6, itemH - 2},
                   showGrid ? "Hide Grid [G]" : "Show Grid [G]")) {
      showGrid = !showGrid;
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH, itemW - 6, itemH - 2},
                   "Reset Camera")) {
      ResetCamera();
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 6) { // Tools
    ui::DrawShadowedBox({dropX, dropY, itemW, itemH * 2.0f + 6.0f});
    if (ui::Button({dropX + 3, dropY + 3, itemW - 6, itemH - 2},
                   "Visual Event Editor")) {
      database.Open(DatabaseTab::Events, activeMapId);
      openMenuIndex = -1;
    }
    if (ui::Button({dropX + 3, dropY + 3 + itemH, itemW - 6, itemH - 2},
                   "Switches Manager")) {
      database.Open(DatabaseTab::Switches, activeMapId);
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 7) { // Help
    ui::DrawShadowedBox({dropX, dropY, itemW, itemH + 6.0f});
    if (ui::Button({dropX + 3, dropY + 3, itemW - 6, itemH - 2},
                   "Controls & Shortcuts")) {
      modal = EditorModal::HelpShortcuts;
      openMenuIndex = -1;
    }
  }
}

void MapEditor::DrawModal(EditorRunRequest & /*runRequestOut*/) {
  const int screenW = GetScreenWidth();
  const int screenH = GetScreenHeight();
  DrawRectangle(0, 0, screenW, screenH, Color{10, 7, 5, 180});

  const Rectangle box{static_cast<float>(screenW) * 0.5f - 200.0f,
                      static_cast<float>(screenH) * 0.5f - 145.0f, 400.0f,
                      290.0f};
  ui::DrawShadowedBox(box, theme::PanelBg, theme::Bronze, 0.03f);

  const float x = box.x + 20.0f;
  const float w = box.width - 40.0f;

  if (modal == EditorModal::NewProject) {
    DrawText("Create New RPG Project", static_cast<int>(x),
             static_cast<int>(box.y + 16), 18, theme::Gold);
    ui::TextField({x, box.y + 56.0f, w, 40.0f}, "Project Folder / Name",
                  modalInputName, 100, focusedFieldId);
    if (ui::Button({x, box.y + 230.0f, 170.0f, 32.0f}, "Create", false,
                   theme::ForestGreen)) {
      std::string dir = (fs::path(projectsRoot) / modalInputName).string();
      std::string err;
      project = ProjectLoader::CreateTemplateProject(modalInputName, dir, err);
      activeMapId = project.startMapId;
      activeLayerIndex = 0;
      selectedEntityIndex = -1;
      dirty = false;
      history.Clear();
      assets.SetProjectRoot(project.rootPath);
      ResetCamera();
      PushStatus("Created project '" + modalInputName + "'.");
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
    if (ui::Button({x + 190.0f, box.y + 230.0f, 170.0f, 32.0f}, "Cancel")) {
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
  } else if (modal == EditorModal::OpenProject) {
    DrawText("Open RPG Project", static_cast<int>(x),
             static_cast<int>(box.y + 16), 18, theme::Gold);
    float py = box.y + 52.0f;
    for (const auto &pName : availableProjects) {
      if (ui::Button({x, py, w, 28.0f}, pName.c_str())) {
        OpenProject((fs::path(projectsRoot) / pName).string());
        modal = EditorModal::None;
      }
      py += 34.0f;
    }
    if (ui::Button({x + 110.0f, box.y + 234.0f, 140.0f, 30.0f}, "Close")) {
      modal = EditorModal::None;
    }
  } else if (modal == EditorModal::NewMap) {
    DrawText("Create New Map", static_cast<int>(x),
             static_cast<int>(box.y + 16), 18, theme::Gold);
    ui::TextField({x, box.y + 50.0f, w, 38.0f}, "Map ID", modalMapId, 101,
                  focusedFieldId);
    ui::IntStepper({x, box.y + 102.0f, w, 24.0f}, "Width", modalMapW, 1, 8, 64);
    ui::IntStepper({x, box.y + 136.0f, w, 24.0f}, "Height", modalMapH, 1, 8, 64);
    if (ui::Button({x, box.y + 230.0f, 170.0f, 32.0f}, "Create Map", false,
                   theme::ForestGreen)) {
      if (!modalMapId.empty() &&
          project.maps.find(modalMapId) == project.maps.end()) {
        MapDefinition nm;
        nm.id = modalMapId;
        nm.name = modalMapId;
        nm.width = modalMapW;
        nm.height = modalMapH;
        nm.tileSize = 32;
        nm.spawnX = 2;
        nm.spawnY = 2;
        const std::string fill =
            project.tileOrder.empty() ? "grass" : project.tileOrder[0];
        nm.tiles.assign(nm.height, std::vector<std::string>(nm.width, fill));
        nm.layers = {
            {"Ground", true, false, false, nm.tiles},
            {"Decoration", true, false, false,
             std::vector<std::vector<std::string>>(
                 nm.height, std::vector<std::string>(nm.width, ""))},
            {"Objects", true, false, false,
             std::vector<std::vector<std::string>>(
                 nm.height, std::vector<std::string>(nm.width, ""))},
            {"Overhead", true, false, true,
             std::vector<std::vector<std::string>>(
                 nm.height, std::vector<std::string>(nm.width, ""))}};
        project.mapOrder.push_back(nm.id);
        project.maps[nm.id] = std::move(nm);
        activeMapId = modalMapId;
        activeLayerIndex = 0;
        selectedEntityIndex = -1;
        editMapWidth = modalMapW;
        editMapHeight = modalMapH;
        dirty = true;
        ResetCamera();
        PushStatus("Created map '" + modalMapId + "'.");
      }
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
    if (ui::Button({x + 190.0f, box.y + 230.0f, 170.0f, 32.0f}, "Cancel")) {
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
  } else if (modal == EditorModal::HelpShortcuts) {
    DrawText("RealmForge Shortcuts", static_cast<int>(x),
             static_cast<int>(box.y + 16), 18, theme::Gold);
    DrawText("Left Click/Drag: Paint, Select, Place", static_cast<int>(x),
             static_cast<int>(box.y + 56), 14, theme::Parchment);
    DrawText("Right/Mid Drag: Pan Camera", static_cast<int>(x),
             static_cast<int>(box.y + 80), 14, theme::Parchment);
    DrawText("Mouse Wheel: Zoom to Cursor", static_cast<int>(x),
             static_cast<int>(box.y + 104), 14, theme::Parchment);
    DrawText("Ctrl+Z / Ctrl+Y: Undo / Redo", static_cast<int>(x),
             static_cast<int>(box.y + 128), 14, theme::Parchment);
    DrawText("Ctrl+C / Ctrl+V: Copy / Paste Region", static_cast<int>(x),
             static_cast<int>(box.y + 152), 14, theme::Parchment);
    DrawText("Ctrl+S: Save   |   F5: Play Game", static_cast<int>(x),
             static_cast<int>(box.y + 176), 14, theme::Parchment);
    if (ui::Button({x + 110.0f, box.y + 230.0f, 140.0f, 30.0f}, "Close")) {
      modal = EditorModal::None;
    }
  }
}
