#include "Renderer.hpp"
#include "raylib.h"

void Renderer::Render(const World &world, const Player &player,
                      const Enemy &enemy) const {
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

  // Draw enemy only if alive
  if (enemy.IsAlive()) {
    DrawRectangle(enemy.GetX() * tileSize + 6, enemy.GetY() * tileSize + 6,
                  tileSize - 12, tileSize - 12, RED);
  }

  // Instructions
  DrawText("Move: WASD / Arrow Keys", 20, 500, 20, DARKGRAY);
  DrawText("SPACE: Attack (when next to enemy)", 20, 530, 20, DARKGRAY);
  DrawText("Blue: Player   Red: Enemy", 20, 560, 20, DARKGRAY);

  // Read-only status display
  const Stats &stats = player.GetStats();
  DrawText(TextFormat("HP: %d/%d   LV: %d   XP: %d/%d   Items: %d",
                      stats.health, stats.maxHealth, player.GetLevel(),
                      player.GetExperience(), player.GetExperienceToNextLevel(),
                      static_cast<int>(player.GetInventory().GetItemCount())),
           20, 595, 20, player.IsAlive() ? DARKBLUE : RED);

  EndDrawing();
}
