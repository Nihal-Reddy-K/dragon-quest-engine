#include "editor/MapEditor.hpp"
#include "ui/SimpleUI.hpp"
#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

void MapEditor::Initialize(const std::string &projectsRootDir,
                           const std::string &initialProjectDir) {
  projectsRoot = projectsRootDir;
  if (!OpenProject(initialProjectDir)) {
    std::string err;
    const std::string fallbackDir =
        (fs::path(projectsRoot) / "StarterProject").string();
    project = ProjectLoader::CreateTemplateProject("Starter RPG", fallbackDir, err);
    projectLoaded = true;
    activeMapId = project.startMapId;
    assets.SetProjectRoot(project.rootPath);
    PushStatus("Created fallback project at " + fallbackDir);
  }
}

void MapEditor::Unload() { assets.UnloadAll(); }

const ProjectDefinition &MapEditor::GetProject() const { return project; }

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
  activeMapId = project.startMapId;
  selectedEntityIndex = -1;
  if (!project.tileOrder.empty()) {
    selectedTileId = project.tileOrder[0];
  }
  const auto &m = project.maps.at(activeMapId);
  editMapWidth = m.width;
  editMapHeight = m.height;
  editTileSize = m.tileSize;
  assets.SetProjectRoot(project.rootPath);
  ResetCamera();
  PushStatus("Opened project '" + project.name + "' (" +
             std::to_string(project.maps.size()) + " maps).");
  return true;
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
  PushStatus("Saved project '" + project.name + "' to " + project.rootPath);
  return true;
}

void MapEditor::ResetCamera() {
  camera.offsetX = 24.0f;
  camera.offsetY = 24.0f;
  camera.zoom = 1.0f;
}

void MapEditor::PushStatus(const std::string &msg, bool isError) {
  statusLogs.push_back((isError ? "[ERR] " : "[OK] ") + msg);
  if (statusLogs.size() > 6) {
    statusLogs.erase(statusLogs.begin());
  }
}

