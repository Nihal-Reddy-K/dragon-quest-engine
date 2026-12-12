#pragma once

#include "Enemy.hpp"
#include "Player.hpp"
#include "World.hpp"
#include "data/Definitions.hpp"
#include "data/ProjectLoader.hpp"
#include "gameplay/EventSystem.hpp"
#include "gameplay/QuestSystem.hpp"
#include "rendering/AssetManager.hpp"
#include "rendering/WorldRenderer.hpp"
#include <string>
#include <unordered_set>
#include <vector>

struct RuntimeEnemyInstance {
  std::string entityId;
  Enemy enemy;
  std::string spritePath;
  SpriteRect sourceRect;
  std::string movement;
};

class GameRuntime {
public:
  bool LoadProjectFromDir(const std::string &projectDir,
                          std::vector<std::string> &errorsOut);
  bool LoadProject(const ProjectDefinition &projectDef,
                   std::vector<std::string> &errorsOut);

  void Update(bool canReturnToEditor, bool &returnToEditorOut);
  void Render(bool canReturnToEditor);
  void Unload();

  bool IsLoaded() const;

private:
  void EnterMap(const std::string &mapId, int spawnX, int spawnY);
  void HandleMovement();
  void HandleInteraction();
  void HandleCombat();
  void HandleInventoryInput();
  void UpdateWanderingEntities(float dt);
  void TriggerTileEvents(int x, int y, const std::string &triggerType);
  void ApplyEventOutcome(const EventOutcome &outcome);
  void StartDialogue(const std::string &dialogueId);
  void AdvanceDialogue();
  void PushLog(const std::string &msg);

  int GetEffectiveAttack() const;
  int GetEffectiveDefense() const;
  bool IsTileBlockedByEntity(int x, int y) const;
  const MapEntityPlacement *FindAdjacentEntity() const;
  RuntimeEnemyInstance *FindAdjacentEnemy();

  ProjectDefinition project;
  bool loaded = false;
  std::string currentMapId;
  World world;
  Player player{2, 2};
  std::vector<RuntimeEnemyInstance> activeEnemies;
  std::unordered_set<std::string> defeatedEnemies;
  std::unordered_set<std::string> openedChests;

  QuestSystem questSystem;
  EventSystem eventSystem;
  AssetManager assets;

  // Dialogue state
  bool dialogueOpen = false;
  std::vector<DialogueLine> activeDialogueLines;
  std::size_t dialogueIndex = 0;

  // UI overlays
  bool inventoryOpen = false;
  int selectedInventoryIdx = 0;
  bool questLogOpen = true;
  bool gameWon = false;

  float wanderTimer = 0.0f;
  std::vector<std::string> combatLog;
};
