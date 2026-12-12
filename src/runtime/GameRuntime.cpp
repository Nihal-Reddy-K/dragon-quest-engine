#include "runtime/GameRuntime.hpp"
#include "raylib.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>

bool GameRuntime::LoadProjectFromDir(const std::string &projectDir,
                                      std::vector<std::string> &errorsOut) {
  ValidationResult res;
  ProjectDefinition loadedProj = ProjectLoader::LoadProject(projectDir, res);
  if (!res.ok) {
    errorsOut = res.errors;
    return false;
  }
  return LoadProject(loadedProj, errorsOut);
}

bool GameRuntime::LoadProject(const ProjectDefinition &projectDef,
                              std::vector<std::string> &errorsOut) {
  ValidationResult res = ProjectLoader::ValidateProject(projectDef);
  if (!res.ok) {
    errorsOut = res.errors;
    return false;
  }

  project = projectDef;
  assets.SetProjectRoot(project.rootPath);
  player.Configure(project.hero);
  player.GetInventory().Clear();
  questSystem.Reset();
  eventSystem.Reset();
  defeatedEnemies.clear();
  openedChests.clear();
  combatLog.clear();
  dialogueOpen = false;
  inventoryOpen = false;
  selectedInventoryIdx = 0;
  gameWon = false;
  wanderTimer = 0.0f;

  const auto &startMap = project.maps.at(project.startMapId);
  EnterMap(startMap.id, startMap.spawnX, startMap.spawnY);
  PushLog("Loaded '" + project.name + "'. Talk to NPCs [E/Space], Move [WASD].");
  loaded = true;
  return true;
}

void GameRuntime::Unload() {
  assets.UnloadAll();
  loaded = false;
}

bool GameRuntime::IsLoaded() const { return loaded; }

void GameRuntime::EnterMap(const std::string &mapId, int spawnX, int spawnY) {
  auto it = project.maps.find(mapId);
  if (it == project.maps.end()) {
    PushLog("Error: Missing map '" + mapId + "'.");
    return;
  }

  currentMapId = mapId;
  const MapDefinition &map = it->second;
  world.LoadFromMap(map, project.tiles);
  player.SetPosition(spawnX, spawnY);

  activeEnemies.clear();
  for (const auto &ent : map.entities) {
    if (ent.type != "enemy") {
      continue;
    }
    if (defeatedEnemies.find(ent.id) != defeatedEnemies.end()) {
      continue;
    }

    EnemyDefinition def;
    auto tplIt = project.enemies.find(ent.definitionId);
    if (tplIt != project.enemies.end()) {
      def.id = tplIt->second.id;
      def.name = ent.name.empty() ? tplIt->second.name : ent.name;
      def.stats = tplIt->second.stats;
      def.experienceReward = tplIt->second.experienceReward;
      // Allow map-level overrides if non-default
      if (ent.health > 0) {
        def.stats.maxHealth = ent.health;
        def.stats.health = ent.health;
      }
      if (ent.attack > 0) {
        def.stats.attack = ent.attack;
      }
      if (ent.defense >= 0) {
        def.stats.defense = ent.defense;
      }
      if (ent.experienceReward > 0) {
        def.experienceReward = ent.experienceReward;
      }
    } else {
      def.id = ent.definitionId.empty() ? ent.id : ent.definitionId;
      def.name = ent.name.empty() ? "Enemy" : ent.name;
      def.stats = {ent.health, ent.health, ent.attack, ent.defense};
      def.experienceReward = ent.experienceReward;
    }

    activeEnemies.push_back(
        {ent.id, Enemy(ent.x, ent.y, def), ent.spritePath, ent.sourceRect,
         ent.movement});
  }

  questSystem.NotifyReach(currentMapId, spawnX, spawnY, project.quests);
  PushLog("Entered: " + map.name);
}

void GameRuntime::PushLog(const std::string &msg) {
  std::cout << msg << '\n';
  combatLog.push_back(msg);
  if (combatLog.size() > 6) {
    combatLog.erase(combatLog.begin());
  }
}

