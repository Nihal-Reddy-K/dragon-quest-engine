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
    }
  }

  return outcome;
}
