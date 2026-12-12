#pragma once

#include "Player.hpp"
#include "data/Definitions.hpp"
#include <string>
#include <unordered_map>
#include <vector>

struct ActiveStatus {
  std::string type; // poison, burn, stun, bleed, def_down, atk_up, regen
  int remainingTurns = 1;
  int magnitude = 4;
};

struct BattleCombatant {
  std::string id;
  std::string templateId;
  std::string name;
  bool isPlayer = false;
  Stats stats;
  int experienceReward = 0;
  std::string aiProfile = "aggressive";
  std::vector<std::string> skillIds;
  std::unordered_map<std::string, int> cooldowns;
  std::unordered_map<std::string, int> elementalModifiers;
  int bossPhaseThreshold = 50;
  std::string bossPhaseSkillId;
  bool phase2Triggered = false;
  bool isDefending = false;
  bool bossTelegraphing = false;
  std::string telegraphedSkillId;
  std::vector<ActiveStatus> statuses;

  // Visual presentation hints (read by runtime UI)
  std::string battleSpritePath;
  SpriteRect battleRect;
  AnimationSpec battleAnim;
  BattleAnimSet battleAnimSet;
  float battleScale = 1.0f;
  float hurtFlashTimer = 0.0f;

  bool IsAlive() const { return stats.health > 0; }
};

struct BattleHitDetail {
  int targetIndex = -1;
  int damage = 0;
  bool crit = false;
  bool miss = false;
  bool defeated = false;
  bool statusApplied = false;
  std::string effectivenessTag;
};

struct BattleTurnResult {
  std::vector<std::string> messages;
  bool actorIsPlayer = true;
  int actorEnemyIndex = -1;
  std::string actionKind = "attack"; // attack, skill, heal, defend, telegraph, status, flee
  bool isMagical = false;
  std::string element = "physical";
  std::string effectivenessTag; // WEAK!, RESIST, or empty
  int lastDamageDealt = 0;
  int manaGained = 0;
  bool lastWasCrit = false;
  bool lastMissed = false;
  bool statusApplied = false;
  bool targetDefeated = false;
  int targetIndex = -1;
  std::vector<BattleHitDetail> hits;
};

enum class BattleOutcome { Ongoing, Victory, Defeat, Fled };

class BattleSystem {
public:
  void StartEncounter(const Player &player,
                      const std::vector<EnemyTemplate> &enemies,
                      const ProjectDefinition &project, unsigned int seed = 0);

  BattleOutcome GetOutcome() const;
  bool IsPlayerTurn() const;
  int GetActiveEnemyTurnIndex() const;
  const BattleCombatant &GetPlayerCombatant() const;
  const std::vector<BattleCombatant> &GetEnemyCombatants() const;
  const std::vector<int> &GetTurnOrder() const; // 0 = player, 1..N = enemy idx+1
  int GetCurrentTurnPointer() const;
  int GetTurnNumber() const;

  BattleTurnResult PlayerAttack(int enemyIndex);
  BattleTurnResult PlayerUseSkill(const std::string &skillId, int enemyIndex,
                                  const ProjectDefinition &project);
  BattleTurnResult PlayerUseItem(const std::string &itemId, Player &player,
                                 const ProjectDefinition &project);
  BattleTurnResult PlayerDefend();
  BattleTurnResult PlayerAttemptFlee();

  BattleTurnResult ExecuteNextEnemyTurn(const ProjectDefinition &project);

  int GetTotalXpReward() const;
  void SyncPlayerBack(Player &player) const;

private:
  void BuildTurnOrder();
  void AdvanceTurnPointer();
  void UpdateOutcome();
  void TickCooldowns(BattleCombatant &unit);
  BattleTurnResult ProcessStartOfTurnStatuses(BattleCombatant &unit,
                                              bool &outIncapacitated);
  bool PrepareUnitTurn(BattleCombatant &unit, BattleTurnResult &res,
                       const char *stunVerb);
  int GrantMana(BattleCombatant &unit, int amount);
  int RollRange(int minVal, int maxVal);
  bool RollPercent(int chance);
  int ComputeAttack(const BattleCombatant &attacker) const;
  int ComputeDefense(const BattleCombatant &defender) const;
  int ApplyDamage(BattleCombatant &attacker, BattleCombatant &defender,
                  int power, bool isMagic, const std::string &element,
                  bool &outCrit, bool &outMiss, std::string &outEffectiveness);
  bool TryApplyStatus(BattleCombatant &target, const SkillDefinition &skill,
                      std::vector<std::string> &logs);
  bool HasStatus(const BattleCombatant &unit, const std::string &type) const;

  BattleCombatant playerUnit;
  std::vector<BattleCombatant> enemyUnits;
  std::vector<int> turnOrder;
  int turnPointer = 0;
  int turnNumber = 1;
  BattleOutcome outcome = BattleOutcome::Ongoing;
  unsigned int rngState = 1234567u;
};
