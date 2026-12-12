#include "runtime/GameRuntime.hpp"
#include "ui/SimpleUI.hpp"
#include "ui/Theme.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

namespace {
SpriteRect ComputeBattleRowFrame(const SpriteRect &base,
                                 const BattleAnimSet &set, int row,
                                 int startCol, int frames, float progress) {
  const int f =
      std::clamp(static_cast<int>(progress * static_cast<float>(frames)), 0,
                 std::max(0, frames - 1));
  const int cols = std::max(1, set.sheetCols);
  const int absCol = std::max(0, startCol) + f;
  const int actualCol = absCol % cols;
  const int actualRow = std::max(0, row) + (absCol / cols);
  const int strideX = set.idle.strideX > 0 ? set.idle.strideX : base.width;
  return {base.x + actualCol * strideX, base.y + actualRow * base.height,
          base.width, base.height};
}

void DrawAspectSprite(AssetManager &assets, const std::string &path,
                      const SpriteRect &src, float bottomCenterX,
                      float groundY, float scale, Color fallback, Color tint,
                      bool flipX = false) {
  const float w = static_cast<float>(src.width) * scale;
  const float h = static_cast<float>(src.height) * scale;
  Rectangle dest{bottomCenterX - w * 0.5f, groundY - h, w, h};
  // Ground shadow
  DrawEllipse(static_cast<int>(bottomCenterX), static_cast<int>(groundY - 4.0f),
              w * 0.34f, std::max(5.0f, h * 0.09f), Color{0, 0, 0, 110});
  WorldRenderer::DrawSpriteRegion(assets, path, src, dest, fallback, tint,
                                  flipX);
}
} // namespace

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
  if (project.items.count("healing_potion")) {
    player.GetInventory().AddItem("healing_potion", 2);
  }
  if (project.items.count("mana_elixir")) {
    player.GetInventory().AddItem("mana_elixir", 2);
  }
  playerFacing = FacingDir::Down;
  playerMoveAnimTimer = 0.0f;

  questSystem.Reset();
  eventSystem.Reset();
  for (const auto &sw : project.initialSwitches) {
    eventSystem.SetSwitch(sw.first, sw.second);
  }
  defeatedEnemies.clear();
  openedChests.clear();
  worldLog.clear();
  battleLog.clear();
  popups.clear();
  activeFx.clear();
  screen = RuntimeScreen::Overworld;
  dialogueOpen = false;
  inventoryOpen = false;
  pauseOpen = false;
  selectedInventoryIdx = 0;
  gameWon = false;
  wanderTimer = 0.0f;

  const auto &startMap = project.maps.at(project.startMapId);
  EnterMap(startMap.id, startMap.spawnX, startMap.spawnY);
  PushLog("Welcome to " + project.name +
          ". Move [WASD], Interact [E], Battle [Space].");
  loaded = true;
  return true;
}

void GameRuntime::Unload() {
  assets.UnloadAll();
  loaded = false;
}

bool GameRuntime::IsLoaded() const { return loaded; }

std::string GameRuntime::GetSaveSlotPath() const {
  std::string safeName = project.name;
  for (char &c : safeName) {
    if (!std::isalnum(static_cast<unsigned char>(c))) {
      c = '_';
    }
  }
  return (fs::path("saves") / (safeName + "_slot1.json")).string();
}

bool GameRuntime::SaveCurrentSlot() {
  RuntimeSaveData data;
  data.projectName = project.name;
  data.currentMapId = currentMapId;
  data.playerX = player.GetX();
  data.playerY = player.GetY();
  data.level = player.GetLevel();
  data.experience = player.GetExperience();
  data.stats = player.GetStats();
  data.weaponId = player.GetWeaponId();
  data.armorId = player.GetArmorId();
  data.accessoryId = player.GetAccessoryId();
  data.inventory = player.GetInventory().GetEntries();
  data.defeatedEnemies = defeatedEnemies;
  data.openedChests = openedChests;
  data.switches = eventSystem.GetAllSwitches();
  data.triggeredEvents = eventSystem.GetTriggeredEvents();
  data.quests = questSystem.GetAllProgress();

  std::string err;
  if (!SaveManager::SaveGame(GetSaveSlotPath(), data, err)) {
    PushLog("Save failed: " + err);
    return false;
  }
  assets.PlaySfx("assets/sfx/confirmation_001.ogg");
  PushLog("Game saved to " + GetSaveSlotPath());
  return true;
}

bool GameRuntime::LoadCurrentSlot() {
  RuntimeSaveData data;
  std::string err;
  if (!SaveManager::LoadGame(GetSaveSlotPath(), data, err)) {
    PushLog("Load failed: " + err);
    return false;
  }

  defeatedEnemies = data.defeatedEnemies;
  openedChests = data.openedChests;
  eventSystem.RestoreState(data.switches, data.triggeredEvents);
  questSystem.RestoreProgress(data.quests);

  player.SetStats(data.stats);
  player.SetLevelAndExperience(data.level, data.experience);
  player.EquipWeapon(data.weaponId);
  player.EquipArmor(data.armorId);
  player.EquipAccessory(data.accessoryId);
  player.GetInventory().Clear();
  for (const auto &entry : data.inventory) {
    player.GetInventory().AddItem(entry.itemId, entry.quantity);
  }

  EnterMap(data.currentMapId, data.playerX, data.playerY);
  screen = RuntimeScreen::Overworld;
  pauseOpen = false;
  assets.PlaySfx("assets/sfx/confirmation_001.ogg");
  PushLog("Loaded saved game!");
  return true;
}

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

  if (!map.musicPath.empty()) {
    assets.PlayMusic(map.musicPath);
  }

  activeEnemies.clear();
  for (const auto &ent : map.entities) {
    if (ent.type != "enemy") {
      continue;
    }
    if (defeatedEnemies.find(ent.id) != defeatedEnemies.end()) {
      continue;
    }

    EnemyDefinition def;
    std::string sprPath = ent.spritePath;
    SpriteRect sprRect = ent.sourceRect;
    AnimationSpec sprAnim = ent.anim;
    auto tplIt = project.enemies.find(ent.definitionId);
    if (tplIt != project.enemies.end()) {
      def.id = tplIt->second.id;
      def.name = ent.name.empty() ? tplIt->second.name : ent.name;
      def.stats = tplIt->second.stats;
      def.experienceReward = tplIt->second.experienceReward;
      if (!tplIt->second.spritePath.empty()) {
        sprPath = tplIt->second.spritePath;
        sprRect = tplIt->second.sourceRect;
        sprAnim = tplIt->second.walkAnim;
      }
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

    activeEnemies.push_back({ent.id, Enemy(ent.x, ent.y, def), sprPath, sprRect,
                             sprAnim, ent.movement, ent.encounterEnemies,
                             FacingDir::Down});
  }

  questSystem.NotifyReach(currentMapId, spawnX, spawnY, project.quests);
  PushLog("Entered: " + map.name);
}

void GameRuntime::PushLog(const std::string &msg) {
  std::cout << msg << '\n';
  worldLog.push_back(msg);
  if (worldLog.size() > 5) {
    worldLog.erase(worldLog.begin());
  }
}

int GameRuntime::GetEffectiveAttack() const {
  int atk = player.GetStats().attack;
  auto addItem = [&](const std::string &id) {
    auto it = project.items.find(id);
    if (it != project.items.end()) {
      atk += it->second.attackBonus;
    }
  };
  addItem(player.GetWeaponId());
  addItem(player.GetArmorId());
  addItem(player.GetAccessoryId());
  return atk;
}