void MapEditor::ResizeActiveMap(int newW, int newH) {
  if (!projectLoaded || newW < 5 || newH < 5 || newW > 64 || newH > 64) {
    return;
  }
  auto &m = project.maps.at(activeMapId);
  const std::string fillId =
      project.tileOrder.empty() ? "grass" : project.tileOrder[0];
  std::vector<std::vector<std::string>> resized(
      newH, std::vector<std::string>(newW, fillId));

  const int copyH = std::min(newH, m.height);
  const int copyW = std::min(newW, m.width);
  for (int y = 0; y < copyH; y++) {
    for (int x = 0; x < copyW; x++) {
      resized[y][x] = m.tiles[y][x];
    }
  }

  m.width = newW;
  m.height = newH;
  m.tiles = std::move(resized);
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

void MapEditor::PlaceOrPaintAtTile(int tx, int ty, bool isInitialClick) {
  auto &m = project.maps.at(activeMapId);
  if (tx < 0 || tx >= m.width || ty < 0 || ty >= m.height) {
    return;
  }

  if (currentTool == EditorTool::PaintTile) {
    if (!selectedTileId.empty()) {
      m.tiles[ty][tx] = selectedTileId;
    }
    return;
  }

  if (currentTool == EditorTool::EraseTile) {
    const int hit = FindEntityAt(tx, ty);
    if (hit >= 0 && isInitialClick) {
      m.entities.erase(m.entities.begin() + hit);
      selectedEntityIndex = -1;
      PushStatus("Removed entity at (" + std::to_string(tx) + "," +
                 std::to_string(ty) + ")");
    } else if (!project.tileOrder.empty()) {
      m.tiles[ty][tx] = project.tileOrder[0];
    }
    return;
  }

  if (!isInitialClick) {
    return;
  }

  if (currentTool == EditorTool::SetSpawn) {
    m.spawnX = tx;
    m.spawnY = ty;
    PushStatus("Set spawn to (" + std::to_string(tx) + "," +
               std::to_string(ty) + ")");
    return;
  }

  if (currentTool == EditorTool::SelectEntity) {
    selectedEntityIndex = FindEntityAt(tx, ty);
    if (selectedEntityIndex >= 0) {
      const auto &ent = m.entities[selectedEntityIndex];
      if (!ent.dialogueId.empty()) {
        auto dit = project.dialogues.find(ent.dialogueId);
        if (dit != project.dialogues.end() && !dit->second.lines.empty()) {
          editDialogueSpeaker = dit->second.lines[0].speaker;
          editDialogueText = dit->second.lines[0].text;
        }
      }
    }
    return;
  }

  // Placing an entity
  MapEntityPlacement ent;
  ent.x = tx;
  ent.y = ty;
  ent.spritePath = "assets/characters/micro_roguelike_packed.png";

  if (currentTool == EditorTool::PlaceNpc) {
    ent.id = GenerateUniqueEntityId("npc");
    ent.type = "npc";
    ent.name = "Villager";
    ent.sourceRect = {48, 0, 8, 8};
    ent.dialogueId = ent.id + "_dlg";
    project.dialogues[ent.dialogueId] = {
        ent.dialogueId, {{ent.name, "Greetings, traveler!"}}};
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
    ent.name = "Locked Door";
    ent.sourceRect = {56, 16, 8, 8};
    ent.requiredSwitch = "dungeon_key";
  } else if (currentTool == EditorTool::PlaceSign) {
    ent.id = GenerateUniqueEntityId("sign");
    ent.type = "sign";
    ent.name = "Wooden Sign";
    ent.sourceRect = {32, 56, 8, 8};
    ent.dialogueId = ent.id + "_dlg";
    project.dialogues[ent.dialogueId] = {
        ent.dialogueId, {{"Sign", "Danger ahead!"}}};
    editDialogueSpeaker = "Sign";
    editDialogueText = "Danger ahead!";
  }

  m.entities.push_back(ent);
  selectedEntityIndex = static_cast<int>(m.entities.size()) - 1;
  PushStatus("Placed " + ent.type + " '" + ent.id + "' at (" +
             std::to_string(tx) + "," + std::to_string(ty) + ")");
}

void MapEditor::Update(EditorRunRequest &runRequestOut) {
  runRequestOut = pendingRunRequest;
  pendingRunRequest = EditorRunRequest{};

  if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_S)) {
    SaveCurrentProject();
  }
  if (IsKeyPressed(KEY_G) && focusedFieldId == -1) {
    showGrid = !showGrid;
  }
  if (IsKeyPressed(KEY_F5) && focusedFieldId == -1) {
    SaveCurrentProject();
    runRequestOut = {true, false, project.rootPath};
  }
}

void MapEditor::Render() {
  BeginDrawing();
  ClearBackground(Color{22, 24, 32, 255});

  const int screenW = GetScreenWidth();
  const int screenH = GetScreenHeight();

  const Rectangle leftBounds{8.0f, 38.0f, 260.0f,
                             static_cast<float>(screenH - 134)};
  const Rectangle rightBounds{static_cast<float>(screenW - 298), 38.0f, 290.0f,
                              static_cast<float>(screenH - 134)};
  const Rectangle viewBounds{276.0f, 38.0f,
                             static_cast<float>(screenW - 276 - 306),
                             static_cast<float>(screenH - 134)};
  const Rectangle bottomBounds{8.0f, static_cast<float>(screenH - 88),
                               static_cast<float>(screenW - 16), 80.0f};

  DrawViewport(viewBounds);
  DrawLeftPanel(leftBounds);
  DrawRightPanel(rightBounds);
  DrawBottomPanel(bottomBounds);
  DrawMenuBar(pendingRunRequest);
  if (modal != EditorModal::None) {
    DrawModal(pendingRunRequest);
  }

  EndDrawing();
}

