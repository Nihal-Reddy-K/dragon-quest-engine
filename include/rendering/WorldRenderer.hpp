#pragma once

#include "data/Definitions.hpp"
#include "editor/ViewportTransform.hpp"
#include "raylib.h"
#include "rendering/AssetManager.hpp"
#include <string>
#include <unordered_map>

enum class FacingDir { Down = 0, Up = 1, Left = 2, Right = 3 };

class WorldRenderer {
public:
  static Camera2D ToRaylibCamera(const ViewportTransform &vt);

  static SpriteRect ComputeAnimatedRect(SpriteRect base,
                                        const AnimationSpec &anim, float time,
                                        FacingDir dir = FacingDir::Down,
                                        bool isMoving = true);

  static void DrawSpriteRegion(AssetManager &assets,
                               const std::string &spritePath,
                               const SpriteRect &src, Rectangle dest,
                               Color fallbackColor, Color tint = WHITE,
                               bool flipX = false);

  static void DrawMapLayers(const MapDefinition &map,
                            const std::unordered_map<std::string, TileDefinition> &tiles,
                            AssetManager &assets, const ViewportTransform &vt,
                            bool drawOverheadPass, bool showGrid, float animTime);

  static void DrawEntityPlacement(const MapEntityPlacement &entity,
                                  int tileSize, AssetManager &assets,
                                  bool selected = false, float animTime = 0.0f,
                                  FacingDir dir = FacingDir::Down,
                                  bool isMoving = false);

  static void DrawPlayerSprite(int tileX, int tileY, int tileSize,
                               const CharacterDefinition &hero,
                               AssetManager &assets, float animTime,
                               FacingDir dir, bool isMoving);
};
