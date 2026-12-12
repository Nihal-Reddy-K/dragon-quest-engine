#include "editor/DatabaseWindow.hpp"
#include "ui/SimpleUI.hpp"
#include "ui/Theme.hpp"
#include <algorithm>
#include <cctype>

namespace {
bool MatchesFilter(const std::string &text, const std::string &filter) {
  if (filter.empty()) {
    return true;
  }
  auto toLower = [](std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
  };
  return toLower(text).find(toLower(filter)) != std::string::npos;
}

std::string MakeUniqueId(const std::string &base,
                         const std::vector<std::string> &existing) {
  for (int i = 1; i < 9999; i++) {
    std::string cand = base + "_" + std::to_string(i);
    if (std::find(existing.begin(), existing.end(), cand) == existing.end()) {
      return cand;
    }
  }
  return base + "_copy";
}
} // namespace

void DatabaseWindow::Open(DatabaseTab tab, const std::string & /*activeMapId*/) {
  open = true;
  activeTab = tab;
  selectedIndex = 0;
  selectedSubIndex = 0;
  cachedAssets.clear();
}

void DatabaseWindow::Close() { open = false; }
bool DatabaseWindow::IsOpen() const { return open; }
DatabaseTab DatabaseWindow::GetActiveTab() const { return activeTab; }

void DatabaseWindow::Render(ProjectDefinition &project, AssetManager &assets,
                            std::string &activeMapId, bool &dirtyFlag,
                            int &focusedFieldId, std::string &statusOut) {
  if (!open) {
    return;
  }

  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  DrawRectangle(0, 0, sw, sh, Color{10, 7, 5, 185});

  const Rectangle win{44.0f, 36.0f, static_cast<float>(sw - 88),
                      static_cast<float>(sh - 72)};
  ui::DrawShadowedBox(win, theme::PanelBg, theme::Bronze, 0.02f);

  // Title bar
  DrawRectangle(static_cast<int>(win.x + 2), static_cast<int>(win.y + 2),
                static_cast<int>(win.width - 4), 32, theme::PanelHeader);
  DrawText("Project Database & Asset Studio", static_cast<int>(win.x + 14),
           static_cast<int>(win.y + 9), 16, theme::Gold);

  if (ui::Button({win.x + win.width - 88.0f, win.y + 4.0f, 78.0f, 26.0f},
                 "Close", false, theme::Crimson)) {
    open = false;
    focusedFieldId = -1;
    return;
  }

  // Tab strip
  const char *tabNames[10] = {"Tiles",  "Hero",      "Enemies", "Items",
                              "Skills", "Quests",    "Dialog",  "Events",
                              "Switch", "Assets"};
  float tx = win.x + 12.0f;
  const float tabY = win.y + 40.0f;
  const float tabW = (win.width - 24.0f - 9.0f * 4.0f) / 10.0f;
  for (int i = 0; i < 10; i++) {
    if (ui::Button({tx, tabY, tabW, 26.0f}, tabNames[i],
                   static_cast<int>(activeTab) == i)) {
      activeTab = static_cast<DatabaseTab>(i);
      selectedIndex = 0;
      selectedSubIndex = 0;
      focusedFieldId = -1;
    }
    tx += tabW + 4.0f;
  }

  const Rectangle area{win.x + 12.0f, win.y + 74.0f, win.width - 24.0f,
                       win.height - 86.0f};
  DrawRectangleRounded(area, 0.01f, 4, theme::ViewportBg);
  DrawRectangleRoundedLinesEx(area, 0.01f, 4, 1.0f, theme::Border);

  switch (activeTab) {
  case DatabaseTab::Tiles:
    DrawTilesTab(area, project, assets, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Hero:
    DrawHeroTab(area, project, assets, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Enemies:
    DrawEnemiesTab(area, project, assets, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Items:
    DrawItemsTab(area, project, assets, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Skills:
    DrawSkillsTab(area, project, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Quests:
    DrawQuestsTab(area, project, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Dialogues:
    DrawDialoguesTab(area, project, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Events:
    DrawEventsTab(area, project, activeMapId, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Switches:
    DrawSwitchesTab(area, project, dirtyFlag, focusedFieldId);
    break;
  case DatabaseTab::Assets:
    DrawAssetsTab(area, project, assets, dirtyFlag, statusOut);
    break;
  }
}

void DatabaseWindow::DrawTilesTab(Rectangle area, ProjectDefinition &project,
                                  AssetManager &assets, bool &dirtyFlag,
                                  int &focusedFieldId) {
  const float listW = 240.0f;
  float y = area.y + 10.0f;
  ui::TextField({area.x + 10.0f, y, listW - 20.0f, 36.0f}, "Search Tiles",
                searchFilter, 200, focusedFieldId);
  y += 42.0f;

  if (ui::Button({area.x + 10.0f, y, 68.0f, 24.0f}, "+ New")) {
    TileDefinition t;
    t.id = MakeUniqueId("tile", project.tileOrder);
    t.name = "New Tile";
    t.spritePath = "assets/tilesets/roguelikeSheet_transparent.png";
    t.sourceRect = {85, 0, 16, 16};
    project.tileOrder.push_back(t.id);
    project.tiles[t.id] = t;
    selectedIndex = static_cast<int>(project.tileOrder.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 82.0f, y, 72.0f, 24.0f}, "Duplicate") &&
      selectedIndex < static_cast<int>(project.tileOrder.size())) {
    TileDefinition copy = project.tiles.at(project.tileOrder[selectedIndex]);
    copy.id = MakeUniqueId(copy.id, project.tileOrder);
    copy.name += " Copy";
    project.tileOrder.push_back(copy.id);
    project.tiles[copy.id] = copy;
    selectedIndex = static_cast<int>(project.tileOrder.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 158.0f, y, 70.0f, 24.0f}, "Delete", false,
                 theme::Crimson) &&
      project.tileOrder.size() > 1 &&
      selectedIndex < static_cast<int>(project.tileOrder.size())) {
    project.tiles.erase(project.tileOrder[selectedIndex]);
    project.tileOrder.erase(project.tileOrder.begin() + selectedIndex);
    selectedIndex = std::max(0, selectedIndex - 1);
    dirtyFlag = true;
  }
  y += 32.0f;

  for (int i = 0; i < static_cast<int>(project.tileOrder.size()); i++) {
    if (y + 26.0f > area.y + area.height - 8.0f) {
      break;
    }
    const auto &td = project.tiles.at(project.tileOrder[i]);
    if (!MatchesFilter(td.name + " " + td.id + " " + td.terrain, searchFilter)) {
      continue;
    }
    if (ui::Button({area.x + 10.0f, y, listW - 20.0f, 24.0f},
                   TextFormat("%s (%s)", td.name.c_str(), td.id.c_str()),
                   i == selectedIndex)) {
      selectedIndex = i;
      focusedFieldId = -1;
    }
    y += 28.0f;
  }

  if (selectedIndex < 0 ||
      selectedIndex >= static_cast<int>(project.tileOrder.size())) {
    return;
  }
  auto &tile = project.tiles.at(project.tileOrder[selectedIndex]);
  const float fx = area.x + listW + 16.0f;
  const float fw = area.width - listW - 32.0f;
  float fy = area.y + 14.0f;

  DrawText(TextFormat("Tile ID: %s", tile.id.c_str()), static_cast<int>(fx),
           static_cast<int>(fy), 16, theme::Gold);
  // Preview
  const Texture2D *tex = assets.GetTexture(tile.spritePath);
  Rectangle pbox{fx + fw - 72.0f, fy, 64.0f, 64.0f};
  DrawRectangleRec(pbox, theme::InputBg);
  if (tex != nullptr && tile.sourceRect.width > 0) {
    DrawTexturePro(*tex,
                   {static_cast<float>(tile.sourceRect.x),
                    static_cast<float>(tile.sourceRect.y),
                    static_cast<float>(tile.sourceRect.width),
                    static_cast<float>(tile.sourceRect.height)},
                   pbox, {0, 0}, 0, WHITE);
  }
  DrawRectangleLinesEx(pbox, 1.5f, theme::Bronze);
  fy += 28.0f;

  if (ui::TextField({fx, fy, fw - 90.0f, 38.0f}, "Name", tile.name, 201,
                    focusedFieldId)) {
    dirtyFlag = true;
  }
  fy += 44.0f;
  if (ui::TextField({fx, fy, fw - 90.0f, 38.0f}, "Terrain Type", tile.terrain,
                    202, focusedFieldId)) {
    dirtyFlag = true;
  }
  fy += 44.0f;
  if (ui::Checkbox({fx, fy, 200.0f, 24.0f}, "Walkable", tile.walkable)) {
    dirtyFlag = true;
  }
  fy += 30.0f;
  if (ui::TextField({fx, fy, fw, 38.0f}, "Sprite Path", tile.spritePath, 203,
                    focusedFieldId)) {
    dirtyFlag = true;
  }
  fy += 46.0f;

  const float half = (fw - 16.0f) * 0.5f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "Src X", tile.sourceRect.x,
                              1, 0, 2048);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "Src Y",
                              tile.sourceRect.y, 1, 0, 2048);
  fy += 28.0f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "Src W",
                              tile.sourceRect.width, 1, 4, 256);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "Src H",
                              tile.sourceRect.height, 1, 4, 256);
  fy += 28.0f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "Anim Frames",
                              tile.animation.frameCount, 1, 1, 16);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "Stride X",
                              tile.animation.strideX, 1, 0, 256);
}

