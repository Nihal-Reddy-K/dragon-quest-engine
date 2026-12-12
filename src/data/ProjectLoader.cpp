#include "data/ProjectLoader.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

bool ReadJsonFile(const fs::path &path, json &out, std::string &errorOut) {
  if (!fs::exists(path)) {
    errorOut = "Missing file: " + path.string();
    return false;
  }

  std::ifstream file(path);
  if (!file.is_open()) {
    errorOut = "Unable to open file: " + path.string();
    return false;
  }

  try {
    file >> out;
  } catch (const std::exception &e) {
    errorOut = "Invalid JSON in " + path.string() + ": " + e.what();
    return false;
  }
  return true;
}

bool WriteJsonFile(const fs::path &path, const json &data,
                   std::string &errorOut) {
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  if (ec) {
    errorOut =
        "Failed to create directory " + path.parent_path().string() + ": " +
        ec.message();
    return false;
  }

  std::ofstream file(path);
  if (!file.is_open()) {
    errorOut = "Unable to write file: " + path.string();
    return false;
  }

  file << data.dump(2) << '\n';
  if (!file.good()) {
    errorOut = "Write failed for: " + path.string();
    return false;
  }
  return true;
}

SpriteRect ParseRect(const json &j, SpriteRect fallback = {0, 0, 16, 16}) {
  if (!j.is_object()) {
    return fallback;
  }
  return {j.value("x", fallback.x), j.value("y", fallback.y),
          j.value("width", fallback.width), j.value("height", fallback.height)};
}

json RectToJson(const SpriteRect &r) {
  return {{"x", r.x}, {"y", r.y}, {"width", r.width}, {"height", r.height}};
}

AnimationSpec ParseAnim(const json &j, AnimationSpec fallback = {}) {
  if (!j.is_object()) {
    return fallback;
  }
  return {j.value("frameCount", fallback.frameCount),
          j.value("frameDuration", fallback.frameDuration),
          j.value("directional", fallback.directional),
          j.value("strideX", fallback.strideX),
          j.value("strideY", fallback.strideY)};
}

json AnimToJson(const AnimationSpec &a) {
  return {{"frameCount", a.frameCount},
          {"frameDuration", a.frameDuration},
          {"directional", a.directional},
          {"strideX", a.strideX},
          {"strideY", a.strideY}};
}

Stats ParseStats(const json &j, Stats fallback = {}) {
  int hp = j.value("health", fallback.health);
  int mp = j.value("mana", fallback.mana);
  return {j.value("maxHealth", hp),
          hp,
          j.value("attack", fallback.attack),
          j.value("defense", fallback.defense),
          j.value("maxMana", mp),
          mp,
          j.value("magicAttack", fallback.magicAttack),
          j.value("magicDefense", fallback.magicDefense),
          j.value("speed", fallback.speed),
          j.value("critChance", fallback.critChance),
          j.value("critMultiplier", fallback.critMultiplier),
          j.value("accuracy", fallback.accuracy),
          j.value("evasion", fallback.evasion)};
}

json StatsToJson(const Stats &s) {
  return {{"maxHealth", s.maxHealth},
          {"health", s.health},
          {"attack", s.attack},
          {"defense", s.defense},
          {"maxMana", s.maxMana},
          {"mana", s.mana},
          {"magicAttack", s.magicAttack},
          {"magicDefense", s.magicDefense},
          {"speed", s.speed},
          {"critChance", s.critChance},
          {"critMultiplier", s.critMultiplier},
          {"accuracy", s.accuracy},
          {"evasion", s.evasion}};
}

ColorRGBA ParseColor(const json &j, ColorRGBA fallback = {120, 120, 120, 255}) {
  if (!j.is_object()) {
    return fallback;
  }
  return {static_cast<unsigned char>(j.value("r", static_cast<int>(fallback.r))),
          static_cast<unsigned char>(j.value("g", static_cast<int>(fallback.g))),
          static_cast<unsigned char>(j.value("b", static_cast<int>(fallback.b))),
          static_cast<unsigned char>(
              j.value("a", static_cast<int>(fallback.a)))};
}

json ColorToJson(const ColorRGBA &c) {
  return {{"r", c.r}, {"g", c.g}, {"b", c.b}, {"a", c.a}};
}

TileDefinition ParseTile(const json &j) {
  TileDefinition t;
  t.id = j.value("id", "");
  t.name = j.value("name", t.id);
  t.terrain = j.value("terrain", "ground");
  t.walkable = j.value("walkable", true);
  t.spritePath = j.value("spritePath", "");
  if (j.contains("sourceRect")) {
    t.sourceRect = ParseRect(j["sourceRect"]);
  }
  if (j.contains("fallbackColor")) {
    t.fallbackColor = ParseColor(j["fallbackColor"]);
  }
  if (j.contains("animation")) {
    t.animation = ParseAnim(j["animation"]);
  }
  if (j.contains("properties") && j["properties"].is_object()) {
    for (auto it = j["properties"].begin(); it != j["properties"].end(); ++it) {
      if (it.value().is_string()) {
        t.properties[it.key()] = it.value().get<std::string>();
      }
    }
  }
  return t;
}

json TileToJson(const TileDefinition &t) {
  json j = {{"id", t.id},
            {"name", t.name},
            {"terrain", t.terrain},
            {"walkable", t.walkable},
            {"spritePath", t.spritePath},
            {"sourceRect", RectToJson(t.sourceRect)},
            {"fallbackColor", ColorToJson(t.fallbackColor)},
            {"animation", AnimToJson(t.animation)}};
  if (!t.properties.empty()) {
    j["properties"] = t.properties;
  }
  return j;
}

SkillDefinition ParseSkill(const json &j) {
  SkillDefinition s;
  s.id = j.value("id", "");
  s.name = j.value("name", s.id);
  s.description = j.value("description", "");
  s.type = j.value("type", "physical");
  s.element = j.value("element", s.type == "magical" ? "fire" : "physical");
  s.manaCost = j.value("manaCost", 5);
  s.power = j.value("power", 20);
  s.target = j.value("target", "single");
  s.statusType = j.value("statusType", "");
  s.statusChance = j.value("statusChance", 0);
  s.statusDuration = j.value("statusDuration", 2);
  s.statusMagnitude = j.value("statusMagnitude", 4);
  s.cooldown = j.value("cooldown", 0);
  return s;
}

