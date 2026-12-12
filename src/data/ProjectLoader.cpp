#include "data/ProjectLoader.hpp"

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
            {"fallbackColor", ColorToJson(t.fallbackColor)}};
  if (!t.properties.empty()) {
    j["properties"] = t.properties;
  }
  return j;
}

EnemyTemplate ParseEnemy(const json &j) {
  EnemyTemplate e;
  e.id = j.value("id", "");
  e.name = j.value("name", e.id);
  int hp = j.value("health", 40);
  e.stats = {j.value("maxHealth", hp), hp, j.value("attack", 10),
             j.value("defense", 2)};
  e.experienceReward = j.value("experienceReward", 50);
  e.spritePath = j.value("spritePath", "assets/characters/micro_roguelike_packed.png");
  if (j.contains("sourceRect")) {
    e.sourceRect = ParseRect(j["sourceRect"], {64, 8, 8, 8});
  }
  return e;
}

json EnemyToJson(const EnemyTemplate &e) {
  return {{"id", e.id},
          {"name", e.name},
          {"maxHealth", e.stats.maxHealth},
          {"health", e.stats.health},
          {"attack", e.stats.attack},
          {"defense", e.stats.defense},
          {"experienceReward", e.experienceReward},
          {"spritePath", e.spritePath},
          {"sourceRect", RectToJson(e.sourceRect)}};
}

ItemDefinition ParseItem(const json &j) {
  ItemDefinition item;
  item.id = j.value("id", "");
  item.name = j.value("name", item.id);
  item.description = j.value("description", "");
  item.type = j.value("type", "consumable");
  item.healAmount = j.value("healAmount", 0);
  item.attackBonus = j.value("attackBonus", 0);
  item.defenseBonus = j.value("defenseBonus", 0);
  item.spritePath = j.value("spritePath", "assets/characters/micro_roguelike_packed.png");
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
          {"healAmount", item.healAmount},
          {"attackBonus", item.attackBonus},
          {"defenseBonus", item.defenseBonus},
          {"spritePath", item.spritePath},
          {"sourceRect", RectToJson(item.sourceRect)}};
}

DialogueDefinition ParseDialogue(const json &j) {
  DialogueDefinition d;
  d.id = j.value("id", "");
  if (j.contains("lines") && j["lines"].is_array()) {
    for (const auto &line : j["lines"]) {
      d.lines.push_back({line.value("speaker", ""), line.value("text", "")});
    }
  }
  return d;
}

json DialogueToJson(const DialogueDefinition &d) {
  json lines = json::array();
  for (const auto &l : d.lines) {
    lines.push_back({{"speaker", l.speaker}, {"text", l.text}});
  }
  return {{"id", d.id}, {"lines", lines}};
}

QuestDefinition ParseQuest(const json &j) {
  QuestDefinition q;
  q.id = j.value("id", "");
  q.name = j.value("name", q.id);
  q.description = j.value("description", "");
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
  return a;
}

json ActionToJson(const EventAction &a) {
  return {{"type", a.type},   {"target", a.target}, {"amount", a.amount},
          {"x", a.x},         {"y", a.y},           {"value", a.value}};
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
  e.spritePath = j.value("spritePath", "assets/characters/micro_roguelike_packed.png");
  if (j.contains("sourceRect")) {
    e.sourceRect = ParseRect(j["sourceRect"], {64, 0, 8, 8});
  }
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
          {"health", e.health},
          {"attack", e.attack},
          {"defense", e.defense},
          {"experienceReward", e.experienceReward},
          {"movement", e.movement},
          {"dialogueId", e.dialogueId},
          {"eventId", e.eventId},
          {"itemId", e.itemId},
          {"itemQty", e.itemQty},
          {"requiredSwitch", e.requiredSwitch}};
}