void DatabaseWindow::DrawHeroTab(Rectangle area, ProjectDefinition &project,
                                 AssetManager &assets, bool &dirtyFlag,
                                 int &focusedFieldId) {
  auto &h = project.hero;
  const float x = area.x + 20.0f;
  const float w = (area.width - 60.0f) * 0.5f;
  float y = area.y + 16.0f;

  DrawText("Hero & Starting Attributes", static_cast<int>(x),
           static_cast<int>(y), 16, theme::Gold);
  y += 28.0f;

  dirtyFlag |= ui::TextField({x, y, w, 38.0f}, "Hero Name", h.name, 220,
                             focusedFieldId);
  y += 44.0f;
  dirtyFlag |= ui::TextField({x, y, w, 38.0f}, "Overworld Sprite", h.spritePath,
                             221, focusedFieldId);
  y += 44.0f;
  dirtyFlag |= ui::TextField({x, y, w, 38.0f}, "Portrait Path",
                             h.portraitPath, 222, focusedFieldId);
  y += 44.0f;
  dirtyFlag |= ui::TextField({x, y, w, 38.0f}, "Battle Sprite",
                             h.battleSpritePath, 223, focusedFieldId);

  const Texture2D *por = assets.GetTexture(h.portraitPath);
  if (por != nullptr) {
    Rectangle pr{x + w + 30.0f, area.y + 44.0f, 84.0f, 84.0f};
    DrawTexturePro(*por,
                   {0, 0, static_cast<float>(por->width),
                    static_cast<float>(por->height)},
                   pr, {0, 0}, 0, WHITE);
    DrawRectangleLinesEx(pr, 1.5f, theme::Bronze);
  }

  const float sx = x + w + 30.0f;
  float sy = area.y + 144.0f;
  if (ui::IntStepper({sx, sy, w, 22.0f}, "Max HP", h.stats.maxHealth, 5, 10,
                     9999)) {
    h.stats.health = h.stats.maxHealth;
    dirtyFlag = true;
  }
  sy += 26.0f;
  if (ui::IntStepper({sx, sy, w, 22.0f}, "Max MP", h.stats.maxMana, 5, 0,
                     999)) {
    h.stats.mana = h.stats.maxMana;
    dirtyFlag = true;
  }
  sy += 26.0f;
  dirtyFlag |= ui::IntStepper({sx, sy, w, 22.0f}, "Attack", h.stats.attack, 1,
                              1, 500);
  sy += 26.0f;
  dirtyFlag |= ui::IntStepper({sx, sy, w, 22.0f}, "Defense", h.stats.defense, 1,
                              0, 500);
  sy += 26.0f;
  dirtyFlag |= ui::IntStepper({sx, sy, w, 22.0f}, "Magic ATK",
                              h.stats.magicAttack, 1, 0, 500);
  sy += 26.0f;
  dirtyFlag |= ui::IntStepper({sx, sy, w, 22.0f}, "Speed", h.stats.speed, 1, 1,
                              200);
  sy += 26.0f;
  dirtyFlag |= ui::IntStepper({sx, sy, w, 22.0f}, "Crit %", h.stats.critChance,
                              1, 0, 100);
}

