
#include "Renderer.hpp"
#include "raylib.h"

void Renderer::Render(const World &world, const Player &player,
                      const Entity &npc) const {
  constexpr int tileSize = World::TILE_SIZE;

  BeginDrawing();
  ClearBackground(RAYWHITE);

  // Draw the world
  for (int y = 0; y < World::MAP_HEIGHT; y++) {
    for (int x = 0; x < World::MAP_WIDTH; x++) {
      int screenX = x * tileSize;
      int screenY = y * tileSize;

      Color tileColor = world.GetTile(x, y) == TileType::Grass
                            ? Color{104, 166, 84, 255}
                            : Color{76, 76, 76, 255};

      DrawRectangle(screenX, screenY, tileSize, tileSize, tileColor);

      DrawRectangleLines(screenX, screenY, tileSize, tileSize,
                         Color{0, 0, 0, 35});
    }
  }

  // Draw player
  DrawRectangle(player.GetX() * tileSize + 6, player.GetY() * tileSize + 6,
                tileSize - 12, tileSize - 12, BLUE);

  // Draw NPC
  DrawRectangle(npc.GetX() * tileSize + 6, npc.GetY() * tileSize + 6,
                tileSize - 12, tileSize - 12, RED);

  // Draw basic instructions
  DrawText("Move: WASD / Arrow Keys", 20, 500, 20, DARKGRAY);

  DrawText("Blue: Player   Red: NPC", 20, 530, 20, DARKGRAY);

  EndDrawing();
}
