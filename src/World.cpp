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
  tileIds = !map.layers.empty() ? map.layers[0].tiles : map.tiles;
  walkability.clear();
  for (const auto &kv : tileset) {
    walkability[kv.first] = kv.second.walkable;
  }

  walkabilityGrid.assign(height, std::vector<bool>(width, true));
  for (int y = 0; y < height; y++) {
    for (int x = 0; x < width; x++) {
      bool canWalk = false;
      if (!map.layers.empty()) {
        for (std::size_t li = 0; li < map.layers.size(); li++) {
          const auto &layer = map.layers[li];
          if (layer.overhead || y >= static_cast<int>(layer.tiles.size()) ||
              x >= static_cast<int>(layer.tiles[y].size())) {
            continue;
          }
          const std::string &tid = layer.tiles[y][x];
          if (tid.empty()) {
            continue;
          }
          auto it = walkability.find(tid);
          const bool tileOk = (it != walkability.end() && it->second);
          if (li == 0) {
            canWalk = tileOk;
          } else if (!tileOk) {
            canWalk = false;
          }
        }
      } else if (y < static_cast<int>(tileIds.size()) &&
                 x < static_cast<int>(tileIds[y].size())) {
        auto it = walkability.find(tileIds[y][x]);
        canWalk = (it != walkability.end() && it->second);
      }
      walkabilityGrid[y][x] = canWalk;
    }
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
    if (y < static_cast<int>(walkabilityGrid.size()) &&
        x < static_cast<int>(walkabilityGrid[y].size())) {
      return walkabilityGrid[y][x];
    }
    return false;
  }

  return tiles[y][x] == TileType::Grass;
}
