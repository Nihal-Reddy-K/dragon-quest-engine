#pragma once

#include "Stats.hpp"
#include <string>
#include <unordered_map>
#include <vector>

struct SpriteRect {
  int x = 0;
  int y = 0;
  int width = 16;
  int height = 16;
};

struct ColorRGBA {
  unsigned char r = 255;
  unsigned char g = 255;
  unsigned char b = 255;
  unsigned char a = 255;
};

struct TileDefinition {
  std::string id;
  std::string name;
  std::string terrain = "ground";
  bool walkable = true;
  std::string spritePath;
  SpriteRect sourceRect;
  ColorRGBA fallbackColor{104, 166, 84, 255};
  std::unordered_map<std::string, std::string> properties;
};

struct CharacterDefinition {
  std::string id = "hero";
  std::string name = "Hero";
  Stats stats{100, 100, 15, 8};
  std::string spritePath;
  SpriteRect sourceRect{32, 0, 8, 8};
};

struct ItemDefinition {
  std::string id;
  std::string name;
  std::string description;
  std::string type = "consumable"; // consumable, weapon, armor, key
  int healAmount = 0;
  int attackBonus = 0;
  int defenseBonus = 0;
  std::string spritePath;
  SpriteRect sourceRect{56, 64, 8, 8};
};

struct DialogueLine {
  std::string speaker;
  std::string text;
};

struct DialogueDefinition {
  std::string id;
  std::vector<DialogueLine> lines;
};

struct EventAction {
  std::string type; // dialogue, give_item, remove_item, start_quest,
                    // complete_quest, open_door, set_switch, battle, teleport
  std::string target;
  int amount = 1;
  int x = 0;
  int y = 0;
  bool value = true;
};

struct EventDefinition {
  std::string id;
  std::string name;
  std::string trigger = "interact"; // interact, enter_tile, approach, auto
  int x = -1;
  int y = -1;
  std::string targetEntityId;
  bool once = false;
  std::string requiredSwitch;
  std::vector<EventAction> actions;
};

struct QuestObjective {
  std::string type = "kill"; // talk, kill, collect, reach
  std::string targetId;
  std::string description;
  int requiredCount = 1;
};

struct QuestDefinition {
  std::string id;
  std::string name;
  std::string description;
  std::vector<QuestObjective> objectives;
  int rewardXp = 0;
  std::string rewardItemId;
  int rewardItemQty = 1;
};

struct MapEntityPlacement {
  std::string id;
  std::string type = "npc"; // npc, enemy, chest, door, sign, object
  std::string name;
  std::string definitionId;
  int x = 0;
  int y = 0;
  std::string spritePath;
  SpriteRect sourceRect{64, 0, 8, 8};
  int health = 40;
  int attack = 10;
  int defense = 2;
  int experienceReward = 50;
  std::string movement = "static"; // static, wander
  std::string dialogueId;
  std::string eventId;
  std::string itemId;
  int itemQty = 1;
  std::string requiredSwitch;
};

struct MapDefinition {
  std::string id;
  std::string name;
  int width = 20;
  int height = 15;
  int tileSize = 32;
  std::vector<std::vector<std::string>> tiles;
  int spawnX = 2;
  int spawnY = 2;
  std::vector<MapEntityPlacement> entities;
  std::vector<EventDefinition> events;
};

struct EnemyTemplate {
  std::string id;
  std::string name;
  Stats stats{40, 40, 10, 2};
  int experienceReward = 50;
  std::string spritePath;
  SpriteRect sourceRect{64, 8, 8, 8};
};

struct ProjectDefinition {
  std::string name = "Untitled RPG";
  std::string version = "1.0";
  std::string rootPath;
  std::string startMapId;
  CharacterDefinition hero;
  std::unordered_map<std::string, TileDefinition> tiles;
  std::vector<std::string> tileOrder;
  std::unordered_map<std::string, EnemyTemplate> enemies;
  std::vector<std::string> enemyOrder;
  std::unordered_map<std::string, ItemDefinition> items;
  std::vector<std::string> itemOrder;
  std::unordered_map<std::string, DialogueDefinition> dialogues;
  std::unordered_map<std::string, QuestDefinition> quests;
  std::vector<std::string> questOrder;
  std::unordered_map<std::string, MapDefinition> maps;
  std::vector<std::string> mapOrder;
};
