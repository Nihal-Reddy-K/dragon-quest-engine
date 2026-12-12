#include "Game.hpp"
#include "raylib.h"

#include <cstdlib>
#include <iostream>

namespace {
EnemyDefinition CreateTestSlimeDefinition() {
  return {"slime", "Slime", {40, 40, 10, 2}, 100};
}
} // namespace

Game::Game() : player(2, 2), enemy(5, 5, CreateTestSlimeDefinition()) {
  player.GetInventory().AddItem("herb");
}

void Game::Initialize() {
  constexpr int screenWidth = 960;
  constexpr int screenHeight = 640;

  InitWindow(screenWidth, screenHeight, "Dragon Quest RPG");
  SetTargetFPS(60);
}

void Game::Run() {
  while (!WindowShouldClose()) {
    Update();
    Render();
  }
}

void Game::Update() {
  if (!player.IsAlive()) {
    return;
  }

  HandleMovement();
  HandleCombat();
}

void Game::HandleMovement() {
  int dx = 0;
  int dy = 0;

  if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP)) {
    dy = -1;
  } else if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN)) {
    dy = 1;
  } else if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT)) {
    dx = -1;
  } else if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) {
    dx = 1;
  }

  if (dx == 0 && dy == 0) {
    return;
  }

  const int targetX = player.GetX() + dx;
  const int targetY = player.GetY() + dy;
  const bool blockedByLivingEnemy =
      enemy.IsAlive() && targetX == enemy.GetX() && targetY == enemy.GetY();

  if (!blockedByLivingEnemy) {
    player.Move(dx, dy, world);
  }
}

void Game::HandleCombat() {
  if (!IsKeyPressed(KEY_SPACE) || !player.IsAlive() || !enemy.IsAlive()) {
    return;
  }

  const int distance = std::abs(player.GetX() - enemy.GetX()) +
                       std::abs(player.GetY() - enemy.GetY());

  if (distance > 1) {
    return;
  }

  const int damage = enemy.TakeDamage(player.GetStats().attack);
  std::cout << "You dealt " << damage << " damage to " << enemy.GetName()
            << "! (" << enemy.GetStats().health << "/"
            << enemy.GetStats().maxHealth << " HP)\n";

  if (!enemy.IsAlive()) {
    const int xpReward = enemy.GetExperienceReward();
    const int previousLevel = player.GetLevel();
    player.GainExperience(xpReward);

    std::cout << enemy.GetName() << " defeated! +" << xpReward << " XP\n";
    if (player.GetLevel() > previousLevel) {
      std::cout << "Level up! You are now level " << player.GetLevel()
                << "!\n";
    }
    return;
  }

  const int enemyDamage = player.TakeDamage(enemy.GetStats().attack);
  std::cout << enemy.GetName() << " dealt " << enemyDamage << " damage! ("
            << player.GetStats().health << "/" << player.GetStats().maxHealth
            << " HP)\n";

  if (!player.IsAlive()) {
    std::cout << "You were defeated!\n";
  }
}

void Game::Render() { renderer.Render(world, player, enemy); }

void Game::Shutdown() { CloseWindow(); }
