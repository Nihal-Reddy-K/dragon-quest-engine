#pragma once

#include "Enemy.hpp"
#include "Player.hpp"
#include "World.hpp"
#include "combat/BattleSystem.hpp"
#include "data/Definitions.hpp"
#include "data/ProjectLoader.hpp"
#include "editor/ViewportTransform.hpp"
#include "gameplay/EventSystem.hpp"
#include "gameplay/QuestSystem.hpp"
#include "rendering/AssetManager.hpp"
#include "rendering/WorldRenderer.hpp"
#include "runtime/SaveManager.hpp"
#include <string>
#include <unordered_set>
#include <vector>

struct RuntimeEnemyInstance {
  std::string entityId;
  Enemy enemy;
  std::string spritePath;
  SpriteRect sourceRect;
  AnimationSpec anim;
  std::string movement;
  std::vector<std::string> encounterEnemies;
  FacingDir facing = FacingDir::Down;
};

struct FloatingPopup {
  std::string text;
  Color color;
  float timer = 1.0f;
  float x = 0.0f;
  float y = 0.0f;
};

struct ActiveBattleFx {
  std::string spritePath;
  int frameWidth = 96;
  int frameHeight = 100;
  int frameCount = 6;
  float duration = 0.4f;
  float elapsed = 0.0f;
  float centerX = 0.0f;
  float centerY = 0.0f;
  Color tint = WHITE;
};

enum class RuntimeScreen { Overworld, Battle };
enum class BattleMenuSub { Root, SkillSelect, ItemSelect };
enum class BattleAnimState {
  BattleStart,
  TurnStart,
  SelectingAction,
  Attacking,
  TakingDamage,
  ApplyingStatus,
  EnemyDefeated,
  BattleEnd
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
  void HandleMovement(float dt);
  void HandleInteraction();
  void CheckEnemyEncounterInput();
  void StartEncounterWith(RuntimeEnemyInstance *enemyInst,
                          const std::vector<std::string> &overrideEnemyIds);
  void BeginTurnResolution(const BattleTurnResult &res);
  void SpawnElementalFx(const std::string &element, const std::string &kind,
                        float cx, float cy);
  void TriggerAttackImpact();
  std::vector<InventoryEntry> GetBattleConsumables() const;
  void UpdateBattle(float dt);
  void HandleInventoryInput();
  void UpdateWanderingEntities(float dt);
  void TriggerTileEvents(int x, int y, const std::string &triggerType);
  void ApplyEventOutcome(const EventOutcome &outcome);
  void StartDialogue(const std::string &dialogueId);
  void AdvanceOrPickDialogue();
  void PushLog(const std::string &msg);

  bool SaveCurrentSlot();
  bool LoadCurrentSlot();
  std::string GetSaveSlotPath() const;

  int GetEffectiveAttack() const;
  int GetEffectiveDefense() const;
  bool IsTileBlockedByEntity(int x, int y) const;
  const MapEntityPlacement *FindAdjacentEntity() const;
  RuntimeEnemyInstance *FindAdjacentEnemy();

  void RenderOverworld(bool canReturnToEditor);
  void RenderBattle();
  void RenderDialogueOverlay();
  void RenderInventoryOverlay();
  void RenderPauseOverlay(bool canReturnToEditor);

  ProjectDefinition project;
  bool loaded = false;
  RuntimeScreen screen = RuntimeScreen::Overworld;
  std::string currentMapId;
  World world;
  Player player{2, 2};
  FacingDir playerFacing = FacingDir::Down;
  float playerMoveAnimTimer = 0.0f;
  float animClock = 0.0f;

  std::vector<RuntimeEnemyInstance> activeEnemies;
  std::unordered_set<std::string> defeatedEnemies;
  std::unordered_set<std::string> openedChests;

  QuestSystem questSystem;
  EventSystem eventSystem;
  AssetManager assets;

  // Battle presentation state machine
  BattleSystem battle;
  BattleAnimState battleAnimState = BattleAnimState::BattleStart;
  float battleStateTimer = 0.0f;
  float battleStateTotal = 0.4f;
  BattleTurnResult pendingTurnRes;
  bool battleImpactTriggered = false;
  bool hasBossInBattle = false;
  std::string battleBannerText;
  std::string activeBattleEntityId;
  BattleMenuSub battleSub = BattleMenuSub::Root;
  int battleRootCursor = 0;
  int battleSubCursor = 0;
  int battleTargetIdx = 0;
  float screenShakeTimer = 0.0f;
  std::vector<ActiveBattleFx> activeFx;
  std::vector<std::string> battleLog;
  std::vector<FloatingPopup> popups;

  // Dialogue state
  bool dialogueOpen = false;
  DialogueDefinition activeDialogue;
  std::size_t dialogueIndex = 0;
  float typewriterChars = 0.0f;
  int selectedChoiceIdx = 0;

  // UI overlays
  bool inventoryOpen = false;
  int selectedInventoryIdx = 0;
  bool questLogOpen = true;
  bool pauseOpen = false;
  int pauseCursor = 0;
  bool gameWon = false;

  float wanderTimer = 0.0f;
  std::vector<std::string> worldLog;
};
