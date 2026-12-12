#include "editor/ViewportTransform.hpp"
#include <algorithm>
#include <cmath>

bool ViewportTransform::ContainsScreenPoint(float screenX, float screenY) const {
  return screenX >= viewportX && screenX < viewportX + viewportW &&
         screenY >= viewportY && screenY < viewportY + viewportH;
}

WorldPoint ViewportTransform::ScreenToWorld(float screenX, float screenY) const {
  const float safeZoom = zoom > 0.001f ? zoom : 1.0f;
  return {(screenX - (viewportX + panX)) / safeZoom,
          (screenY - (viewportY + panY)) / safeZoom};
}

WorldPoint ViewportTransform::WorldToScreen(float worldX, float worldY) const {
  return {worldX * zoom + (viewportX + panX),
          worldY * zoom + (viewportY + panY)};
}

TileCoord ViewportTransform::WorldToTile(float worldX, float worldY) const {
  if (tileSize <= 0) {
    return {0, 0, false};
  }
  const float invTile = 1.0f / static_cast<float>(tileSize);
  const int tx = static_cast<int>(std::floor(worldX * invTile));
  const int ty = static_cast<int>(std::floor(worldY * invTile));
  return {tx, ty, true};
}

TileCoord ViewportTransform::ScreenToTile(float screenX, float screenY,
                                          int mapWidth, int mapHeight) const {
  if (!ContainsScreenPoint(screenX, screenY) || tileSize <= 0) {
    return {-1, -1, false};
  }
  const WorldPoint world = ScreenToWorld(screenX, screenY);
  const TileCoord raw = WorldToTile(world.x, world.y);
  if (!raw.valid || raw.x < 0 || raw.x >= mapWidth || raw.y < 0 ||
      raw.y >= mapHeight) {
    return {-1, -1, false};
  }
  return {raw.x, raw.y, true};
}

void ViewportTransform::ZoomAtScreenPoint(float screenX, float screenY,
                                          float newZoom) {
  const float clamped = std::clamp(newZoom, 0.4f, 4.0f);
  const WorldPoint before = ScreenToWorld(screenX, screenY);
  zoom = clamped;
  panX = screenX - viewportX - before.x * zoom;
  panY = screenY - viewportY - before.y * zoom;
}
