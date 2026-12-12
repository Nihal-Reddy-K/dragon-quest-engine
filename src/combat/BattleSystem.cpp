#include "combat/BattleSystem.hpp"
#include "combat/EnemyAI.hpp"
#include <algorithm>

namespace {
int EffectiveAttr(int base, const std::vector<ActiveStatus> &statuses,
                  const char *upType, const char *downType) {
  int val = base;
  for (const auto &s : statuses) {
    if (s.type == upType) {
      val += s.magnitude;
    } else if (s.type == downType) {
      val = std::max(1, val - s.magnitude);
    }
  }
  return val;
}
} // namespace

int BattleSystem::RollRange(int minVal, int maxVal) {
  rngState = rngState * 1664525u + 1013904223u;
  const int span = std::max(1, maxVal - minVal + 1);
  return minVal +
         static_cast<int>((rngState >> 16) % static_cast<unsigned>(span));
}

bool BattleSystem::RollPercent(int chance) {
  if (chance <= 0) {
    return false;
  }
  if (chance >= 100) {
    return true;
  }
  return RollRange(1, 100) <= chance;
}

void BattleSystem::StartEncounter(const Player &player,
                                  const std::vector<EnemyTemplate> &enemies,
                                  const ProjectDefinition &project,
                                  unsigned int seed) {
  rngState = seed != 0 ? seed : 987654321u;
  outcome = BattleOutcome::Ongoing;
  turnNumber = 1;

  playerUnit = BattleCombatant{};
  playerUnit.id = "player";
  playerUnit.name = player.GetName();
  playerUnit.isPlayer = true;
  playerUnit.stats = player.GetStats();
  playerUnit.skillIds = project.hero.skillIds;
  playerUnit.battleSpritePath = project.hero.battleSpritePath;
  playerUnit.battleRect = project.hero.battleRect;
  playerUnit.battleAnim = project.hero.battleAnim;
  playerUnit.battleAnimSet = project.hero.battleAnimSet;
  playerUnit.battleScale = 1.0f;

  auto applyEquip = [&](const std::string &itemId) {
    auto it = project.items.find(itemId);
    if (it != project.items.end()) {
      playerUnit.stats.attack += it->second.attackBonus;
      playerUnit.stats.defense += it->second.defenseBonus;
      playerUnit.stats.magicAttack += it->second.magicAttackBonus;
      playerUnit.stats.speed += it->second.speedBonus;
    }
  };
  applyEquip(player.GetWeaponId());
  applyEquip(player.GetArmorId());
  applyEquip(player.GetAccessoryId());

  enemyUnits.clear();
  for (std::size_t i = 0; i < enemies.size(); i++) {
    const auto &tpl = enemies[i];
    BattleCombatant e;
    e.id = tpl.id + "_" + std::to_string(i + 1);
    e.templateId = tpl.id;
    e.name = tpl.name +
             (enemies.size() > 1
                  ? (" " + std::string(1, 'A' + static_cast<char>(i)))
                  : "");
    e.isPlayer = false;
    e.stats = tpl.stats;
    e.experienceReward = tpl.experienceReward;
    e.aiProfile = tpl.aiProfile;
    e.skillIds = tpl.skills;
    e.elementalModifiers = tpl.elementalModifiers;
    e.bossPhaseThreshold = tpl.bossPhaseThreshold;
    e.bossPhaseSkillId = tpl.bossPhaseSkillId;
    e.battleSpritePath = tpl.battleSpritePath;
    e.battleRect = tpl.battleRect;
    e.battleAnim = tpl.battleAnim;
    e.battleAnimSet = tpl.battleAnimSet;
    e.battleScale = tpl.battleScale;
    enemyUnits.push_back(std::move(e));
  }

  BuildTurnOrder();
}