void DatabaseWindow::DrawEnemiesTab(Rectangle area, ProjectDefinition &project,
                                    AssetManager &assets, bool &dirtyFlag,
                                    int &focusedFieldId) {
  const float listW = 240.0f;
  float y = area.y + 10.0f;
  ui::TextField({area.x + 10.0f, y, listW - 20.0f, 36.0f}, "Search Enemies",
                searchFilter, 230, focusedFieldId);
  y += 42.0f;

  if (ui::Button({area.x + 10.0f, y, 68.0f, 24.0f}, "+ New")) {
    EnemyTemplate e;
    e.id = MakeUniqueId("enemy", project.enemyOrder);
    e.name = "New Monster";
    e.spritePath = "assets/characters/micro_roguelike_packed.png";
    e.sourceRect = {64, 8, 8, 8};
    e.battleSpritePath = "assets/enemies/slime_battle_sheet.png";
    e.battleRect = {0, 0, 141, 107};
    project.enemyOrder.push_back(e.id);
    project.enemies[e.id] = e;
    selectedIndex = static_cast<int>(project.enemyOrder.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 82.0f, y, 72.0f, 24.0f}, "Duplicate") &&
      selectedIndex < static_cast<int>(project.enemyOrder.size())) {
    EnemyTemplate copy = project.enemies.at(project.enemyOrder[selectedIndex]);
    copy.id = MakeUniqueId(copy.id, project.enemyOrder);
    copy.name += " II";
    project.enemyOrder.push_back(copy.id);
    project.enemies[copy.id] = copy;
    selectedIndex = static_cast<int>(project.enemyOrder.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 158.0f, y, 70.0f, 24.0f}, "Delete", false,
                 theme::Crimson) &&
      !project.enemyOrder.empty() &&
      selectedIndex < static_cast<int>(project.enemyOrder.size())) {
    project.enemies.erase(project.enemyOrder[selectedIndex]);
    project.enemyOrder.erase(project.enemyOrder.begin() + selectedIndex);
    selectedIndex = std::max(0, selectedIndex - 1);
    dirtyFlag = true;
  }
  y += 32.0f;

  for (int i = 0; i < static_cast<int>(project.enemyOrder.size()); i++) {
    if (y + 26.0f > area.y + area.height - 8.0f) {
      break;
    }
    const auto &en = project.enemies.at(project.enemyOrder[i]);
    if (!MatchesFilter(en.name + " " + en.id, searchFilter)) {
      continue;
    }
    if (ui::Button({area.x + 10.0f, y, listW - 20.0f, 24.0f},
                   TextFormat("%s (%s)", en.name.c_str(), en.id.c_str()),
                   i == selectedIndex)) {
      selectedIndex = i;
      focusedFieldId = -1;
    }
    y += 28.0f;
  }

  if (selectedIndex < 0 ||
      selectedIndex >= static_cast<int>(project.enemyOrder.size())) {
    return;
  }
  auto &en = project.enemies.at(project.enemyOrder[selectedIndex]);
  const float fx = area.x + listW + 16.0f;
  const float fw = area.width - listW - 32.0f;
  const float half = (fw - 16.0f) * 0.5f;
  float fy = area.y + 14.0f;

  DrawText(TextFormat("Enemy Template: %s", en.id.c_str()),
           static_cast<int>(fx), static_cast<int>(fy), 16, theme::Gold);
  const Texture2D *bt = assets.GetTexture(en.battleSpritePath);
  if (bt != nullptr && en.battleRect.width > 0) {
    Rectangle br{fx + fw - 84.0f, fy, 76.0f, 64.0f};
    DrawRectangleRec(br, theme::InputBg);
    DrawTexturePro(*bt,
                   {static_cast<float>(en.battleRect.x),
                    static_cast<float>(en.battleRect.y),
                    static_cast<float>(en.battleRect.width),
                    static_cast<float>(en.battleRect.height)},
                   br, {0, 0}, 0, WHITE);
    DrawRectangleLinesEx(br, 1.5f, theme::Bronze);
  }
  fy += 28.0f;

  dirtyFlag |= ui::TextField({fx, fy, fw - 100.0f, 38.0f}, "Name", en.name,
                             231, focusedFieldId);
  fy += 44.0f;
  dirtyFlag |= ui::TextField({fx, fy, fw - 100.0f, 38.0f},
                             "AI Profile (aggressive/defensive/healer/boss)",
                             en.aiProfile, 232, focusedFieldId);
  fy += 48.0f;

  if (ui::IntStepper({fx, fy, half, 22.0f}, "Max HP", en.stats.maxHealth, 5, 1,
                     9999)) {
    en.stats.health = en.stats.maxHealth;
    dirtyFlag = true;
  }
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "XP Reward",
                              en.experienceReward, 10, 0, 9999);
  fy += 28.0f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "Attack", en.stats.attack,
                              1, 1, 500);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "Defense",
                              en.stats.defense, 1, 0, 500);
  fy += 28.0f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "Speed", en.stats.speed, 1,
                              1, 200);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f},
                              "Phase2 HP%", en.bossPhaseThreshold, 5, 10, 90);
  fy += 32.0f;
  dirtyFlag |= ui::TextField({fx, fy, fw, 38.0f}, "Battle Sprite Sheet",
                             en.battleSpritePath, 233, focusedFieldId);
  fy += 44.0f;
  dirtyFlag |= ui::TextField({fx, fy, fw, 38.0f}, "Boss Phase Skill ID",
                             en.bossPhaseSkillId, 234, focusedFieldId);
}