json SkillToJson(const SkillDefinition &s) {
  return {{"id", s.id},
          {"name", s.name},
          {"description", s.description},
          {"type", s.type},
          {"element", s.element},
          {"manaCost", s.manaCost},
          {"power", s.power},
          {"target", s.target},
          {"statusType", s.statusType},
          {"statusChance", s.statusChance},
          {"statusDuration", s.statusDuration},
          {"statusMagnitude", s.statusMagnitude},
          {"cooldown", s.cooldown}};
}

BattleAnimSet ParseBattleAnimSet(const json &j, AnimationSpec idleFallback) {
  BattleAnimSet b;
  b.idle = idleFallback;
  if (!j.is_object()) {
    return b;
  }
  if (j.contains("idle")) {
    b.idle = ParseAnim(j["idle"], idleFallback);
  }
  b.sheetCols = std::max(1, j.value("sheetCols", 5));
  b.flipFacing = j.value("flipFacing", true);
  b.attackRow = j.value("attackRow", 1);
  b.attackCol = j.value("attackCol", 0);
  b.attackFrames = j.value("attackFrames", 5);
  b.castRow = j.value("castRow", 2);
  b.castCol = j.value("castCol", 0);
  b.castFrames = j.value("castFrames", 5);
  b.hurtRow = j.value("hurtRow", 3);
  b.hurtCol = j.value("hurtCol", 0);
  b.hurtFrames = j.value("hurtFrames", 3);
  b.guardRow = j.value("guardRow", 2);
  b.guardCol = j.value("guardCol", 0);
  b.guardFrames = j.value("guardFrames", 3);
  b.defeatRow = j.value("defeatRow", 3);
  b.defeatCol = j.value("defeatCol", 0);
  b.defeatFrames = j.value("defeatFrames", 2);
  return b;
}

json BattleAnimSetToJson(const BattleAnimSet &b) {
  return {{"idle", AnimToJson(b.idle)},
          {"sheetCols", b.sheetCols},
          {"flipFacing", b.flipFacing},
          {"attackRow", b.attackRow},
          {"attackCol", b.attackCol},
          {"attackFrames", b.attackFrames},
          {"castRow", b.castRow},
          {"castCol", b.castCol},
          {"castFrames", b.castFrames},
          {"hurtRow", b.hurtRow},
          {"hurtCol", b.hurtCol},
          {"hurtFrames", b.hurtFrames},
          {"guardRow", b.guardRow},
          {"guardCol", b.guardCol},
          {"guardFrames", b.guardFrames},
          {"defeatRow", b.defeatRow},
          {"defeatCol", b.defeatCol},
          {"defeatFrames", b.defeatFrames}};
}

EnemyTemplate ParseEnemy(const json &j) {
  EnemyTemplate e;
  e.id = j.value("id", "");
  e.name = j.value("name", e.id);
  e.stats = ParseStats(j, {40, 40, 10, 2, 20, 20, 8, 4, 9, 8, 150, 92, 5});
  e.experienceReward = j.value("experienceReward", 50);
  e.aiProfile = j.value("aiProfile", "aggressive");
  if (j.contains("skills") && j["skills"].is_array()) {
    for (const auto &sk : j["skills"]) {
      if (sk.is_string()) {
        e.skills.push_back(sk.get<std::string>());
      }
    }
  }
  e.bossPhaseThreshold = j.value("bossPhaseThreshold", 50);
  e.bossPhaseSkillId = j.value("bossPhaseSkillId", "");
  if (j.contains("elementalModifiers") && j["elementalModifiers"].is_object()) {
    for (auto it = j["elementalModifiers"].begin();
         it != j["elementalModifiers"].end(); ++it) {
      if (it.value().is_number_integer()) {
        e.elementalModifiers[it.key()] = it.value().get<int>();
      }
    }
  }
  e.spritePath =
      j.value("spritePath", "assets/enemies/walk_skeleton.png");
  if (j.contains("sourceRect")) {
    e.sourceRect = ParseRect(j["sourceRect"], {0, 0, 16, 16});
  }
  if (j.contains("walkAnim")) {
    e.walkAnim = ParseAnim(j["walkAnim"], {4, 0.2f, true, 16, 16});
  }
  e.battleSpritePath = j.value("battleSpritePath", "");
  if (j.contains("battleRect")) {
    e.battleRect = ParseRect(j["battleRect"], {0, 0, 141, 107});
  }
  if (j.contains("battleAnim")) {
    e.battleAnim = ParseAnim(j["battleAnim"], {5, 0.18f, false, 141, 0});
  }
  e.battleAnimSet = ParseBattleAnimSet(j.value("battleAnimSet", json::object()),
                                       e.battleAnim);
  e.battleScale = j.value("battleScale", 1.0f);
  return e;
}

json EnemyToJson(const EnemyTemplate &e) {
  json j = StatsToJson(e.stats);
  j["id"] = e.id;
  j["name"] = e.name;
  j["experienceReward"] = e.experienceReward;
  j["aiProfile"] = e.aiProfile;
  j["skills"] = e.skills;
  j["bossPhaseThreshold"] = e.bossPhaseThreshold;
  j["bossPhaseSkillId"] = e.bossPhaseSkillId;
  j["elementalModifiers"] = e.elementalModifiers;
  j["spritePath"] = e.spritePath;
  j["sourceRect"] = RectToJson(e.sourceRect);
  j["walkAnim"] = AnimToJson(e.walkAnim);
  j["battleSpritePath"] = e.battleSpritePath;
  j["battleRect"] = RectToJson(e.battleRect);
  j["battleAnim"] = AnimToJson(e.battleAnim);
  j["battleAnimSet"] = BattleAnimSetToJson(e.battleAnimSet);
  j["battleScale"] = e.battleScale;
  return j;
}

