#pragma once

#include "Inventory.hpp"
#include "Player.hpp"
#include "data/Definitions.hpp"
#include <string>
#include <unordered_map>
#include <vector>

enum class QuestStatus { NotStarted, Active, Completed };

struct QuestProgress {
  QuestStatus status = QuestStatus::NotStarted;
  std::vector<int> objectiveCounts;
};

class QuestSystem {
public:
  void Reset();

  bool StartQuest(const QuestDefinition &quest);
  bool IsActive(const std::string &questId) const;
  bool IsCompleted(const std::string &questId) const;
  QuestStatus GetStatus(const std::string &questId) const;
  const QuestProgress *GetProgress(const std::string &questId) const;

  // Progress notifications (return true if any active quest updated)
  bool NotifyTalk(const std::string &targetId,
                  const std::unordered_map<std::string, QuestDefinition> &quests);
  bool NotifyKill(const std::string &enemyDefId,
                  const std::unordered_map<std::string, QuestDefinition> &quests);
  bool NotifyCollect(const Inventory &inventory,
                     const std::unordered_map<std::string, QuestDefinition> &quests);
  bool NotifyReach(const std::string &mapId, int x, int y,
                   const std::unordered_map<std::string, QuestDefinition> &quests);

  bool AreObjectivesMet(const QuestDefinition &quest,
                        const Inventory &inventory) const;

  bool CompleteQuest(const QuestDefinition &quest, Player &player,
                     std::vector<std::string> &messages);

  const std::unordered_map<std::string, QuestProgress> &GetAllProgress() const;
  void RestoreProgress(
      const std::unordered_map<std::string, QuestProgress> &saved);

private:
  std::unordered_map<std::string, QuestProgress> progressByQuest;
};