int GameRuntime::GetEffectiveAttack() const {
  int atk = player.GetStats().attack;
  auto it = project.items.find(player.GetWeaponId());
  if (it != project.items.end()) {
    atk += it->second.attackBonus;
  }
  return atk;
}

int GameRuntime::GetEffectiveDefense() const {
  int def = player.GetStats().defense;
  auto it = project.items.find(player.GetArmorId());
  if (it != project.items.end()) {
    def += it->second.defenseBonus;
  }
  return def;
}

bool GameRuntime::IsTileBlockedByEntity(int x, int y) const {
  for (const auto &re : activeEnemies) {
    if (re.enemy.IsAlive() && re.enemy.GetX() == x && re.enemy.GetY() == y) {
      return true;
    }
  }

  const auto &map = project.maps.at(currentMapId);
  for (const auto &ent : map.entities) {
    if (ent.type == "enemy") {
      continue;
    }
    if (ent.type == "door" && !ent.requiredSwitch.empty() &&
        eventSystem.GetSwitch(ent.requiredSwitch)) {
      continue; // Opened door is walkable
    }
    if (ent.x == x && ent.y == y) {
      return true;
    }
  }
  return false;
}

const MapEntityPlacement *GameRuntime::FindAdjacentEntity() const {
  const auto &map = project.maps.at(currentMapId);
  for (const auto &ent : map.entities) {
    if (ent.type == "enemy") {
      continue;
    }
    const int dist =
        std::abs(player.GetX() - ent.x) + std::abs(player.GetY() - ent.y);
    if (dist <= 1) {
      return &ent;
    }
  }
  return nullptr;
}

RuntimeEnemyInstance *GameRuntime::FindAdjacentEnemy() {
  for (auto &re : activeEnemies) {
    if (!re.enemy.IsAlive()) {
      continue;
    }
    const int dist = std::abs(player.GetX() - re.enemy.GetX()) +
                     std::abs(player.GetY() - re.enemy.GetY());
    if (dist <= 1) {
      return &re;
    }
  }
  return nullptr;
}

void GameRuntime::StartDialogue(const std::string &dialogueId) {
  auto it = project.dialogues.find(dialogueId);
  if (it == project.dialogues.end() || it->second.lines.empty()) {
    return;
  }
  activeDialogueLines = it->second.lines;
  dialogueIndex = 0;
  dialogueOpen = true;
  assets.PlaySfx("assets/sfx/bookOpen.ogg");
  questSystem.NotifyTalk(dialogueId, project.quests);
}

void GameRuntime::AdvanceDialogue() {
  if (!dialogueOpen) {
    return;
  }
  dialogueIndex++;
  if (dialogueIndex >= activeDialogueLines.size()) {
    dialogueOpen = false;
    activeDialogueLines.clear();
    dialogueIndex = 0;
  }
}

void GameRuntime::ApplyEventOutcome(const EventOutcome &outcome) {
  if (!outcome.executed) {
    return;
  }
  for (const auto &msg : outcome.messages) {
    PushLog(msg);
  }
  if (!outcome.dialogueId.empty()) {
    StartDialogue(outcome.dialogueId);
  }
  if (outcome.teleport && !outcome.targetMapId.empty()) {
    assets.PlaySfx("assets/sfx/doorOpen_1.ogg");
    EnterMap(outcome.targetMapId, outcome.targetX, outcome.targetY);
  }
}

void GameRuntime::TriggerTileEvents(int x, int y,
                                    const std::string &triggerType) {
  const auto &map = project.maps.at(currentMapId);
  for (const auto &ev : map.events) {
    if (ev.trigger == triggerType && ev.x == x && ev.y == y) {
      EventOutcome out = eventSystem.ExecuteEvent(ev, project, player, questSystem);
      ApplyEventOutcome(out);
      if (out.teleport) {
        return; // Map changed
      }
    }
  }
}