ItemDefinition ParseItem(const json &j) {
  ItemDefinition item;
  item.id = j.value("id", "");
  item.name = j.value("name", item.id);
  item.description = j.value("description", "");
  item.type = j.value("type", "consumable");
  item.rarity = j.value("rarity", "common");
  item.healAmount = j.value("healAmount", 0);
  item.manaRestore = j.value("manaRestore", 0);
  item.attackBonus = j.value("attackBonus", 0);
  item.defenseBonus = j.value("defenseBonus", 0);
  item.magicAttackBonus = j.value("magicAttackBonus", 0);
  item.speedBonus = j.value("speedBonus", 0);
  item.maxStack = j.value("maxStack", 99);
  item.usableInBattle = j.value("usableInBattle", true);
  item.usableOutsideBattle = j.value("usableOutsideBattle", true);
  item.spritePath =
      j.value("spritePath", "assets/characters/micro_roguelike_packed.png");
  if (j.contains("sourceRect")) {
    item.sourceRect = ParseRect(j["sourceRect"], {56, 64, 8, 8});
  }
  return item;
}

json ItemToJson(const ItemDefinition &item) {
  return {{"id", item.id},
          {"name", item.name},
          {"description", item.description},
          {"type", item.type},
          {"rarity", item.rarity},
          {"healAmount", item.healAmount},
          {"manaRestore", item.manaRestore},
          {"attackBonus", item.attackBonus},
          {"defenseBonus", item.defenseBonus},
          {"magicAttackBonus", item.magicAttackBonus},
          {"speedBonus", item.speedBonus},
          {"maxStack", item.maxStack},
          {"usableInBattle", item.usableInBattle},
          {"usableOutsideBattle", item.usableOutsideBattle},
          {"spritePath", item.spritePath},
          {"sourceRect", RectToJson(item.sourceRect)}};
}

DialogueDefinition ParseDialogue(const json &j) {
  DialogueDefinition d;
  d.id = j.value("id", "");
  if (j.contains("lines") && j["lines"].is_array()) {
    for (const auto &line : j["lines"]) {
      d.lines.push_back({line.value("speaker", ""), line.value("text", ""),
                         line.value("portraitPath", "")});
    }
  }
  if (j.contains("choices") && j["choices"].is_array()) {
    for (const auto &ch : j["choices"]) {
      d.choices.push_back({ch.value("text", ""),
                           ch.value("nextDialogueId", ""),
                           ch.value("setSwitch", ""),
                           ch.value("switchValue", true),
                           ch.value("startQuestId", ""),
                           ch.value("requiredSwitch", "")});
    }
  }
  return d;
}

json DialogueToJson(const DialogueDefinition &d) {
  json lines = json::array();
  for (const auto &l : d.lines) {
    lines.push_back({{"speaker", l.speaker},
                     {"text", l.text},
                     {"portraitPath", l.portraitPath}});
  }
  json choices = json::array();
  for (const auto &c : d.choices) {
    choices.push_back({{"text", c.text},
                       {"nextDialogueId", c.nextDialogueId},
                       {"setSwitch", c.setSwitch},
                       {"switchValue", c.switchValue},
                       {"startQuestId", c.startQuestId},
                       {"requiredSwitch", c.requiredSwitch}});
  }
  return {{"id", d.id}, {"lines", lines}, {"choices", choices}};
}

QuestDefinition ParseQuest(const json &j) {
  QuestDefinition q;
  q.id = j.value("id", "");
  q.name = j.value("name", q.id);
  q.description = j.value("description", "");
  q.category = j.value("category", "main");
  q.prerequisiteQuestId = j.value("prerequisiteQuestId", "");
  q.rewardXp = j.value("rewardXp", 0);
  q.rewardItemId = j.value("rewardItemId", "");
  q.rewardItemQty = j.value("rewardItemQty", 1);
  if (j.contains("objectives") && j["objectives"].is_array()) {
    for (const auto &obj : j["objectives"]) {
      q.objectives.push_back({obj.value("type", "kill"),
                              obj.value("targetId", ""),
                              obj.value("description", ""),
                              obj.value("requiredCount", 1)});
    }
  }
  return q;
}

json QuestToJson(const QuestDefinition &q) {
  json objs = json::array();
  for (const auto &o : q.objectives) {
    objs.push_back({{"type", o.type},
                    {"targetId", o.targetId},
                    {"description", o.description},
                    {"requiredCount", o.requiredCount}});
  }
  return {{"id", q.id},
          {"name", q.name},
          {"description", q.description},
          {"category", q.category},
          {"prerequisiteQuestId", q.prerequisiteQuestId},
          {"objectives", objs},
          {"rewardXp", q.rewardXp},
          {"rewardItemId", q.rewardItemId},
          {"rewardItemQty", q.rewardItemQty}};
}

EventAction ParseAction(const json &j) {
  EventAction a;
  a.type = j.value("type", "");
  a.target = j.value("target", "");
  a.amount = j.value("amount", 1);
  a.x = j.value("x", 0);
  a.y = j.value("y", 0);
  a.value = j.value("value", true);
  a.elseTarget = j.value("elseTarget", "");
  return a;
}

json ActionToJson(const EventAction &a) {
  return {{"type", a.type},     {"target", a.target}, {"amount", a.amount},
          {"x", a.x},           {"y", a.y},           {"value", a.value},
          {"elseTarget", a.elseTarget}};
}

EventDefinition ParseEvent(const json &j) {
  EventDefinition ev;
  ev.id = j.value("id", "");
  ev.name = j.value("name", ev.id);
  ev.trigger = j.value("trigger", "interact");
  ev.x = j.value("x", -1);
  ev.y = j.value("y", -1);
  ev.targetEntityId = j.value("targetEntityId", "");
  ev.once = j.value("once", false);
  ev.requiredSwitch = j.value("requiredSwitch", "");
  if (j.contains("actions") && j["actions"].is_array()) {
    for (const auto &act : j["actions"]) {
      ev.actions.push_back(ParseAction(act));
    }
  }
  return ev;
}

json EventToJson(const EventDefinition &ev) {
  json actions = json::array();
  for (const auto &a : ev.actions) {
    actions.push_back(ActionToJson(a));
  }
  return {{"id", ev.id},
          {"name", ev.name},
          {"trigger", ev.trigger},
          {"x", ev.x},
          {"y", ev.y},
          {"targetEntityId", ev.targetEntityId},
          {"once", ev.once},
          {"requiredSwitch", ev.requiredSwitch},
          {"actions", actions}};
}