void BattleSystem::BuildTurnOrder() {
  turnOrder.clear();
  if (playerUnit.IsAlive()) {
    turnOrder.push_back(0);
  }
  for (int i = 0; i < static_cast<int>(enemyUnits.size()); i++) {
    if (enemyUnits[i].IsAlive()) {
      turnOrder.push_back(i + 1);
    }
  }
  std::sort(turnOrder.begin(), turnOrder.end(), [&](int a, int b) {
    const int spdA =
        (a == 0) ? playerUnit.stats.speed : enemyUnits[a - 1].stats.speed;
    const int spdB =
        (b == 0) ? playerUnit.stats.speed : enemyUnits[b - 1].stats.speed;
    if (spdA != spdB) {
      return spdA > spdB;
    }
    return a < b;
  });
  turnPointer = 0;
}

void BattleSystem::AdvanceTurnPointer() {
  if (turnOrder.empty()) {
    return;
  }
  for (std::size_t step = 0; step < turnOrder.size(); step++) {
    turnPointer++;
    if (turnPointer >= static_cast<int>(turnOrder.size())) {
      turnNumber++;
      BuildTurnOrder();
      return;
    }
    const int id = turnOrder[turnPointer];
    if (id == 0 && playerUnit.IsAlive()) {
      return;
    }
    if (id > 0 && id - 1 < static_cast<int>(enemyUnits.size()) &&
        enemyUnits[id - 1].IsAlive()) {
      return;
    }
  }
}

void BattleSystem::UpdateOutcome() {
  if (outcome == BattleOutcome::Fled) {
    return;
  }
  if (!playerUnit.IsAlive()) {
    outcome = BattleOutcome::Defeat;
    return;
  }
  bool anyEnemyAlive = false;
  for (const auto &e : enemyUnits) {
    if (e.IsAlive()) {
      anyEnemyAlive = true;
      break;
    }
  }
  outcome = anyEnemyAlive ? BattleOutcome::Ongoing : BattleOutcome::Victory;
}

void BattleSystem::TickCooldowns(BattleCombatant &unit) {
  for (auto &kv : unit.cooldowns) {
    if (kv.second > 0) {
      kv.second--;
    }
  }
}

BattleOutcome BattleSystem::GetOutcome() const { return outcome; }

bool BattleSystem::IsPlayerTurn() const {
  if (outcome != BattleOutcome::Ongoing || turnOrder.empty() ||
      turnPointer >= static_cast<int>(turnOrder.size())) {
    return false;
  }
  return turnOrder[turnPointer] == 0;
}

int BattleSystem::GetActiveEnemyTurnIndex() const {
  if (outcome != BattleOutcome::Ongoing || turnOrder.empty() ||
      turnPointer >= static_cast<int>(turnOrder.size())) {
    return -1;
  }
  const int id = turnOrder[turnPointer];
  return id > 0 ? id - 1 : -1;
}

const BattleCombatant &BattleSystem::GetPlayerCombatant() const {
  return playerUnit;
}

const std::vector<BattleCombatant> &BattleSystem::GetEnemyCombatants() const {
  return enemyUnits;
}

const std::vector<int> &BattleSystem::GetTurnOrder() const { return turnOrder; }
int BattleSystem::GetCurrentTurnPointer() const { return turnPointer; }
int BattleSystem::GetTurnNumber() const { return turnNumber; }

int BattleSystem::ComputeAttack(const BattleCombatant &attacker) const {
  return EffectiveAttr(attacker.stats.attack, attacker.statuses, "atk_up",
                       "atk_down");
}

int BattleSystem::ComputeDefense(const BattleCombatant &defender) const {
  return EffectiveAttr(defender.stats.defense, defender.statuses, "def_up",
                       "def_down");
}

bool BattleSystem::HasStatus(const BattleCombatant &unit,
                             const std::string &type) const {
  for (const auto &s : unit.statuses) {
    if (s.type == type && s.remainingTurns > 0) {
      return true;
    }
  }
  return false;
}