int GameRuntime::GetEffectiveDefense() const {
  int def = player.GetStats().defense;
  auto addItem = [&](const std::string &id) {
    auto it = project.items.find(id);
    if (it != project.items.end()) {
      def += it->second.defenseBonus;
    }
  };
  addItem(player.GetWeaponId());
  addItem(player.GetArmorId());
  addItem(player.GetAccessoryId());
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
    if (ent.type == "enemy" || ent.type == "decoration") {
      continue;
    }
    if (ent.type == "door" && !ent.requiredSwitch.empty() &&
        eventSystem.GetSwitch(ent.requiredSwitch)) {
      continue;
    }
    if (ent.type == "chest" &&
        openedChests.find(ent.id) != openedChests.end()) {
      continue;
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
    if (ent.type == "enemy" || ent.type == "decoration") {
      continue;
    }
    if (ent.type == "chest" &&
        openedChests.find(ent.id) != openedChests.end()) {
      continue;
    }
    if (ent.type == "door" && !ent.requiredSwitch.empty() &&
        eventSystem.GetSwitch(ent.requiredSwitch)) {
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
  activeDialogue = it->second;
  dialogueIndex = 0;
  typewriterChars = 0.0f;
  selectedChoiceIdx = 0;
  dialogueOpen = true;
  assets.PlaySfx("assets/sfx/bookOpen.ogg");
  questSystem.NotifyTalk(dialogueId, project.quests);
}

void GameRuntime::AdvanceOrPickDialogue() {
  if (!dialogueOpen || activeDialogue.lines.empty()) {
    return;
  }
  const auto &curLine = activeDialogue.lines[dialogueIndex];
  if (typewriterChars < static_cast<float>(curLine.text.size())) {
    typewriterChars = static_cast<float>(curLine.text.size());
    return;
  }

  const bool onLastLine = (dialogueIndex + 1 >= activeDialogue.lines.size());
  if (onLastLine && !activeDialogue.choices.empty()) {
    std::vector<const DialogueChoice *> visible;
    for (const auto &c : activeDialogue.choices) {
      if (c.requiredSwitch.empty() || eventSystem.GetSwitch(c.requiredSwitch)) {
        visible.push_back(&c);
      }
    }
    if (!visible.empty()) {
      const int idx = std::clamp(selectedChoiceIdx, 0,
                                 static_cast<int>(visible.size()) - 1);
      const DialogueChoice *chosen = visible[idx];
      if (!chosen->setSwitch.empty()) {
        eventSystem.SetSwitch(chosen->setSwitch, chosen->switchValue);
      }
      if (!chosen->startQuestId.empty()) {
        auto qIt = project.quests.find(chosen->startQuestId);
        if (qIt != project.quests.end() &&
            questSystem.StartQuest(qIt->second)) {
          questSystem.NotifyCollect(player.GetInventory(), project.quests);
          PushLog("Quest Started: " + qIt->second.name);
        }
      }
      if (!chosen->nextDialogueId.empty()) {
        StartDialogue(chosen->nextDialogueId);
        return;
      }
      dialogueOpen = false;
      return;
    }
  }

  dialogueIndex++;
  typewriterChars = 0.0f;
  if (dialogueIndex >= activeDialogue.lines.size()) {
    dialogueOpen = false;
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
  if (outcome.startBattle && !outcome.battleEnemyId.empty()) {
    StartEncounterWith(nullptr, {outcome.battleEnemyId});
    return;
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
      EventOutcome out =
          eventSystem.ExecuteEvent(ev, project, player, questSystem);
      ApplyEventOutcome(out);
      if (out.teleport) {
        return;
      }
    }
  }
}

void GameRuntime::StartEncounterWith(
    RuntimeEnemyInstance *enemyInst,
    const std::vector<std::string> &overrideEnemyIds) {
  std::vector<EnemyTemplate> pack;
  if (!overrideEnemyIds.empty()) {
    for (const auto &eid : overrideEnemyIds) {
      auto it = project.enemies.find(eid);
      if (it != project.enemies.end()) {
        pack.push_back(it->second);
      }
    }
  } else if (enemyInst != nullptr) {
    if (!enemyInst->encounterEnemies.empty()) {
      for (const auto &eid : enemyInst->encounterEnemies) {
        auto it = project.enemies.find(eid);
        if (it != project.enemies.end()) {
          pack.push_back(it->second);
        }
      }
    }
    if (pack.empty()) {
      auto it = project.enemies.find(enemyInst->enemy.GetId());
      if (it != project.enemies.end()) {
        pack.push_back(it->second);
      } else {
        EnemyTemplate fallback;
        fallback.id = enemyInst->enemy.GetId();
        fallback.name = enemyInst->enemy.GetName();
        fallback.stats = enemyInst->enemy.GetStats();
        fallback.experienceReward = enemyInst->enemy.GetExperienceReward();
        pack.push_back(fallback);
      }
    }
  }

  if (pack.empty()) {
    return;
  }

  hasBossInBattle = false;
  for (const auto &t : pack) {
    if (t.aiProfile == "boss") {
      hasBossInBattle = true;
      break;
    }
  }

  activeBattleEntityId = enemyInst ? enemyInst->entityId : "";
  battle.StartEncounter(player, pack, project,
                        static_cast<unsigned int>(GetTime() * 1000.0) + 17u);
  screen = RuntimeScreen::Battle;
  battleAnimState = BattleAnimState::BattleStart;
  battleStateTotal = hasBossInBattle ? 1.1f : 0.75f;
  battleStateTimer = battleStateTotal;
  battleBannerText = hasBossInBattle
                         ? ("BOSS ENCOUNTER: " + pack[0].name + "!")
                         : ("Battle: " + pack[0].name +
                            (pack.size() > 1 ? " & Allies!" : "!"));
  battleSub = BattleMenuSub::Root;
  battleRootCursor = 0;
  battleSubCursor = 0;
  battleTargetIdx = 0;
  screenShakeTimer = 0.0f;
  activeFx.clear();
  popups.clear();
  battleLog.clear();
  battleLog.push_back(battleBannerText);
  assets.PlayMusic("assets/music/theme_battle.ogg");
}

std::vector<InventoryEntry> GameRuntime::GetBattleConsumables() const {
  std::vector<InventoryEntry> list;
  for (const auto &e : player.GetInventory().GetEntries()) {
    auto it = project.items.find(e.itemId);
    if (it != project.items.end() && it->second.type == "consumable" &&
        it->second.usableInBattle) {
      list.push_back(e);
    }
  }
  return list;
}

void GameRuntime::SpawnElementalFx(const std::string &element,
                                   const std::string &kind, float cx,
                                   float cy) {
  if (kind == "heal") {
    activeFx.push_back(
        {"assets/ui/fx_heal.png", 102, 96, 5, 0.42f, 0.0f, cx, cy, WHITE});
  } else if (element == "fire" || element == "lightning") {
    activeFx.push_back(
        {"assets/ui/fx_fire.png", 140, 86, 6, 0.42f, 0.0f, cx, cy, WHITE});
  } else if (element == "ice") {
    activeFx.push_back({"assets/ui/fx_slash.png", 96, 100, 7, 0.38f, 0.0f, cx,
                        cy, Color{150, 235, 255, 255}});
    activeFx.push_back({"assets/ui/fx_impact.png", 117, 102, 6, 0.44f, 0.0f,
                        cx, cy, Color{110, 220, 255, 255}});
  } else if (element == "earth") {
    activeFx.push_back(
        {"assets/ui/fx_ice.png", 193, 190, 11, 0.48f, 0.0f, cx, cy, WHITE});
  } else if (element == "dark") {
    activeFx.push_back(
        {"assets/ui/fx_dark.png", 117, 102, 6, 0.42f, 0.0f, cx, cy, WHITE});
  } else if (kind == "skill") {
    activeFx.push_back(
        {"assets/ui/fx_impact.png", 117, 102, 6, 0.38f, 0.0f, cx, cy, WHITE});
  } else {
    activeFx.push_back(
        {"assets/ui/fx_slash.png", 96, 100, 7, 0.38f, 0.0f, cx, cy, WHITE});
  }
}

void GameRuntime::TriggerAttackImpact() {
  if (battleImpactTriggered) {
    return;
  }
  battleImpactTriggered = true;
  assets.PlaySfx("assets/sfx/knifeSlice.ogg");
  if (pendingTurnRes.lastWasCrit || pendingTurnRes.effectivenessTag == "WEAK!") {
    screenShakeTimer = 0.22f;
  }

  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  const float arenaGroundY = static_cast<float>(sh - 216) * 0.80f;
  const float fxY = arenaGroundY - 62.0f;
  const float heroX = static_cast<float>(sw) * 0.24f;
  const float enemyBaseX = static_cast<float>(sw) * 0.64f;

  auto spawnHitPopup = [&](float px, int dmg, bool crit, bool miss,
                           const std::string &eff) {
    std::string popText =
        miss ? "MISS"
             : (crit ? ("CRIT -" + std::to_string(dmg))
                     : ("-" + std::to_string(dmg)));
    if (!eff.empty()) {
      popText += " " + eff;
    }
    Color popCol = miss ? LIGHTGRAY
                        : (crit || eff == "WEAK!" ? theme::Gold : WHITE);
    popups.push_back({popText, popCol, 1.0f, px - 28.0f, fxY - 48.0f});
  };

  if (pendingTurnRes.actorIsPlayer && !pendingTurnRes.hits.empty()) {
    for (const auto &h : pendingTurnRes.hits) {
      const float ex =
          enemyBaseX + static_cast<float>(std::max(0, h.targetIndex)) * 165.0f;
      if (!h.miss) {
        SpawnElementalFx(pendingTurnRes.element, pendingTurnRes.actionKind, ex,
                         fxY);
      }
      spawnHitPopup(ex, h.damage, h.crit, h.miss, h.effectivenessTag);
    }
    if (pendingTurnRes.manaGained > 0) {
      popups.push_back({"+" + std::to_string(pendingTurnRes.manaGained) + " MP",
                        theme::ManaBlue, 0.95f, heroX - 24.0f, fxY - 62.0f});
    }
  } else {
    const float targetX =
        pendingTurnRes.actorIsPlayer
            ? (enemyBaseX +
               static_cast<float>(std::max(0, pendingTurnRes.targetIndex)) *
                   165.0f)
            : heroX;
    if (!pendingTurnRes.lastMissed) {
      SpawnElementalFx(pendingTurnRes.element, pendingTurnRes.actionKind,
                       targetX, fxY);
    }
    spawnHitPopup(targetX, pendingTurnRes.lastDamageDealt,
                  pendingTurnRes.lastWasCrit, pendingTurnRes.lastMissed,
                  pendingTurnRes.effectivenessTag);
  }
}

void GameRuntime::BeginTurnResolution(const BattleTurnResult &res) {
  pendingTurnRes = res;
  battleImpactTriggered = false;
  for (const auto &m : res.messages) {
    battleLog.push_back(m);
    if (battleLog.size() > 5) {
      battleLog.erase(battleLog.begin());
    }
  }

  // If action was rejected (e.g. out of MP / on cooldown / invalid), stay in menu
  if (res.actorIsPlayer && battle.IsPlayerTurn() &&
      battle.GetOutcome() == BattleOutcome::Ongoing &&
      res.actionKind != "flee" && res.hits.empty() && res.lastDamageDealt == 0 &&
      res.manaGained == 0) {
    battleAnimState = BattleAnimState::SelectingAction;
    return;
  }

  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  const float arenaGroundY = static_cast<float>(sh - 216) * 0.80f;
  const float heroX = static_cast<float>(sw) * 0.24f;
  const float enemyBaseX = static_cast<float>(sw) * 0.64f;

  if (res.actionKind == "flee") {
    battleAnimState = (battle.GetOutcome() == BattleOutcome::Fled)
                          ? BattleAnimState::BattleEnd
                          : BattleAnimState::TurnStart;
    battleStateTotal = 0.35f;
    battleStateTimer = 0.35f;
    return;
  }

  if (res.actionKind == "attack" || res.actionKind == "skill") {
    battleAnimState = BattleAnimState::Attacking;
    battleStateTotal = res.isMagical ? 0.56f : 0.50f;
    battleStateTimer = battleStateTotal;
    return;
  }

  if (res.actionKind == "heal") {
    const float fxX = res.actorIsPlayer
                          ? heroX
                          : (enemyBaseX +
                             static_cast<float>(std::max(0, res.actorEnemyIndex)) *
                                 165.0f);
    SpawnElementalFx("holy", "heal", fxX, arenaGroundY - 62.0f);
    assets.PlaySfx("assets/sfx/confirmation_001.ogg");
    if (res.lastDamageDealt > 0) {
      popups.push_back({"+" + std::to_string(res.lastDamageDealt) + " HP",
                        theme::ForestGreen, 0.95f, fxX - 24.0f,
                        arenaGroundY - 102.0f});
    }
    if (res.manaGained > 0) {
      popups.push_back({"+" + std::to_string(res.manaGained) + " MP",
                        theme::ManaBlue, 0.95f, fxX - 24.0f,
                        arenaGroundY - 128.0f});
    }
  } else if (res.actionKind == "defend" && res.manaGained > 0) {
    assets.PlaySfx("assets/sfx/confirmation_001.ogg");
    const float fxX = res.actorIsPlayer ? heroX : enemyBaseX;
    popups.push_back({"+" + std::to_string(res.manaGained) + " MP",
                      theme::ManaBlue, 0.95f, fxX - 24.0f,
                      arenaGroundY - 105.0f});
  }

  battleAnimState = BattleAnimState::ApplyingStatus;
  battleStateTotal = 0.45f;
  battleStateTimer = 0.45f;
}

void GameRuntime::Update(bool canReturnToEditor, bool &returnToEditorOut) {
  returnToEditorOut = false;
  if (!loaded) {
    return;
  }

  const float dt = GetFrameTime();
  animClock += dt;
  assets.UpdateMusic();

  if (canReturnToEditor && IsKeyPressed(KEY_F5)) {
    returnToEditorOut = true;
    return;
  }

  if (screen == RuntimeScreen::Battle) {
    UpdateBattle(dt);
    return;
  }

  if (IsKeyPressed(KEY_ESCAPE)) {
    if (dialogueOpen) {
      dialogueOpen = false;
      return;
    }
    if (inventoryOpen) {
      inventoryOpen = false;
      return;
    }
    pauseOpen = !pauseOpen;
    pauseCursor = 0;
    return;
  }

  if (pauseOpen) {
    const int itemCount = 4;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
      pauseCursor = (pauseCursor + itemCount - 1) % itemCount;
    } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
      pauseCursor = (pauseCursor + 1) % itemCount;
    } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
      if (pauseCursor == 0) {
        pauseOpen = false;
      } else if (pauseCursor == 1) {
        SaveCurrentSlot();
      } else if (pauseCursor == 2) {
        LoadCurrentSlot();
      } else if (pauseCursor == 3) {
        if (canReturnToEditor) {
          returnToEditorOut = true;
        } else {
          pauseOpen = false;
        }
      }
    }
    return;
  }

  if (IsKeyPressed(KEY_Q)) {
    questLogOpen = !questLogOpen;
  }

  if (dialogueOpen) {
    if (dialogueIndex < activeDialogue.lines.size()) {
      typewriterChars += dt * 55.0f;
      if (dialogueIndex + 1 >= activeDialogue.lines.size() &&
          !activeDialogue.choices.empty()) {
        int visibleCount = 0;
        for (const auto &c : activeDialogue.choices) {
          if (c.requiredSwitch.empty() ||
              eventSystem.GetSwitch(c.requiredSwitch)) {
            visibleCount++;
          }
        }
        if (visibleCount > 0) {
          if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
            selectedChoiceIdx =
                (selectedChoiceIdx + visibleCount - 1) % visibleCount;
          } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
            selectedChoiceIdx = (selectedChoiceIdx + 1) % visibleCount;
          }
        }
      }
    }
    if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) ||
        IsKeyPressed(KEY_E)) {
      AdvanceOrPickDialogue();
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

  HandleMovement(dt);
  CheckEnemyEncounterInput();
  HandleInteraction();
  UpdateWanderingEntities(dt);

  if (!gameWon && !project.questOrder.empty()) {
    bool allDone = true;
    for (const auto &qId : project.questOrder) {
      if (project.quests.at(qId).category == "main" &&
          !questSystem.IsCompleted(qId)) {
        allDone = false;
        break;
      }
    }
    if (allDone) {
      gameWon = true;
      assets.PlaySfx("assets/music/jingles_PIZZI10.ogg");
      PushLog("VICTORY! Main Story Completed!");
    }
  }
}