void MapEditor::DrawViewport(Rectangle bounds) {
  DrawRectangleRec(bounds, Color{15, 17, 23, 255});

  if (!projectLoaded || project.maps.find(activeMapId) == project.maps.end()) {
    DrawText("No active map.", static_cast<int>(bounds.x + 20),
             static_cast<int>(bounds.y + 20), 18, RED);
    DrawRectangleLinesEx(bounds, 1.0f, Color{65, 72, 94, 255});
    return;
  }

  auto &map = project.maps.at(activeMapId);
  const Vector2 mouse = GetMousePosition();
  const bool mouseInside =
      modal == EditorModal::None && openMenuIndex == -1 &&
      CheckCollisionPointRec(mouse, bounds);

  if (mouseInside) {
    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
      camera.zoom = std::clamp(camera.zoom + wheel * 0.15f, 0.5f, 4.0f);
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
      camera.offsetX += mouse.x - lastMouse.x;
      camera.offsetY += mouse.y - lastMouse.y;
      lastMouse = mouse;
    } else {
      draggingPan = false;
    }
  }

  const float scaledTile = static_cast<float>(map.tileSize) * camera.zoom;
  hoverTileX = -1;
  hoverTileY = -1;
  if (mouseInside && scaledTile > 1.0f) {
    const int tx =
        static_cast<int>((mouse.x - bounds.x - camera.offsetX) / scaledTile);
    const int ty =
        static_cast<int>((mouse.y - bounds.y - camera.offsetY) / scaledTile);
    if (tx >= 0 && tx < map.width && ty >= 0 && ty < map.height) {
      hoverTileX = tx;
      hoverTileY = ty;
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        focusedFieldId = -1;
        PlaceOrPaintAtTile(tx, ty, true);
      } else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        PlaceOrPaintAtTile(tx, ty, false);
      }
    }
  }

  BeginScissorMode(static_cast<int>(bounds.x), static_cast<int>(bounds.y),
                   static_cast<int>(bounds.width),
                   static_cast<int>(bounds.height));
  WorldRenderer::DrawMapTiles(map, project.tiles, assets, bounds, camera,
                              showGrid);

  // Draw player spawn marker
  Rectangle spawnRect{
      bounds.x + camera.offsetX + static_cast<float>(map.spawnX) * scaledTile,
      bounds.y + camera.offsetY + static_cast<float>(map.spawnY) * scaledTile,
      scaledTile, scaledTile};
  DrawRectangleLinesEx(spawnRect, 2.0f, LIME);
  DrawText("S", static_cast<int>(spawnRect.x + 4),
           static_cast<int>(spawnRect.y + 2), 12, LIME);

  for (int i = 0; i < static_cast<int>(map.entities.size()); i++) {
    WorldRenderer::DrawEntityPlacement(map.entities[i], map.tileSize, assets,
                                       bounds, camera,
                                       i == selectedEntityIndex);
  }

  if (hoverTileX >= 0 && hoverTileY >= 0) {
    Rectangle hov{
        bounds.x + camera.offsetX + static_cast<float>(hoverTileX) * scaledTile,
        bounds.y + camera.offsetY + static_cast<float>(hoverTileY) * scaledTile,
        scaledTile, scaledTile};
    DrawRectangleLinesEx(hov, 2.0f, GOLD);
  }
  EndScissorMode();
  DrawRectangleLinesEx(bounds, 1.0f, Color{65, 72, 94, 255});
}