void DatabaseWindow::DrawItemsTab(Rectangle area, ProjectDefinition &project,
                                  AssetManager & /*assets*/, bool &dirtyFlag,
                                  int &focusedFieldId) {
  const float listW = 240.0f;
  float y = area.y + 10.0f;
  ui::TextField({area.x + 10.0f, y, listW - 20.0f, 36.0f}, "Search Items",
                searchFilter, 240, focusedFieldId);
  y += 42.0f;

  if (ui::Button({area.x + 10.0f, y, 68.0f, 24.0f}, "+ New")) {
    ItemDefinition it;
    it.id = MakeUniqueId("item", project.itemOrder);
    it.name = "New Item";
    it.description = "Custom item.";
    project.itemOrder.push_back(it.id);
    project.items[it.id] = it;
    selectedIndex = static_cast<int>(project.itemOrder.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 82.0f, y, 72.0f, 24.0f}, "Duplicate") &&
      selectedIndex < static_cast<int>(project.itemOrder.size())) {
    ItemDefinition copy = project.items.at(project.itemOrder[selectedIndex]);
    copy.id = MakeUniqueId(copy.id, project.itemOrder);
    copy.name += " +";
    project.itemOrder.push_back(copy.id);
    project.items[copy.id] = copy;
    selectedIndex = static_cast<int>(project.itemOrder.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 158.0f, y, 70.0f, 24.0f}, "Delete", false,
                 theme::Crimson) &&
      !project.itemOrder.empty() &&
      selectedIndex < static_cast<int>(project.itemOrder.size())) {
    project.items.erase(project.itemOrder[selectedIndex]);
    project.itemOrder.erase(project.itemOrder.begin() + selectedIndex);
    selectedIndex = std::max(0, selectedIndex - 1);
    dirtyFlag = true;
  }
  y += 32.0f;

  for (int i = 0; i < static_cast<int>(project.itemOrder.size()); i++) {
    if (y + 26.0f > area.y + area.height - 8.0f) {
      break;
    }
    const auto &it = project.items.at(project.itemOrder[i]);
    if (!MatchesFilter(it.name + " " + it.id + " " + it.type, searchFilter)) {
      continue;
    }
    if (ui::Button({area.x + 10.0f, y, listW - 20.0f, 24.0f},
                   TextFormat("%s [%s]", it.name.c_str(), it.type.c_str()),
                   i == selectedIndex)) {
      selectedIndex = i;
      focusedFieldId = -1;
    }
    y += 28.0f;
  }

  if (selectedIndex < 0 ||
      selectedIndex >= static_cast<int>(project.itemOrder.size())) {
    return;
  }
  auto &item = project.items.at(project.itemOrder[selectedIndex]);
  const float fx = area.x + listW + 16.0f;
  const float fw = area.width - listW - 32.0f;
  const float half = (fw - 16.0f) * 0.5f;
  float fy = area.y + 14.0f;

  DrawText(TextFormat("Item ID: %s", item.id.c_str()), static_cast<int>(fx),
           static_cast<int>(fy), 16, theme::Gold);
  fy += 26.0f;

  dirtyFlag |= ui::TextField({fx, fy, half, 38.0f}, "Name", item.name, 241,
                             focusedFieldId);
  dirtyFlag |= ui::TextField({fx + half + 16.0f, fy, half, 38.0f},
                             "Type (consumable/weapon/armor/accessory/key)",
                             item.type, 242, focusedFieldId);
  fy += 44.0f;
  dirtyFlag |= ui::TextField({fx, fy, fw, 38.0f}, "Description",
                             item.description, 243, focusedFieldId);
  fy += 48.0f;

  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "Heal HP", item.healAmount,
                              5, 0, 999);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "Restore MP",
                              item.manaRestore, 5, 0, 999);
  fy += 28.0f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "ATK Bonus",
                              item.attackBonus, 1, 0, 200);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "DEF Bonus",
                              item.defenseBonus, 1, 0, 200);
  fy += 28.0f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "MATK Bonus",
                              item.magicAttackBonus, 1, 0, 200);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "SPD Bonus",
                              item.speedBonus, 1, 0, 100);
}