MapEntityPlacement ParseEntity(const json &j) {
  MapEntityPlacement e;
  e.id = j.value("id", "");
  e.type = j.value("type", "npc");
  e.name = j.value("name", e.id);
  e.definitionId = j.value("definitionId", "");
  e.x = j.value("x", 0);
  e.y = j.value("y", 0);
  e.spritePath =
      j.value("spritePath", "assets/characters/micro_roguelike_packed.png");
  if (j.contains("sourceRect")) {
    e.sourceRect = ParseRect(j["sourceRect"], {0, 0, 16, 16});
  }
  if (j.contains("anim")) {
    e.anim = ParseAnim(j["anim"]);
  }
  e.portraitPath = j.value("portraitPath", "");
  e.health = j.value("health", 40);
  e.attack = j.value("attack", 10);
  e.defense = j.value("defense", 2);
  e.experienceReward = j.value("experienceReward", 50);
  e.movement = j.value("movement", "static");
  e.dialogueId = j.value("dialogueId", "");
  e.eventId = j.value("eventId", "");
  e.itemId = j.value("itemId", "");
  e.itemQty = j.value("itemQty", 1);
  e.requiredSwitch = j.value("requiredSwitch", "");
  e.requiredQuestId = j.value("requiredQuestId", "");
  if (j.contains("encounterEnemies") && j["encounterEnemies"].is_array()) {
    for (const auto &en : j["encounterEnemies"]) {
      if (en.is_string()) {
        e.encounterEnemies.push_back(en.get<std::string>());
      }
    }
  }
  return e;
}

json EntityToJson(const MapEntityPlacement &e) {
  return {{"id", e.id},
          {"type", e.type},
          {"name", e.name},
          {"definitionId", e.definitionId},
          {"x", e.x},
          {"y", e.y},
          {"spritePath", e.spritePath},
          {"sourceRect", RectToJson(e.sourceRect)},
          {"anim", AnimToJson(e.anim)},
          {"portraitPath", e.portraitPath},
          {"health", e.health},
          {"attack", e.attack},
          {"defense", e.defense},
          {"experienceReward", e.experienceReward},
          {"movement", e.movement},
          {"dialogueId", e.dialogueId},
          {"eventId", e.eventId},
          {"itemId", e.itemId},
          {"itemQty", e.itemQty},
          {"requiredSwitch", e.requiredSwitch},
          {"requiredQuestId", e.requiredQuestId},
          {"encounterEnemies", e.encounterEnemies}};
}

std::vector<std::vector<std::string>> ParseTileGrid(const json &arr) {
  std::vector<std::vector<std::string>> grid;
  if (!arr.is_array()) {
    return grid;
  }
  for (const auto &row : arr) {
    if (row.is_array()) {
      std::vector<std::string> rowIds;
      for (const auto &cell : row) {
        rowIds.push_back(cell.is_string() ? cell.get<std::string>() : "");
      }
      grid.push_back(std::move(rowIds));
    }
  }
  return grid;
}

MapDefinition ParseMap(const json &j) {
  MapDefinition m;
  m.id = j.value("id", "");
  m.name = j.value("name", m.id);
  m.width = j.value("width", 20);
  m.height = j.value("height", 15);
  m.tileSize = j.value("tileSize", 32);
  m.musicPath = j.value("musicPath", "");
  m.battleBackgroundPath = j.value("battleBackgroundPath", "");
  m.spawnX = j.value("spawnX", 2);
  m.spawnY = j.value("spawnY", 2);

  if (j.contains("tiles")) {
    m.tiles = ParseTileGrid(j["tiles"]);
  }

  if (j.contains("layers") && j["layers"].is_array() && !j["layers"].empty()) {
    for (const auto &lj : j["layers"]) {
      MapLayer layer;
      layer.name = lj.value("name", "Layer");
      layer.visible = lj.value("visible", true);
      layer.locked = lj.value("locked", false);
      layer.overhead = lj.value("overhead", false);
      layer.tiles = ParseTileGrid(lj["tiles"]);
      m.layers.push_back(std::move(layer));
    }
    if (m.tiles.empty() && !m.layers[0].tiles.empty()) {
      m.tiles = m.layers[0].tiles;
    }
  } else if (!m.tiles.empty()) {
    // Auto-create multi-layer structure from legacy single-grid map
    MapLayer ground{"Ground", true, false, false, m.tiles};
    MapLayer deco{"Decoration", true, false, false,
                  std::vector<std::vector<std::string>>(
                      m.height, std::vector<std::string>(m.width, ""))};
    MapLayer objects{"Objects", true, false, false,
                     std::vector<std::vector<std::string>>(
                         m.height, std::vector<std::string>(m.width, ""))};
    MapLayer overhead{"Overhead", true, false, true,
                      std::vector<std::vector<std::string>>(
                          m.height, std::vector<std::string>(m.width, ""))};
    m.layers = {std::move(ground), std::move(deco), std::move(objects),
                std::move(overhead)};
  }

  if (j.contains("entities") && j["entities"].is_array()) {
    for (const auto &ent : j["entities"]) {
      m.entities.push_back(ParseEntity(ent));
    }
  }
  if (j.contains("events") && j["events"].is_array()) {
    for (const auto &ev : j["events"]) {
      m.events.push_back(ParseEvent(ev));
    }
  }
  return m;
}

json MapToJson(const MapDefinition &m) {
  json entities = json::array();
  for (const auto &e : m.entities) {
    entities.push_back(EntityToJson(e));
  }
  json events = json::array();
  for (const auto &ev : m.events) {
    events.push_back(EventToJson(ev));
  }
  json layers = json::array();
  for (const auto &l : m.layers) {
    layers.push_back({{"name", l.name},
                      {"visible", l.visible},
                      {"locked", l.locked},
                      {"overhead", l.overhead},
                      {"tiles", l.tiles}});
  }
  return {{"id", m.id},
          {"name", m.name},
          {"width", m.width},
          {"height", m.height},
          {"tileSize", m.tileSize},
          {"musicPath", m.musicPath},
          {"battleBackgroundPath", m.battleBackgroundPath},
          {"spawnX", m.spawnX},
          {"spawnY", m.spawnY},
          {"tiles", !m.layers.empty() ? m.layers[0].tiles : m.tiles},
          {"layers", layers},
          {"entities", entities},
          {"events", events}};
}

std::vector<std::string> ExtractFileList(const json &proj, const char *key) {
  std::vector<std::string> list;
  if (!proj.contains(key)) {
    return list;
  }
  if (proj[key].is_string()) {
    list.push_back(proj[key].get<std::string>());
  } else if (proj[key].is_array()) {
    for (const auto &item : proj[key]) {
      if (item.is_string()) {
        list.push_back(item.get<std::string>());
      }
    }
  }
  return list;
}

