
#include "Game.hpp"
#include "raylib.h"

Game::Game() : player(2, 2), npc(12, 7) {}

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

  if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP))
    player.Move(0, -1, world);

  else if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN))
    player.Move(0, 1, world);

  else if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT))
    player.Move(-1, 0, world);

  else if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT))
    player.Move(1, 0, world);
}

void Game::Render() { renderer.Render(world, player, npc); }

void Game::Shutdown() { CloseWindow(); }
