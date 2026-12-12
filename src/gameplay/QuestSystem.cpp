#include "gameplay/QuestSystem.hpp"
#include <algorithm>

void QuestSystem::Reset() { progressByQuest.clear(); }

bool QuestSystem::StartQuest(const QuestDefinition &quest) {
  if (quest.id.empty()) {
    return false;
  }
  auto &prog = progressByQuest[quest.id];
  if (prog.status != QuestStatus::NotStarted) {
    return false;
  }
  prog.status = QuestStatus::Active;
  prog.objectiveCounts.assign(quest.objectives.size(), 0);
  return true;
}

bool QuestSystem::IsActive(const std::string &questId) const {
  return GetStatus(questId) == QuestStatus::Active;
}

bool QuestSystem::IsCompleted(const std::string &questId) const {
  return GetStatus(questId) == QuestStatus::Completed;
}

QuestStatus QuestSystem::GetStatus(const std::string &questId) const {
  auto it = progressByQuest.find(questId);
  if (it == progressByQuest.end()) {
    return QuestStatus::NotStarted;
  }
  return it->second.status;
}

const QuestProgress *QuestSystem::GetProgress(const std::string &questId) const {
  auto it = progressByQuest.find(questId);
  return it != progressByQuest.end() ? &it->second : nullptr;
}

bool QuestSystem::NotifyTalk(
    const std::string &targetId,
    const std::unordered_map<std::string, QuestDefinition> &quests) {
  bool updated = false;
  for (auto &kv : progressByQuest) {
    if (kv.second.status != QuestStatus::Active) {
      continue;
    }
    auto qIt = quests.find(kv.first);
    if (qIt == quests.end()) {
      continue;
    }
    const auto &q = qIt->second;
    for (std::size_t i = 0; i < q.objectives.size(); i++) {
      if (q.objectives[i].type == "talk" &&
          q.objectives[i].targetId == targetId) {
        if (kv.second.objectiveCounts[i] < q.objectives[i].requiredCount) {
          kv.second.objectiveCounts[i]++;
          updated = true;
        }
      }
    }
  }
  return updated;
}

bool QuestSystem::NotifyKill(
    const std::string &enemyDefId,
    const std::unordered_map<std::string, QuestDefinition> &quests) {
  bool updated = false;
  for (auto &kv : progressByQuest) {
    if (kv.second.status != QuestStatus::Active) {
      continue;
    }
    auto qIt = quests.find(kv.first);
    if (qIt == quests.end()) {
      continue;
    }
    const auto &q = qIt->second;
    for (std::size_t i = 0; i < q.objectives.size(); i++) {
      if (q.objectives[i].type == "kill" &&
          q.objectives[i].targetId == enemyDefId) {
        if (kv.second.objectiveCounts[i] < q.objectives[i].requiredCount) {
          kv.second.objectiveCounts[i]++;
          updated = true;
        }
      }
    }
  }
  return updated;
}

bool QuestSystem::NotifyCollect(
    const Inventory &inventory,
    const std::unordered_map<std::string, QuestDefinition> &quests) {
  bool updated = false;
  for (auto &kv : progressByQuest) {
    if (kv.second.status != QuestStatus::Active) {
      continue;
    }
    auto qIt = quests.find(kv.first);
    if (qIt == quests.end()) {
      continue;
    }
    const auto &q = qIt->second;
    for (std::size_t i = 0; i < q.objectives.size(); i++) {
      if (q.objectives[i].type == "collect") {
        int qty = std::min(q.objectives[i].requiredCount,
                           inventory.GetQuantity(q.objectives[i].targetId));
        if (qty != kv.second.objectiveCounts[i]) {
          kv.second.objectiveCounts[i] = qty;
          updated = true;
        }
      }
    }
  }
  return updated;
}

bool QuestSystem::NotifyReach(
    const std::string &mapId, int /*x*/, int /*y*/,
    const std::unordered_map<std::string, QuestDefinition> &quests) {
  bool updated = false;
  for (auto &kv : progressByQuest) {
    if (kv.second.status != QuestStatus::Active) {
      continue;
    }
    auto qIt = quests.find(kv.first);
    if (qIt == quests.end()) {
      continue;
    }
    const auto &q = qIt->second;
    for (std::size_t i = 0; i < q.objectives.size(); i++) {
      if (q.objectives[i].type == "reach" && q.objectives[i].targetId == mapId) {
        if (kv.second.objectiveCounts[i] < q.objectives[i].requiredCount) {
          kv.second.objectiveCounts[i] = q.objectives[i].requiredCount;
          updated = true;
        }
      }
    }
  }
  return updated;
}

bool QuestSystem::AreObjectivesMet(const QuestDefinition &quest,
                                   const Inventory &inventory) const {
  auto it = progressByQuest.find(quest.id);
  if (it == progressByQuest.end() || it->second.status != QuestStatus::Active) {
    return false;
  }

  for (std::size_t i = 0; i < quest.objectives.size(); i++) {
    const auto &obj = quest.objectives[i];
    if (obj.type == "collect") {
      if (!inventory.HasItem(obj.targetId, obj.requiredCount)) {
        return false;
      }
    } else if (i < it->second.objectiveCounts.size()) {
      if (it->second.objectiveCounts[i] < obj.requiredCount) {
        return false;
      }
    }
  }
  return true;
}

bool QuestSystem::CompleteQuest(const QuestDefinition &quest, Player &player,
                                std::vector<std::string> &messages) {
  if (!AreObjectivesMet(quest, player.GetInventory())) {
    return false;
  }

  auto &prog = progressByQuest[quest.id];
  prog.status = QuestStatus::Completed;

  if (quest.rewardXp > 0) {
    const int prevLevel = player.GetLevel();
    player.GainExperience(quest.rewardXp);
    messages.push_back("Quest Complete: " + quest.name + "! +" +
                       std::to_string(quest.rewardXp) + " XP");
    if (player.GetLevel() > prevLevel) {
      messages.push_back("Level up! Reached level " +
                         std::to_string(player.GetLevel()) + "!");
    }
  } else {
    messages.push_back("Quest Complete: " + quest.name + "!");
  }

  if (!quest.rewardItemId.empty()) {
    player.GetInventory().AddItem(quest.rewardItemId, quest.rewardItemQty);
    messages.push_back("Received reward item: " + quest.rewardItemId + " x" +
                       std::to_string(quest.rewardItemQty));
  }
  return true;
}

const std::unordered_map<std::string, QuestProgress> &
QuestSystem::GetAllProgress() const {
  return progressByQuest;
}

void QuestSystem::RestoreProgress(
    const std::unordered_map<std::string, QuestProgress> &saved) {
  progressByQuest = saved;
}
