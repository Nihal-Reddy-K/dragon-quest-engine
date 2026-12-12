#include "rendering/WorldRenderer.hpp"
#include <algorithm>
#include <cmath>

Camera2D WorldRenderer::ToRaylibCamera(const ViewportTransform &vt) {
  Camera2D cam{};
  cam.target = {0.0f, 0.0f};
  cam.offset = {vt.viewportX + vt.panX, vt.viewportY + vt.panY};
  cam.rotation = 0.0f;
  cam.zoom = vt.zoom > 0.001f ? vt.zoom : 1.0f;
  return cam;
}

SpriteRect WorldRenderer::ComputeAnimatedRect(SpriteRect base,
                                              const AnimationSpec &anim,
                                              float time, FacingDir dir,
                                              bool isMoving) {
  if (anim.directional) {
    const int dirCol = static_cast<int>(dir);
    int frameRow = 0;
    if (isMoving && anim.frameCount > 1 && anim.frameDuration > 0.01f) {
      frameRow = static_cast<int>(time / anim.frameDuration) % anim.frameCount;
    }
    base.x += dirCol * (anim.strideX > 0 ? anim.strideX : base.width);
    base.y += frameRow * (anim.strideY > 0 ? anim.strideY : base.height);
    return base;
  }

  if (anim.frameCount > 1 && anim.frameDuration > 0.01f) {
    const int frame =
        static_cast<int>(time / anim.frameDuration) % anim.frameCount;
    base.x += frame * anim.strideX;
    base.y += frame * anim.strideY;
  }
  return base;
}

void WorldRenderer::DrawSpriteRegion(AssetManager &assets,
                                     const std::string &spritePath,
                                     const SpriteRect &src, Rectangle dest,
                                     Color fallbackColor, Color tint,
                                     bool flipX) {
  const Texture2D *tex = assets.GetTexture(spritePath);
  if (tex != nullptr && src.width > 0 && src.height > 0) {
    Rectangle source{static_cast<float>(src.x), static_cast<float>(src.y),
                     flipX ? -static_cast<float>(src.width)
                           : static_cast<float>(src.width),
                     static_cast<float>(src.height)};
    DrawTexturePro(*tex, source, dest, {0.0f, 0.0f}, 0.0f, tint);
  } else {
    DrawRectangleRec(dest, fallbackColor);
  }
}