void DatabaseWindow::DrawSkillsTab(Rectangle area, ProjectDefinition &project,
                                   bool &dirtyFlag, int &focusedFieldId) {
  const float listW = 240.0f;
  float y = area.y + 10.0f;
  if (ui::Button({area.x + 10.0f, y, 106.0f, 24.0f}, "+ New Skill")) {
    SkillDefinition sk;
    sk.id = MakeUniqueId("skill", project.skillOrder);
    sk.name = "New Skill";
    project.skillOrder.push_back(sk.id);
    project.skills[sk.id] = sk;
    selectedIndex = static_cast<int>(project.skillOrder.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 122.0f, y, 106.0f, 24.0f}, "Delete", false,
                 theme::Crimson) &&
      !project.skillOrder.empty() &&
      selectedIndex < static_cast<int>(project.skillOrder.size())) {
    project.skills.erase(project.skillOrder[selectedIndex]);
    project.skillOrder.erase(project.skillOrder.begin() + selectedIndex);
    selectedIndex = std::max(0, selectedIndex - 1);
    dirtyFlag = true;
  }
  y += 32.0f;

  for (int i = 0; i < static_cast<int>(project.skillOrder.size()); i++) {
    const auto &sk = project.skills.at(project.skillOrder[i]);
    if (ui::Button({area.x + 10.0f, y, listW - 20.0f, 24.0f},
                   TextFormat("%s (%d MP)", sk.name.c_str(), sk.manaCost),
                   i == selectedIndex)) {
      selectedIndex = i;
      focusedFieldId = -1;
    }
    y += 28.0f;
  }

  if (selectedIndex < 0 ||
      selectedIndex >= static_cast<int>(project.skillOrder.size())) {
    return;
  }
  auto &sk = project.skills.at(project.skillOrder[selectedIndex]);
  const float fx = area.x + listW + 16.0f;
  const float fw = area.width - listW - 32.0f;
  const float half = (fw - 16.0f) * 0.5f;
  float fy = area.y + 14.0f;

  DrawText(TextFormat("Skill ID: %s", sk.id.c_str()), static_cast<int>(fx),
           static_cast<int>(fy), 16, theme::Gold);
  fy += 26.0f;
  dirtyFlag |= ui::TextField({fx, fy, half, 38.0f}, "Name", sk.name, 250,
                             focusedFieldId);
  dirtyFlag |= ui::TextField({fx + half + 16.0f, fy, half, 38.0f},
                             "Type (physical/magical/heal/buff)", sk.type, 251,
                             focusedFieldId);
  fy += 44.0f;
  dirtyFlag |= ui::TextField({fx, fy, half, 38.0f},
                             "Target (single/all_enemies/self)", sk.target, 252,
                             focusedFieldId);
  dirtyFlag |= ui::TextField({fx + half + 16.0f, fy, half, 38.0f},
                             "Status (poison/burn/stun/def_down/atk_up/regen)",
                             sk.statusType, 253, focusedFieldId);
  fy += 44.0f;
  dirtyFlag |= ui::TextField({fx, fy, fw, 38.0f}, "Description", sk.description,
                             254, focusedFieldId);
  fy += 48.0f;

  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "MP Cost", sk.manaCost, 1,
                              0, 200);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "Power",
                              sk.power, 5, 0, 500);
  fy += 28.0f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "Status %",
                              sk.statusChance, 5, 0, 100);
  dirtyFlag |= ui::IntStepper({fx + half + 16.0f, fy, half, 22.0f}, "Duration",
                              sk.statusDuration, 1, 1, 10);
}

void DatabaseWindow::DrawQuestsTab(Rectangle area, ProjectDefinition &project,
                                   bool &dirtyFlag, int &focusedFieldId) {
  const float listW = 240.0f;
  float y = area.y + 10.0f;
  if (ui::Button({area.x + 10.0f, y, 106.0f, 24.0f}, "+ New Quest")) {
    QuestDefinition q;
    q.id = MakeUniqueId("quest", project.questOrder);
    q.name = "New Quest";
    q.objectives.push_back({"kill", "slime", "Defeat Slimes", 1});
    project.questOrder.push_back(q.id);
    project.quests[q.id] = q;
    selectedIndex = static_cast<int>(project.questOrder.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 122.0f, y, 106.0f, 24.0f}, "Delete", false,
                 theme::Crimson) &&
      !project.questOrder.empty() &&
      selectedIndex < static_cast<int>(project.questOrder.size())) {
    project.quests.erase(project.questOrder[selectedIndex]);
    project.questOrder.erase(project.questOrder.begin() + selectedIndex);
    selectedIndex = std::max(0, selectedIndex - 1);
    dirtyFlag = true;
  }
  y += 32.0f;

  for (int i = 0; i < static_cast<int>(project.questOrder.size()); i++) {
    const auto &q = project.quests.at(project.questOrder[i]);
    if (ui::Button({area.x + 10.0f, y, listW - 20.0f, 24.0f}, q.name.c_str(),
                   i == selectedIndex)) {
      selectedIndex = i;
      focusedFieldId = -1;
    }
    y += 28.0f;
  }

  if (selectedIndex < 0 ||
      selectedIndex >= static_cast<int>(project.questOrder.size())) {
    return;
  }
  auto &q = project.quests.at(project.questOrder[selectedIndex]);
  const float fx = area.x + listW + 16.0f;
  const float fw = area.width - listW - 32.0f;
  const float half = (fw - 16.0f) * 0.5f;
  float fy = area.y + 14.0f;

  DrawText(TextFormat("Quest ID: %s", q.id.c_str()), static_cast<int>(fx),
           static_cast<int>(fy), 16, theme::Gold);
  fy += 26.0f;
  dirtyFlag |= ui::TextField({fx, fy, half, 38.0f}, "Title", q.name, 260,
                             focusedFieldId);
  dirtyFlag |= ui::TextField({fx + half + 16.0f, fy, half, 38.0f},
                             "Category (main/side)", q.category, 261,
                             focusedFieldId);
  fy += 44.0f;
  dirtyFlag |= ui::TextField({fx, fy, fw, 38.0f}, "Description", q.description,
                             262, focusedFieldId);
  fy += 46.0f;
  dirtyFlag |= ui::IntStepper({fx, fy, half, 22.0f}, "Reward XP", q.rewardXp,
                              25, 0, 9999);
  dirtyFlag |= ui::TextField({fx + half + 16.0f, fy - 12.0f, half, 38.0f},
                             "Reward Item ID", q.rewardItemId, 263,
                             focusedFieldId);
  fy += 36.0f;

  DrawText("Objectives:", static_cast<int>(fx), static_cast<int>(fy), 14,
           theme::Gold);
  if (ui::Button({fx + 100.0f, fy - 4.0f, 110.0f, 22.0f}, "+ Objective")) {
    q.objectives.push_back({"kill", "slime", "New Objective", 1});
    dirtyFlag = true;
  }
  fy += 26.0f;
  for (std::size_t oi = 0; oi < q.objectives.size(); oi++) {
    auto &obj = q.objectives[oi];
    const int baseId = 270 + static_cast<int>(oi) * 3;
    dirtyFlag |= ui::TextField({fx, fy, 110.0f, 36.0f}, "Type", obj.type,
                               baseId, focusedFieldId);
    dirtyFlag |= ui::TextField({fx + 116.0f, fy, 140.0f, 36.0f}, "Target ID",
                               obj.targetId, baseId + 1, focusedFieldId);
    dirtyFlag |= ui::TextField({fx + 262.0f, fy, fw - 380.0f, 36.0f},
                               "Description", obj.description, baseId + 2,
                               focusedFieldId);
    dirtyFlag |= ui::IntStepper({fx + fw - 110.0f, fy + 14.0f, 110.0f, 22.0f},
                                "#", obj.requiredCount, 1, 1, 99);
    fy += 42.0f;
  }
}

