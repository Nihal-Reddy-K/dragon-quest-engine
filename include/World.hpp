#pragma once

#include <array>
#include <string>
#include <unordered_map>
#include <vector>

struct MapDefinition;
struct TileDefinition;

enum class TileType { Grass, Wall };

class World {
public:
  static constexpr int MAP_WIDTH = 20;
  static constexpr int MAP_HEIGHT = 15;
  static constexpr int TILE_SIZE = 32;

  World();

  void LoadFromMap(const MapDefinition &map,
                   const std::unordered_map<std::string, TileDefinition> &tileset);

  int GetWidth() const;
  int GetHeight() const;
  int GetTileSize() const;

  TileType GetTile(int x, int y) const;
  const std::string &GetTileId(int x, int y) const;
  bool IsWalkable(int x, int y) const;

private:
  int width = MAP_WIDTH;
  int height = MAP_HEIGHT;
  int tileSize = TILE_SIZE;
  std::array<std::array<TileType, MAP_WIDTH>, MAP_HEIGHT> tiles{};
  std::vector<std::vector<std::string>> tileIds;
  std::vector<std::vector<bool>> walkabilityGrid;
  std::unordered_map<std::string, bool> walkability;
  bool usingDynamicMap = false;
};
