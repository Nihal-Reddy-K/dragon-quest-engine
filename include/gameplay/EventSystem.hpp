#pragma once

#include "Player.hpp"
#include "data/Definitions.hpp"
#include "gameplay/QuestSystem.hpp"
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct EventOutcome {
  bool executed = false;
  std::string dialogueId;
  bool startBattle = false;
  std::string battleEnemyId;
  bool teleport = false;
  std::string targetMapId;
  int targetX = 0;
  int targetY = 0;
  std::vector<std::string> messages;
};

class EventSystem {
public:
  void Reset();

  void SetSwitch(const std::string &name, bool value);
  bool GetSwitch(const std::string &name) const;
  bool HasTriggered(const std::string &eventId) const;

  bool CanTrigger(const EventDefinition &ev) const;
  EventOutcome ExecuteEvent(const EventDefinition &ev,
                            const ProjectDefinition &project, Player &player,
                            QuestSystem &quests);

  const std::unordered_map<std::string, bool> &GetAllSwitches() const;
  const std::unordered_set<std::string> &GetTriggeredEvents() const;
  void RestoreState(const std::unordered_map<std::string, bool> &savedSwitches,
                    const std::unordered_set<std::string> &savedTriggered);

private:
  std::unordered_map<std::string, bool> switches;
  std::unordered_set<std::string> triggeredOnce;
};