void DatabaseWindow::DrawDialoguesTab(Rectangle area,
                                      ProjectDefinition &project,
                                      bool &dirtyFlag, int &focusedFieldId) {
  std::vector<std::string> ids;
  ids.reserve(project.dialogues.size());
  for (const auto &kv : project.dialogues) {
    ids.push_back(kv.first);
  }
  std::sort(ids.begin(), ids.end());

  const float listW = 220.0f;
  float y = area.y + 10.0f;
  if (ui::Button({area.x + 10.0f, y, 200.0f, 24.0f}, "+ New Dialogue")) {
    std::string nid = MakeUniqueId("dlg", ids);
    project.dialogues[nid] = {nid, {{"Speaker", "New dialogue line.", ""}}, {}};
    ids.push_back(nid);
    std::sort(ids.begin(), ids.end());
    selectedIndex =
        static_cast<int>(std::find(ids.begin(), ids.end(), nid) - ids.begin());
    dirtyFlag = true;
  }
  y += 32.0f;

  for (int i = 0; i < static_cast<int>(ids.size()); i++) {
    if (y + 26.0f > area.y + area.height - 8.0f) {
      break;
    }
    if (ui::Button({area.x + 10.0f, y, listW - 20.0f, 24.0f}, ids[i].c_str(),
                   i == selectedIndex)) {
      selectedIndex = i;
      focusedFieldId = -1;
    }
    y += 28.0f;
  }

  if (selectedIndex < 0 || selectedIndex >= static_cast<int>(ids.size())) {
    return;
  }
  auto &dlg = project.dialogues.at(ids[selectedIndex]);
  const float fx = area.x + listW + 16.0f;
  const float fw = area.width - listW - 32.0f;
  float fy = area.y + 14.0f;

  DrawText(TextFormat("Dialogue: %s", dlg.id.c_str()), static_cast<int>(fx),
           static_cast<int>(fy), 16, theme::Gold);
  if (ui::Button({fx + 220.0f, fy - 2.0f, 100.0f, 22.0f}, "+ Line")) {
    dlg.lines.push_back({"NPC", "New line...", ""});
    dirtyFlag = true;
  }
  if (ui::Button({fx + 328.0f, fy - 2.0f, 110.0f, 22.0f}, "+ Choice")) {
    dlg.choices.push_back({"Ask more...", "", "", true, "", ""});
    dirtyFlag = true;
  }
  fy += 30.0f;

  for (std::size_t li = 0; li < dlg.lines.size() && li < 5; li++) {
    const int baseId = 300 + static_cast<int>(li) * 3;
    dirtyFlag |= ui::TextField({fx, fy, 150.0f, 36.0f}, "Speaker",
                               dlg.lines[li].speaker, baseId, focusedFieldId);
    dirtyFlag |= ui::TextField({fx + 158.0f, fy, fw - 320.0f, 36.0f}, "Text",
                               dlg.lines[li].text, baseId + 1, focusedFieldId);
    dirtyFlag |= ui::TextField({fx + fw - 156.0f, fy, 156.0f, 36.0f},
                               "Portrait Path", dlg.lines[li].portraitPath,
                               baseId + 2, focusedFieldId);
    fy += 42.0f;
  }

  if (!dlg.choices.empty()) {
    fy += 6.0f;
    DrawText("Branching Choices:", static_cast<int>(fx), static_cast<int>(fy),
             14, theme::Gold);
    fy += 22.0f;
    for (std::size_t ci = 0; ci < dlg.choices.size() && ci < 3; ci++) {
      const int baseId = 340 + static_cast<int>(ci) * 3;
      dirtyFlag |= ui::TextField({fx, fy, 200.0f, 36.0f}, "Choice Label",
                                 dlg.choices[ci].text, baseId, focusedFieldId);
      dirtyFlag |= ui::TextField({fx + 208.0f, fy, 180.0f, 36.0f},
                                 "Next Dialogue ID",
                                 dlg.choices[ci].nextDialogueId, baseId + 1,
                                 focusedFieldId);
      dirtyFlag |= ui::TextField({fx + 396.0f, fy, 180.0f, 36.0f}, "Set Switch",
                                 dlg.choices[ci].setSwitch, baseId + 2,
                                 focusedFieldId);
      fy += 42.0f;
    }
  }
}