template <typename Fn>
void LoadArrayOrObjectFile(const fs::path &path, const char *wrapperKey,
                           ValidationResult &result, Fn &&onItem) {
  json data;
  std::string err;
  if (!ReadJsonFile(path, data, err)) {
    result.AddError(err);
    return;
  }

  if (data.is_array()) {
    for (const auto &elem : data) {
      onItem(elem);
    }
  } else if (data.is_object() && data.contains(wrapperKey) &&
             data[wrapperKey].is_array()) {
    for (const auto &elem : data[wrapperKey]) {
      onItem(elem);
    }
  } else if (data.is_object()) {
    onItem(data);
  } else {
    result.AddError("Unexpected JSON format in " + path.string());
  }
}

} // namespace

std::vector<TileDefinition> ProjectLoader::CreateDefaultTiles() {
  const std::string sheet = "assets/tilesets/roguelikeSheet_transparent.png";
  const std::string dungeonSheet =
      "assets/tilesets/roguelikeDungeon_transparent.png";
  return {
      {"grass", "Grass", "grass", true, sheet, {85, 0, 16, 16}, {104, 166, 84, 255}, {}, {}},
      {"flower_grass", "Flowers", "grass", true, sheet, {476, 153, 16, 16}, {123, 173, 44, 255}, {}, {}},
      {"dirt", "Dirt Path", "dirt", true, sheet, {102, 0, 16, 16}, {180, 131, 85, 255}, {}, {}},
      {"stone", "Stone Plaza", "stone", true, sheet, {153, 0, 16, 16}, {168, 182, 183, 255}, {}, {}},
      {"sand", "Sand", "sand", true, sheet, {136, 0, 16, 16}, {230, 218, 191, 255}, {}, {}},
      {"shallow_water", "Shallow Water", "water", true, sheet, {0, 0, 16, 16}, {142, 212, 219, 255}, {2, 0.55f, false, 17, 0}, {{"speed", "slow"}}},
      {"water", "Deep Water", "water", false, sheet, {51, 17, 16, 16}, {99, 197, 207, 255}, {}, {}},
      {"bridge", "Wood Bridge", "bridge", true, sheet, {136, 34, 16, 16}, {180, 92, 36, 255}, {}, {}},
      {"tree", "Forest Tree", "tree", false, sheet, {221, 187, 16, 16}, {45, 115, 50, 255}, {}, {}},
      {"wall", "Stone Wall", "wall", false, dungeonSheet, {170, 0, 16, 16}, {120, 120, 120, 255}, {}, {}},
      {"dungeon_floor", "Dungeon Floor", "dungeon", true, dungeonSheet, {272, 204, 16, 16}, {64, 64, 64, 255}, {}, {}},
      {"house_wall", "House Wall", "building", false, sheet, {578, 255, 16, 16}, {163, 84, 34, 255}, {}, {}},
      {"house_roof", "House Roof", "building", false, sheet, {595, 408, 16, 16}, {185, 125, 72, 255}, {}, {}},
      {"wood_floor", "Wood Floor", "indoor", true, sheet, {85, 34, 16, 16}, {160, 110, 68, 255}, {}, {}},
      {"banner", "Wall Banner", "decor", true, sheet, {425, 0, 16, 16}, {180, 60, 50, 255}, {}, {}},
  };
}

