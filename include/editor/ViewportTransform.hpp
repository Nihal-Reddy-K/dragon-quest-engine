#pragma once

struct WorldPoint {
  float x = 0.0f;
  float y = 0.0f;
};

struct TileCoord {
  int x = 0;
  int y = 0;
  bool valid = false;
};

// Single source of truth for screen <-> world <-> tile coordinate mapping.
// Matches raylib Camera2D with target = {0, 0}, offset = {viewportX + panX,
// viewportY + panY}, zoom = zoom.
class ViewportTransform {
public:
  float viewportX = 0.0f;
  float viewportY = 0.0f;
  float viewportW = 0.0f;
  float viewportH = 0.0f;
  float panX = 0.0f;
  float panY = 0.0f;
  float zoom = 1.0f;
  int tileSize = 32;

  bool ContainsScreenPoint(float screenX, float screenY) const;
  WorldPoint ScreenToWorld(float screenX, float screenY) const;
  WorldPoint WorldToScreen(float worldX, float worldY) const;
  TileCoord WorldToTile(float worldX, float worldY) const;
  TileCoord ScreenToTile(float screenX, float screenY, int mapWidth,
                         int mapHeight) const;

  void ZoomAtScreenPoint(float screenX, float screenY, float newZoom);
};