void WorldRenderer::DrawMapLayers(
    const MapDefinition &map,
    const std::unordered_map<std::string, TileDefinition> &tiles,
    AssetManager &assets, const ViewportTransform &vt, bool drawOverheadPass,
    bool showGrid, float animTime) {
  const float ts = static_cast<float>(map.tileSize);

  // Determine visible world bounds for culling inside BeginMode2D
  const WorldPoint tl = vt.ScreenToWorld(vt.viewportX, vt.viewportY);
  const WorldPoint br =
      vt.ScreenToWorld(vt.viewportX + vt.viewportW, vt.viewportY + vt.viewportH);
  const int minX = std::max(0, static_cast<int>(std::floor(tl.x / ts)) - 1);
  const int minY = std::max(0, static_cast<int>(std::floor(tl.y / ts)) - 1);
  const int maxX =
      std::min(map.width - 1, static_cast<int>(std::floor(br.x / ts)) + 1);
  const int maxY =
      std::min(map.height - 1, static_cast<int>(std::floor(br.y / ts)) + 1);

  auto drawGridSlice = [&](const std::vector<std::vector<std::string>> &grid,
                           bool skipEmpty) {
    for (int y = minY; y <= maxY; y++) {
      if (y >= static_cast<int>(grid.size())) {
        continue;
      }
      for (int x = minX; x <= maxX; x++) {
        if (x >= static_cast<int>(grid[y].size())) {
          continue;
        }
        const std::string &tileId = grid[y][x];
        if (skipEmpty && tileId.empty()) {
          continue;
        }
        Rectangle dest{static_cast<float>(x) * ts, static_cast<float>(y) * ts,
                       ts, ts};
        auto it = tiles.find(tileId);
        if (it != tiles.end()) {
          const auto &def = it->second;
          Color fallback{def.fallbackColor.r, def.fallbackColor.g,
                         def.fallbackColor.b, def.fallbackColor.a};
          const SpriteRect src =
              ComputeAnimatedRect(def.sourceRect, def.animation, animTime);
          DrawSpriteRegion(assets, def.spritePath, src, dest, fallback);
        } else if (!skipEmpty) {
          DrawRectangleRec(dest, MAGENTA);
        }
      }
    }
  };

  if (map.layers.empty()) {
    if (!drawOverheadPass) {
      drawGridSlice(map.tiles, false);
    }
  } else {
    for (std::size_t i = 0; i < map.layers.size(); i++) {
      const auto &layer = map.layers[i];
      if (!layer.visible || layer.overhead != drawOverheadPass) {
        continue;
      }
      drawGridSlice(layer.tiles, i > 0);
    }
  }

  if (showGrid && !drawOverheadPass) {
    const float lineThick = std::max(0.5f, 1.0f / std::max(0.4f, vt.zoom));
    for (int x = 0; x <= map.width; x++) {
      const float wx = static_cast<float>(x) * ts;
      DrawLineEx({wx, 0.0f}, {wx, static_cast<float>(map.height) * ts},
                 lineThick, Color{255, 240, 210, 38});
    }
    for (int y = 0; y <= map.height; y++) {
      const float wy = static_cast<float>(y) * ts;
      DrawLineEx({0.0f, wy}, {static_cast<float>(map.width) * ts, wy}, lineThick,
                 Color{255, 240, 210, 38});
    }
  }
}

void WorldRenderer::DrawEntityPlacement(const MapEntityPlacement &entity,
                                        int tileSize, AssetManager &assets,
                                        bool selected, float animTime,
                                        FacingDir dir, bool isMoving) {
  const float ts = static_cast<float>(tileSize);
  const float pad = ts * 0.06f;
  Rectangle dest{static_cast<float>(entity.x) * ts + pad,
                 static_cast<float>(entity.y) * ts + pad, ts - pad * 2.0f,
                 ts - pad * 2.0f};

  // Subtle shadow under character/object
  DrawEllipse(static_cast<int>(dest.x + dest.width * 0.5f),
              static_cast<int>(dest.y + dest.height - 2.0f),
              dest.width * 0.36f, dest.height * 0.14f, Color{0, 0, 0, 95});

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

  const SpriteRect src =
      ComputeAnimatedRect(entity.sourceRect, entity.anim, animTime, dir, isMoving);
  DrawSpriteRegion(assets, entity.spritePath, src, dest, fallback);

  if (selected) {
    Rectangle box{static_cast<float>(entity.x) * ts,
                  static_cast<float>(entity.y) * ts, ts, ts};
    DrawRectangleLinesEx(box, 2.0f, Color{214, 169, 84, 255});
  }
}

void WorldRenderer::DrawPlayerSprite(int tileX, int tileY, int tileSize,
                                     const CharacterDefinition &hero,
                                     AssetManager &assets, float animTime,
                                     FacingDir dir, bool isMoving) {
  const float ts = static_cast<float>(tileSize);
  const float pad = ts * 0.05f;
  Rectangle dest{static_cast<float>(tileX) * ts + pad,
                 static_cast<float>(tileY) * ts + pad, ts - pad * 2.0f,
                 ts - pad * 2.0f};

  DrawEllipse(static_cast<int>(dest.x + dest.width * 0.5f),
              static_cast<int>(dest.y + dest.height - 2.0f),
              dest.width * 0.38f, dest.height * 0.15f, Color{0, 0, 0, 110});

  const SpriteRect src =
      ComputeAnimatedRect(hero.sourceRect, hero.walkAnim, animTime, dir, isMoving);
  DrawSpriteRegion(assets, hero.spritePath, src, dest, BLUE);
}