void GameRuntime::Update(bool canReturnToEditor, bool &returnToEditorOut) {
  returnToEditorOut = false;
  if (!loaded) {
    return;
  }

  if (canReturnToEditor && IsKeyPressed(KEY_F5)) {
    returnToEditorOut = true;
    return;
  }

  if (IsKeyPressed(KEY_Q)) {
    questLogOpen = !questLogOpen;
  }

  if (dialogueOpen) {
    if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) ||
        IsKeyPressed(KEY_E)) {
      AdvanceDialogue();
    }
    return;
  }

  if (IsKeyPressed(KEY_I)) {
    inventoryOpen = !inventoryOpen;
  }

  if (inventoryOpen) {
    HandleInventoryInput();
    return;
  }

  if (!player.IsAlive()) {
    if (IsKeyPressed(KEY_R)) {
      std::vector<std::string> errs;
      LoadProject(project, errs);
    }
    return;
  }

  HandleMovement();
  HandleCombat();
  HandleInteraction();
  UpdateWanderingEntities(GetFrameTime());

  // Check if all quests in project are completed
  if (!gameWon && !project.questOrder.empty()) {
    bool allDone = true;
    for (const auto &qId : project.questOrder) {
      if (!questSystem.IsCompleted(qId)) {
        allDone = false;
        break;
      }
    }
    if (allDone) {
      gameWon = true;
      PushLog("VICTORY! All quests completed!");
    }
  }
}

void GameRuntime::HandleMovement() {
  int dx = 0;
  int dy = 0;
  if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP)) {
    dy = -1;
  } else if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN)) {
    dy = 1;
  } else if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT)) {
    dx = -1;
  } else if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) {
    dx = 1;
  }

  if (dx == 0 && dy == 0) {
    return;
  }

  const int nx = player.GetX() + dx;
  const int ny = player.GetY() + dy;
  if (!world.IsWalkable(nx, ny) || IsTileBlockedByEntity(nx, ny)) {
    return;
  }

  player.Move(dx, dy, world);
  assets.PlaySfx("assets/sfx/footstep00.ogg");
  questSystem.NotifyReach(currentMapId, player.GetX(), player.GetY(),
                          project.quests);
  TriggerTileEvents(player.GetX(), player.GetY(), "enter_tile");
}

void GameRuntime::HandleCombat() {
  if (!IsKeyPressed(KEY_SPACE)) {
    return;
  }

  RuntimeEnemyInstance *target = FindAdjacentEnemy();
  if (target == nullptr) {
    return;
  }

  const int playerAtk = GetEffectiveAttack();
  const int dmg = target->enemy.TakeDamage(playerAtk);
  assets.PlaySfx("assets/sfx/knifeSlice.ogg");
  PushLog("You hit " + target->enemy.GetName() + " for " + std::to_string(dmg) +
          " dmg! (" + std::to_string(target->enemy.GetStats().health) + "/" +
          std::to_string(target->enemy.GetStats().maxHealth) + " HP)");

  if (!target->enemy.IsAlive()) {
    defeatedEnemies.insert(target->entityId);
    const int xp = target->enemy.GetExperienceReward();
    const int prevLv = player.GetLevel();
    player.GainExperience(xp);
    questSystem.NotifyKill(target->enemy.GetId(), project.quests);
    PushLog(target->enemy.GetName() + " defeated! +" + std::to_string(xp) +
            " XP");
    if (player.GetLevel() > prevLv) {
      PushLog("Level up! Reached level " + std::to_string(player.GetLevel()) +
              "!");
    }
    return;
  }

  // Enemy counterattack mitigated by player's effective defense (base + armor)
  const int baseDef = player.GetStats().defense;
  const int effDef = GetEffectiveDefense();
  const int armorReduction = std::max(0, effDef - baseDef);
  const int mitigatedEnemyAtk =
      std::max(1, target->enemy.GetStats().attack - armorReduction);
  const int enemyDmg = player.TakeDamage(mitigatedEnemyAtk);
  PushLog(target->enemy.GetName() + " hits you for " +
          std::to_string(enemyDmg) + " dmg! (" +
          std::to_string(player.GetStats().health) + "/" +
          std::to_string(player.GetStats().maxHealth) + " HP)");

  if (!player.IsAlive()) {
    PushLog("You were defeated! Press [R] to restart.");
  }
}