int BattleSystem::ApplyDamage(BattleCombatant &attacker,
                              BattleCombatant &defender, int power,
                              bool isMagic, const std::string &element,
                              bool &outCrit, bool &outMiss,
                              std::string &outEffectiveness) {
  outCrit = false;
  outMiss = false;
  outEffectiveness.clear();

  const int hitChance =
      std::clamp(attacker.stats.accuracy - defender.stats.evasion, 15, 100);
  if (!RollPercent(hitChance)) {
    outMiss = true;
    return 0;
  }

  int rawOffense = isMagic ? (attacker.stats.magicAttack + power)
                           : (ComputeAttack(attacker) + power);
  int mit = isMagic ? defender.stats.magicDefense : ComputeDefense(defender);

  int dmg = std::max(1, rawOffense - mit / 2 - mit / 3);

  // Elemental affinity multiplier
  if (!element.empty()) {
    auto modIt = defender.elementalModifiers.find(element);
    if (modIt != defender.elementalModifiers.end()) {
      const int mult = modIt->second;
      dmg = std::max(1, (dmg * mult) / 100);
      if (mult >= 125) {
        outEffectiveness = "WEAK!";
      } else if (mult <= 75) {
        outEffectiveness = "RESIST";
      }
    }
  }

  if (RollPercent(attacker.stats.critChance)) {
    outCrit = true;
    dmg = std::max(1, (dmg * attacker.stats.critMultiplier) / 100);
  }
  if (defender.isDefending) {
    dmg = std::max(1, dmg / 2);
  }

  defender.stats.health = std::max(0, defender.stats.health - dmg);
  defender.hurtFlashTimer = 0.35f;
  return dmg;
}

bool BattleSystem::TryApplyStatus(BattleCombatant &target,
                                  const SkillDefinition &skill,
                                  std::vector<std::string> &logs) {
  if (skill.statusType.empty() || !target.IsAlive()) {
    return false;
  }
  if (!RollPercent(skill.statusChance)) {
    return false;
  }
  for (auto &s : target.statuses) {
    if (s.type == skill.statusType) {
      s.remainingTurns = std::max(s.remainingTurns, skill.statusDuration);
      s.magnitude = std::max(s.magnitude, skill.statusMagnitude);
      logs.push_back(target.name + "'s " + skill.statusType +
                     " was refreshed!");
      return true;
    }
  }
  target.statuses.push_back(
      {skill.statusType, skill.statusDuration, skill.statusMagnitude});
  logs.push_back(target.name + " is afflicted with " + skill.statusType + "!");
  return true;
}

BattleTurnResult BattleSystem::ProcessStartOfTurnStatuses(BattleCombatant &unit,
                                                          bool &outIncapacitated) {
  BattleTurnResult res;
  // Check incapacitation BEFORE decrementing durations so a 1-turn stun
  // actually skips the unit's next turn cleanly.
  outIncapacitated = HasStatus(unit, "stun") || HasStatus(unit, "sleep");
  unit.isDefending = false;
  TickCooldowns(unit);
  for (auto &s : unit.statuses) {
    if (s.type == "poison" || s.type == "burn" || s.type == "bleed") {
      unit.stats.health = std::max(0, unit.stats.health - s.magnitude);
      res.messages.push_back(unit.name + " takes " +
                             std::to_string(s.magnitude) + " " + s.type +
                             " damage!");
    } else if (s.type == "regen" && unit.IsAlive()) {
      const int healed =
          std::min(unit.stats.maxHealth - unit.stats.health, s.magnitude);
      unit.stats.health += healed;
      if (healed > 0) {
        res.messages.push_back(unit.name + " regenerates " +
                               std::to_string(healed) + " HP.");
      }
    }
    s.remainingTurns--;
  }
  unit.statuses.erase(
      std::remove_if(unit.statuses.begin(), unit.statuses.end(),
                     [](const ActiveStatus &s) { return s.remainingTurns <= 0; }),
      unit.statuses.end());
  return res;
}

int BattleSystem::GrantMana(BattleCombatant &unit, int amount) {
  if (amount <= 0 || unit.stats.mana >= unit.stats.maxMana) {
    return 0;
  }
  const int gained = std::min(amount, unit.stats.maxMana - unit.stats.mana);
  unit.stats.mana += gained;
  return gained;
}

