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

struct AnimationSpec {
  int frameCount = 1;
  float frameDuration = 0.22f;
  bool directional = false; // If true, columns = directions (D,U,L,R), rows = frames
  int strideX = 0;
  int strideY = 0;
};

struct TileDefinition {
  std::string id;
  std::string name;
  std::string terrain = "ground";
  bool walkable = true;
  std::string spritePath;
  SpriteRect sourceRect;
  ColorRGBA fallbackColor{104, 166, 84, 255};
  AnimationSpec animation;
  std::unordered_map<std::string, std::string> properties;
};

struct SkillDefinition {
  std::string id;
  std::string name;
  std::string description;
  std::string type = "physical"; // physical, magical, heal, buff, debuff
  std::string element = "physical"; // physical, fire, ice, lightning, earth, dark, holy
  int manaCost = 5;
  int power = 20;
  std::string target = "single"; // single, all_enemies, self
  std::string statusType;        // poison, burn, stun, bleed, def_down, atk_up, regen
  int statusChance = 0;          // 0..100
  int statusDuration = 2;
  int statusMagnitude = 4;
  int cooldown = 0;
};

struct BattleAnimSet {
  AnimationSpec idle{5, 0.18f, false, 141, 0};
  int sheetCols = 5;
  bool flipFacing = true;
  int attackRow = 1;
  int attackCol = 0;
  int attackFrames = 5;
  int castRow = 2;
  int castCol = 0;
  int castFrames = 5;
  int hurtRow = 3;
  int hurtCol = 0;
  int hurtFrames = 3;
  int guardRow = 2;
  int guardCol = 0;
  int guardFrames = 3;
  int defeatRow = 3;
  int defeatCol = 0;
  int defeatFrames = 2;
};

struct CharacterDefinition {
  std::string id = "hero";
  std::string name = "Hero";
  Stats stats;
  std::string spritePath;
  SpriteRect sourceRect{0, 0, 16, 16};
  AnimationSpec walkAnim{4, 0.16f, true, 16, 16};
  std::string portraitPath;
  std::string battleSpritePath;
  SpriteRect battleRect{0, 0, 240, 104};
  AnimationSpec battleAnim{5, 0.18f, false, 240, 0};
  BattleAnimSet battleAnimSet{
      {5, 0.18f, false, 240, 0}, 5, true, 1, 0, 5, 2, 2, 3, 3, 1, 2, 2, 2, 3, 3, 1, 2};
  std::vector<std::string> skillIds{"power_slash", "mending_light"};
};

struct ItemDefinition {
  std::string id;
  std::string name;
  std::string description;
  std::string type = "consumable"; // consumable, weapon, armor, accessory, key, material
  std::string rarity = "common";   // common, uncommon, rare, relic
  int healAmount = 0;
  int manaRestore = 0;
  int attackBonus = 0;
  int defenseBonus = 0;
  int magicAttackBonus = 0;
  int speedBonus = 0;
  int maxStack = 99;
  bool usableInBattle = true;
  bool usableOutsideBattle = true;
  std::string spritePath;
  SpriteRect sourceRect{56, 64, 8, 8};
};

struct DialogueChoice {
  std::string text;
  std::string nextDialogueId;
  std::string setSwitch;
  bool switchValue = true;
  std::string startQuestId;
  std::string requiredSwitch;
};

struct DialogueLine {
  std::string speaker;
  std::string text;
  std::string portraitPath;
};

struct DialogueDefinition {
  std::string id;
  std::vector<DialogueLine> lines;
  std::vector<DialogueChoice> choices;
};

struct EventAction {
  std::string type; // dialogue, give_item, remove_item, start_quest,
                    // complete_quest, open_door, set_switch, battle, teleport,
                    // give_xp, heal_party, branch_switch
  std::string target;
  int amount = 1;
  int x = 0;
  int y = 0;
  bool value = true;
  std::string elseTarget;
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
  std::string category = "main"; // main, side, character
  std::string prerequisiteQuestId;
  std::vector<QuestObjective> objectives;
  int rewardXp = 0;
  std::string rewardItemId;
  int rewardItemQty = 1;
};

struct MapEntityPlacement {
  std::string id;
  std::string type = "npc"; // npc, enemy, chest, door, sign, object, decoration
  std::string name;
  std::string definitionId;
  int x = 0;
  int y = 0;
  std::string spritePath;
  SpriteRect sourceRect{0, 0, 16, 16};
  AnimationSpec anim;
  std::string portraitPath;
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
  std::string requiredQuestId;
  std::vector<std::string> encounterEnemies; // Optional multi-enemy pack
};

struct MapLayer {
  std::string name = "Ground";
  bool visible = true;
  bool locked = false;
  bool overhead = false; // Drawn above characters when true
  std::vector<std::vector<std::string>> tiles;
};

struct MapDefinition {
  std::string id;
  std::string name;
  int width = 20;
  int height = 15;
  int tileSize = 32;
  std::string musicPath;
  std::string battleBackgroundPath;
  std::vector<std::vector<std::string>> tiles; // Ground layer alias for compatibility
  std::vector<MapLayer> layers;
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
  std::string aiProfile = "aggressive"; // aggressive, defensive, support, debuffer, boss
  std::vector<std::string> skills;
  int bossPhaseThreshold = 50; // HP % threshold for phase 2
  std::string bossPhaseSkillId;
  std::unordered_map<std::string, int> elementalModifiers; // element -> % (150=weak, 50=resist)
  std::string spritePath;
  SpriteRect sourceRect{0, 0, 16, 16};
  AnimationSpec walkAnim{4, 0.2f, true, 16, 16};
  std::string battleSpritePath;
  SpriteRect battleRect{0, 0, 141, 107};
  AnimationSpec battleAnim{5, 0.18f, false, 141, 0};
  BattleAnimSet battleAnimSet;
  float battleScale = 1.0f;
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
  std::unordered_map<std::string, SkillDefinition> skills;
  std::vector<std::string> skillOrder;
  std::unordered_map<std::string, DialogueDefinition> dialogues;
  std::unordered_map<std::string, QuestDefinition> quests;
  std::vector<std::string> questOrder;
  std::unordered_map<std::string, MapDefinition> maps;
  std::vector<std::string> mapOrder;
  std::unordered_map<std::string, bool> initialSwitches;
};