void MapEditor::DrawLeftPanel(Rectangle bounds) {
  ui::DrawPanel(bounds, "Tools & Tile Palette");

  float y = bounds.y + 34.0f;
  const float x = bounds.x + 10.0f;
  const float colW = 76.0f;

  struct ToolBtn {
    EditorTool tool;
    const char *label;
  };
  static constexpr ToolBtn toolBtns[] = {
      {EditorTool::PaintTile, "Paint"},   {EditorTool::EraseTile, "Erase"},
      {EditorTool::SetSpawn, "Spawn"},    {EditorTool::PlaceNpc, "NPC"},
      {EditorTool::PlaceEnemy, "Enemy"},  {EditorTool::PlaceChest, "Chest"},
      {EditorTool::PlaceDoor, "Door"},    {EditorTool::PlaceSign, "Sign"},
      {EditorTool::SelectEntity, "Select"}};

  for (int i = 0; i < 9; i++) {
    const int col = i % 3;
    const int row = i / 3;
    Rectangle r{x + static_cast<float>(col) * (colW + 6.0f),
                y + static_cast<float>(row) * 28.0f, colW, 24.0f};
    if (ui::Button(r, toolBtns[i].label, currentTool == toolBtns[i].tool)) {
      currentTool = toolBtns[i].tool;
    }
  }
  y += 92.0f;

  // Template selector for Enemy or Chest
  if (currentTool == EditorTool::PlaceEnemy && !project.enemyOrder.empty()) {
    const auto &id =
        project.enemyOrder[selectedEnemyTplIdx % project.enemyOrder.size()];
    const auto &tpl = project.enemies.at(id);
    DrawText(TextFormat("Enemy: %s", tpl.name.c_str()), static_cast<int>(x),
             static_cast<int>(y), 13, GOLD);
    if (ui::Button({x + 170.0f, y - 2.0f, 70.0f, 20.0f}, "Next")) {
      selectedEnemyTplIdx =
          (selectedEnemyTplIdx + 1) % static_cast<int>(project.enemyOrder.size());
    }
    y += 26.0f;
  } else if (currentTool == EditorTool::PlaceChest &&
             !project.itemOrder.empty()) {
    const auto &id =
        project.itemOrder[selectedItemTplIdx % project.itemOrder.size()];
    const auto &tpl = project.items.at(id);
    DrawText(TextFormat("Item: %s", tpl.name.c_str()), static_cast<int>(x),
             static_cast<int>(y), 13, GOLD);
    if (ui::Button({x + 170.0f, y - 2.0f, 70.0f, 20.0f}, "Next")) {
      selectedItemTplIdx =
          (selectedItemTplIdx + 1) % static_cast<int>(project.itemOrder.size());
    }
    y += 26.0f;
  }

  DrawText("Tiles:", static_cast<int>(x), static_cast<int>(y), 14, LIGHTGRAY);
  y += 20.0f;

  for (const auto &tileId : project.tileOrder) {
    if (y + 30.0f > bounds.y + bounds.height - 6.0f) {
      break;
    }
    const auto &td = project.tiles.at(tileId);
    const bool selected = (tileId == selectedTileId);
    Rectangle rowRect{x, y, bounds.width - 20.0f, 28.0f};
    if (ui::Button(rowRect, "", selected, Color{42, 46, 58, 255})) {
      selectedTileId = tileId;
      currentTool = EditorTool::PaintTile;
    }
    Color fallback{td.fallbackColor.r, td.fallbackColor.g, td.fallbackColor.b,
                   td.fallbackColor.a};
    WorldRenderer::DrawSpriteRegion(assets, td.spritePath, td.sourceRect,
                                    {x + 4.0f, y + 4.0f, 20.0f, 20.0f},
                                    fallback);
    DrawText(td.name.c_str(), static_cast<int>(x + 30),
             static_cast<int>(y + 7), 13, selected ? GOLD : RAYWHITE);
    DrawText(td.walkable ? "[W]" : "[X]",
             static_cast<int>(bounds.x + bounds.width - 36),
             static_cast<int>(y + 7), 13, td.walkable ? GREEN : RED);
    y += 32.0f;
  }
}