void GameRuntime::UpdateBattle(float dt) {
  if (screenShakeTimer > 0.0f) {
    screenShakeTimer = std::max(0.0f, screenShakeTimer - dt);
  }

  for (auto &p : popups) {
    p.timer -= dt;
    p.y -= 28.0f * dt;
  }
  popups.erase(std::remove_if(popups.begin(), popups.end(),
                              [](const FloatingPopup &p) {
                                return p.timer <= 0.0f;
                              }),
               popups.end());

  for (auto &fx : activeFx) {
    fx.elapsed += dt;
  }
  activeFx.erase(std::remove_if(activeFx.begin(), activeFx.end(),
                                [](const ActiveBattleFx &fx) {
                                  return fx.elapsed >= fx.duration;
                                }),
                 activeFx.end());

  const auto &enemies = battle.GetEnemyCombatants();
  if (!enemies.empty() &&
      (battleTargetIdx >= static_cast<int>(enemies.size()) ||
       !enemies[battleTargetIdx].IsAlive())) {
    for (int i = 0; i < static_cast<int>(enemies.size()); i++) {
      if (enemies[i].IsAlive()) {
        battleTargetIdx = i;
        break;
      }
    }
  }

  // Non-blocking animation state machine
  if (battleAnimState == BattleAnimState::BattleStart) {
    battleStateTimer -= dt;
    if (battleStateTimer <= 0.0f) {
      battleAnimState = BattleAnimState::TurnStart;
      battleStateTotal = 0.22f;
      battleStateTimer = 0.22f;
    }
    return;
  }

  if (battleAnimState == BattleAnimState::TurnStart) {
    battleStateTimer -= dt;
    if (battleStateTimer <= 0.0f) {
      if (battle.GetOutcome() != BattleOutcome::Ongoing) {
        battleAnimState = BattleAnimState::BattleEnd;
        return;
      }
      if (battle.IsPlayerTurn()) {
        battleAnimState = BattleAnimState::SelectingAction;
      } else {
        BeginTurnResolution(battle.ExecuteNextEnemyTurn(project));
      }
    }
    return;
  }

  if (battleAnimState == BattleAnimState::Attacking) {
    battleStateTimer -= dt;
    const float progress =
        battleStateTotal > 0.01f
            ? std::clamp(1.0f - (battleStateTimer / battleStateTotal), 0.0f, 1.0f)
            : 1.0f;
    if (!battleImpactTriggered && progress >= 0.45f) {
      TriggerAttackImpact();
    }
    if (battleStateTimer <= 0.0f) {
      TriggerAttackImpact();
      battleAnimState = BattleAnimState::TakingDamage;
      battleStateTotal = 0.38f;
      battleStateTimer = 0.38f;
    }
    return;
  }

  if (battleAnimState == BattleAnimState::TakingDamage) {
    battleStateTimer -= dt;
    if (battleStateTimer <= 0.0f) {
      if (pendingTurnRes.statusApplied) {
        battleAnimState = BattleAnimState::ApplyingStatus;
        battleStateTotal = 0.28f;
        battleStateTimer = 0.28f;
      } else if (pendingTurnRes.targetDefeated) {
        battleAnimState = BattleAnimState::EnemyDefeated;
        battleStateTotal = 0.45f;
        battleStateTimer = 0.45f;
      } else if (battle.GetOutcome() != BattleOutcome::Ongoing) {
        battleAnimState = BattleAnimState::BattleEnd;
      } else {
        battleAnimState = BattleAnimState::TurnStart;
        battleStateTotal = 0.20f;
        battleStateTimer = 0.20f;
      }
    }
    return;
  }

  if (battleAnimState == BattleAnimState::ApplyingStatus ||
      battleAnimState == BattleAnimState::EnemyDefeated) {
    battleStateTimer -= dt;
    if (battleStateTimer <= 0.0f) {
      if (battle.GetOutcome() != BattleOutcome::Ongoing) {
        battleAnimState = BattleAnimState::BattleEnd;
      } else {
        battleAnimState = BattleAnimState::TurnStart;
        battleStateTotal = 0.20f;
        battleStateTimer = 0.20f;
      }
    }
    return;
  }

  if (battleAnimState == BattleAnimState::BattleEnd ||
      battle.GetOutcome() != BattleOutcome::Ongoing) {
    if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)) {
      if (battle.GetOutcome() == BattleOutcome::Victory) {
        battle.SyncPlayerBack(player);
        // Post-battle focus breather recovers a small amount of MP
        Stats postSt = player.GetStats();
        postSt.mana = std::min(postSt.maxMana, postSt.mana + 6);
        player.SetStats(postSt);

        const int xp = battle.GetTotalXpReward();
        const int prevLv = player.GetLevel();
        player.GainExperience(xp);
        PushLog("Battle won! Gained " + std::to_string(xp) + " XP (+6 MP).");
        if (player.GetLevel() > prevLv) {
          PushLog("Level up! Reached level " +
                  std::to_string(player.GetLevel()) + " (HP/MP restored)!");
        }
        for (const auto &e : battle.GetEnemyCombatants()) {
          if (!e.IsAlive()) {
            questSystem.NotifyKill(e.templateId, project.quests);
          }
        }
        if (!activeBattleEntityId.empty()) {
          defeatedEnemies.insert(activeBattleEntityId);
          for (auto &re : activeEnemies) {
            if (re.entityId == activeBattleEntityId) {
              re.enemy.TakeDamage(999999);
            }
          }
        }
      } else if (battle.GetOutcome() == BattleOutcome::Defeat) {
        Stats revived = player.GetStats();
        revived.health = revived.maxHealth;
        revived.mana = revived.maxMana;
        player.SetStats(revived);
        if (!project.startMapId.empty() &&
            project.maps.count(project.startMapId)) {
          const auto &startMap = project.maps.at(project.startMapId);
          EnterMap(startMap.id, startMap.spawnX, startMap.spawnY);
        }
        PushLog("Defeated... Awakened at Oakhaven with full HP & MP.");
      } else {
        battle.SyncPlayerBack(player);
        PushLog("Escaped from battle.");
      }

      screen = RuntimeScreen::Overworld;
      const auto &map = project.maps.at(currentMapId);
      if (!map.musicPath.empty()) {
        assets.PlayMusic(map.musicPath);
      } else {
        assets.StopMusic();
      }
    }
    return;
  }

  // BattleAnimState::SelectingAction (Player Turn Input)
  if (!battle.IsPlayerTurn()) {
    battleAnimState = BattleAnimState::TurnStart;
    battleStateTimer = 0.1f;
    return;
  }

  if (battleSub == BattleMenuSub::Root) {
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
      battleRootCursor = (battleRootCursor + 4) % 5;
    } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
      battleRootCursor = (battleRootCursor + 1) % 5;
    } else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
      battleTargetIdx =
          (battleTargetIdx + static_cast<int>(enemies.size()) - 1) %
          static_cast<int>(enemies.size());
    } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
      battleTargetIdx =
          (battleTargetIdx + 1) % static_cast<int>(enemies.size());
    } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
      if (battleRootCursor == 0) {
        BeginTurnResolution(battle.PlayerAttack(battleTargetIdx));
      } else if (battleRootCursor == 1) {
        battleSub = BattleMenuSub::SkillSelect;
        battleSubCursor = 0;
      } else if (battleRootCursor == 2) {
        battleSub = BattleMenuSub::ItemSelect;
        battleSubCursor = 0;
      } else if (battleRootCursor == 3) {
        BeginTurnResolution(battle.PlayerDefend());
      } else if (battleRootCursor == 4) {
        BeginTurnResolution(battle.PlayerAttemptFlee());
      }
    }
  } else if (battleSub == BattleMenuSub::SkillSelect) {
    const auto &skIds = project.hero.skillIds;
    if (IsKeyPressed(KEY_ESCAPE) || skIds.empty()) {
      battleSub = BattleMenuSub::Root;
      return;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
      battleSubCursor =
          (battleSubCursor + static_cast<int>(skIds.size()) - 1) %
          static_cast<int>(skIds.size());
    } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
      battleSubCursor = (battleSubCursor + 1) % static_cast<int>(skIds.size());
    } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
      BeginTurnResolution(
          battle.PlayerUseSkill(skIds[battleSubCursor], battleTargetIdx, project));
      battleSub = BattleMenuSub::Root;
    }
  } else if (battleSub == BattleMenuSub::ItemSelect) {
    const auto consumables = GetBattleConsumables();
    if (IsKeyPressed(KEY_ESCAPE) || consumables.empty()) {
      battleSub = BattleMenuSub::Root;
      return;
    }
    if (battleSubCursor >= static_cast<int>(consumables.size())) {
      battleSubCursor = static_cast<int>(consumables.size()) - 1;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
      battleSubCursor =
          (battleSubCursor + static_cast<int>(consumables.size()) - 1) %
          static_cast<int>(consumables.size());
    } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
      battleSubCursor =
          (battleSubCursor + 1) % static_cast<int>(consumables.size());
    } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
      BeginTurnResolution(battle.PlayerUseItem(
          consumables[battleSubCursor].itemId, player, project));
      battleSub = BattleMenuSub::Root;
    }
  }
}

