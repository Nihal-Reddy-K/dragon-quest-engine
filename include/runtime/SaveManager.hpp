#pragma once

#include "Player.hpp"
#include "gameplay/EventSystem.hpp"
#include "gameplay/QuestSystem.hpp"
#include <string>
#include <unordered_set>

struct RuntimeSaveData {
  std::string projectName;
  std::string currentMapId;
  int playerX = 0;
  int playerY = 0;
  int level = 1;
  int experience = 0;
  Stats stats;
  std::string weaponId;
  std::string armorId;
  std::string accessoryId;
  std::vector<InventoryEntry> inventory;
  std::unordered_set<std::string> defeatedEnemies;
  std::unordered_set<std::string> openedChests;
  std::unordered_map<std::string, bool> switches;
  std::unordered_set<std::string> triggeredEvents;
  std::unordered_map<std::string, QuestProgress> quests;
};

class SaveManager {
public:
  static bool SaveGame(const std::string &savePath, const RuntimeSaveData &data,
                       std::string &errorOut);
  static bool LoadGame(const std::string &savePath, RuntimeSaveData &dataOut,
                       std::string &errorOut);
};
