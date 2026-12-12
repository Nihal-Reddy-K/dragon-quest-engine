#include "World.hpp"

World::World() {
  const char *layout[MAP_HEIGHT] = {
      "WWWWWWWWWWWWWWWWWWWW", "WGGGGGGGGGGGGGGGGGGW", "WGGGGGGGGGGGGGGGGGGW",
      "WGGGGGWWWWGGGGGGGGGW", "WGGGGGWWWWGGGGGGGGGW", "WGGGGGGGGGGGGGGGGGGW",
      "WGGGGGGGGGGGGGGGGGGW", "WGGGGGGGGGGGGGGGGGGW", "WGGGGGGGGGGGGGGGGGGW",
      "WGGGGGGGGGGGGGGGGGGW", "WGGGGGGGGGGGGGGGGGGW", "WGGGGGGGGGGGGGGGGGGW",
      "WGGGGGGGGGGGGGGGGGGW", "WGGGGGGGGGGGGGGGGGGW", "WWWWWWWWWWWWWWWWWWWW"};

  for (int y = 0; y < MAP_HEIGHT; y++) {
    for (int x = 0; x < MAP_WIDTH; x++) {
      tiles[y][x] = (layout[y][x] == 'W') ? TileType::Wall : TileType::Grass;
    }
  }
}

TileType World::GetTile(int x, int y) const {
  if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT) {
    return TileType::Wall;
  }

  return tiles[y][x];
}

bool World::IsWalkable(int x, int y) const {
  return GetTile(x, y) == TileType::Grass;
}