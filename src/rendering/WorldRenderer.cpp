#include "rendering/WorldRenderer.hpp"
#include <algorithm>

void WorldRenderer::DrawSpriteRegion(AssetManager &assets,
                                     const std::string &spritePath,
                                     const SpriteRect &src, Rectangle dest,
                                     Color fallbackColor) {
  const Texture2D *tex = assets.GetTexture(spritePath);
  if (tex != nullptr && src.width > 0 && src.height > 0) {
    Rectangle source{static_cast<float>(src.x), static_cast<float>(src.y),
                     static_cast<float>(src.width),
                     static_cast<float>(src.height)};
    DrawTexturePro(*tex, source, dest, {0.0f, 0.0f}, 0.0f, WHITE);
  } else {
    DrawRectangleRec(dest, fallbackColor);
  }
}

void WorldRenderer::DrawMapTiles(
    const MapDefinition &map,
    const std::unordered_map<std::string, TileDefinition> &tiles,
    AssetManager &assets, Rectangle viewport, const RenderCamera2D &cam,
    bool showGrid) {
  const float scaledTile = static_cast<float>(map.tileSize) * cam.zoom;
  if (scaledTile <= 1.0f) {
    return;
  }

  for (int y = 0; y < map.height; y++) {
    for (int x = 0; x < map.width; x++) {
      const float sx = viewport.x + cam.offsetX + static_cast<float>(x) * scaledTile;
      const float sy = viewport.y + cam.offsetY + static_cast<float>(y) * scaledTile;

      if (sx + scaledTile < viewport.x || sx > viewport.x + viewport.width ||
          sy + scaledTile < viewport.y || sy > viewport.y + viewport.height) {
        continue;
      }

      Rectangle dest{sx, sy, scaledTile, scaledTile};
      const std::string &tileId = map.tiles[y][x];
      auto it = tiles.find(tileId);
      if (it != tiles.end()) {
        const auto &def = it->second;
        Color fallback{def.fallbackColor.r, def.fallbackColor.g,
                       def.fallbackColor.b, def.fallbackColor.a};
        DrawSpriteRegion(assets, def.spritePath, def.sourceRect, dest, fallback);
      } else {
        DrawRectangleRec(dest, MAGENTA);
      }

      if (showGrid) {
        DrawRectangleLinesEx(dest, 1.0f, Color{0, 0, 0, 45});
      }
    }
  }
}

void WorldRenderer::DrawEntityPlacement(const MapEntityPlacement &entity,
                                        int tileSize, AssetManager &assets,
                                        Rectangle viewport,
                                        const RenderCamera2D &cam,
                                        bool selected) {
  const float scaledTile = static_cast<float>(tileSize) * cam.zoom;
  const float pad = std::max(1.0f, scaledTile * 0.08f);
  Rectangle dest{
      viewport.x + cam.offsetX + static_cast<float>(entity.x) * scaledTile + pad,
      viewport.y + cam.offsetY + static_cast<float>(entity.y) * scaledTile + pad,
      scaledTile - pad * 2.0f, scaledTile - pad * 2.0f};

  Color fallback = GRAY;
  if (entity.type == "enemy") {
    fallback = RED;
  } else if (entity.type == "npc") {
    fallback = SKYBLUE;
  } else if (entity.type == "chest") {
    fallback = GOLD;
  } else if (entity.type == "door") {
    fallback = BROWN;
  } else if (entity.type == "sign") {
    fallback = ORANGE;
  }

  DrawSpriteRegion(assets, entity.spritePath, entity.sourceRect, dest, fallback);

  if (selected) {
    Rectangle box{viewport.x + cam.offsetX + static_cast<float>(entity.x) * scaledTile,
                  viewport.y + cam.offsetY + static_cast<float>(entity.y) * scaledTile,
                  scaledTile, scaledTile};
    DrawRectangleLinesEx(box, 2.5f, YELLOW);
  }
}

void WorldRenderer::DrawPlayerSprite(int tileX, int tileY, int tileSize,
                                     const CharacterDefinition &hero,
                                     AssetManager &assets, Rectangle viewport,
                                     const RenderCamera2D &cam) {
  const float scaledTile = static_cast<float>(tileSize) * cam.zoom;
  const float pad = std::max(1.0f, scaledTile * 0.06f);
  Rectangle dest{
      viewport.x + cam.offsetX + static_cast<float>(tileX) * scaledTile + pad,
      viewport.y + cam.offsetY + static_cast<float>(tileY) * scaledTile + pad,
      scaledTile - pad * 2.0f, scaledTile - pad * 2.0f};

  DrawSpriteRegion(assets, hero.spritePath, hero.sourceRect, dest, BLUE);
}