bool BattleSystem::PrepareUnitTurn(BattleCombatant &unit, BattleTurnResult &res,
                                   const char *stunVerb) {
  bool incapacitated = false;
  BattleTurnResult tick = ProcessStartOfTurnStatuses(unit, incapacitated);
  res.messages.insert(res.messages.end(), tick.messages.begin(),
                      tick.messages.end());
  if (!unit.IsAlive()) {
    res.actionKind = "status";
    res.targetDefeated = true;
    res.messages.push_back(unit.name + " succumbed to status effects!");
    UpdateOutcome();
    if (outcome == BattleOutcome::Ongoing) {
      AdvanceTurnPointer();
    }
    return false;
  }
  if (incapacitated) {
    res.actionKind = "status";
    res.messages.push_back(unit.name + " is stunned and cannot " + stunVerb + "!");
    AdvanceTurnPointer();
    UpdateOutcome();
    return false;
  }
  return true;
}

BattleTurnResult BattleSystem::PlayerAttack(int enemyIndex) {
  BattleTurnResult res;
  res.actorIsPlayer = true;
  res.actionKind = "attack";
  res.isMagical = false;
  res.element = "physical";
  if (!IsPlayerTurn() || enemyIndex < 0 ||
      enemyIndex >= static_cast<int>(enemyUnits.size()) ||
      !enemyUnits[enemyIndex].IsAlive()) {
    return res;
  }

  if (!PrepareUnitTurn(playerUnit, res, "act")) {
    return res;
  }

  auto &target = enemyUnits[enemyIndex];
  bool crit = false;
  bool miss = false;
  std::string eff;
  const int dmg =
      ApplyDamage(playerUnit, target, 0, false, "physical", crit, miss, eff);
  res.lastDamageDealt = dmg;
  res.lastWasCrit = crit;
  res.lastMissed = miss;
  res.effectivenessTag = eff;
  res.targetIndex = enemyIndex;
  res.targetDefeated = !target.IsAlive();

  if (!miss) {
    res.manaGained = GrantMana(playerUnit, 3);
  }
  res.hits.push_back({enemyIndex, dmg, crit, miss, res.targetDefeated, false, eff});

  if (miss) {
    res.messages.push_back(playerUnit.name + "'s attack missed " + target.name +
                           "!");
  } else {
    std::string msg = playerUnit.name +
                      (crit ? " CRITICALLY strikes " : " hits ") + target.name +
                      " for " + std::to_string(dmg) + "!";
    if (res.manaGained > 0) {
      msg += " (+" + std::to_string(res.manaGained) + " MP)";
    }
    if (!eff.empty()) {
      msg += " [" + eff + "]";
    }
    res.messages.push_back(msg);
  }

  UpdateOutcome();
  if (outcome == BattleOutcome::Ongoing) {
    AdvanceTurnPointer();
  }
  return res;
}

