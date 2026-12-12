#include "runtime/SaveManager.hpp"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

bool SaveManager::SaveGame(const std::string &savePath,
                           const RuntimeSaveData &data, std::string &errorOut) {
  std::error_code ec;
  fs::create_directories(fs::path(savePath).parent_path(), ec);
  if (ec) {
    errorOut = "Unable to create save folder: " + ec.message();
    return false;
  }

  json inv = json::array();
  for (const auto &entry : data.inventory) {
    inv.push_back({{"itemId", entry.itemId}, {"quantity", entry.quantity}});
  }

  json quests = json::object();
  for (const auto &kv : data.quests) {
    quests[kv.first] = {{"status", static_cast<int>(kv.second.status)},
                        {"counts", kv.second.objectiveCounts}};
  }

  json j = {{"projectName", data.projectName},
            {"currentMapId", data.currentMapId},
            {"playerX", data.playerX},
            {"playerY", data.playerY},
            {"level", data.level},
            {"experience", data.experience},
            {"maxHealth", data.stats.maxHealth},
            {"health", data.stats.health},
            {"attack", data.stats.attack},
            {"defense", data.stats.defense},
            {"maxMana", data.stats.maxMana},
            {"mana", data.stats.mana},
            {"magicAttack", data.stats.magicAttack},
            {"magicDefense", data.stats.magicDefense},
            {"speed", data.stats.speed},
            {"weaponId", data.weaponId},
            {"armorId", data.armorId},
            {"accessoryId", data.accessoryId},
            {"inventory", inv},
            {"defeatedEnemies", data.defeatedEnemies},
            {"openedChests", data.openedChests},
            {"switches", data.switches},
            {"triggeredEvents", data.triggeredEvents},
            {"quests", quests}};

  std::ofstream file(savePath);
  if (!file.is_open()) {
    errorOut = "Unable to write save file: " + savePath;
    return false;
  }
  file << j.dump(2) << '\n';
  return file.good();
}

bool SaveManager::LoadGame(const std::string &savePath,
                           RuntimeSaveData &dataOut, std::string &errorOut) {
  if (!fs::exists(savePath)) {
    errorOut = "Save file does not exist: " + savePath;
    return false;
  }

  std::ifstream file(savePath);
  if (!file.is_open()) {
    errorOut = "Unable to open save file: " + savePath;
    return false;
  }

  json j;
  try {
    file >> j;
  } catch (const std::exception &e) {
    errorOut = std::string("Invalid save JSON: ") + e.what();
    return false;
  }

  dataOut = RuntimeSaveData{};
  dataOut.projectName = j.value("projectName", "");
  dataOut.currentMapId = j.value("currentMapId", "");
  dataOut.playerX = j.value("playerX", 0);
  dataOut.playerY = j.value("playerY", 0);
  dataOut.level = j.value("level", 1);
  dataOut.experience = j.value("experience", 0);
  dataOut.stats.maxHealth = j.value("maxHealth", 100);
  dataOut.stats.health = j.value("health", 100);
  dataOut.stats.attack = j.value("attack", 15);
  dataOut.stats.defense = j.value("defense", 8);
  dataOut.stats.maxMana = j.value("maxMana", 30);
  dataOut.stats.mana = j.value("mana", 30);
  dataOut.stats.magicAttack = j.value("magicAttack", 10);
  dataOut.stats.magicDefense = j.value("magicDefense", 6);
  dataOut.stats.speed = j.value("speed", 10);
  dataOut.weaponId = j.value("weaponId", "");
  dataOut.armorId = j.value("armorId", "");
  dataOut.accessoryId = j.value("accessoryId", "");

  if (j.contains("inventory") && j["inventory"].is_array()) {
    for (const auto &it : j["inventory"]) {
      dataOut.inventory.push_back(
          {it.value("itemId", ""), it.value("quantity", 1)});
    }
  }
  if (j.contains("defeatedEnemies") && j["defeatedEnemies"].is_array()) {
    for (const auto &id : j["defeatedEnemies"]) {
      if (id.is_string()) {
        dataOut.defeatedEnemies.insert(id.get<std::string>());
      }
    }
  }
  if (j.contains("openedChests") && j["openedChests"].is_array()) {
    for (const auto &id : j["openedChests"]) {
      if (id.is_string()) {
        dataOut.openedChests.insert(id.get<std::string>());
      }
    }
  }
  if (j.contains("switches") && j["switches"].is_object()) {
    for (auto it = j["switches"].begin(); it != j["switches"].end(); ++it) {
      if (it.value().is_boolean()) {
        dataOut.switches[it.key()] = it.value().get<bool>();
      }
    }
  }
  if (j.contains("triggeredEvents") && j["triggeredEvents"].is_array()) {
    for (const auto &id : j["triggeredEvents"]) {
      if (id.is_string()) {
        dataOut.triggeredEvents.insert(id.get<std::string>());
      }
    }
  }
  if (j.contains("quests") && j["quests"].is_object()) {
    for (auto it = j["quests"].begin(); it != j["quests"].end(); ++it) {
      QuestProgress qp;
      qp.status = static_cast<QuestStatus>(it.value().value("status", 0));
      if (it.value().contains("counts") && it.value()["counts"].is_array()) {
        for (const auto &c : it.value()["counts"]) {
          qp.objectiveCounts.push_back(c.get<int>());
        }
      }
      dataOut.quests[it.key()] = std::move(qp);
    }
  }
  return true;
}