void GameRuntime::HandleInteraction() {
  const bool pressedInteract =
      IsKeyPressed(KEY_E) || IsKeyPressed(KEY_ENTER) ||
      (IsKeyPressed(KEY_SPACE) && FindAdjacentEnemy() == nullptr);
  if (!pressedInteract) {
    return;
  }

  const MapEntityPlacement *ent = FindAdjacentEntity();
  if (ent == nullptr) {
    return;
  }

  questSystem.NotifyTalk(ent->id, project.quests);

  // Check if a map event targets this entity (e.g. elder quest start/turn-in)
  const auto &map = project.maps.at(currentMapId);
  bool eventHandled = false;
  for (const auto &ev : map.events) {
    if (ev.trigger == "interact" &&
        (ev.targetEntityId == ent->id ||
         (!ent->eventId.empty() && ev.id == ent->eventId))) {
      // Special check: if event has complete_quest, ensure objectives are met
      bool canRun = eventSystem.CanTrigger(ev);
      for (const auto &act : ev.actions) {
        if (act.type == "complete_quest") {
          auto qIt = project.quests.find(act.target);
          if (qIt == project.quests.end() ||
              !questSystem.AreObjectivesMet(qIt->second, player.GetInventory())) {
            canRun = false;
          }
        }
      }
      if (canRun) {
        EventOutcome out =
            eventSystem.ExecuteEvent(ev, project, player, questSystem);
        ApplyEventOutcome(out);
        eventHandled = true;
        if (out.teleport) {
          return;
        }
        break;
      }
    }
  }

  if (ent->type == "chest") {
    if (openedChests.find(ent->id) == openedChests.end()) {
      openedChests.insert(ent->id);
      if (!ent->itemId.empty()) {
        player.GetInventory().AddItem(ent->itemId, ent->itemQty);
        questSystem.NotifyCollect(player.GetInventory(), project.quests);
        auto it = project.items.find(ent->itemId);
        const std::string itemName =
            it != project.items.end() ? it->second.name : ent->itemId;
        PushLog("Opened chest: Found " + itemName + " x" +
                std::to_string(ent->itemQty) + "!");
        assets.PlaySfx("assets/sfx/doorOpen_1.ogg");
      }
    } else {
      PushLog("The chest is empty.");
    }
    return;
  }

  if (ent->type == "door") {
    if (!ent->requiredSwitch.empty() &&
        !eventSystem.GetSwitch(ent->requiredSwitch)) {
      if (player.GetInventory().HasItem(ent->requiredSwitch)) {
        eventSystem.SetSwitch(ent->requiredSwitch, true);
        assets.PlaySfx("assets/sfx/doorOpen_1.ogg");
        PushLog("Unlocked the door using " + ent->requiredSwitch + "!");
      } else {
        PushLog("The door is locked. Required: " + ent->requiredSwitch);
      }
    }
    return;
  }

  if (!eventHandled && !ent->dialogueId.empty()) {
    StartDialogue(ent->dialogueId);
  }
}

void GameRuntime::HandleInventoryInput() {
  const auto &entries = player.GetInventory().GetEntries();
  if (entries.empty()) {
    if (IsKeyPressed(KEY_ESCAPE)) {
      inventoryOpen = false;
    }
    return;
  }

  if (selectedInventoryIdx >= static_cast<int>(entries.size())) {
    selectedInventoryIdx = static_cast<int>(entries.size()) - 1;
  }
  if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
    selectedInventoryIdx = std::max(0, selectedInventoryIdx - 1);
  } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
    selectedInventoryIdx =
        std::min(static_cast<int>(entries.size()) - 1, selectedInventoryIdx + 1);
  }

  if (IsKeyPressed(KEY_U) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_E)) {
    const std::string itemId = entries[selectedInventoryIdx].itemId;
    auto it = project.items.find(itemId);
    if (it == project.items.end()) {
      return;
    }
    const auto &def = it->second;
    if (def.type == "consumable") {
      if (player.GetStats().health < player.GetStats().maxHealth) {
        player.Heal(def.healAmount);
        player.GetInventory().RemoveItem(itemId, 1);
        PushLog("Used " + def.name + "! Restored up to " +
                std::to_string(def.healAmount) + " HP.");
      } else {
        PushLog("HP is already full.");
      }
    } else if (def.type == "weapon") {
      player.EquipWeapon(def.id);
      PushLog("Equipped weapon: " + def.name + " (+" +
              std::to_string(def.attackBonus) + " ATK).");
    } else if (def.type == "armor") {
      player.EquipArmor(def.id);
      PushLog("Equipped armor: " + def.name + " (+" +
              std::to_string(def.defenseBonus) + " DEF).");
    } else {
      PushLog(def.name + ": " + def.description);
    }
  }
}

