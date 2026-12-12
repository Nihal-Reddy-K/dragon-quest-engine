#include "World.hpp"
#include "data/Definitions.hpp"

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

void World::LoadFromMap(
    const MapDefinition &map,
    const std::unordered_map<std::string, TileDefinition> &tileset) {
  width = map.width;
  height = map.height;
  tileSize = map.tileSize;
  tileIds = map.tiles;
  walkability.clear();
  for (const auto &kv : tileset) {
    walkability[kv.first] = kv.second.walkable;
  }
  usingDynamicMap = true;
}

int World::GetWidth() const { return width; }

int World::GetHeight() const { return height; }

int World::GetTileSize() const { return tileSize; }

TileType World::GetTile(int x, int y) const {
  if (x < 0 || x >= width || y < 0 || y >= height) {
    return TileType::Wall;
  }

  if (usingDynamicMap) {
    return IsWalkable(x, y) ? TileType::Grass : TileType::Wall;
  }
  return tiles[y][x];
}

const std::string &World::GetTileId(int x, int y) const {
  static const std::string empty;
  if (!usingDynamicMap || x < 0 || x >= width || y < 0 || y >= height) {
    return empty;
  }
  return tileIds[y][x];
}

bool World::IsWalkable(int x, int y) const {
  if (x < 0 || x >= width || y < 0 || y >= height) {
    return false;
  }

  if (usingDynamicMap) {
    const std::string &id = tileIds[y][x];
    auto it = walkability.find(id);
    return it != walkability.end() && it->second;
  }

  return tiles[y][x] == TileType::Grass;
}