ProjectDefinition ProjectLoader::LoadProject(const std::string &projectDir,
                                             ValidationResult &result) {
  ProjectDefinition project;
  project.rootPath = projectDir;
  result = ValidationResult{};

  const fs::path root(projectDir);
  json projJson;
  std::string err;
  if (!ReadJsonFile(root / "project.json", projJson, err)) {
    result.AddError(err);
    return project;
  }

  project.name = projJson.value("name", "Untitled RPG");
  project.version = projJson.value("version", "1.0");
  project.startMapId = projJson.value("startMapId", "");

  if (projJson.contains("initialSwitches") &&
      projJson["initialSwitches"].is_object()) {
    for (auto it = projJson["initialSwitches"].begin();
         it != projJson["initialSwitches"].end(); ++it) {
      if (it.value().is_boolean()) {
        project.initialSwitches[it.key()] = it.value().get<bool>();
      }
    }
  }

  // Load Hero
  const std::string heroFile =
      projJson.value("heroFile", "characters/hero.json");
  if (fs::exists(root / heroFile)) {
    json hj;
    if (ReadJsonFile(root / heroFile, hj, err)) {
      project.hero.id = hj.value("id", "hero");
      project.hero.name = hj.value("name", "Hero");
      project.hero.stats = ParseStats(hj, project.hero.stats);
      project.hero.spritePath =
          hj.value("spritePath", "assets/characters/walk_hero.png");
      if (hj.contains("sourceRect")) {
        project.hero.sourceRect = ParseRect(hj["sourceRect"], {0, 0, 16, 16});
      }
      if (hj.contains("walkAnim")) {
        project.hero.walkAnim =
            ParseAnim(hj["walkAnim"], {4, 0.16f, true, 16, 16});
      }
      project.hero.portraitPath =
          hj.value("portraitPath", "assets/characters/portrait_hero.png");
      project.hero.battleSpritePath =
          hj.value("battleSpritePath", "assets/characters/hero_battle_sheet.png");
      if (hj.contains("battleRect")) {
        project.hero.battleRect = ParseRect(hj["battleRect"], {0, 0, 240, 104});
      }
      if (hj.contains("battleAnim")) {
        project.hero.battleAnim =
            ParseAnim(hj["battleAnim"], {5, 0.18f, false, 240, 0});
      }
      if (hj.contains("battleAnimSet")) {
        project.hero.battleAnimSet =
            ParseBattleAnimSet(hj["battleAnimSet"], project.hero.battleAnim);
      }
      if (hj.contains("skillIds") && hj["skillIds"].is_array()) {
        project.hero.skillIds.clear();
        for (const auto &sk : hj["skillIds"]) {
          if (sk.is_string()) {
            project.hero.skillIds.push_back(sk.get<std::string>());
          }
        }
      }
    } else {
      result.AddError(err);
    }
  } else {
    result.AddWarning("Hero file not found (" + heroFile +
                      "), using default Hero definition.");
  }

  // Load Tiles
  auto tileFiles = ExtractFileList(projJson, "tilesFiles");
  if (tileFiles.empty()) {
    tileFiles.push_back("tiles/tiles.json");
  }
  for (const auto &rel : tileFiles) {
    LoadArrayOrObjectFile(root / rel, "tiles", result, [&](const json &elem) {
      TileDefinition t = ParseTile(elem);
      if (t.id.empty()) {
        result.AddError("Tile definition missing 'id' in " + rel);
        return;
      }
      if (project.tiles.find(t.id) == project.tiles.end()) {
        project.tileOrder.push_back(t.id);
      }
      project.tiles[t.id] = std::move(t);
    });
  }

  // Load Skills (optional file)
  for (const auto &rel : ExtractFileList(projJson, "skillFiles")) {
    LoadArrayOrObjectFile(root / rel, "skills", result, [&](const json &elem) {
      SkillDefinition s = ParseSkill(elem);
      if (s.id.empty()) {
        result.AddError("Skill definition missing 'id' in " + rel);
        return;
      }
      if (project.skills.find(s.id) == project.skills.end()) {
        project.skillOrder.push_back(s.id);
      }
      project.skills[s.id] = std::move(s);
    });
  }

  // Load Enemies
  for (const auto &rel : ExtractFileList(projJson, "enemyFiles")) {
    LoadArrayOrObjectFile(root / rel, "enemies", result, [&](const json &elem) {
      EnemyTemplate e = ParseEnemy(elem);
      if (e.id.empty()) {
        result.AddError("Enemy definition missing 'id' in " + rel);
        return;
      }
      if (project.enemies.find(e.id) == project.enemies.end()) {
        project.enemyOrder.push_back(e.id);
      }
      project.enemies[e.id] = std::move(e);
    });
  }

  // Load Items
  for (const auto &rel : ExtractFileList(projJson, "itemFiles")) {
    LoadArrayOrObjectFile(root / rel, "items", result, [&](const json &elem) {
      ItemDefinition item = ParseItem(elem);
      if (item.id.empty()) {
        result.AddError("Item definition missing 'id' in " + rel);
        return;
      }
      if (project.items.find(item.id) == project.items.end()) {
        project.itemOrder.push_back(item.id);
      }
      project.items[item.id] = std::move(item);
    });
  }

  // Load Dialogues
  for (const auto &rel : ExtractFileList(projJson, "dialogueFiles")) {
    LoadArrayOrObjectFile(
        root / rel, "dialogues", result, [&](const json &elem) {
          DialogueDefinition d = ParseDialogue(elem);
          if (d.id.empty()) {
            result.AddError("Dialogue definition missing 'id' in " + rel);
            return;
          }
          project.dialogues[d.id] = std::move(d);
        });
  }

  // Load Quests
  for (const auto &rel : ExtractFileList(projJson, "questFiles")) {
    LoadArrayOrObjectFile(root / rel, "quests", result, [&](const json &elem) {
      QuestDefinition q = ParseQuest(elem);
      if (q.id.empty()) {
        result.AddError("Quest definition missing 'id' in " + rel);
        return;
      }
      if (project.quests.find(q.id) == project.quests.end()) {
        project.questOrder.push_back(q.id);
      }
      project.quests[q.id] = std::move(q);
    });
  }

  // Load Maps
  for (const auto &rel : ExtractFileList(projJson, "mapFiles")) {
    json mj;
    if (!ReadJsonFile(root / rel, mj, err)) {
      result.AddError(err);
      continue;
    }
    MapDefinition m = ParseMap(mj);
    if (m.id.empty()) {
      result.AddError("Map missing 'id' in " + rel);
      continue;
    }
    if (project.maps.find(m.id) == project.maps.end()) {
      project.mapOrder.push_back(m.id);
    }
    project.maps[m.id] = std::move(m);
  }

  ValidationResult structural = ValidateProject(project);
  for (const auto &e : structural.errors) {
    result.AddError(e);
  }
  for (const auto &w : structural.warnings) {
    result.AddWarning(w);
  }
  return project;
}

ValidationResult ProjectLoader::ValidateProject(const ProjectDefinition &project) {
  ValidationResult res;

  if (project.name.empty()) {
    res.AddError("Project name cannot be empty.");
  }
  if (project.maps.empty()) {
    res.AddError("Project contains no maps.");
    return res;
  }
  if (project.startMapId.empty() ||
      project.maps.find(project.startMapId) == project.maps.end()) {
    res.AddError("Project startMapId '" + project.startMapId +
                 "' does not match any loaded map.");
  }
  if (project.tiles.empty()) {
    res.AddError("Project contains no tile definitions.");
  }

  for (const auto &mapId : project.mapOrder) {
    const auto &m = project.maps.at(mapId);
    if (m.width <= 0 || m.height <= 0 || m.tileSize <= 0) {
      res.AddError("Map '" + m.id + "' has invalid dimensions or tileSize.");
      continue;
    }
    const auto &baseTiles = !m.layers.empty() ? m.layers[0].tiles : m.tiles;
    if (static_cast<int>(baseTiles.size()) != m.height) {
      res.AddError("Map '" + m.id + "' row count (" +
                   std::to_string(baseTiles.size()) + ") != height (" +
                   std::to_string(m.height) + ").");
      continue;
    }
    for (int y = 0; y < m.height; y++) {
      if (static_cast<int>(baseTiles[y].size()) != m.width) {
        res.AddError("Map '" + m.id + "' row " + std::to_string(y) +
                     " width != " + std::to_string(m.width) + ".");
        break;
      }
      for (int x = 0; x < m.width; x++) {
        const auto &tileId = baseTiles[y][x];
        if (project.tiles.find(tileId) == project.tiles.end()) {
          res.AddError("Map '" + m.id + "' references unknown tile '" +
                       tileId + "' at (" + std::to_string(x) + "," +
                       std::to_string(y) + ").");
        }
      }
    }

    for (std::size_t li = 1; li < m.layers.size(); li++) {
      const auto &layer = m.layers[li];
      if (static_cast<int>(layer.tiles.size()) != m.height) {
        res.AddError("Map '" + m.id + "' layer '" + layer.name +
                     "' row count mismatch.");
        continue;
      }
      for (int y = 0; y < m.height; y++) {
        for (int x = 0; x < m.width && x < static_cast<int>(layer.tiles[y].size());
             x++) {
          const auto &tid = layer.tiles[y][x];
          if (!tid.empty() && project.tiles.find(tid) == project.tiles.end()) {
            res.AddError("Map '" + m.id + "' layer '" + layer.name +
                         "' unknown tile '" + tid + "'.");
          }
        }
      }
    }

    if (m.spawnX < 0 || m.spawnX >= m.width || m.spawnY < 0 ||
        m.spawnY >= m.height) {
      res.AddError("Map '" + m.id + "' spawn (" + std::to_string(m.spawnX) +
                   "," + std::to_string(m.spawnY) + ") is out of bounds.");
    }

    for (const auto &ent : m.entities) {
      if (ent.x < 0 || ent.x >= m.width || ent.y < 0 || ent.y >= m.height) {
        res.AddError("Entity '" + ent.id + "' in map '" + m.id +
                     "' is out of bounds.");
      }
      if (ent.type == "enemy" && !ent.definitionId.empty() &&
          project.enemies.find(ent.definitionId) == project.enemies.end()) {
        res.AddWarning("Enemy '" + ent.id + "' references unknown template '" +
                       ent.definitionId + "'.");
      }
      if (!ent.dialogueId.empty() &&
          project.dialogues.find(ent.dialogueId) == project.dialogues.end()) {
        res.AddWarning("Entity '" + ent.id + "' references unknown dialogue '" +
                       ent.dialogueId + "'.");
      }
      if (!ent.itemId.empty() &&
          project.items.find(ent.itemId) == project.items.end()) {
        res.AddWarning("Entity '" + ent.id + "' references unknown item '" +
                       ent.itemId + "'.");
      }
    }
  }

  return res;
}