void GameRuntime::UpdateWanderingEntities(float dt) {
  wanderTimer += dt;
  if (wanderTimer < 1.25f) {
    return;
  }
  wanderTimer = 0.0f;

  static constexpr int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (auto &re : activeEnemies) {
    if (!re.enemy.IsAlive() || re.movement != "wander") {
      continue;
    }
    const int d = GetRandomValue(0, 3);
    const int nx = re.enemy.GetX() + dirs[d][0];
    const int ny = re.enemy.GetY() + dirs[d][1];
    if (nx == player.GetX() && ny == player.GetY()) {
      continue;
    }
    if (world.IsWalkable(nx, ny) && !IsTileBlockedByEntity(nx, ny)) {
      re.enemy = Enemy(nx, ny,
                       {re.enemy.GetId(), re.enemy.GetName(),
                        re.enemy.GetStats(), re.enemy.GetExperienceReward()});
    }
  }
}

void GameRuntime::Render(bool canReturnToEditor) {
  BeginDrawing();
  ClearBackground(Color{22, 24, 32, 255});

  if (!loaded) {
    DrawText("No project loaded.", 40, 40, 24, RED);
    EndDrawing();
    return;
  }

  const int screenW = GetScreenWidth();
  const int screenH = GetScreenHeight();
  const Rectangle viewport{16.0f, 44.0f, static_cast<float>(screenW - 340),
                           static_cast<float>(screenH - 180)};

  const MapDefinition &map = project.maps.at(currentMapId);
  const float zoom = 1.25f;
  const float scaledTile = static_cast<float>(map.tileSize) * zoom;
  RenderCamera2D cam;
  cam.zoom = zoom;
  cam.offsetX = viewport.width * 0.5f -
                (static_cast<float>(player.GetX()) + 0.5f) * scaledTile;
  cam.offsetY = viewport.height * 0.5f -
                (static_cast<float>(player.GetY()) + 0.5f) * scaledTile;

  // Clamp camera if map fits inside viewport
  const float mapPxW = static_cast<float>(map.width) * scaledTile;
  const float mapPxH = static_cast<float>(map.height) * scaledTile;
  if (mapPxW <= viewport.width) {
    cam.offsetX = (viewport.width - mapPxW) * 0.5f;
  }
  if (mapPxH <= viewport.height) {
    cam.offsetY = (viewport.height - mapPxH) * 0.5f;
  }

  // Top Header
  DrawRectangle(0, 0, screenW, 36, Color{32, 36, 48, 255});
  DrawText(TextFormat("%s  |  Map: %s", project.name.c_str(), map.name.c_str()),
           16, 9, 18, RAYWHITE);
  if (canReturnToEditor) {
    DrawText("[F5] Return to Editor", screenW - 210, 9, 18, GOLD);
  } else {
    DrawText("[ESC] Quit", screenW - 110, 9, 18, LIGHTGRAY);
  }

  // Map Viewport
  BeginScissorMode(static_cast<int>(viewport.x), static_cast<int>(viewport.y),
                   static_cast<int>(viewport.width),
                   static_cast<int>(viewport.height));
  DrawRectangleRec(viewport, Color{14, 16, 22, 255});
  WorldRenderer::DrawMapTiles(map, project.tiles, assets, viewport, cam, false);

  for (const auto &ent : map.entities) {
    if (ent.type == "enemy") {
      continue;
    }
    if (ent.type == "door" && !ent.requiredSwitch.empty() &&
        eventSystem.GetSwitch(ent.requiredSwitch)) {
      continue; // Opened door hidden
    }
    if (ent.type == "chest" &&
        openedChests.find(ent.id) != openedChests.end()) {
      continue; // Opened chest hidden
    }
    WorldRenderer::DrawEntityPlacement(ent, map.tileSize, assets, viewport, cam,
                                       false);
  }

  for (const auto &re : activeEnemies) {
    if (!re.enemy.IsAlive()) {
      continue;
    }
    MapEntityPlacement proxy;
    proxy.type = "enemy";
    proxy.x = re.enemy.GetX();
    proxy.y = re.enemy.GetY();
    proxy.spritePath = re.spritePath;
    proxy.sourceRect = re.sourceRect;
    WorldRenderer::DrawEntityPlacement(proxy, map.tileSize, assets, viewport,
                                       cam, false);
  }

  WorldRenderer::DrawPlayerSprite(player.GetX(), player.GetY(), map.tileSize,
                                  project.hero, assets, viewport, cam);
  EndScissorMode();
  DrawRectangleLinesEx(viewport, 1.0f, Color{70, 78, 100, 255});

  // Right Side Panel (Stats + Equipment + Quests)
  const int sideX = screenW - 310;
  DrawRectangle(sideX, 44, 294, screenH - 180, Color{30, 33, 44, 255});
  DrawRectangleLines(sideX, 44, 294, screenH - 180, Color{70, 78, 100, 255});

  int py = 56;
  const Stats &st = player.GetStats();
  DrawText(player.GetName().c_str(), sideX + 14, py, 20, GOLD);
  py += 26;
  DrawText(TextFormat("Level: %d   XP: %d / %d", player.GetLevel(),
                      player.GetExperience(),
                      player.GetExperienceToNextLevel()),
           sideX + 14, py, 16, RAYWHITE);
  py += 22;
  DrawText(TextFormat("HP: %d / %d", st.health, st.maxHealth), sideX + 14, py,
           16, player.IsAlive() ? GREEN : RED);
  py += 22;
  DrawText(TextFormat("ATK: %d   DEF: %d", GetEffectiveAttack(),
                      GetEffectiveDefense()),
           sideX + 14, py, 16, SKYBLUE);
  py += 26;

  DrawText(TextFormat("Weapon: %s", player.GetWeaponId().empty()
                                        ? "(none)"
                                        : player.GetWeaponId().c_str()),
           sideX + 14, py, 14, LIGHTGRAY);
  py += 18;
  DrawText(TextFormat("Armor:  %s", player.GetArmorId().empty()
                                        ? "(none)"
                                        : player.GetArmorId().c_str()),
           sideX + 14, py, 14, LIGHTGRAY);
  py += 26;

  DrawLine(sideX + 10, py, sideX + 284, py, Color{70, 78, 100, 255});
  py += 10;

  if (questLogOpen) {
    DrawText("Quests [Q]", sideX + 14, py, 18, GOLD);
    py += 24;
    if (project.questOrder.empty()) {
      DrawText("No quests in project.", sideX + 14, py, 14, GRAY);
    } else {
      for (const auto &qId : project.questOrder) {
        const auto &q = project.quests.at(qId);
        const QuestStatus stQ = questSystem.GetStatus(qId);
        const char *tag = stQ == QuestStatus::Completed ? "[DONE]"
                          : stQ == QuestStatus::Active  ? "[ACTIVE]"
                                                        : "[NEW]";
        Color c = stQ == QuestStatus::Completed ? GREEN
                  : stQ == QuestStatus::Active  ? YELLOW
                                                : GRAY;
        DrawText(TextFormat("%s %s", tag, q.name.c_str()), sideX + 14, py, 14,
                 c);
        py += 18;
        if (stQ == QuestStatus::Active) {
          const auto *prog = questSystem.GetProgress(qId);
          for (std::size_t i = 0; i < q.objectives.size(); i++) {
            int cur = (prog && i < prog->objectiveCounts.size())
                          ? prog->objectiveCounts[i]
                          : 0;
            DrawText(TextFormat(" - %s (%d/%d)",
                                q.objectives[i].description.c_str(), cur,
                                q.objectives[i].requiredCount),
                     sideX + 14, py, 13, RAYWHITE);
            py += 16;
          }
        }
      }
    }
  }

  // Bottom Log & Controls Bar
  const int logY = screenH - 124;
  DrawRectangle(16, logY, screenW - 32, 112, Color{26, 29, 38, 255});
  DrawRectangleLines(16, logY, screenW - 32, 112, Color{70, 78, 100, 255});
  DrawText("[WASD/Arrows] Move  |  [E] Interact/Talk  |  [Space] Attack/Next  |  [I] Inventory  |  [Q] Quests",
           26, logY + 8, 14, GOLD);

  int ly = logY + 28;
  for (const auto &line : combatLog) {
    DrawText(line.c_str(), 26, ly, 14, LIGHTGRAY);
    ly += 14;
  }

  // Dialogue Overlay
  if (dialogueOpen && dialogueIndex < activeDialogueLines.size()) {
    const int boxW = screenW - 360;
    const int boxH = 120;
    const int boxX = 32;
    const int boxY = screenH - 255;
    DrawRectangle(boxX, boxY, boxW, boxH, Color{18, 22, 34, 245});
    DrawRectangleLinesEx({static_cast<float>(boxX), static_cast<float>(boxY),
                          static_cast<float>(boxW), static_cast<float>(boxH)},
                         2.0f, GOLD);
    const auto &line = activeDialogueLines[dialogueIndex];
    DrawText(line.speaker.c_str(), boxX + 16, boxY + 12, 18, GOLD);
    DrawText(line.text.c_str(), boxX + 16, boxY + 42, 18, RAYWHITE);
    DrawText("[Space / E] Continue...", boxX + boxW - 190, boxY + boxH - 24, 14,
             LIGHTGRAY);
  }

  // Inventory Overlay
  if (inventoryOpen) {
    const int invW = 460;
    const int invH = 340;
    const int invX = (screenW - invW) / 2;
    const int invY = (screenH - invH) / 2;
    DrawRectangle(invX, invY, invW, invH, Color{24, 27, 38, 248});
    DrawRectangleLinesEx({static_cast<float>(invX), static_cast<float>(invY),
                          static_cast<float>(invW), static_cast<float>(invH)},
                         2.0f, SKYBLUE);
    DrawText("Inventory & Equipment [I to close]", invX + 16, invY + 14, 18,
             SKYBLUE);
    const auto &entries = player.GetInventory().GetEntries();
    if (entries.empty()) {
      DrawText("Inventory is empty.", invX + 20, invY + 56, 16, GRAY);
    } else {
      int iy = invY + 52;
      for (int i = 0; i < static_cast<int>(entries.size()); i++) {
        const auto &entry = entries[i];
        auto it = project.items.find(entry.itemId);
        const std::string name =
            it != project.items.end() ? it->second.name : entry.itemId;
        const std::string desc =
            it != project.items.end() ? it->second.description : "";
        const bool sel = (i == selectedInventoryIdx);
        if (sel) {
          DrawRectangle(invX + 12, iy - 2, invW - 24, 24,
                        Color{55, 70, 105, 255});
        }
        DrawText(TextFormat("%s x%d", name.c_str(), entry.quantity), invX + 20,
                 iy, 16, sel ? GOLD : RAYWHITE);
        DrawText(desc.c_str(), invX + 210, iy + 2, 13, LIGHTGRAY);
        iy += 28;
      }
      DrawText("[Up/Down] Select   [U / Enter] Use or Equip", invX + 16,
               invY + invH - 28, 14, GOLD);
    }
  }

  // Victory Banner
  if (gameWon && !dialogueOpen) {
    DrawRectangle(40, 56, 460, 44, Color{25, 85, 40, 235});
    DrawRectangleLines(40, 56, 460, 44, GOLD);
    DrawText("THE FORGOTTEN REALM SAVED! (Quest Complete)", 56, 70, 16, GOLD);
  }

  EndDrawing();
}