void GameRuntime::HandleMovement(float dt) {
  if (playerMoveAnimTimer > 0.0f) {
    playerMoveAnimTimer = std::max(0.0f, playerMoveAnimTimer - dt);
  }

  int dx = 0;
  int dy = 0;
  if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP)) {
    dy = -1;
    playerFacing = FacingDir::Up;
  } else if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN)) {
    dy = 1;
    playerFacing = FacingDir::Down;
  } else if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT)) {
    dx = -1;
    playerFacing = FacingDir::Left;
  } else if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) {
    dx = 1;
    playerFacing = FacingDir::Right;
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
  playerMoveAnimTimer = 0.25f;
  assets.PlaySfx("assets/sfx/footstep00.ogg");
  questSystem.NotifyReach(currentMapId, player.GetX(), player.GetY(),
                          project.quests);
  TriggerTileEvents(player.GetX(), player.GetY(), "enter_tile");
}

void GameRuntime::CheckEnemyEncounterInput() {
  if (!IsKeyPressed(KEY_SPACE)) {
    return;
  }
  RuntimeEnemyInstance *target = FindAdjacentEnemy();
  if (target != nullptr) {
    StartEncounterWith(target, {});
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

  const auto &map = project.maps.at(currentMapId);
  bool eventHandled = false;
  for (const auto &ev : map.events) {
    if (ev.trigger == "interact" &&
        (ev.targetEntityId == ent->id ||
         (!ent->eventId.empty() && ev.id == ent->eventId))) {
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
        PushLog("Found " + itemName + " x" + std::to_string(ent->itemQty) +
                "!");
        assets.PlaySfx("assets/sfx/confirmation_001.ogg");
      }
    }
    return;
  }

  if (ent->type == "door") {
    if (!ent->requiredSwitch.empty() &&
        !eventSystem.GetSwitch(ent->requiredSwitch)) {
      if (player.GetInventory().HasItem(ent->requiredSwitch)) {
        eventSystem.SetSwitch(ent->requiredSwitch, true);
        assets.PlaySfx("assets/sfx/doorOpen_1.ogg");
        PushLog("Unlocked " + ent->name + "!");
      } else {
        PushLog("Locked! Requires: " + ent->requiredSwitch);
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
      if (player.GetStats().health < player.GetStats().maxHealth ||
          player.GetStats().mana < player.GetStats().maxMana) {
        player.Heal(def.healAmount);
        Stats st = player.GetStats();
        st.mana = std::min(st.maxMana, st.mana + def.manaRestore);
        player.SetStats(st);
        player.GetInventory().RemoveItem(itemId, 1);
        assets.PlaySfx("assets/sfx/confirmation_001.ogg");
        PushLog("Used " + def.name + "!");
      } else {
        PushLog("HP & MP are already full.");
      }
    } else if (def.type == "weapon") {
      player.EquipWeapon(def.id);
      assets.PlaySfx("assets/sfx/click_001.ogg");
      PushLog("Equipped weapon: " + def.name);
    } else if (def.type == "armor") {
      player.EquipArmor(def.id);
      assets.PlaySfx("assets/sfx/click_001.ogg");
      PushLog("Equipped armor: " + def.name);
    } else if (def.type == "accessory") {
      player.EquipAccessory(def.id);
      assets.PlaySfx("assets/sfx/click_001.ogg");
      PushLog("Equipped accessory: " + def.name);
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
  static constexpr FacingDir facings[4] = {FacingDir::Right, FacingDir::Left,
                                           FacingDir::Down, FacingDir::Up};
  for (auto &re : activeEnemies) {
    if (!re.enemy.IsAlive() || re.movement != "wander") {
      continue;
    }
    const int d = GetRandomValue(0, 3);
    re.facing = facings[d];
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
  ClearBackground(theme::AppBg);

  if (!loaded) {
    DrawText("No project loaded.", 40, 40, 24, theme::Crimson);
    EndDrawing();
    return;
  }

  if (screen == RuntimeScreen::Battle) {
    RenderBattle();
  } else {
    RenderOverworld(canReturnToEditor);
  }

  if (dialogueOpen) {
    RenderDialogueOverlay();
  }
  if (inventoryOpen) {
    RenderInventoryOverlay();
  }
  if (pauseOpen) {
    RenderPauseOverlay(canReturnToEditor);
  }

  EndDrawing();
}

void GameRuntime::RenderOverworld(bool canReturnToEditor) {
  const int screenW = GetScreenWidth();
  const int screenH = GetScreenHeight();
  const Rectangle viewport{14.0f, 44.0f, static_cast<float>(screenW - 332),
                           static_cast<float>(screenH - 172)};

  const MapDefinition &map = project.maps.at(currentMapId);
  ViewportTransform vt;
  vt.viewportX = viewport.x;
  vt.viewportY = viewport.y;
  vt.viewportW = viewport.width;
  vt.viewportH = viewport.height;
  vt.tileSize = map.tileSize;
  vt.zoom = 1.5f; // Integer-friendly 16->48px crisp nearest-neighbor scaling

  const float scaledTile = static_cast<float>(map.tileSize) * vt.zoom;
  vt.panX = viewport.width * 0.5f -
            (static_cast<float>(player.GetX()) + 0.5f) * scaledTile;
  vt.panY = viewport.height * 0.5f -
            (static_cast<float>(player.GetY()) + 0.5f) * scaledTile;

  const float mapPxW = static_cast<float>(map.width) * scaledTile;
  const float mapPxH = static_cast<float>(map.height) * scaledTile;
  if (mapPxW <= viewport.width) {
    vt.panX = (viewport.width - mapPxW) * 0.5f;
  }
  if (mapPxH <= viewport.height) {
    vt.panY = (viewport.height - mapPxH) * 0.5f;
  }

  DrawRectangle(0, 0, screenW, 38, theme::PanelHeader);
  DrawLine(0, 38, screenW, 38, theme::Bronze);
  DrawText(TextFormat("%s   |   %s", project.name.c_str(), map.name.c_str()),
           16, 10, 18, theme::Gold);
  DrawText(canReturnToEditor ? "[F5] Editor   [ESC] Pause" : "[ESC] Pause",
           screenW - 235, 11, 15, theme::ParchmentMuted);

  DrawRectangleRounded(viewport, 0.01f, 4, theme::ViewportBg);
  BeginScissorMode(static_cast<int>(viewport.x), static_cast<int>(viewport.y),
                   static_cast<int>(viewport.width),
                   static_cast<int>(viewport.height));
  BeginMode2D(WorldRenderer::ToRaylibCamera(vt));

  WorldRenderer::DrawMapLayers(map, project.tiles, assets, vt, false, false,
                               animClock);

  for (const auto &ent : map.entities) {
    if (ent.type == "enemy") {
      continue;
    }
    if (ent.type == "door" && !ent.requiredSwitch.empty() &&
        eventSystem.GetSwitch(ent.requiredSwitch)) {
      continue;
    }
    if (ent.type == "chest" &&
        openedChests.find(ent.id) != openedChests.end()) {
      continue;
    }
    WorldRenderer::DrawEntityPlacement(ent, map.tileSize, assets, false,
                                       animClock);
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
    proxy.anim = re.anim;
    WorldRenderer::DrawEntityPlacement(proxy, map.tileSize, assets, false,
                                       animClock, re.facing, true);
  }

  WorldRenderer::DrawPlayerSprite(player.GetX(), player.GetY(), map.tileSize,
                                  project.hero, assets, animClock, playerFacing,
                                  playerMoveAnimTimer > 0.0f);

  WorldRenderer::DrawMapLayers(map, project.tiles, assets, vt, true, false,
                               animClock);

  EndMode2D();
  EndScissorMode();
  DrawRectangleRoundedLinesEx(viewport, 0.01f, 4, 1.5f, theme::Bronze);

  const Rectangle sidePanel{static_cast<float>(screenW - 308), 44.0f, 294.0f,
                            static_cast<float>(screenH - 172)};
  ui::DrawPanel(sidePanel, player.GetName().c_str());

  int py = static_cast<int>(sidePanel.y + 36);
  const int sx = static_cast<int>(sidePanel.x + 14);
  const Stats &st = player.GetStats();
  DrawText(TextFormat("Level %d   |   XP: %d / %d", player.GetLevel(),
                      player.GetExperience(),
                      player.GetExperienceToNextLevel()),
           sx, py, 14, theme::Parchment);
  py += 22;

  const float barW = sidePanel.width - 28.0f;
  const float hpFrac = static_cast<float>(st.health) /
                       static_cast<float>(std::max(1, st.maxHealth));
  DrawRectangleRounded(
      {static_cast<float>(sx), static_cast<float>(py), barW, 18.0f}, 0.2f, 4,
      theme::InputBg);
  DrawRectangleRounded(
      {static_cast<float>(sx), static_cast<float>(py), barW * hpFrac, 18.0f},
      0.2f, 4, theme::ForestGreen);
  DrawText(TextFormat("HP %d/%d", st.health, st.maxHealth), sx + 6, py + 2, 13,
           WHITE);
  py += 24;

  const float mpFrac =
      static_cast<float>(st.mana) / static_cast<float>(std::max(1, st.maxMana));
  DrawRectangleRounded(
      {static_cast<float>(sx), static_cast<float>(py), barW, 16.0f}, 0.2f, 4,
      theme::InputBg);
  DrawRectangleRounded(
      {static_cast<float>(sx), static_cast<float>(py), barW * mpFrac, 16.0f},
      0.2f, 4, theme::ManaBlue);
  DrawText(TextFormat("MP %d/%d", st.mana, st.maxMana), sx + 6, py + 1, 13,
           WHITE);
  py += 24;

  DrawText(TextFormat("ATK: %d   DEF: %d   SPD: %d", GetEffectiveAttack(),
                      GetEffectiveDefense(), st.speed),
           sx, py, 14, theme::Gold);
  py += 22;
  DrawText(TextFormat("Wpn: %s", player.GetWeaponId().empty()
                                     ? "(none)"
                                     : player.GetWeaponId().c_str()),
           sx, py, 13, theme::ParchmentMuted);
  py += 17;
  DrawText(TextFormat("Arm: %s", player.GetArmorId().empty()
                                     ? "(none)"
                                     : player.GetArmorId().c_str()),
           sx, py, 13, theme::ParchmentMuted);
  py += 24;

  DrawLine(sx, py, sx + static_cast<int>(barW), py, theme::Border);
  py += 10;

  if (questLogOpen) {
    DrawText("Quest Journal [Q]", sx, py, 15, theme::Gold);
    py += 22;
    for (const auto &qId : project.questOrder) {
      if (py + 22 > screenH - 135) {
        break;
      }
      const auto &q = project.quests.at(qId);
      const QuestStatus stQ = questSystem.GetStatus(qId);
      const char *tag = stQ == QuestStatus::Completed ? "[DONE]"
                        : stQ == QuestStatus::Active  ? "[ACTIVE]"
                                                      : "[NEW]";
      Color c = stQ == QuestStatus::Completed ? theme::ForestGreen
                : stQ == QuestStatus::Active  ? theme::Gold
                                              : theme::ParchmentMuted;
      DrawText(TextFormat("%s %s", tag, q.name.c_str()), sx, py, 13, c);
      py += 18;
      if (stQ == QuestStatus::Active) {
        const auto *prog = questSystem.GetProgress(qId);
        for (std::size_t i = 0; i < q.objectives.size(); i++) {
          int cur = (prog && i < prog->objectiveCounts.size())
                        ? prog->objectiveCounts[i]
                        : 0;
          if (q.objectives[i].type == "collect") {
            cur = std::min(q.objectives[i].requiredCount,
                           player.GetInventory().GetQuantity(
                               q.objectives[i].targetId));
          }
          DrawText(TextFormat(" - %s (%d/%d)",
                              q.objectives[i].description.c_str(), cur,
                              q.objectives[i].requiredCount),
                   sx, py, 12, theme::Parchment);
          py += 15;
        }
      }
    }
  }

  const Rectangle logBox{14.0f, static_cast<float>(screenH - 118),
                         static_cast<float>(screenW - 28), 106.0f};
  DrawRectangleRounded(logBox, 0.04f, 4, theme::PanelBg);
  DrawRectangleRoundedLinesEx(logBox, 0.04f, 4, 1.0f, theme::Bronze);
  DrawText("[WASD/Arrows] Move  |  [E] Interact  |  [Space] Battle/Next  |  [I] Bag/Gear  |  [Q] Quests  |  [ESC] Pause",
           28, screenH - 110, 13, theme::Gold);

  int ly = screenH - 88;
  for (const auto &line : worldLog) {
    DrawText(line.c_str(), 28, ly, 13, theme::Parchment);
    ly += 15;
  }

  if (gameWon && !dialogueOpen) {
    ui::DrawShadowedBox({36.0f, 58.0f, 480.0f, 44.0f}, theme::ForestGreen,
                        theme::Gold, 0.2f);
    DrawText("THE FORGOTTEN REALM SAVED! (Main Quest Complete)", 54, 72, 15,
             theme::Gold);
  }
}

void GameRuntime::RenderBattle() {
  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  const float shakeX =
      screenShakeTimer > 0.0f ? std::sin(animClock * 65.0f) * 6.0f : 0.0f;
  const float shakeY =
      screenShakeTimer > 0.0f ? std::cos(animClock * 50.0f) * 4.0f : 0.0f;

  // Arena backdrop
  const float arenaH = static_cast<float>(sh - 216);
  const MapDefinition &map = project.maps.at(currentMapId);
  const std::string bgPath = !map.battleBackgroundPath.empty()
                                 ? map.battleBackgroundPath
                                 : "assets/ui/bg_forest.png";
  const Texture2D *bgTex = assets.GetTexture(bgPath);
  if (bgTex != nullptr) {
    DrawTexturePro(*bgTex,
                   {0, 0, static_cast<float>(bgTex->width),
                    static_cast<float>(bgTex->height)},
                   {shakeX, shakeY, static_cast<float>(sw), arenaH}, {0, 0},
                   0, WHITE);
    DrawRectangle(0, 0, sw, static_cast<int>(arenaH), Color{18, 12, 10, 65});
  } else {
    DrawRectangleGradientV(0, 0, sw, static_cast<int>(arenaH),
                           Color{28, 20, 18, 255}, Color{46, 33, 25, 255});
  }

  DrawRectangle(0, sh - 216, sw, 216, theme::PanelBg);
  DrawLine(0, sh - 216, sw, sh - 216, theme::Bronze);

  // Turn Order Strip
  DrawRectangle(14, 10, sw - 28, 34, Color{24, 18, 15, 230});
  DrawRectangleLines(14, 10, sw - 28, 34, theme::Bronze);
  DrawText(TextFormat("Turn %d  |  Order:", battle.GetTurnNumber()), 26, 19, 15,
           theme::Gold);
  const auto &order = battle.GetTurnOrder();
  const auto &enemies = battle.GetEnemyCombatants();
  float ox = 176.0f;
  for (int i = 0; i < static_cast<int>(order.size()); i++) {
    const int id = order[i];
    const char *nm = (id == 0) ? battle.GetPlayerCombatant().name.c_str()
                               : enemies[id - 1].name.c_str();
    const bool active = (i == battle.GetCurrentTurnPointer());
    DrawRectangleRounded({ox, 15.0f, 120.0f, 24.0f}, 0.2f, 4,
                         active ? theme::SurfaceActive : theme::Surface);
    DrawText(nm, static_cast<int>(ox + 8), 20, 12,
             active ? theme::Gold : theme::ParchmentMuted);
    ox += 126.0f;
  }

  const float animProgress =
      battleStateTotal > 0.01f
          ? std::clamp(1.0f - (battleStateTimer / battleStateTotal), 0.0f, 1.0f)
          : 0.0f;
  const float arenaGroundY = arenaH * 0.80f + shakeY;

  // Player Hero Combatant (Left)
  const auto &pUnit = battle.GetPlayerCombatant();
  float heroCenterX = static_cast<float>(sw) * 0.24f + shakeX;
  SpriteRect heroSrc = WorldRenderer::ComputeAnimatedRect(
      pUnit.battleRect, pUnit.battleAnimSet.idle, animClock);
  Color heroTint = WHITE;

  if (battleAnimState == BattleAnimState::Attacking &&
      pendingTurnRes.actorIsPlayer) {
    const float reach = pendingTurnRes.isMagical ? 26.0f : 92.0f;
    heroCenterX += std::sin(animProgress * 3.14159f) * reach;
    const int row = pendingTurnRes.isMagical ? pUnit.battleAnimSet.castRow
                                             : pUnit.battleAnimSet.attackRow;
    const int col = pendingTurnRes.isMagical ? pUnit.battleAnimSet.castCol
                                             : pUnit.battleAnimSet.attackCol;
    const int fcnt = pendingTurnRes.isMagical
                         ? pUnit.battleAnimSet.castFrames
                         : pUnit.battleAnimSet.attackFrames;
    heroSrc = ComputeBattleRowFrame(pUnit.battleRect, pUnit.battleAnimSet, row,
                                    col, fcnt, animProgress);
  } else if (battleAnimState == BattleAnimState::TakingDamage &&
             !pendingTurnRes.actorIsPlayer && !pendingTurnRes.lastMissed) {
    heroCenterX -= std::sin(animProgress * 3.14159f) * 16.0f;
    heroSrc = ComputeBattleRowFrame(
        pUnit.battleRect, pUnit.battleAnimSet, pUnit.battleAnimSet.hurtRow,
        pUnit.battleAnimSet.hurtCol, pUnit.battleAnimSet.hurtFrames,
        animProgress);
    heroTint = Color{255, 130, 130, 255};
  } else if (pUnit.isDefending) {
    heroSrc = ComputeBattleRowFrame(
        pUnit.battleRect, pUnit.battleAnimSet, pUnit.battleAnimSet.guardRow,
        pUnit.battleAnimSet.guardCol, pUnit.battleAnimSet.guardFrames, 0.5f);
  }

  DrawAspectSprite(assets, pUnit.battleSpritePath, heroSrc, heroCenterX,
                   arenaGroundY, 1.25f, theme::ManaBlue, heroTint,
                   pUnit.battleAnimSet.flipFacing);

  auto wasEnemyHit = [&](int idx, bool onlyFatal) {
    if (!pendingTurnRes.actorIsPlayer) {
      return false;
    }
    if (!pendingTurnRes.hits.empty()) {
      for (const auto &h : pendingTurnRes.hits) {
        if (h.targetIndex == idx && !h.miss && (!onlyFatal || h.defeated)) {
          return true;
        }
      }
      return false;
    }
    return pendingTurnRes.targetIndex == idx && !pendingTurnRes.lastMissed &&
           (!onlyFatal || pendingTurnRes.targetDefeated);
  };

  // Enemies (Right)
  for (int i = 0; i < static_cast<int>(enemies.size()); i++) {
    const auto &en = enemies[i];
    const bool dyingHere =
        (battleAnimState == BattleAnimState::EnemyDefeated &&
         wasEnemyHit(i, true));
    if (!en.IsAlive() && !dyingHere) {
      continue;
    }

    float ex = static_cast<float>(sw) * 0.64f + static_cast<float>(i) * 165.0f +
               shakeX;
    const float ey = arenaGroundY - static_cast<float>(i % 2) * 28.0f;

    SpriteRect eSrc = WorldRenderer::ComputeAnimatedRect(
        en.battleRect, en.battleAnimSet.idle, animClock);
    Color eTint = WHITE;

    if (battleAnimState == BattleAnimState::Attacking &&
        !pendingTurnRes.actorIsPlayer && pendingTurnRes.actorEnemyIndex == i) {
      const float reach = pendingTurnRes.isMagical ? 26.0f : 92.0f;
      ex -= std::sin(animProgress * 3.14159f) * reach;
      const int row = pendingTurnRes.isMagical ? en.battleAnimSet.castRow
                                               : en.battleAnimSet.attackRow;
      const int col = pendingTurnRes.isMagical ? en.battleAnimSet.castCol
                                               : en.battleAnimSet.attackCol;
      const int fcnt = pendingTurnRes.isMagical ? en.battleAnimSet.castFrames
                                                : en.battleAnimSet.attackFrames;
      eSrc = ComputeBattleRowFrame(en.battleRect, en.battleAnimSet, row, col,
                                   fcnt, animProgress);
    } else if (battleAnimState == BattleAnimState::TakingDamage &&
               wasEnemyHit(i, false)) {
      ex += std::sin(animProgress * 3.14159f) * 16.0f;
      eSrc = ComputeBattleRowFrame(
          en.battleRect, en.battleAnimSet, en.battleAnimSet.hurtRow,
          en.battleAnimSet.hurtCol, en.battleAnimSet.hurtFrames, animProgress);
      eTint = Color{255, 130, 130, 255};
    } else if (dyingHere) {
      eSrc = ComputeBattleRowFrame(en.battleRect, en.battleAnimSet,
                                   en.battleAnimSet.defeatRow,
                                   en.battleAnimSet.defeatCol,
                                   en.battleAnimSet.defeatFrames, animProgress);
      eTint = Color{255, 255, 255,
                    static_cast<unsigned char>((1.0f - animProgress) * 220.0f)};
    }

    const float scale = en.battleScale > 0.1f ? en.battleScale : 1.0f;
    DrawAspectSprite(assets, en.battleSpritePath, eSrc, ex, ey, scale,
                     theme::Crimson, eTint, en.battleAnimSet.flipFacing);

    const float spriteH = static_cast<float>(en.battleRect.height) * scale;
    const float barX = ex - 70.0f;
    const float barY = ey + 6.0f;

    if (i == battleTargetIdx && en.IsAlive()) {
      DrawTriangle({ex, ey - spriteH - 16.0f}, {ex - 8.0f, ey - spriteH - 28.0f},
                   {ex + 8.0f, ey - spriteH - 28.0f}, theme::Gold);
    }

    DrawText(en.name.c_str(), static_cast<int>(barX),
             static_cast<int>(ey - spriteH - 20.0f), 15, theme::Parchment);
    const float frac =
        static_cast<float>(en.stats.health) /
        static_cast<float>(std::max(1, en.stats.maxHealth));
    DrawRectangleRounded({barX, barY, 140.0f, 14.0f}, 0.2f, 4, theme::InputBg);
    DrawRectangleRounded({barX, barY, 140.0f * frac, 14.0f}, 0.2f, 4,
                         theme::Crimson);
    DrawText(TextFormat("%d/%d", en.stats.health, en.stats.maxHealth),
             static_cast<int>(barX + 6), static_cast<int>(barY), 12, WHITE);

    if (en.bossTelegraphing) {
      DrawText("! TELEGRAPHING ASHEN NOVA !", static_cast<int>(barX - 24),
               static_cast<int>(ey - spriteH - 42.0f), 14, ORANGE);
    }

    float sx = barX;
    for (const auto &st : en.statuses) {
      DrawText(st.type.c_str(), static_cast<int>(sx),
               static_cast<int>(barY + 16.0f), 12, theme::Gold);
      sx += 54.0f;
    }
  }

  // Active Elemental FX
  for (const auto &fx : activeFx) {
    const float prog = std::clamp(fx.elapsed / fx.duration, 0.0f, 0.99f);
    const int frame = static_cast<int>(prog * static_cast<float>(fx.frameCount));
    const float w = static_cast<float>(fx.frameWidth) * 1.4f;
    const float h = static_cast<float>(fx.frameHeight) * 1.4f;
    WorldRenderer::DrawSpriteRegion(
        assets, fx.spritePath,
        {frame * fx.frameWidth, 0, fx.frameWidth, fx.frameHeight},
        {fx.centerX - w * 0.5f, fx.centerY - h * 0.5f, w, h},
        Color{255, 255, 255, 0}, fx.tint);
  }

  // Floating Damage Popups
  for (const auto &pop : popups) {
    DrawText(pop.text.c_str(), static_cast<int>(pop.x + 1),
             static_cast<int>(pop.y + 1), 20, BLACK);
    DrawText(pop.text.c_str(), static_cast<int>(pop.x), static_cast<int>(pop.y),
             20, pop.color);
  }

  // Intro Banner
  if (battleAnimState == BattleAnimState::BattleStart) {
    ui::DrawShadowedBox(
        {static_cast<float>(sw) * 0.5f - 230.0f, 64.0f, 460.0f, 46.0f},
        hasBossInBattle ? theme::Crimson : theme::PanelHeader, theme::Gold,
        0.15f);
    const int tw = MeasureText(battleBannerText.c_str(), 18);
    DrawText(battleBannerText.c_str(), (sw - tw) / 2, 78, 18, theme::Gold);
  }

  // Bottom Battle Command & Status Deck
  const Rectangle menuPanel{14.0f, static_cast<float>(sh - 204), 310.0f, 192.0f};
  ui::DrawPanel(menuPanel, "Battle Actions");

  if (battleAnimState == BattleAnimState::BattleEnd ||
      battle.GetOutcome() != BattleOutcome::Ongoing) {
    const char *resText =
        battle.GetOutcome() == BattleOutcome::Victory
            ? "VICTORY! Press [Space/Enter]"
            : (battle.GetOutcome() == BattleOutcome::Defeat
                   ? "DEFEATED... Press [Space/Enter]"
                   : "ESCAPED! Press [Space/Enter]");
    DrawText(resText, static_cast<int>(menuPanel.x + 18),
             static_cast<int>(menuPanel.y + 70), 16, theme::Gold);
  } else if (battleAnimState != BattleAnimState::SelectingAction) {
    DrawText(battle.IsPlayerTurn() ? "Executing action..." : "Enemy turn...",
             static_cast<int>(menuPanel.x + 18),
             static_cast<int>(menuPanel.y + 76), 16, theme::ParchmentMuted);
  } else if (battleSub == BattleMenuSub::Root) {
    const char *cmds[5] = {"Attack (+3 MP)", "Skill", "Item",
                           "Defend (+10 MP)", "Flee"};
    for (int i = 0; i < 5; i++) {
      ui::Button({menuPanel.x + 14.0f,
                  menuPanel.y + 34.0f + static_cast<float>(i) * 30.0f,
                  menuPanel.width - 28.0f, 25.0f},
                 cmds[i], battleRootCursor == i);
    }
  } else if (battleSub == BattleMenuSub::SkillSelect) {
    const auto &skIds = project.hero.skillIds;
    for (int i = 0; i < static_cast<int>(skIds.size()) && i < 5; i++) {
      auto it = project.skills.find(skIds[i]);
      const char *lbl =
          it != project.skills.end()
              ? TextFormat("%s (%d MP)", it->second.name.c_str(),
                           it->second.manaCost)
              : skIds[i].c_str();
      ui::Button({menuPanel.x + 14.0f,
                  menuPanel.y + 34.0f + static_cast<float>(i) * 30.0f,
                  menuPanel.width - 28.0f, 25.0f},
                 lbl, battleSubCursor == i);
    }
    DrawText("[ESC] Back", static_cast<int>(menuPanel.x + 14),
             static_cast<int>(menuPanel.y + 174), 12, theme::ParchmentMuted);
  } else if (battleSub == BattleMenuSub::ItemSelect) {
    const auto consumables = GetBattleConsumables();
    if (consumables.empty()) {
      DrawText("No battle consumables left.",
               static_cast<int>(menuPanel.x + 16),
               static_cast<int>(menuPanel.y + 68), 14, theme::ParchmentMuted);
    } else {
      const int startIdx = std::max(0, battleSubCursor - 4);
      for (int row = 0;
           row < 5 && startIdx + row < static_cast<int>(consumables.size());
           row++) {
        const auto &en = consumables[startIdx + row];
        auto it = project.items.find(en.itemId);
        const char *lbl =
            TextFormat("%s x%d",
                       it != project.items.end() ? it->second.name.c_str()
                                                 : en.itemId.c_str(),
                       en.quantity);
        ui::Button({menuPanel.x + 14.0f,
                    menuPanel.y + 34.0f + static_cast<float>(row) * 30.0f,
                    menuPanel.width - 28.0f, 25.0f},
                   lbl, battleSubCursor == startIdx + row);
      }
    }
    DrawText("[ESC] Back", static_cast<int>(menuPanel.x + 14),
             static_cast<int>(menuPanel.y + 174), 12, theme::ParchmentMuted);
  }

  // Hero Portrait + Battle Log + Skill Info
  const Rectangle logPanel{336.0f, static_cast<float>(sh - 204),
                           static_cast<float>(sw - 350), 192.0f};
  ui::DrawPanel(logPanel, "Hero Status & Combat Log");

  float infoX = logPanel.x + 14.0f;
  const Texture2D *por = assets.GetTexture(project.hero.portraitPath);
  if (por != nullptr) {
    Rectangle pr{logPanel.x + 12.0f, logPanel.y + 36.0f, 64.0f, 64.0f};
    DrawTexturePro(*por,
                   {0, 0, static_cast<float>(por->width),
                    static_cast<float>(por->height)},
                   pr, {0, 0}, 0, WHITE);
    DrawRectangleLinesEx(pr, 1.5f, theme::Bronze);
    infoX = logPanel.x + 88.0f;
  }

  DrawText(TextFormat("%s   HP: %d/%d   MP: %d/%d   ATK: %d   DEF: %d",
                      pUnit.name.c_str(), pUnit.stats.health,
                      pUnit.stats.maxHealth, pUnit.stats.mana,
                      pUnit.stats.maxMana, pUnit.stats.attack,
                      pUnit.stats.defense),
           static_cast<int>(infoX), static_cast<int>(logPanel.y + 36), 15,
           theme::Gold);

  // Show selected skill or consumable description
  if (battleSub == BattleMenuSub::SkillSelect &&
      battleSubCursor < static_cast<int>(project.hero.skillIds.size())) {
    auto skIt = project.skills.find(project.hero.skillIds[battleSubCursor]);
    if (skIt != project.skills.end()) {
      DrawText(TextFormat("[%s | %s | Cost: %d MP] %s",
                          skIt->second.element.c_str(),
                          skIt->second.target.c_str(), skIt->second.manaCost,
                          skIt->second.description.c_str()),
               static_cast<int>(infoX), static_cast<int>(logPanel.y + 58), 13,
               SKYBLUE);
    }
  } else if (battleSub == BattleMenuSub::ItemSelect) {
    const auto consumables = GetBattleConsumables();
    if (!consumables.empty() &&
        battleSubCursor < static_cast<int>(consumables.size())) {
      auto it = project.items.find(consumables[battleSubCursor].itemId);
      if (it != project.items.end()) {
        DrawText(TextFormat("[%s] %s", it->second.name.c_str(),
                            it->second.description.c_str()),
                 static_cast<int>(infoX), static_cast<int>(logPanel.y + 58),
                 13, SKYBLUE);
      }
    }
  } else if (!pUnit.statuses.empty()) {
    std::string stLine = "Hero Status:";
    for (const auto &s : pUnit.statuses) {
      stLine += " [" + s.type + " " + std::to_string(s.remainingTurns) + "t]";
    }
    DrawText(stLine.c_str(), static_cast<int>(infoX),
             static_cast<int>(logPanel.y + 58), 13, ORANGE);
  }

  int ly = static_cast<int>(logPanel.y + 84);
  for (const auto &line : battleLog) {
    DrawText(line.c_str(), static_cast<int>(infoX), ly, 13, theme::Parchment);
    ly += 20;
  }
}

void GameRuntime::RenderDialogueOverlay() {
  if (dialogueIndex >= activeDialogue.lines.size()) {
    return;
  }
  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  const Rectangle box{32.0f, static_cast<float>(sh - 280),
                      static_cast<float>(sw - 350), 148.0f};
  ui::DrawShadowedBox(box, theme::PanelBg, theme::Bronze, 0.04f);

  const auto &line = activeDialogue.lines[dialogueIndex];
  float textStartX = box.x + 18.0f;
  if (!line.portraitPath.empty()) {
    const Texture2D *por = assets.GetTexture(line.portraitPath);
    if (por != nullptr) {
      Rectangle pRect{box.x + 14.0f, box.y + 16.0f, 88.0f, 88.0f};
      DrawTexturePro(*por,
                     {0, 0, static_cast<float>(por->width),
                      static_cast<float>(por->height)},
                     pRect, {0, 0}, 0, WHITE);
      DrawRectangleLinesEx(pRect, 1.5f, theme::Bronze);
      textStartX = box.x + 116.0f;
    }
  }

  DrawText(line.speaker.c_str(), static_cast<int>(textStartX),
           static_cast<int>(box.y + 14), 18, theme::Gold);
  const std::size_t shownCount =
      std::min(line.text.size(), static_cast<std::size_t>(typewriterChars));
  const std::string shown = line.text.substr(0, shownCount);
  DrawText(shown.c_str(), static_cast<int>(textStartX),
           static_cast<int>(box.y + 44), 16, theme::Parchment);

  if (dialogueIndex + 1 >= activeDialogue.lines.size() &&
      !activeDialogue.choices.empty() && shownCount >= line.text.size()) {
    float cy = box.y + 78.0f;
    int visIdx = 0;
    for (const auto &c : activeDialogue.choices) {
      if (!c.requiredSwitch.empty() &&
          !eventSystem.GetSwitch(c.requiredSwitch)) {
        continue;
      }
      const bool sel = (visIdx == selectedChoiceIdx);
      DrawText(TextFormat("%s %s", sel ? ">" : " ", c.text.c_str()),
               static_cast<int>(textStartX), static_cast<int>(cy), 15,
               sel ? theme::Gold : theme::ParchmentMuted);
      cy += 20.0f;
      visIdx++;
    }
  } else {
    DrawText("[Space / E] Continue", static_cast<int>(box.x + box.width - 175),
             static_cast<int>(box.y + box.height - 24), 13,
             theme::ParchmentMuted);
  }
}

void GameRuntime::RenderInventoryOverlay() {
  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  const Rectangle box{static_cast<float>(sw) * 0.5f - 250.0f,
                      static_cast<float>(sh) * 0.5f - 180.0f, 500.0f, 360.0f};
  ui::DrawShadowedBox(box, theme::PanelBg, theme::Bronze, 0.03f);
  DrawText("Inventory & Equipment [I to close]", static_cast<int>(box.x + 18),
           static_cast<int>(box.y + 14), 18, theme::Gold);

  const auto &entries = player.GetInventory().GetEntries();
  if (entries.empty()) {
    DrawText("Inventory is empty.", static_cast<int>(box.x + 22),
             static_cast<int>(box.y + 56), 16, theme::ParchmentMuted);
    return;
  }

  int iy = static_cast<int>(box.y + 52);
  for (int i = 0; i < static_cast<int>(entries.size()) && i < 9; i++) {
    const auto &entry = entries[i];
    auto it = project.items.find(entry.itemId);
    const std::string name =
        it != project.items.end() ? it->second.name : entry.itemId;
    const std::string desc =
        it != project.items.end() ? it->second.description : "";
    const bool sel = (i == selectedInventoryIdx);
    if (sel) {
      DrawRectangleRounded({box.x + 12.0f, static_cast<float>(iy - 2),
                            box.width - 24.0f, 26.0f},
                           0.15f, 4, theme::SurfaceActive);
    }
    DrawText(TextFormat("%s x%d", name.c_str(), entry.quantity),
             static_cast<int>(box.x + 22), iy + 2, 15,
             sel ? theme::Gold : theme::Parchment);
    DrawText(desc.c_str(), static_cast<int>(box.x + 230), iy + 4, 13,
             theme::ParchmentMuted);
    iy += 30;
  }
  DrawText("[Up/Down] Select   [U / Enter] Use or Equip",
           static_cast<int>(box.x + 18),
           static_cast<int>(box.y + box.height - 28), 14, theme::Gold);
}

void GameRuntime::RenderPauseOverlay(bool canReturnToEditor) {
  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  DrawRectangle(0, 0, sw, sh, Color{10, 7, 5, 165});
  const Rectangle box{static_cast<float>(sw) * 0.5f - 150.0f,
                      static_cast<float>(sh) * 0.5f - 120.0f, 300.0f, 240.0f};
  ui::DrawShadowedBox(box, theme::PanelBg, theme::Bronze, 0.04f);
  DrawText("Game Paused", static_cast<int>(box.x + 90),
           static_cast<int>(box.y + 18), 18, theme::Gold);

  const char *opts[4] = {"Resume", "Save Game (Slot 1)", "Load Game (Slot 1)",
                         canReturnToEditor ? "Return to Editor [F5]"
                                           : "Close Menu"};
  for (int i = 0; i < 4; i++) {
    ui::Button({box.x + 24.0f, box.y + 56.0f + static_cast<float>(i) * 40.0f,
                box.width - 48.0f, 32.0f},
               opts[i], pauseCursor == i);
  }
}