void DatabaseWindow::DrawEventsTab(Rectangle area, ProjectDefinition &project,
                                   std::string &activeMapId, bool &dirtyFlag,
                                   int &focusedFieldId) {
  if (project.maps.find(activeMapId) == project.maps.end()) {
    return;
  }
  auto &map = project.maps.at(activeMapId);

  const float listW = 230.0f;
  float y = area.y + 10.0f;
  DrawText(TextFormat("Map Events: %s", map.name.c_str()),
           static_cast<int>(area.x + 10), static_cast<int>(y), 14,
           theme::Gold);
  y += 22.0f;
  if (ui::Button({area.x + 10.0f, y, 100.0f, 24.0f}, "+ New Event")) {
    EventDefinition ev;
    ev.id = "ev_" + std::to_string(map.events.size() + 1);
    ev.name = "New Event";
    ev.trigger = "interact";
    ev.actions.push_back({"dialogue", "", 1, 0, 0, true, ""});
    map.events.push_back(ev);
    selectedIndex = static_cast<int>(map.events.size()) - 1;
    dirtyFlag = true;
  }
  if (ui::Button({area.x + 116.0f, y, 100.0f, 24.0f}, "Delete", false,
                 theme::Crimson) &&
      !map.events.empty() &&
      selectedIndex < static_cast<int>(map.events.size())) {
    map.events.erase(map.events.begin() + selectedIndex);
    selectedIndex = std::max(0, selectedIndex - 1);
    dirtyFlag = true;
  }
  y += 32.0f;

  for (int i = 0; i < static_cast<int>(map.events.size()); i++) {
    if (ui::Button({area.x + 10.0f, y, listW - 20.0f, 24.0f},
                   map.events[i].name.c_str(), i == selectedIndex)) {
      selectedIndex = i;
      focusedFieldId = -1;
    }
    y += 28.0f;
  }

  if (selectedIndex < 0 ||
      selectedIndex >= static_cast<int>(map.events.size())) {
    return;
  }
  auto &ev = map.events[selectedIndex];
  const float fx = area.x + listW + 16.0f;
  const float fw = area.width - listW - 32.0f;
  const float third = (fw - 24.0f) / 3.0f;
  float fy = area.y + 12.0f;

  dirtyFlag |= ui::TextField({fx, fy, third, 36.0f}, "Event ID", ev.id, 360,
                             focusedFieldId);
  dirtyFlag |= ui::TextField({fx + third + 12.0f, fy, third, 36.0f}, "Name",
                             ev.name, 361, focusedFieldId);
  dirtyFlag |= ui::TextField({fx + (third + 12.0f) * 2.0f, fy, third, 36.0f},
                             "Trigger (interact/enter_tile/approach/auto)",
                             ev.trigger, 362, focusedFieldId);
  fy += 42.0f;

  dirtyFlag |= ui::TextField({fx, fy, third, 36.0f}, "Target Entity ID",
                             ev.targetEntityId, 363, focusedFieldId);
  dirtyFlag |= ui::TextField({fx + third + 12.0f, fy, third, 36.0f},
                             "Required Switch", ev.requiredSwitch, 364,
                             focusedFieldId);
  dirtyFlag |= ui::Checkbox({fx + (third + 12.0f) * 2.0f, fy + 14.0f, third, 22.0f},
                            "Run Once", ev.once);
  fy += 44.0f;

  dirtyFlag |= ui::IntStepper({fx, fy, third, 22.0f}, "Tile X", ev.x, 1, -1,
                              map.width - 1);
  dirtyFlag |= ui::IntStepper({fx + third + 12.0f, fy, third, 22.0f}, "Tile Y",
                              ev.y, 1, -1, map.height - 1);
  fy += 32.0f;

  DrawText("Command Sequence:", static_cast<int>(fx), static_cast<int>(fy), 14,
           theme::Gold);
  const char *presets[6] = {"+Dialogue", "+GiveItem", "+Quest",
                            "+Switch",   "+Teleport", "+Battle"};
  const char *presetTypes[6] = {"dialogue",    "give_item", "start_quest",
                                "set_switch",  "teleport",  "battle"};
  float bx = fx + 150.0f;
  for (int p = 0; p < 6; p++) {
    if (ui::Button({bx, fy - 3.0f, 82.0f, 22.0f}, presets[p])) {
      ev.actions.push_back({presetTypes[p], "", 1, 1, 1, true, ""});
      dirtyFlag = true;
    }
    bx += 86.0f;
  }
  fy += 28.0f;

  for (std::size_t ai = 0; ai < ev.actions.size() && ai < 6; ai++) {
    auto &act = ev.actions[ai];
    const int baseId = 370 + static_cast<int>(ai) * 3;
    dirtyFlag |= ui::TextField({fx, fy, 130.0f, 36.0f}, "Action Type", act.type,
                               baseId, focusedFieldId);
    dirtyFlag |= ui::TextField({fx + 138.0f, fy, 200.0f, 36.0f},
                               "Target (ID / Map / Switch)", act.target,
                               baseId + 1, focusedFieldId);
    dirtyFlag |= ui::IntStepper({fx + 346.0f, fy + 14.0f, 115.0f, 22.0f}, "Amt",
                                act.amount, 1, 0, 999);
    dirtyFlag |= ui::IntStepper({fx + 468.0f, fy + 14.0f, 100.0f, 22.0f}, "X",
                                act.x, 1, 0, 64);
    dirtyFlag |= ui::IntStepper({fx + 574.0f, fy + 14.0f, 100.0f, 22.0f}, "Y",
                                act.y, 1, 0, 64);
    if (ui::Button({fx + fw - 34.0f, fy + 14.0f, 30.0f, 22.0f}, "X", false,
                   theme::Crimson)) {
      ev.actions.erase(ev.actions.begin() + static_cast<std::ptrdiff_t>(ai));
      dirtyFlag = true;
      break;
    }
    fy += 42.0f;
  }
}

