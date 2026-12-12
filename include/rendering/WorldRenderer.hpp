#pragma once

#include "data/Definitions.hpp"
#include "raylib.h"
#include "rendering/AssetManager.hpp"
#include <string>
#include <unordered_map>

struct RenderCamera2D {
  float offsetX = 0.0f;
  float offsetY = 0.0f;
  float zoom = 1.0f;
};

class WorldRenderer {
public:
  static void DrawSpriteRegion(AssetManager &assets,
                               const std::string &spritePath,
                               const SpriteRect &src, Rectangle dest,
                               Color fallbackColor);

  static void DrawMapTiles(const MapDefinition &map,
                           const std::unordered_map<std::string, TileDefinition> &tiles,
                           AssetManager &assets, Rectangle viewport,
                           const RenderCamera2D &cam, bool showGrid);

  static void DrawEntityPlacement(const MapEntityPlacement &entity,
                                  int tileSize, AssetManager &assets,
                                  Rectangle viewport, const RenderCamera2D &cam,
                                  bool selected = false);

  static void DrawPlayerSprite(int tileX, int tileY, int tileSize,
                               const CharacterDefinition &hero,
                               AssetManager &assets, Rectangle viewport,
                               const RenderCamera2D &cam);
};