bool ProjectLoader::SaveMap(const MapDefinition &map,
                            const std::string &projectDir,
                            std::string &errorOut) {
  const fs::path mapPath = fs::path(projectDir) / "maps" / (map.id + ".json");
  return WriteJsonFile(mapPath, MapToJson(map), errorOut);
}

bool ProjectLoader::SaveProject(const ProjectDefinition &project,
                                const std::string &projectDir,
                                std::string &errorOut) {
  const fs::path root(projectDir);

  // Save Hero
  json heroJson = StatsToJson(project.hero.stats);
  heroJson["id"] = project.hero.id;
  heroJson["name"] = project.hero.name;
  heroJson["spritePath"] = project.hero.spritePath;
  heroJson["sourceRect"] = RectToJson(project.hero.sourceRect);
  heroJson["walkAnim"] = AnimToJson(project.hero.walkAnim);
  heroJson["portraitPath"] = project.hero.portraitPath;
  heroJson["battleSpritePath"] = project.hero.battleSpritePath;
  heroJson["battleRect"] = RectToJson(project.hero.battleRect);
  heroJson["battleAnim"] = AnimToJson(project.hero.battleAnim);
  heroJson["skillIds"] = project.hero.skillIds;
  if (!WriteJsonFile(root / "characters" / "hero.json", heroJson, errorOut)) {
    return false;
  }

  // Save Tiles
  json tilesArray = json::array();
  for (const auto &id : project.tileOrder) {
    auto it = project.tiles.find(id);
    if (it != project.tiles.end()) {
      tilesArray.push_back(TileToJson(it->second));
    }
  }
  if (!WriteJsonFile(root / "tiles" / "tiles.json", {{"tiles", tilesArray}},
                     errorOut)) {
    return false;
  }

  // Save Skills
  json skillsArray = json::array();
  for (const auto &id : project.skillOrder) {
    auto it = project.skills.find(id);
    if (it != project.skills.end()) {
      skillsArray.push_back(SkillToJson(it->second));
    }
  }
  if (!WriteJsonFile(root / "skills" / "skills.json", {{"skills", skillsArray}},
                     errorOut)) {
    return false;
  }

  // Save Enemies
  json enemiesArray = json::array();
  for (const auto &id : project.enemyOrder) {
    auto it = project.enemies.find(id);
    if (it != project.enemies.end()) {
      enemiesArray.push_back(EnemyToJson(it->second));
    }
  }
  if (!WriteJsonFile(root / "enemies" / "enemies.json",
                     {{"enemies", enemiesArray}}, errorOut)) {
    return false;
  }

  // Save Items
  json itemsArray = json::array();
  for (const auto &id : project.itemOrder) {
    auto it = project.items.find(id);
    if (it != project.items.end()) {
      itemsArray.push_back(ItemToJson(it->second));
    }
  }
  if (!WriteJsonFile(root / "items" / "items.json", {{"items", itemsArray}},
                     errorOut)) {
    return false;
  }

  // Save Dialogues
  json dialoguesArray = json::array();
  for (const auto &kv : project.dialogues) {
    dialoguesArray.push_back(DialogueToJson(kv.second));
  }
  if (!WriteJsonFile(root / "dialogues" / "dialogues.json",
                     {{"dialogues", dialoguesArray}}, errorOut)) {
    return false;
  }

  // Save Quests
  json questsArray = json::array();
  for (const auto &id : project.questOrder) {
    auto it = project.quests.find(id);
    if (it != project.quests.end()) {
      questsArray.push_back(QuestToJson(it->second));
    }
  }
  if (!WriteJsonFile(root / "quests" / "quests.json", {{"quests", questsArray}},
                     errorOut)) {
    return false;
  }

  // Save Maps
  json mapFiles = json::array();
  for (const auto &id : project.mapOrder) {
    auto it = project.maps.find(id);
    if (it != project.maps.end()) {
      if (!SaveMap(it->second, projectDir, errorOut)) {
        return false;
      }
      mapFiles.push_back("maps/" + it->second.id + ".json");
    }
  }

  json projJson = {{"name", project.name},
                   {"version", project.version},
                   {"startMapId", project.startMapId},
                   {"heroFile", "characters/hero.json"},
                   {"tilesFiles", {"tiles/tiles.json"}},
                   {"skillFiles", {"skills/skills.json"}},
                   {"enemyFiles", {"enemies/enemies.json"}},
                   {"itemFiles", {"items/items.json"}},
                   {"dialogueFiles", {"dialogues/dialogues.json"}},
                   {"questFiles", {"quests/quests.json"}},
                   {"mapFiles", mapFiles},
                   {"initialSwitches", project.initialSwitches}};

  return WriteJsonFile(root / "project.json", projJson, errorOut);
}

