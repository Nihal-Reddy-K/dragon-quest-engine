#include "combat/EnemyAI.hpp"
#include <algorithm>

namespace {
bool HasActiveStatus(const BattleCombatant &unit, const std::string &type) {
  for (const auto &s : unit.statuses) {
    if (s.type == type && s.remainingTurns > 0) {
      return true;
    }
  }
  return false;
}

int HealthPercent(const BattleCombatant &unit) {
  return (unit.stats.health * 100) / std::max(1, unit.stats.maxHealth);
}
} // namespace

bool EnemyAI::CanAffordSkill(const BattleCombatant &unit,
                             const SkillDefinition &skill) {
  if (unit.stats.mana < skill.manaCost) {
    return false;
  }
  auto cdIt = unit.cooldowns.find(skill.id);
  if (cdIt != unit.cooldowns.end() && cdIt->second > 0) {
    return false;
  }
  return true;
}

EnemyAIDecision EnemyAI::DecideAction(
    const BattleCombatant &self, int selfIndex,
    const std::vector<BattleCombatant> &allies, const BattleCombatant &player,
    const std::unordered_map<std::string, SkillDefinition> &skills,
    int turnNumber, int rollPercent) {
  EnemyAIDecision decision;

  // Gather affordable skills split by role
  std::vector<const SkillDefinition *> offensiveSkills;
  std::vector<const SkillDefinition *> healSkills;
  std::vector<const SkillDefinition *> buffSkills;
  std::vector<const SkillDefinition *> debuffSkills;

  for (const auto &skId : self.skillIds) {
    auto it = skills.find(skId);
    if (it == skills.end() || !CanAffordSkill(self, it->second)) {
      continue;
    }
    const auto &sk = it->second;
    if (sk.type == "heal") {
      healSkills.push_back(&sk);
    } else if (sk.type == "buff") {
      buffSkills.push_back(&sk);
    } else if (sk.type == "debuff" || !sk.statusType.empty()) {
      debuffSkills.push_back(&sk);
      if (sk.power > 0) {
        offensiveSkills.push_back(&sk);
      }
    } else {
      offensiveSkills.push_back(&sk);
    }
  }

  auto pickBestOffense = [&]() -> const SkillDefinition * {
    const SkillDefinition *best = nullptr;
    for (const auto *sk : offensiveSkills) {
      if (best == nullptr || sk->power > best->power) {
        best = sk;
      }
    }
    return best;
  };

  const int selfHpPct = HealthPercent(self);
  const int playerHpPct = HealthPercent(player);

  // 1. BOSS AI: multi-phase behavior + telegraphed heavy strikes
  if (self.aiProfile == "boss") {
    if (self.bossTelegraphing && !self.telegraphedSkillId.empty()) {
      auto skIt = skills.find(self.telegraphedSkillId);
      if (skIt != skills.end() && CanAffordSkill(self, skIt->second)) {
        decision.type = EnemyActionType::Skill;
        decision.skillId = skIt->second.id;
        decision.reason = self.name + " unleashes " + skIt->second.name + "!";
        return decision;
      }
    }

    // In Phase 2, telegraph the dangerous signature skill every 3rd turn
    if (self.phase2Triggered && !self.bossPhaseSkillId.empty() &&
        (turnNumber % 3 == 0 || rollPercent <= 40)) {
      auto skIt = skills.find(self.bossPhaseSkillId);
      if (skIt != skills.end() && CanAffordSkill(self, skIt->second)) {
        decision.type = EnemyActionType::Telegraph;
        decision.skillId = self.bossPhaseSkillId;
        decision.reason = self.name + " gathers dark flame! (" +
                          skIt->second.name + " incoming!)";
        return decision;
      }
    }

    // Apply bleed/burn/debuff if player is un-afflicted
    for (const auto *sk : debuffSkills) {
      if (!sk->statusType.empty() && !HasActiveStatus(player, sk->statusType)) {
        decision.type = EnemyActionType::Skill;
        decision.skillId = sk->id;
        decision.reason = self.name + " presses the assault with " + sk->name + "!";
        return decision;
      }
    }

    if (const auto *best = pickBestOffense()) {
      if (rollPercent <= 65) {
        decision.type = EnemyActionType::Skill;
        decision.skillId = best->id;
        decision.reason = self.name + " strikes with " + best->name + "!";
        return decision;
      }
    }

    decision.type = EnemyActionType::Attack;
    decision.reason = self.name + " claws fiercely!";
    return decision;
  }

  // 2. SUPPORT / HEALER AI: heal lowest-HP ally or buff allies
  if (self.aiProfile == "support" || self.aiProfile == "healer") {
    int lowestIdx = -1;
    int lowestPct = 70;
    for (int i = 0; i < static_cast<int>(allies.size()); i++) {
      if (!allies[i].IsAlive()) {
        continue;
      }
      const int pct = HealthPercent(allies[i]);
      if (pct < lowestPct) {
        lowestPct = pct;
        lowestIdx = i;
      }
    }
    if (lowestIdx >= 0 && !healSkills.empty()) {
      decision.type = EnemyActionType::HealAlly;
      decision.skillId = healSkills[0]->id;
      decision.targetAllyIndex = lowestIdx;
      decision.reason = self.name + " tends to " + allies[lowestIdx].name + "!";
      return decision;
    }
    if (!buffSkills.empty() && !HasActiveStatus(self, "atk_up") &&
        rollPercent <= 55) {
      decision.type = EnemyActionType::Skill;
      decision.skillId = buffSkills[0]->id;
      decision.targetAllyIndex = selfIndex;
      decision.reason = self.name + " chants a battle ward!";
      return decision;
    }
  }

  // 3. DEFENSIVE AI: guard or heal self when low on HP
  if (self.aiProfile == "defensive") {
    if (selfHpPct <= 45) {
      if (!healSkills.empty()) {
        decision.type = EnemyActionType::HealAlly;
        decision.skillId = healSkills[0]->id;
        decision.targetAllyIndex = selfIndex;
        decision.reason = self.name + " recovers its strength!";
        return decision;
      }
      if (!self.isDefending && rollPercent <= 60) {
        decision.type = EnemyActionType::Defend;
        decision.reason = self.name + " braces behind a defensive stance!";
        return decision;
      }
    }
    if (!debuffSkills.empty() && rollPercent <= 45) {
      decision.type = EnemyActionType::Skill;
      decision.skillId = debuffSkills[0]->id;
      decision.reason = self.name + " uses " + debuffSkills[0]->name + "!";
      return decision;
    }
  }

  // 4. DEBUFFER AI: prioritize inflicting missing status effects
  if (self.aiProfile == "debuffer") {
    for (const auto *sk : debuffSkills) {
      if (!sk->statusType.empty() && !HasActiveStatus(player, sk->statusType)) {
        decision.type = EnemyActionType::Skill;
        decision.skillId = sk->id;
        decision.reason = self.name + " afflicts with " + sk->name + "!";
        return decision;
      }
    }
  }

  // 5. AGGRESSIVE AI & default fallback: maximize pressure, finish weak targets
  const int skillThreshold = (playerHpPct <= 40 || selfHpPct <= 50) ? 75 : 55;
  if (const auto *best = pickBestOffense()) {
    if (rollPercent <= skillThreshold) {
      decision.type = EnemyActionType::Skill;
      decision.skillId = best->id;
      decision.reason = self.name + " attacks aggressively with " + best->name + "!";
      return decision;
    }
  }

  decision.type = EnemyActionType::Attack;
  decision.reason = self.name + " lunges forward!";
  return decision;
}
