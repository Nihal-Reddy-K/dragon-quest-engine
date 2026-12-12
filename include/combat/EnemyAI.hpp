#pragma once

#include "combat/BattleSystem.hpp"
#include "data/Definitions.hpp"
#include <string>
#include <unordered_map>
#include <vector>

enum class EnemyActionType { Attack, Skill, Defend, HealAlly, Telegraph };

struct EnemyAIDecision {
  EnemyActionType type = EnemyActionType::Attack;
  std::string skillId;
  int targetAllyIndex = -1;
  std::string reason;
};

class EnemyAI {
public:
  static EnemyAIDecision DecideAction(
      const BattleCombatant &self, int selfIndex,
      const std::vector<BattleCombatant> &allies,
      const BattleCombatant &player,
      const std::unordered_map<std::string, SkillDefinition> &skills,
      int turnNumber, int rollPercent);

  static bool CanAffordSkill(const BattleCombatant &unit,
                             const SkillDefinition &skill);
};
