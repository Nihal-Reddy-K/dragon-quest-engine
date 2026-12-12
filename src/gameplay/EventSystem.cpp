#include "gameplay/EventSystem.hpp"

void EventSystem::Reset() {
  switches.clear();
  triggeredOnce.clear();
}

void EventSystem::SetSwitch(const std::string &name, bool value) {
  if (!name.empty()) {
    switches[name] = value;
  }
}

bool EventSystem::GetSwitch(const std::string &name) const {
  auto it = switches.find(name);
  return it != switches.end() && it->second;
}

bool EventSystem::HasTriggered(const std::string &eventId) const {
  return triggeredOnce.find(eventId) != triggeredOnce.end();
}

bool EventSystem::CanTrigger(const EventDefinition &ev) const {
  if (ev.once && HasTriggered(ev.id)) {
    return false;
  }
  if (!ev.requiredSwitch.empty() && !GetSwitch(ev.requiredSwitch)) {
    return false;
  }
  return true;
}

EventOutcome EventSystem::ExecuteEvent(const EventDefinition &ev,
                                       const ProjectDefinition &project,
                                       Player &player, QuestSystem &quests) {
  EventOutcome outcome;
  if (!CanTrigger(ev)) {
    return outcome;
  }

  outcome.executed = true;
  if (ev.once && !ev.id.empty()) {
    triggeredOnce.insert(ev.id);
  }

  for (const auto &action : ev.actions) {
    if (action.type == "dialogue") {
      outcome.dialogueId = action.target;
    } else if (action.type == "give_item") {
      player.GetInventory().AddItem(action.target, action.amount);
      quests.NotifyCollect(player.GetInventory(), project.quests);
      auto itemIt = project.items.find(action.target);
      const std::string label =
          itemIt != project.items.end() ? itemIt->second.name : action.target;
      outcome.messages.push_back("Obtained " + label + " x" +
                                 std::to_string(action.amount) + ".");
    } else if (action.type == "remove_item") {
      if (player.GetInventory().RemoveItem(action.target, action.amount)) {
        outcome.messages.push_back("Used " + action.target + ".");
      }
    } else if (action.type == "start_quest") {
      auto qIt = project.quests.find(action.target);
      if (qIt != project.quests.end()) {
        if (quests.StartQuest(qIt->second)) {
          quests.NotifyCollect(player.GetInventory(), project.quests);
          outcome.messages.push_back("Quest Started: " + qIt->second.name);
        }
      }
    } else if (action.type == "complete_quest") {
      auto qIt = project.quests.find(action.target);
      if (qIt != project.quests.end()) {
        quests.CompleteQuest(qIt->second, player, outcome.messages);
      }
    } else if (action.type == "open_door") {
      SetSwitch(action.target, true);
      outcome.messages.push_back("Door opened!");
    } else if (action.type == "set_switch") {
      SetSwitch(action.target, action.value);
    } else if (action.type == "battle") {
      outcome.startBattle = true;
      outcome.battleEnemyId = action.target;
    } else if (action.type == "teleport") {
      outcome.teleport = true;
      outcome.targetMapId = action.target;
      outcome.targetX = action.x;
      outcome.targetY = action.y;
    } else if (action.type == "give_xp") {
      const int prevLv = player.GetLevel();
      player.GainExperience(action.amount);
      outcome.messages.push_back("Gained " + std::to_string(action.amount) +
                                 " XP!");
      if (player.GetLevel() > prevLv) {
        outcome.messages.push_back("Level up! Reached level " +
                                   std::to_string(player.GetLevel()) + "!");
      }
    } else if (action.type == "heal_party") {
      Stats s = player.GetStats();
      s.health = s.maxHealth;
      s.mana = s.maxMana;
      player.SetStats(s);
      outcome.messages.push_back("Restored full HP and MP!");
    } else if (action.type == "branch_switch") {
      outcome.dialogueId =
          GetSwitch(action.target) ? action.elseTarget : outcome.dialogueId;
    }
  }

  return outcome;
}

const std::unordered_map<std::string, bool> &
EventSystem::GetAllSwitches() const {
  return switches;
}

const std::unordered_set<std::string> &
EventSystem::GetTriggeredEvents() const {
  return triggeredOnce;
}

void EventSystem::RestoreState(
    const std::unordered_map<std::string, bool> &savedSwitches,
    const std::unordered_set<std::string> &savedTriggered) {
  switches = savedSwitches;
  triggeredOnce = savedTriggered;
}