BattleTurnResult BattleSystem::PlayerUseSkill(const std::string &skillId,
                                              int enemyIndex,
                                              const ProjectDefinition &project) {
  BattleTurnResult res;
  res.actorIsPlayer = true;
  res.actionKind = "skill";
  auto skIt = project.skills.find(skillId);
  if (!IsPlayerTurn() || skIt == project.skills.end()) {
    return res;
  }
  const auto &skill = skIt->second;
  res.element = skill.element;
  res.isMagical = (skill.type == "magical" || skill.type == "heal" ||
                   skill.type == "buff" || skill.type == "debuff");
  if (playerUnit.stats.mana < skill.manaCost) {
    res.messages.push_back("Not enough MP for " + skill.name + "!");
    return res;
  }
  auto cdIt = playerUnit.cooldowns.find(skill.id);
  if (cdIt != playerUnit.cooldowns.end() && cdIt->second > 0) {
    res.messages.push_back(skill.name + " is on cooldown (" +
                           std::to_string(cdIt->second) + "t)!");
    return res;
  }

  if (!PrepareUnitTurn(playerUnit, res, "cast")) {
    return res;
  }

  playerUnit.stats.mana -= skill.manaCost;
  if (skill.cooldown > 0) {
    playerUnit.cooldowns[skill.id] = skill.cooldown + 1;
  }

  if (skill.type == "heal") {
    res.actionKind = "heal";
    const int heal = std::min(playerUnit.stats.maxHealth - playerUnit.stats.health,
                              skill.power + playerUnit.stats.magicAttack / 2);
    playerUnit.stats.health += heal;
    res.lastDamageDealt = heal;
    res.messages.push_back(playerUnit.name + " casts " + skill.name +
                           " and recovers " + std::to_string(heal) + " HP!");
    res.statusApplied = TryApplyStatus(playerUnit, skill, res.messages);
  } else if (skill.type == "buff") {
    res.actionKind = "heal";
    res.messages.push_back(playerUnit.name + " uses " + skill.name + "!");
    res.statusApplied = TryApplyStatus(playerUnit, skill, res.messages);
  } else {
    const bool isMagic = (skill.type == "magical" || skill.type == "debuff");
    auto hitEnemy = [&](int idx) {
      if (idx < 0 || idx >= static_cast<int>(enemyUnits.size()) ||
          !enemyUnits[idx].IsAlive()) {
        return;
      }
      bool crit = false;
      bool miss = false;
      std::string eff;
      const int dmg = ApplyDamage(playerUnit, enemyUnits[idx], skill.power,
                                  isMagic, skill.element, crit, miss, eff);
      const bool defeatedNow = !enemyUnits[idx].IsAlive();
      bool appliedHere = false;
      res.lastDamageDealt += dmg;
      res.lastWasCrit = res.lastWasCrit || crit;
      res.lastMissed = res.hits.empty() ? miss : (res.lastMissed && miss);
      if (res.effectivenessTag.empty() || eff == "WEAK!") {
        res.effectivenessTag = eff;
      }
      if (res.targetIndex < 0 || eff == "WEAK!" || defeatedNow) {
        res.targetIndex = idx;
      }
      if (defeatedNow) {
        res.targetDefeated = true;
      }
      if (miss) {
        res.messages.push_back(skill.name + " missed " + enemyUnits[idx].name +
                               "!");
      } else {
        std::string msg = playerUnit.name +
                          (skill.type == "physical" ? " strikes with " : " casts ") +
                          skill.name + " on " + enemyUnits[idx].name + " for " +
                          std::to_string(dmg) + (crit ? " (CRIT!)" : "!");
        if (!eff.empty()) {
          msg += " [" + eff + "]";
        }
        res.messages.push_back(msg);
        if (TryApplyStatus(enemyUnits[idx], skill, res.messages)) {
          appliedHere = true;
          res.statusApplied = true;
        }
      }
      res.hits.push_back(
          {idx, dmg, crit, miss, defeatedNow, appliedHere, eff});
    };

    if (skill.target == "all_enemies") {
      for (int i = 0; i < static_cast<int>(enemyUnits.size()); i++) {
        hitEnemy(i);
      }
    } else {
      hitEnemy(enemyIndex);
    }
  }

  UpdateOutcome();
  if (outcome == BattleOutcome::Ongoing) {
    AdvanceTurnPointer();
  }
  return res;
}

BattleTurnResult BattleSystem::PlayerUseItem(const std::string &itemId,
                                             Player &player,
                                             const ProjectDefinition &project) {
  BattleTurnResult res;
  res.actorIsPlayer = true;
  res.actionKind = "heal";
  auto it = project.items.find(itemId);
  if (!IsPlayerTurn() || it == project.items.end() ||
      !player.GetInventory().HasItem(itemId)) {
    return res;
  }
  const auto &item = it->second;
  if (!item.usableInBattle || item.type != "consumable") {
    res.messages.push_back(item.name + " cannot be used in battle.");
    return res;
  }

  if (!PrepareUnitTurn(playerUnit, res, "use an item")) {
    return res;
  }

  player.GetInventory().RemoveItem(itemId, 1);
  const int healed = std::min(playerUnit.stats.maxHealth - playerUnit.stats.health,
                              item.healAmount);
  const int mpRestored = GrantMana(playerUnit, item.manaRestore);
  playerUnit.stats.health += healed;
  res.lastDamageDealt = healed;
  res.manaGained = mpRestored;
  res.messages.push_back(playerUnit.name + " uses " + item.name + " (+" +
                         std::to_string(healed) + " HP, +" +
                         std::to_string(mpRestored) + " MP).");

  AdvanceTurnPointer();
  UpdateOutcome();
  return res;
}