void MapEditor::DrawRightPanel(Rectangle bounds) {
  ui::DrawPanel(bounds, "Properties Inspector");
  if (!projectLoaded || project.maps.find(activeMapId) == project.maps.end()) {
    return;
  }

  auto &map = project.maps.at(activeMapId);
  const float x = bounds.x + 12.0f;
  const float w = bounds.width - 24.0f;
  float y = bounds.y + 34.0f;

  // Map Selector Pills
  DrawText(TextFormat("Map: %s (%s)", map.name.c_str(), map.id.c_str()),
           static_cast<int>(x), static_cast<int>(y), 14, RAYWHITE);
  y += 20.0f;
  if (project.mapOrder.size() > 1) {
    if (ui::Button({x, y, 126.0f, 22.0f}, "Switch Map")) {
      auto it =
          std::find(project.mapOrder.begin(), project.mapOrder.end(), activeMapId);
      std::size_t nextIdx = 0;
      if (it != project.mapOrder.end()) {
        nextIdx = (static_cast<std::size_t>(it - project.mapOrder.begin()) + 1) %
                  project.mapOrder.size();
      }
      activeMapId = project.mapOrder[nextIdx];
      selectedEntityIndex = -1;
      const auto &nm = project.maps.at(activeMapId);
      editMapWidth = nm.width;
      editMapHeight = nm.height;
      editTileSize = nm.tileSize;
      ResetCamera();
    }
    if (ui::Button({x + 134.0f, y, 126.0f, 22.0f}, "New Map")) {
      modal = EditorModal::NewMap;
      modalMapId = "map_" + std::to_string(project.mapOrder.size() + 1);
    }
    y += 28.0f;
  }

  DrawLine(static_cast<int>(x), static_cast<int>(y),
           static_cast<int>(x + w), static_cast<int>(y),
           Color{65, 72, 94, 255});
  y += 8.0f;

  if (selectedEntityIndex >= 0 &&
      selectedEntityIndex < static_cast<int>(map.entities.size())) {
    auto &ent = map.entities[selectedEntityIndex];
    DrawText(TextFormat("Entity [%s]", ent.type.c_str()), static_cast<int>(x),
             static_cast<int>(y), 15, GOLD);
    y += 22.0f;

    ui::TextField({x, y, w, 38.0f}, "ID", ent.id, 10, focusedFieldId);
    y += 42.0f;
    ui::TextField({x, y, w, 38.0f}, "Name", ent.name, 11, focusedFieldId);
    y += 42.0f;

    ui::IntStepper({x, y, w, 22.0f}, "X", ent.x, 1, 0, map.width - 1);
    y += 26.0f;
    ui::IntStepper({x, y, w, 22.0f}, "Y", ent.y, 1, 0, map.height - 1);
    y += 28.0f;

    if (ent.type == "enemy") {
      ui::IntStepper({x, y, w, 22.0f}, "HP", ent.health, 5, 1, 999);
      y += 26.0f;
      ui::IntStepper({x, y, w, 22.0f}, "ATK", ent.attack, 1, 1, 200);
      y += 26.0f;
      ui::IntStepper({x, y, w, 22.0f}, "DEF", ent.defense, 1, 0, 200);
      y += 26.0f;
      ui::IntStepper({x, y, w, 22.0f}, "XP", ent.experienceReward, 10, 0, 5000);
      y += 28.0f;
    } else if (ent.type == "chest") {
      ui::TextField({x, y, w, 38.0f}, "Item ID", ent.itemId, 12, focusedFieldId);
      y += 42.0f;
    } else if (ent.type == "door") {
      ui::TextField({x, y, w, 38.0f}, "Key / Switch", ent.requiredSwitch, 13,
                    focusedFieldId);
      y += 42.0f;
    }

    if (ent.type == "npc" || ent.type == "enemy") {
      bool wanders = (ent.movement == "wander");
      if (ui::Checkbox({x, y, w, 22.0f}, "Wander Movement", wanders)) {
        ent.movement = wanders ? "wander" : "static";
      }
      y += 26.0f;
    }

    if (ent.type == "npc" || ent.type == "sign") {
      ui::TextField({x, y, w, 38.0f}, "Dialogue ID", ent.dialogueId, 14,
                    focusedFieldId);
      y += 42.0f;
      if (ui::TextField({x, y, w, 38.0f}, "Speaker", editDialogueSpeaker, 15,
                        focusedFieldId) ||
          ui::TextField({x, y + 42.0f, w, 38.0f}, "Line Text", editDialogueText,
                        16, focusedFieldId)) {
        if (!ent.dialogueId.empty()) {
          project.dialogues[ent.dialogueId] = {
              ent.dialogueId, {{editDialogueSpeaker, editDialogueText}}};
        }
      }
      y += 86.0f;
    }

    if (ui::Button({x, y, w, 26.0f}, "Delete Entity", false,
                   Color{140, 48, 48, 255})) {
      map.entities.erase(map.entities.begin() + selectedEntityIndex);
      selectedEntityIndex = -1;
      PushStatus("Deleted selected entity.");
    }
    return;
  }

  // Selected Tile Properties
  auto tileIt = project.tiles.find(selectedTileId);
  if (tileIt != project.tiles.end()) {
    auto &td = tileIt->second;
    DrawText(TextFormat("Tile: %s (%s)", td.name.c_str(), td.id.c_str()),
             static_cast<int>(x), static_cast<int>(y), 14, GOLD);
    y += 20.0f;
    DrawText(TextFormat("Terrain: %s", td.terrain.c_str()),
             static_cast<int>(x), static_cast<int>(y), 13, LIGHTGRAY);
    y += 22.0f;
    ui::Checkbox({x, y, w, 22.0f}, "Walkable", td.walkable);
    y += 30.0f;
  }

  DrawLine(static_cast<int>(x), static_cast<int>(y),
           static_cast<int>(x + w), static_cast<int>(y),
           Color{65, 72, 94, 255});
  y += 10.0f;

  // Map Dimensions
  DrawText("Map Settings", static_cast<int>(x), static_cast<int>(y), 14, GOLD);
  y += 22.0f;
  ui::TextField({x, y, w, 38.0f}, "Map Name", map.name, 20, focusedFieldId);
  y += 44.0f;
  ui::IntStepper({x, y, w, 22.0f}, "Width", editMapWidth, 1, 8, 64);
  y += 26.0f;
  ui::IntStepper({x, y, w, 22.0f}, "Height", editMapHeight, 1, 8, 64);
  y += 26.0f;
  ui::IntStepper({x, y, w, 22.0f}, "Tile Px", editTileSize, 4, 16, 64);
  y += 30.0f;

  if (ui::Button({x, y, w, 26.0f}, "Apply Size / TilePx")) {
    map.tileSize = editTileSize;
    ResizeActiveMap(editMapWidth, editMapHeight);
  }
}