MapDefinition ParseMap(const json &j) {
  MapDefinition m;
  m.id = j.value("id", "");
  m.name = j.value("name", m.id);
  m.width = j.value("width", 20);
  m.height = j.value("height", 15);
  m.tileSize = j.value("tileSize", 32);
  m.spawnX = j.value("spawnX", 2);
  m.spawnY = j.value("spawnY", 2);

  if (j.contains("tiles") && j["tiles"].is_array()) {
    for (const auto &row : j["tiles"]) {
      if (row.is_array()) {
        std::vector<std::string> rowIds;
        for (const auto &cell : row) {
          rowIds.push_back(cell.is_string() ? cell.get<std::string>() : "");
        }
        m.tiles.push_back(std::move(rowIds));
      }
    }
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
  return {{"id", m.id},         {"name", m.name},       {"width", m.width},
          {"height", m.height}, {"tileSize", m.tileSize}, {"spawnX", m.spawnX},
          {"spawnY", m.spawnY}, {"tiles", m.tiles},     {"entities", entities},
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
  return {
      {"grass", "Grass", "grass", true, sheet, {85, 0, 16, 16}, {104, 166, 84, 255}, {}},
      {"flower_grass", "Flowers", "grass", true, sheet, {0, 102, 16, 16}, {123, 173, 44, 255}, {}},
      {"dirt", "Dirt Path", "dirt", true, sheet, {102, 0, 16, 16}, {180, 131, 85, 255}, {}},
      {"stone", "Stone Floor", "stone", true, sheet, {119, 0, 16, 16}, {168, 182, 183, 255}, {}},
      {"sand", "Sand", "sand", true, sheet, {136, 0, 16, 16}, {230, 218, 191, 255}, {}},
      {"shallow_water", "Shallow Water", "water", true, sheet, {68, 34, 16, 16}, {142, 212, 219, 255}, {{"speed", "slow"}}},
      {"water", "Deep Water", "water", false, sheet, {51, 17, 16, 16}, {99, 197, 207, 255}, {}},
      {"bridge", "Wood Bridge", "bridge", true, sheet, {170, 0, 16, 16}, {180, 92, 36, 255}, {}},
      {"tree", "Forest Tree", "tree", false, sheet, {221, 170, 16, 16}, {45, 115, 50, 255}, {}},
      {"wall", "Stone Wall", "wall", false, sheet, {357, 204, 16, 16}, {120, 120, 120, 255}, {}},
      {"dungeon_floor", "Dungeon Floor", "dungeon", true, sheet, {204, 0, 16, 16}, {64, 64, 64, 255}, {}},
      {"house_wall", "House Wall", "building", false, sheet, {238, 0, 16, 16}, {163, 84, 34, 255}, {}},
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

  // Load Hero
  const std::string heroFile =
      projJson.value("heroFile", "characters/hero.json");
  if (fs::exists(root / heroFile)) {
    json hj;
    if (ReadJsonFile(root / heroFile, hj, err)) {
      project.hero.id = hj.value("id", "hero");
      project.hero.name = hj.value("name", "Hero");
      int hp = hj.value("health", 100);
      project.hero.stats = {hj.value("maxHealth", hp), hp,
                            hj.value("attack", 15), hj.value("defense", 8)};
      project.hero.spritePath =
          hj.value("spritePath", "assets/characters/micro_roguelike_packed.png");
      if (hj.contains("sourceRect")) {
        project.hero.sourceRect = ParseRect(hj["sourceRect"], {32, 0, 8, 8});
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
    if (static_cast<int>(m.tiles.size()) != m.height) {
      res.AddError("Map '" + m.id + "' row count (" +
                   std::to_string(m.tiles.size()) + ") != height (" +
                   std::to_string(m.height) + ").");
      continue;
    }
    for (int y = 0; y < m.height; y++) {
      if (static_cast<int>(m.tiles[y].size()) != m.width) {
        res.AddError("Map '" + m.id + "' row " + std::to_string(y) +
                     " width != " + std::to_string(m.width) + ".");
        break;
      }
      for (int x = 0; x < m.width; x++) {
        const auto &tileId = m.tiles[y][x];
        if (project.tiles.find(tileId) == project.tiles.end()) {
          res.AddError("Map '" + m.id + "' references unknown tile '" +
                       tileId + "' at (" + std::to_string(x) + "," +
                       std::to_string(y) + ").");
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
  json heroJson = {{"id", project.hero.id},
                   {"name", project.hero.name},
                   {"maxHealth", project.hero.stats.maxHealth},
                   {"health", project.hero.stats.health},
                   {"attack", project.hero.stats.attack},
                   {"defense", project.hero.stats.defense},
                   {"spritePath", project.hero.spritePath},
                   {"sourceRect", RectToJson(project.hero.sourceRect)}};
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
                   {"enemyFiles", {"enemies/enemies.json"}},
                   {"itemFiles", {"items/items.json"}},
                   {"dialogueFiles", {"dialogues/dialogues.json"}},
                   {"questFiles", {"quests/quests.json"}},
                   {"mapFiles", mapFiles}};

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

  p.hero = {"hero",
            "Hero",
            {100, 100, 16, 8},
            "assets/characters/micro_roguelike_packed.png",
            {32, 0, 8, 8}};

  for (const auto &t : CreateDefaultTiles()) {
    p.tileOrder.push_back(t.id);
    p.tiles[t.id] = t;
  }

  EnemyTemplate slime{"slime",
                      "Slime",
                      {40, 40, 10, 2},
                      100,
                      "assets/characters/micro_roguelike_packed.png",
                      {64, 8, 8, 8}};
  p.enemyOrder.push_back(slime.id);
  p.enemies[slime.id] = slime;

  ItemDefinition potion{"healing_potion",
                        "Healing Potion",
                        "Restores 35 HP.",
                        "consumable",
                        35,
                        0,
                        0,
                        "assets/characters/micro_roguelike_packed.png",
                        {56, 64, 8, 8}};
  p.itemOrder.push_back(potion.id);
  p.items[potion.id] = potion;

  DialogueDefinition welcome{
      "guide_welcome",
      {{"Guide", "Welcome to " + p.name + "!"},
       {"Guide", "Paint tiles and place NPCs or enemies in the Editor."}}};
  p.dialogues[welcome.id] = welcome;

  MapDefinition m;
  m.id = "starter_map";
  m.name = "Starter Meadow";
  m.width = 20;
  m.height = 15;
  m.tileSize = 32;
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

  MapEntityPlacement guide;
  guide.id = "npc_guide";
  guide.type = "npc";
  guide.name = "Guide";
  guide.x = 5;
  guide.y = 6;
  guide.spritePath = "assets/characters/micro_roguelike_packed.png";
  guide.sourceRect = {64, 0, 8, 8};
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