BattleTurnResult BattleSystem::PlayerDefend() {
  BattleTurnResult res;
  res.actorIsPlayer = true;
  res.actionKind = "defend";
  if (!IsPlayerTurn()) {
    return res;
  }
  if (!PrepareUnitTurn(playerUnit, res, "defend")) {
    return res;
  }
  playerUnit.isDefending = true;
  const int gained = GrantMana(playerUnit, 10);
  res.manaGained = gained;
  res.messages.push_back(playerUnit.name +
                         " guards & meditates! (+" + std::to_string(gained) +
                         " MP, incoming DMG halved)");
  AdvanceTurnPointer();
  UpdateOutcome();
  return res;
}

BattleTurnResult BattleSystem::PlayerAttemptFlee() {
  BattleTurnResult res;
  res.actorIsPlayer = true;
  res.actionKind = "flee";
  if (!IsPlayerTurn()) {
    return res;
  }
  bool hasBoss = false;
  for (const auto &e : enemyUnits) {
    if (e.IsAlive() && e.aiProfile == "boss") {
      hasBoss = true;
      break;
    }
  }
  if (hasBoss) {
    res.messages.push_back("Cannot flee from a Boss battle!");
    AdvanceTurnPointer();
    return res;
  }
  if (RollPercent(65)) {
    outcome = BattleOutcome::Fled;
    res.messages.push_back("Escaped safely from battle!");
  } else {
    res.messages.push_back("Failed to escape!");
    AdvanceTurnPointer();
  }
  return res;
}