void MapEditor::DrawBottomPanel(Rectangle bounds) {
  DrawRectangleRec(bounds, Color{26, 29, 38, 255});
  DrawRectangleLinesEx(bounds, 1.0f, Color{65, 72, 94, 255});

  const std::string tileInfo =
      (hoverTileX >= 0 && hoverTileY >= 0)
          ? ("Tile (" + std::to_string(hoverTileX) + ", " +
             std::to_string(hoverTileY) + ")")
          : "Tile (-, -)";
  DrawText(TextFormat("Project: %s  |  %s  |  Zoom: %.0f%%  |  [Ctrl+S] Save  [F5] Play  [G] Grid",
                      project.name.c_str(), tileInfo.c_str(),
                      camera.zoom * 100.0f),
           static_cast<int>(bounds.x + 10), static_cast<int>(bounds.y + 6), 14,
           GOLD);

  int ly = static_cast<int>(bounds.y + 26);
  const int startIdx =
      statusLogs.size() > 3 ? static_cast<int>(statusLogs.size()) - 3 : 0;
  for (int i = startIdx; i < static_cast<int>(statusLogs.size()); i++) {
    const bool isErr = statusLogs[i].rfind("[ERR]", 0) == 0;
    DrawText(statusLogs[i].c_str(), static_cast<int>(bounds.x + 10), ly, 13,
             isErr ? RED : LIGHTGRAY);
    ly += 16;
  }
}

