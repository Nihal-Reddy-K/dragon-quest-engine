#pragma once

#include <array>

enum class TileType { Grass, Wall };

class World {
public:
  static constexpr int MAP_WIDTH = 20;
  static constexpr int MAP_HEIGHT = 15;
  static constexpr int TILE_SIZE = 32;

  World();

  TileType GetTile(int x, int y) const;
  bool IsWalkable(int x, int y) const;

private:
  std::array<std::array<TileType, MAP_WIDTH>, MAP_HEIGHT> tiles;
};