void DatabaseWindow::DrawSwitchesTab(Rectangle area,
                                     ProjectDefinition &project,
                                     bool &dirtyFlag, int &focusedFieldId) {
  float y = area.y + 16.0f;
  const float x = area.x + 20.0f;
  DrawText("Initial World Switches", static_cast<int>(x), static_cast<int>(y),
           16, theme::Gold);
  y += 28.0f;

  ui::TextField({x, y, 260.0f, 38.0f}, "New Switch Name", newSwitchName, 400,
                focusedFieldId);
  if (ui::Button({x + 272.0f, y + 14.0f, 120.0f, 24.0f}, "+ Add Switch") &&
      !newSwitchName.empty()) {
    project.initialSwitches[newSwitchName] = false;
    dirtyFlag = true;
  }
  y += 50.0f;

  for (auto it = project.initialSwitches.begin();
       it != project.initialSwitches.end();) {
    if (ui::Checkbox({x, y, 280.0f, 24.0f}, it->first.c_str(), it->second)) {
      dirtyFlag = true;
    }
    if (ui::Button({x + 300.0f, y, 70.0f, 22.0f}, "Delete", false,
                   theme::Crimson)) {
      it = project.initialSwitches.erase(it);
      dirtyFlag = true;
      continue;
    }
    ++it;
    y += 28.0f;
  }
}

void DatabaseWindow::DrawAssetsTab(Rectangle area, ProjectDefinition &project,
                                   AssetManager &assets, bool &dirtyFlag,
                                   std::string &statusOut) {
  if (cachedAssets.empty()) {
    cachedAssets = assets.ListAssetsByExtension({".png", ".ogg"});
  }

  const float listW = 280.0f;
  float y = area.y + 12.0f;
  DrawText("Local Assets (CC0)", static_cast<int>(area.x + 12),
           static_cast<int>(y), 15, theme::Gold);
  if (ui::Button({area.x + 190.0f, y - 2.0f, 80.0f, 22.0f}, "Refresh")) {
    cachedAssets = assets.ListAssetsByExtension({".png", ".ogg"});
  }
  y += 26.0f;

  for (int i = 0; i < static_cast<int>(cachedAssets.size()); i++) {
    if (y + 24.0f > area.y + area.height - 10.0f) {
      break;
    }
    std::string shortName = cachedAssets[i];
    if (shortName.size() > 34) {
      shortName = "..." + shortName.substr(shortName.size() - 31);
    }
    if (ui::Button({area.x + 10.0f, y, listW - 20.0f, 22.0f}, shortName.c_str(),
                   i == selectedAssetIdx)) {
      selectedAssetIdx = i;
    }
    y += 25.0f;
  }

  if (selectedAssetIdx < 0 ||
      selectedAssetIdx >= static_cast<int>(cachedAssets.size())) {
    return;
  }
  const std::string &path = cachedAssets[selectedAssetIdx];
  const float px = area.x + listW + 16.0f;
  const float pw = area.width - listW - 30.0f;
  float py = area.y + 12.0f;

  DrawText(path.c_str(), static_cast<int>(px), static_cast<int>(py), 15,
           theme::Gold);
  py += 26.0f;

  if (path.size() >= 4 && path.substr(path.size() - 4) == ".ogg") {
    if (ui::Button({px, py, 160.0f, 28.0f}, "Preview Sound (SFX)")) {
      assets.PlaySfx(path);
    }
    return;
  }

  const Texture2D *tex = assets.GetTexture(path);
  if (tex == nullptr) {
    DrawText("Failed to load texture.", static_cast<int>(px),
             static_cast<int>(py), 14, theme::Crimson);
    return;
  }

  ui::IntStepper({px, py, 150.0f, 22.0f}, "Cell", assetCellSize, 8, 8, 256);
  ui::IntStepper({px + 166.0f, py, 150.0f, 22.0f}, "Stride", assetStride, 1, 8,
                 260);
  DrawText(TextFormat("Picked: x=%d y=%d %dx%d", pickedRect.x, pickedRect.y,
                      pickedRect.width, pickedRect.height),
           static_cast<int>(px + 330), static_cast<int>(py + 4), 14,
           theme::Parchment);
  py += 30.0f;

  if (!project.tileOrder.empty() &&
      ui::Button({px, py, 240.0f, 24.0f}, "Assign Picked Region to Tile 0")) {
    auto &t = project.tiles.at(project.tileOrder[0]);
    t.spritePath = path;
    t.sourceRect = pickedRect;
    dirtyFlag = true;
    statusOut = "Assigned sprite region to tile '" + t.id + "'.";
  }
  py += 32.0f;

  const Rectangle imgArea{px, py, pw, area.y + area.height - py - 12.0f};
  DrawRectangleRec(imgArea, theme::InputBg);
  const float scale =
      std::min(imgArea.width / static_cast<float>(tex->width),
               imgArea.height / static_cast<float>(tex->height));
  const Rectangle dest{imgArea.x, imgArea.y,
                       static_cast<float>(tex->width) * scale,
                       static_cast<float>(tex->height) * scale};
  DrawTexturePro(*tex,
                 {0, 0, static_cast<float>(tex->width),
                  static_cast<float>(tex->height)},
                 dest, {0, 0}, 0, WHITE);

  if (CheckCollisionPointRec(GetMousePosition(), dest) &&
      IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && assetStride > 0) {
    const Vector2 m = GetMousePosition();
    const int texX = static_cast<int>((m.x - dest.x) / scale);
    const int texY = static_cast<int>((m.y - dest.y) / scale);
    const int col = texX / assetStride;
    const int row = texY / assetStride;
    pickedRect = {col * assetStride, row * assetStride, assetCellSize,
                  assetCellSize};
  }

  Rectangle selScreen{dest.x + static_cast<float>(pickedRect.x) * scale,
                      dest.y + static_cast<float>(pickedRect.y) * scale,
                      static_cast<float>(pickedRect.width) * scale,
                      static_cast<float>(pickedRect.height) * scale};
  DrawRectangleLinesEx(selScreen, 2.0f, theme::Gold);
}