void MapEditor::DrawMenuBar(EditorRunRequest &runRequestOut) {
  const int screenW = GetScreenWidth();
  DrawRectangle(0, 0, screenW, 30, Color{38, 42, 56, 255});
  DrawLine(0, 30, screenW, 30, Color{70, 78, 100, 255});

  const char *labels[5] = {"File", "Edit", "Project", "View", "Run"};
  for (int i = 0; i < 5; i++) {
    Rectangle btn{6.0f + static_cast<float>(i) * 76.0f, 3.0f, 70.0f, 24.0f};
    if (ui::Button(btn, labels[i], openMenuIndex == i)) {
      openMenuIndex = (openMenuIndex == i) ? -1 : i;
    }
  }

  // Quick Save & Play shortcuts on right side of menu bar
  if (ui::Button({static_cast<float>(screenW - 250), 3.0f, 76.0f, 24.0f},
                 "Save")) {
    SaveCurrentProject();
  }
  if (ui::Button({static_cast<float>(screenW - 168), 3.0f, 160.0f, 24.0f},
                 "Play Project [F5]", false, Color{48, 118, 68, 255})) {
    SaveCurrentProject();
    runRequestOut = {true, false, project.rootPath};
  }

  if (openMenuIndex < 0) {
    return;
  }

  const float menuX = 6.0f + static_cast<float>(openMenuIndex) * 76.0f;
  const float menuY = 30.0f;
  const float itemW = 210.0f;
  const float itemH = 26.0f;

  if (openMenuIndex == 0) { // File
    if (ui::Button({menuX, menuY, itemW, itemH}, "New Project...")) {
      modal = EditorModal::NewProject;
      modalInputName = "MyRPG";
      openMenuIndex = -1;
    }
    if (ui::Button({menuX, menuY + itemH, itemW, itemH}, "Open Project...")) {
      availableProjects = ProjectLoader::ListProjects(projectsRoot);
      modal = EditorModal::OpenProject;
      openMenuIndex = -1;
    }
    if (ui::Button({menuX, menuY + itemH * 2, itemW, itemH}, "Save Project")) {
      SaveCurrentProject();
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 1) { // Edit
    if (ui::Button({menuX, menuY, itemW, itemH}, "Fill Map w/ Selected Tile")) {
      auto &m = project.maps.at(activeMapId);
      for (auto &row : m.tiles) {
        std::fill(row.begin(), row.end(), selectedTileId);
      }
      PushStatus("Filled map with '" + selectedTileId + "'.");
      openMenuIndex = -1;
    }
    if (ui::Button({menuX, menuY + itemH, itemW, itemH}, "Clear All Entities")) {
      project.maps.at(activeMapId).entities.clear();
      selectedEntityIndex = -1;
      PushStatus("Cleared entities on active map.");
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 2) { // Project
    if (ui::Button({menuX, menuY, itemW, itemH}, "New Map...")) {
      modal = EditorModal::NewMap;
      modalMapId = "map_" + std::to_string(project.mapOrder.size() + 1);
      openMenuIndex = -1;
    }
    if (ui::Button({menuX, menuY + itemH, itemW, itemH}, "Validate Project")) {
      ValidationResult res = ProjectLoader::ValidateProject(project);
      if (res.ok) {
        PushStatus("Validation passed (" + std::to_string(res.warnings.size()) +
                   " warnings).");
      } else {
        for (const auto &e : res.errors) {
          PushStatus(e, true);
        }
      }
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 3) { // View
    if (ui::Button({menuX, menuY, itemW, itemH},
                   showGrid ? "Hide Grid [G]" : "Show Grid [G]")) {
      showGrid = !showGrid;
      openMenuIndex = -1;
    }
    if (ui::Button({menuX, menuY + itemH, itemW, itemH}, "Reset Camera")) {
      ResetCamera();
      openMenuIndex = -1;
    }
  } else if (openMenuIndex == 4) { // Run
    if (ui::Button({menuX, menuY, itemW, itemH}, "Play Current Project")) {
      SaveCurrentProject();
      runRequestOut = {true, false, project.rootPath};
      openMenuIndex = -1;
    }
    if (ui::Button({menuX, menuY + itemH, itemW, itemH},
                   "Play Demo: Forgotten Realm")) {
      runRequestOut = {true, true,
                       (fs::path(projectsRoot) / "TheForgottenRealm").string()};
      openMenuIndex = -1;
    }
  }
}

void MapEditor::DrawModal(EditorRunRequest & /*runRequestOut*/) {
  const int screenW = GetScreenWidth();
  const int screenH = GetScreenHeight();
  DrawRectangle(0, 0, screenW, screenH, Color{0, 0, 0, 140});

  const Rectangle box{static_cast<float>(screenW) * 0.5f - 190.0f,
                      static_cast<float>(screenH) * 0.5f - 140.0f, 380.0f,
                      280.0f};
  DrawRectangleRec(box, Color{34, 38, 50, 255});
  DrawRectangleLinesEx(box, 2.0f, GOLD);

  const float x = box.x + 20.0f;
  const float w = box.width - 40.0f;

  if (modal == EditorModal::NewProject) {
    DrawText("Create New RPG Project", static_cast<int>(x),
             static_cast<int>(box.y + 16), 18, GOLD);
    ui::TextField({x, box.y + 56.0f, w, 40.0f}, "Project Folder / Name",
                  modalInputName, 100, focusedFieldId);
    if (ui::Button({x, box.y + 220.0f, 160.0f, 32.0f}, "Create", false,
                   Color{48, 118, 68, 255})) {
      std::string dir = (fs::path(projectsRoot) / modalInputName).string();
      std::string err;
      project = ProjectLoader::CreateTemplateProject(modalInputName, dir, err);
      activeMapId = project.startMapId;
      selectedEntityIndex = -1;
      assets.SetProjectRoot(project.rootPath);
      ResetCamera();
      PushStatus("Created project '" + modalInputName + "'.");
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
    if (ui::Button({x + 180.0f, box.y + 220.0f, 160.0f, 32.0f}, "Cancel")) {
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
  } else if (modal == EditorModal::OpenProject) {
    DrawText("Open Project", static_cast<int>(x), static_cast<int>(box.y + 16),
             18, GOLD);
    float py = box.y + 52.0f;
    for (const auto &pName : availableProjects) {
      if (ui::Button({x, py, w, 28.0f}, pName.c_str())) {
        OpenProject((fs::path(projectsRoot) / pName).string());
        modal = EditorModal::None;
      }
      py += 34.0f;
    }
    if (ui::Button({x + 100.0f, box.y + 228.0f, 140.0f, 30.0f}, "Close")) {
      modal = EditorModal::None;
    }
  } else if (modal == EditorModal::NewMap) {
    DrawText("Create New Map", static_cast<int>(x),
             static_cast<int>(box.y + 16), 18, GOLD);
    ui::TextField({x, box.y + 50.0f, w, 38.0f}, "Map ID", modalMapId, 101,
                  focusedFieldId);
    ui::IntStepper({x, box.y + 102.0f, w, 24.0f}, "Width", modalMapW, 1, 8, 64);
    ui::IntStepper({x, box.y + 136.0f, w, 24.0f}, "Height", modalMapH, 1, 8, 64);
    if (ui::Button({x, box.y + 220.0f, 160.0f, 32.0f}, "Create Map", false,
                   Color{48, 118, 68, 255})) {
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
        project.mapOrder.push_back(nm.id);
        project.maps[nm.id] = std::move(nm);
        activeMapId = modalMapId;
        selectedEntityIndex = -1;
        editMapWidth = modalMapW;
        editMapHeight = modalMapH;
        ResetCamera();
        PushStatus("Created map '" + modalMapId + "'.");
      }
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
    if (ui::Button({x + 180.0f, box.y + 220.0f, 160.0f, 32.0f}, "Cancel")) {
      modal = EditorModal::None;
      focusedFieldId = -1;
    }
  }
}