ProjectDefinition ProjectLoader::CreateTemplateProject(
    const std::string &projectName, const std::string &projectDir,
    std::string &errorOut) {
  ProjectDefinition p;
  p.name = projectName.empty() ? "New RPG Project" : projectName;
  p.version = "1.0";
  p.rootPath = projectDir;
  p.startMapId = "starter_map";

  p.hero.id = "hero";
  p.hero.name = "Hero";
  p.hero.spritePath = "assets/characters/walk_hero.png";
  p.hero.sourceRect = {0, 0, 16, 16};
  p.hero.walkAnim = {4, 0.16f, true, 16, 16};
  p.hero.portraitPath = "assets/characters/portrait_hero.png";
  p.hero.battleSpritePath = "assets/characters/hero_battle_sheet.png";
  p.hero.battleRect = {0, 0, 240, 104};

  for (const auto &t : CreateDefaultTiles()) {
    p.tileOrder.push_back(t.id);
    p.tiles[t.id] = t;
  }

  SkillDefinition slash{"power_slash", "Power Slash", "A heavy sword strike.",
                        "physical",    "physical",    4,
                        22,            "single",      "",
                        0,             0,             0,
                        0};
  SkillDefinition heal{"mending_light", "Mending Light", "Restores 35 HP.",
                       "heal",          "holy",          6,
                       35,              "self",          "",
                       0,               0,               0,
                       0};
  p.skillOrder = {slash.id, heal.id};
  p.skills[slash.id] = slash;
  p.skills[heal.id] = heal;

  EnemyTemplate slime;
  slime.id = "slime";
  slime.name = "Slime";
  slime.stats = {40, 40, 10, 2};
  slime.experienceReward = 100;
  slime.aiProfile = "aggressive";
  slime.elementalModifiers = {{"fire", 150}};
  slime.spritePath = "assets/enemies/walk_skeleton.png";
  slime.sourceRect = {0, 0, 16, 16};
  slime.walkAnim = {4, 0.2f, true, 16, 16};
  slime.battleSpritePath = "assets/enemies/slime_battle_sheet.png";
  slime.battleRect = {0, 0, 141, 107};
  slime.battleAnim = {5, 0.18f, false, 141, 0};
  p.enemyOrder.push_back(slime.id);
  p.enemies[slime.id] = slime;

  ItemDefinition potion;
  potion.id = "healing_potion";
  potion.name = "Healing Potion";
  potion.description = "Restores 40 HP.";
  potion.type = "consumable";
  potion.healAmount = 40;
  potion.spritePath = "assets/characters/micro_roguelike_packed.png";
  potion.sourceRect = {56, 64, 8, 8};
  p.itemOrder.push_back(potion.id);
  p.items[potion.id] = potion;

  DialogueDefinition welcome{
      "guide_welcome",
      {{"Guide", "Welcome to " + p.name + "!",
        "assets/characters/portrait_elder.png"},
       {"Guide", "Paint multi-layer maps and craft quests right in the Editor.",
        "assets/characters/portrait_elder.png"}},
      {}};
  p.dialogues[welcome.id] = welcome;

  MapDefinition m;
  m.id = "starter_map";
  m.name = "Starter Meadow";
  m.width = 20;
  m.height = 15;
  m.tileSize = 32;
  m.musicPath = "assets/music/theme_village.ogg";
  m.spawnX = 3;
  m.spawnY = 7;
  m.tiles.assign(m.height, std::vector<std::string>(m.width, "grass"));
  for (int x = 0; x < m.width; x++) {
    m.tiles[0][x] = "tree";
    m.tiles[m.height - 1][x] = "tree";
  }
  for (int y = 0; y < m.height; y++) {
    m.tiles[y][0] = "tree";
    m.tiles[y][m.width - 1] = "tree";
  }
  for (int x = 3; x <= 14; x++) {
    m.tiles[7][x] = "dirt";
  }
  m.layers = {
      {"Ground", true, false, false, m.tiles},
      {"Decoration", true, false, false,
       std::vector<std::vector<std::string>>(
           m.height, std::vector<std::string>(m.width, ""))},
      {"Objects", true, false, false,
       std::vector<std::vector<std::string>>(
           m.height, std::vector<std::string>(m.width, ""))},
      {"Overhead", true, false, true,
       std::vector<std::vector<std::string>>(
           m.height, std::vector<std::string>(m.width, ""))}};

  MapEntityPlacement guide;
  guide.id = "npc_guide";
  guide.type = "npc";
  guide.name = "Guide";
  guide.x = 5;
  guide.y = 6;
  guide.spritePath = "assets/characters/walk_npc1.png";
  guide.sourceRect = {0, 0, 16, 16};
  guide.anim = {4, 0.2f, true, 16, 16};
  guide.portraitPath = "assets/characters/portrait_elder.png";
  guide.dialogueId = "guide_welcome";
  m.entities.push_back(guide);

  MapEntityPlacement testSlime;
  testSlime.id = "enemy_slime_1";
  testSlime.type = "enemy";
  testSlime.name = "Slime";
  testSlime.definitionId = "slime";
  testSlime.x = 12;
  testSlime.y = 7;
  testSlime.spritePath = "assets/characters/micro_roguelike_packed.png";
  testSlime.sourceRect = {64, 8, 8, 8};
  testSlime.health = 40;
  testSlime.attack = 10;
  testSlime.defense = 2;
  testSlime.experienceReward = 100;
  m.entities.push_back(testSlime);

  p.mapOrder.push_back(m.id);
  p.maps[m.id] = std::move(m);

  SaveProject(p, projectDir, errorOut);
  return p;
}

std::vector<std::string>
ProjectLoader::ListProjects(const std::string &projectsRoot) {
  std::vector<std::string> found;
  const fs::path root(projectsRoot);
  if (!fs::exists(root) || !fs::is_directory(root)) {
    return found;
  }

  for (const auto &entry : fs::directory_iterator(root)) {
    if (entry.is_directory() &&
        fs::exists(entry.path() / "project.json")) {
      found.push_back(entry.path().filename().string());
    }
  }
  std::sort(found.begin(), found.end());
  return found;
}