BattleTurnResult
BattleSystem::ExecuteNextEnemyTurn(const ProjectDefinition &project) {
  BattleTurnResult res;
  res.actorIsPlayer = false;
  const int idx = GetActiveEnemyTurnIndex();
  res.actorEnemyIndex = idx;
  if (idx < 0 || idx >= static_cast<int>(enemyUnits.size())) {
    return res;
  }

  auto &enemy = enemyUnits[idx];
  if (!enemy.IsAlive()) {
    AdvanceTurnPointer();
    UpdateOutcome();
    return res;
  }

  if (!PrepareUnitTurn(enemy, res, "act")) {
    return res;
  }

  // Boss Phase 2 transition check
  if (enemy.aiProfile == "boss" && !enemy.phase2Triggered) {
    const int hpPct =
        (enemy.stats.health * 100) / std::max(1, enemy.stats.maxHealth);
    if (hpPct <= enemy.bossPhaseThreshold) {
      enemy.phase2Triggered = true;
      enemy.stats.attack += 5;
      enemy.stats.magicAttack += 4;
      enemy.stats.speed += 2;
      enemy.bossTelegraphing = !enemy.bossPhaseSkillId.empty();
      enemy.telegraphedSkillId = enemy.bossPhaseSkillId;
      res.actionKind = "telegraph";
      res.messages.push_back(
          enemy.name +
          " enters PHASE 2! Scales ignite (+ATK/MATK/SPD) and telegraphs Ashen Nova!");
      AdvanceTurnPointer();
      return res;
    }
  }

  // Rule-based AI decision
  const int roll = RollRange(1, 100);
  const EnemyAIDecision decision = EnemyAI::DecideAction(
      enemy, idx, enemyUnits, playerUnit, project.skills, turnNumber, roll);

  if (decision.type == EnemyActionType::Telegraph) {
    enemy.bossTelegraphing = true;
    enemy.telegraphedSkillId = decision.skillId;
    res.actionKind = "telegraph";
    res.messages.push_back(decision.reason);
    AdvanceTurnPointer();
    return res;
  }

  if (decision.type == EnemyActionType::Defend) {
    enemy.isDefending = true;
    res.actionKind = "defend";
    res.messages.push_back(decision.reason);
    AdvanceTurnPointer();
    return res;
  }

  if (decision.type == EnemyActionType::HealAlly) {
    auto skIt = project.skills.find(decision.skillId);
    if (skIt != project.skills.end() &&
        EnemyAI::CanAffordSkill(enemy, skIt->second)) {
      const auto &sk = skIt->second;
      enemy.stats.mana -= sk.manaCost;
      if (sk.cooldown > 0) {
        enemy.cooldowns[sk.id] = sk.cooldown + 1;
      }
      int allyIdx = (decision.targetAllyIndex >= 0 &&
                     decision.targetAllyIndex < static_cast<int>(enemyUnits.size()))
                        ? decision.targetAllyIndex
                        : idx;
      auto &ally = enemyUnits[allyIdx];
      const int heal =
          std::min(ally.stats.maxHealth - ally.stats.health, sk.power);
      ally.stats.health += heal;
      res.actionKind = "heal";
      res.lastDamageDealt = heal;
      res.messages.push_back(enemy.name + " casts " + sk.name + " on " +
                             ally.name + " (+" + std::to_string(heal) + " HP)!");
      AdvanceTurnPointer();
      return res;
    }
  }

  if (decision.type == EnemyActionType::Skill) {
    auto skIt = project.skills.find(decision.skillId);
    if (skIt != project.skills.end() &&
        EnemyAI::CanAffordSkill(enemy, skIt->second)) {
      const auto &sk = skIt->second;
      enemy.stats.mana -= sk.manaCost;
      if (sk.cooldown > 0) {
        enemy.cooldowns[sk.id] = sk.cooldown + 1;
      }
      if (enemy.bossTelegraphing && decision.skillId == enemy.telegraphedSkillId) {
        enemy.bossTelegraphing = false;
      }
      res.actionKind = "skill";
      res.isMagical = (sk.type == "magical" || sk.type == "debuff");
      res.element = sk.element;

      if (sk.type == "buff") {
        res.actionKind = "heal";
        res.messages.push_back(decision.reason);
        res.statusApplied = TryApplyStatus(enemy, sk, res.messages);
        AdvanceTurnPointer();
        return res;
      }

      bool crit = false;
      bool miss = false;
      std::string eff;
      const int dmg = ApplyDamage(enemy, playerUnit, sk.power,
                                  sk.type == "magical", sk.element, crit, miss,
                                  eff);
      res.lastDamageDealt = dmg;
      res.lastWasCrit = crit;
      res.lastMissed = miss;
      res.effectivenessTag = eff;
      res.targetDefeated = !playerUnit.IsAlive();
      res.messages.push_back(
          miss ? (enemy.name + "'s " + sk.name + " missed!")
               : (enemy.name + " uses " + sk.name + " for " +
                  std::to_string(dmg) + " damage!" +
                  (crit ? " (CRIT!)" : "")));
      if (!miss) {
        res.statusApplied = TryApplyStatus(playerUnit, sk, res.messages);
      }
      UpdateOutcome();
      if (outcome == BattleOutcome::Ongoing) {
        AdvanceTurnPointer();
      }
      return res;
    }
  }

  // Standard physical attack
  bool crit = false;
  bool miss = false;
  std::string eff;
  const int dmg = ApplyDamage(enemy, playerUnit, 0, false, "physical", crit,
                              miss, eff);
  res.actionKind = "attack";
  res.element = "physical";
  res.lastDamageDealt = dmg;
  res.lastWasCrit = crit;
  res.lastMissed = miss;
  res.targetDefeated = !playerUnit.IsAlive();
  res.messages.push_back(
      miss ? (enemy.name + " attacks, but you dodge!")
           : (enemy.name +
              (crit ? " lands a CRITICAL hit for " : " attacks for ") +
              std::to_string(dmg) + " damage!"));

  UpdateOutcome();
  if (outcome == BattleOutcome::Ongoing) {
    AdvanceTurnPointer();
  }
  return res;
}

int BattleSystem::GetTotalXpReward() const {
  int total = 0;
  for (const auto &e : enemyUnits) {
    if (!e.IsAlive()) {
      total += e.experienceReward;
    }
  }
  return total;
}

void BattleSystem::SyncPlayerBack(Player &player) const {
  Stats synced = player.GetStats();
  synced.health = std::clamp(playerUnit.stats.health, 0, synced.maxHealth);
  synced.mana = std::clamp(playerUnit.stats.mana, 0, synced.maxMana);
  player.SetStats(synced);
}
