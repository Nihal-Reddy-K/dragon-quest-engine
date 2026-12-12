#pragma once

#include "data/Definitions.hpp"
#include "raylib.h"
#include "rendering/AssetManager.hpp"
#include <string>
#include <vector>

enum class DatabaseTab {
  Tiles = 0,
  Hero = 1,
  Enemies = 2,
  Items = 3,
  Skills = 4,
  Quests = 5,
  Dialogues = 6,
  Events = 7,
  Switches = 8,
  Assets = 9
};

class DatabaseWindow {
public:
  void Open(DatabaseTab tab, const std::string &activeMapId);
  void Close();
  bool IsOpen() const;
  DatabaseTab GetActiveTab() const;

  void Render(ProjectDefinition &project, AssetManager &assets,
              std::string &activeMapId, bool &dirtyFlag, int &focusedFieldId,
              std::string &statusOut);

private:
  void DrawTilesTab(Rectangle area, ProjectDefinition &project,
                    AssetManager &assets, bool &dirtyFlag, int &focusedFieldId);
  void DrawHeroTab(Rectangle area, ProjectDefinition &project,
                   AssetManager &assets, bool &dirtyFlag, int &focusedFieldId);
  void DrawEnemiesTab(Rectangle area, ProjectDefinition &project,
                      AssetManager &assets, bool &dirtyFlag, int &focusedFieldId);
  void DrawItemsTab(Rectangle area, ProjectDefinition &project,
                    AssetManager &assets, bool &dirtyFlag, int &focusedFieldId);
  void DrawSkillsTab(Rectangle area, ProjectDefinition &project, bool &dirtyFlag,
                     int &focusedFieldId);
  void DrawQuestsTab(Rectangle area, ProjectDefinition &project, bool &dirtyFlag,
                     int &focusedFieldId);
  void DrawDialoguesTab(Rectangle area, ProjectDefinition &project,
                        bool &dirtyFlag, int &focusedFieldId);
  void DrawEventsTab(Rectangle area, ProjectDefinition &project,
                     std::string &activeMapId, bool &dirtyFlag,
                     int &focusedFieldId);
  void DrawSwitchesTab(Rectangle area, ProjectDefinition &project,
                       bool &dirtyFlag, int &focusedFieldId);
  void DrawAssetsTab(Rectangle area, ProjectDefinition &project,
                     AssetManager &assets, bool &dirtyFlag,
                     std::string &statusOut);

  bool open = false;
  DatabaseTab activeTab = DatabaseTab::Tiles;
  std::string searchFilter;
  int selectedIndex = 0;
  int selectedSubIndex = 0;

  // Asset browser state
  std::vector<std::string> cachedAssets;
  int selectedAssetIdx = 0;
  int assetCellSize = 16;
  int assetStride = 16;
  SpriteRect pickedRect{0, 0, 16, 16};
  std::string newSwitchName = "quest_flag";
  std::string newActionType = "dialogue";
};
